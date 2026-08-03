/********************************************************************
 * FileName:        MiWiPRO_Test.c
 *
 * Purpose:
 *   Drop-in MiWi PRO implementation with a non-blocking application
 *   unicast queue.
 *
 * Build requirement:
 *   Compile this file instead of MiWiPRO.c.  This file includes the vendor
 *   implementation after renaming three entry points, then supplies public
 *   wrappers that service the queued-unicast state machine.
 *
 * Scope:
 *   - Removes the two-second MiWi PRO ACK wait from the new queued API.
 *   - Adds four copied-payload transaction slots.
 *   - Adds bounded ACK-timeout retries with randomized backoff.
 *   - Preserves the original stack and legacy MiApp_UnicastConnection().
 *   - MiMAC_SendPacket() remains synchronous (up to about 40 ms with
 *     VERIFY_TRANSMIT enabled).
 ********************************************************************/

#include "ConfigApp.h"

#if defined(PROTOCOL_MIWI_PRO)

#include "WirelessProtocols/MiWiPRO/MiWiPRO_Test.h"
#include "WirelessProtocols/MCHP_API.h"

/*
 * Rename the vendor entry points that require wrappers.  All other vendor
 * symbols retain their normal public names.
 */
#define MiWiPROTasks             MiWiPROTasks_Vendor
#define MiApp_MessageAvailable   MiApp_MessageAvailable_Vendor
#define MiApp_ProtocolInit       MiApp_ProtocolInit_Vendor
#define MiApp_UnicastConnection  MiApp_UnicastConnection_Vendor
#define MiApp_UnicastAddress     MiApp_UnicastAddress_Vendor
#define MiApp_BroadcastPacket    MiApp_BroadcastPacket_Vendor
#define MultiCast                MultiCast_Vendor

/* Prototypes required by calls that precede the vendor definitions. */
void MiWiPROTasks_Vendor(void);
BOOL MiApp_MessageAvailable_Vendor(void);
BOOL MiApp_ProtocolInit_Vendor(BOOL bNetworkFreezer);
BOOL MiApp_UnicastConnection_Vendor(BYTE connectionIndex,
                                    BOOL securityEnabled);
BOOL MiApp_UnicastAddress_Vendor(BYTE *destinationAddress,
                                 BOOL permanentAddress,
                                 BOOL securityEnabled);
BOOL MiApp_BroadcastPacket_Vendor(BOOL securityEnabled);
BOOL MultiCast_Vendor(BYTE multiCastMode, BOOL securityEnabled);

#include "MiWiPRO.c"

#undef MiWiPROTasks
#undef MiApp_MessageAvailable
#undef MiApp_ProtocolInit
#undef MiApp_UnicastConnection
#undef MiApp_UnicastAddress
#undef MiApp_BroadcastPacket
#undef MultiCast

#define MIWI_INVALID_TX_SLOT     0xFFu
#define MIWI_QUEUED_TX_ID_PRESENT 0x08u
#define MIWI_UNICAST_DUPLICATE_WINDOW \
    ((MIWI_PRO_ACK_TIMEOUT * (MIWI_UNICAST_RETRY_COUNT + 1ul)) + \
     ONE_SECOND)

typedef struct
{
    BYTE handle;
    MIWI_UNICAST_STATUS status;
    BYTE connectionIndex;
    BYTE nextQueuedSlot;

    WORD_VAL destinationPAN;
    WORD_VAL destinationAddress;

    BYTE payloadLength;
    BYTE payload[TX_BUFFER_SIZE];

    BYTE miwiSequence;
    BYTE retryCount;
    BOOL securityEnabled;
    WORD transactionId;

    MIWI_TICK stateTick;
    DWORD retryDelayTicks;
} MIWI_UNICAST_TRANSACTION;

typedef struct
{
    BOOL valid;
    WORD_VAL sourcePAN;
    WORD_VAL sourceAddress;
    WORD transactionId;
    MIWI_TICK receivedTick;
} MIWI_UNICAST_RX_RECORD;

static MIWI_UNICAST_TRANSACTION
    MiWiUnicastQueue[MIWI_UNICAST_QUEUE_SIZE];
static MIWI_UNICAST_RX_RECORD
    MiWiUnicastRxHistory[MIWI_UNICAST_RX_HISTORY_SIZE];

static BYTE MiWiActiveTxSlot = MIWI_INVALID_TX_SLOT;
static BYTE MiWiQueueHead = MIWI_INVALID_TX_SLOT;
static BYTE MiWiQueueTail = MIWI_INVALID_TX_SLOT;
static BYTE MiWiNextTxHandle = 1u;
static WORD MiWiNextTransactionId = 1u;
static BOOL MiWiLegacyTxInProgress = FALSE;


static BOOL MiWiPRO_TestIsTerminalStatus(MIWI_UNICAST_STATUS status)
{
    switch(status)
    {
        case MIWI_UNICAST_MAC_ACCEPTED:
        case MIWI_UNICAST_DELIVERED:
        case MIWI_UNICAST_INDIRECT_QUEUED:
        case MIWI_UNICAST_FORWARDED_TO_SLEEPING_PARENT:
        case MIWI_UNICAST_ROUTE_FAILED:
        case MIWI_UNICAST_ACK_TIMEOUT:
        case MIWI_UNICAST_CONNECTION_INVALID:
            return TRUE;

        default:
            return FALSE;
    }
}


static void MiWiPRO_TestInitializeQueue(void)
{
    BYTE i;

    MiWiActiveTxSlot = MIWI_INVALID_TX_SLOT;
    MiWiQueueHead = MIWI_INVALID_TX_SLOT;
    MiWiQueueTail = MIWI_INVALID_TX_SLOT;
    MiWiNextTxHandle = 1u;
    MiWiNextTransactionId = 1u;
    MiWiLegacyTxInProgress = FALSE;

    for(i = 0u; i < MIWI_UNICAST_QUEUE_SIZE; i++)
    {
        MiWiUnicastQueue[i].handle = 0u;
        MiWiUnicastQueue[i].status = MIWI_UNICAST_FREE;
        MiWiUnicastQueue[i].nextQueuedSlot = MIWI_INVALID_TX_SLOT;
        MiWiUnicastQueue[i].payloadLength = 0u;
        MiWiUnicastQueue[i].retryCount = 0u;
        MiWiUnicastQueue[i].miwiSequence = 0xFFu;
        MiWiUnicastQueue[i].retryDelayTicks = 0ul;
    }

    for(i = 0u; i < MIWI_UNICAST_RX_HISTORY_SIZE; i++)
    {
        MiWiUnicastRxHistory[i].valid = FALSE;
    }
}


static WORD MiWiPRO_TestAllocateTransactionId(void)
{
    WORD transactionId;

    transactionId = MiWiNextTransactionId++;

    if(MiWiNextTransactionId == 0u)
    {
        MiWiNextTransactionId = 1u;
    }

    return transactionId;
}


/*
 * Returns TRUE after discarding a duplicate queued unicast.  A duplicate is
 * still acknowledged by the vendor RX path before it is hidden from the
 * application, allowing an ACK-lost sender to finish its transaction.
 */
static BOOL MiWiPRO_TestFilterQueuedDuplicate(void)
{
    BYTE i;
    BYTE freeSlot;
    BYTE replacementSlot;
    DWORD age;
    DWORD oldestAge;
    WORD transactionId;
    WORD_VAL sourcePAN;
    WORD_VAL sourceAddress;
    MIWI_TICK now;

    if(MiWiPROStateMachine.bits.RxHasUserData == 0u ||
       MACRxPacket.flags.bits.broadcast ||
       MACRxPacket.PayloadLen <
           (MIWI_PRO_HEADER_LEN + MIWI_UNICAST_TRANSACTION_ID_SIZE) ||
       (MACRxPacket.Payload[1] & MIWI_QUEUED_TX_ID_PRESENT) == 0u)
    {
        return FALSE;
    }

    sourcePAN.v[0] = MACRxPacket.Payload[6];
    sourcePAN.v[1] = MACRxPacket.Payload[7];
    sourceAddress.v[0] = MACRxPacket.Payload[8];
    sourceAddress.v[1] = MACRxPacket.Payload[9];
    transactionId = MACRxPacket.Payload[
        MACRxPacket.PayloadLen - MIWI_UNICAST_TRANSACTION_ID_SIZE];
    transactionId |= ((WORD)
        MACRxPacket.Payload[MACRxPacket.PayloadLen - 1u]) << 8;

    now = MiWi_TickGet();
    freeSlot = MIWI_INVALID_TX_SLOT;
    replacementSlot = MIWI_INVALID_TX_SLOT;
    oldestAge = 0ul;

    for(i = 0u; i < MIWI_UNICAST_RX_HISTORY_SIZE; i++)
    {
        if(MiWiUnicastRxHistory[i].valid)
        {
            age = MiWi_TickGetDiff(
                now, MiWiUnicastRxHistory[i].receivedTick);

            if(age > MIWI_UNICAST_DUPLICATE_WINDOW)
            {
                MiWiUnicastRxHistory[i].valid = FALSE;

                if(freeSlot == MIWI_INVALID_TX_SLOT)
                {
                    freeSlot = i;
                }

                continue;
            }

            if(MiWiUnicastRxHistory[i].sourcePAN.Val == sourcePAN.Val &&
               MiWiUnicastRxHistory[i].sourceAddress.Val ==
                   sourceAddress.Val &&
               MiWiUnicastRxHistory[i].transactionId == transactionId)
            {
                MiApp_DiscardMessage();
                return TRUE;
            }

            if(replacementSlot == MIWI_INVALID_TX_SLOT || age > oldestAge)
            {
                replacementSlot = i;
                oldestAge = age;
            }
        }
        else if(freeSlot == MIWI_INVALID_TX_SLOT)
        {
            freeSlot = i;
        }
    }

    if(freeSlot < MIWI_UNICAST_RX_HISTORY_SIZE)
    {
        replacementSlot = freeSlot;
    }

    if(replacementSlot < MIWI_UNICAST_RX_HISTORY_SIZE)
    {
        MiWiUnicastRxHistory[replacementSlot].valid = TRUE;
        MiWiUnicastRxHistory[replacementSlot].sourcePAN.Val = sourcePAN.Val;
        MiWiUnicastRxHistory[replacementSlot].sourceAddress.Val =
            sourceAddress.Val;
        MiWiUnicastRxHistory[replacementSlot].transactionId = transactionId;
        MiWiUnicastRxHistory[replacementSlot].receivedTick = now;
    }

    /* The private transaction ID is a suffix, so the payload stays aligned. */
    rxMessage.PayloadSize -= MIWI_UNICAST_TRANSACTION_ID_SIZE;

    return FALSE;
}


static BYTE MiWiPRO_TestAllocateHandle(void)
{
    BYTE candidate;
    BYTE i;
    BOOL inUse;

    do
    {
        candidate = MiWiNextTxHandle++;

        if(MiWiNextTxHandle == 0u)
        {
            MiWiNextTxHandle = 1u;
        }

        if(candidate == 0u)
        {
            continue;
        }

        inUse = FALSE;

        for(i = 0u; i < MIWI_UNICAST_QUEUE_SIZE; i++)
        {
            if(MiWiUnicastQueue[i].status != MIWI_UNICAST_FREE &&
               MiWiUnicastQueue[i].handle == candidate)
            {
                inUse = TRUE;
                break;
            }
        }
    }
    while(inUse);

    return candidate;
}


static BOOL MiWiPRO_TestHasPendingQueuedTx(void)
{
    return (MiWiActiveTxSlot < MIWI_UNICAST_QUEUE_SIZE ||
            MiWiQueueHead < MIWI_UNICAST_QUEUE_SIZE) ? TRUE : FALSE;
}


static BOOL MiWiPRO_TestConnectionStillMatches(
    const MIWI_UNICAST_TRANSACTION *transaction)
{
    BYTE connectionIndex;

    connectionIndex = transaction->connectionIndex;

    if(connectionIndex >= CONNECTION_SIZE ||
       ConnectionTable[connectionIndex].status.bits.isValid == 0u)
    {
        return FALSE;
    }

    if(ConnectionTable[connectionIndex].PANID.Val !=
           transaction->destinationPAN.Val ||
       ConnectionTable[connectionIndex].AltAddress.Val !=
           transaction->destinationAddress.Val)
    {
        return FALSE;
    }

    return TRUE;
}


static void MiWiPRO_TestCompleteActive(MIWI_UNICAST_STATUS status)
{
    if(MiWiActiveTxSlot >= MIWI_UNICAST_QUEUE_SIZE)
    {
        return;
    }

    MiWiUnicastQueue[MiWiActiveTxSlot].status = status;
    MiWiActiveTxSlot = MIWI_INVALID_TX_SLOT;
    MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0u;
}


static void MiWiPRO_TestStartQueuedUnicast(BYTE slot)
{
    BYTE i;
    BYTE frameControl;
    BOOL localSleepingChild;
    MIWI_UNICAST_TRANSACTION *transaction;

    if(slot >= MIWI_UNICAST_QUEUE_SIZE)
    {
        return;
    }

    transaction = &MiWiUnicastQueue[slot];
    MiWiActiveTxSlot = slot;

    if(MiWiPRO_TestConnectionStillMatches(transaction) == FALSE)
    {
        MiWiPRO_TestCompleteActive(MIWI_UNICAST_CONNECTION_INVALID);
        return;
    }

    /* Restore this request into the vendor stack's single TX buffer. */
    MiApp_FlushTx();

    for(i = 0u; i < transaction->payloadLength; i++)
    {
        MiApp_WriteData(transaction->payload[i]);
    }

    /* Preserve the vendor stack-report discriminator at payload byte zero. */
    if(transaction->payload[0] != MIWI_PRO_STACK_REPORT_TYPE)
    {
        MiApp_WriteData((BYTE)transaction->transactionId);
        MiApp_WriteData((BYTE)(transaction->transactionId >> 8));
    }

    if(MiWiPROAckRequired &&
       transaction->payloadLength > 0u &&
       transaction->payload[0] != MIWI_PRO_STACK_REPORT_TYPE)
    {
        frameControl = 0x06u | MIWI_QUEUED_TX_ID_PRESENT;
        MiWiPROStateMachine.bits.MiWiPROAckInProgress = 1u;
        AcknowledgementSeq = MiWiPROSeqNum;
        AcknowledgementAddr.Val = transaction->destinationAddress.Val;
    }
    else
    {
        frameControl = 0x02u;

        if(transaction->payload[0] != MIWI_PRO_STACK_REPORT_TYPE)
        {
            frameControl |= MIWI_QUEUED_TX_ID_PRESENT;
        }

        MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0u;
    }

    TxBuffer[0] = defaultHops;
    TxBuffer[1] = frameControl;
    TxBuffer[2] = transaction->destinationPAN.v[0];
    TxBuffer[3] = transaction->destinationPAN.v[1];
    TxBuffer[4] = transaction->destinationAddress.v[0];
    TxBuffer[5] = transaction->destinationAddress.v[1];
    TxBuffer[6] = myPANID.v[0];
    TxBuffer[7] = myPANID.v[1];
    TxBuffer[8] = myShortAddress.v[0];
    TxBuffer[9] = myShortAddress.v[1];

    transaction->miwiSequence = MiWiPROSeqNum;
    TxBuffer[10] = MiWiPROSeqNum++;

    if(RouteMessage(transaction->destinationPAN,
                    transaction->destinationAddress,
                    transaction->securityEnabled) == FALSE)
    {
        MiWiPRO_TestCompleteActive(MIWI_UNICAST_ROUTE_FAILED);
        return;
    }

    localSleepingChild =
        (transaction->destinationAddress.v[1] == myShortAddress.v[1]) &&
        (transaction->destinationAddress.v[0] > 0x80u);

    if(localSleepingChild)
    {
        MiWiPRO_TestCompleteActive(MIWI_UNICAST_INDIRECT_QUEUED);
        return;
    }

    if(transaction->destinationAddress.v[0] > 0x80u)
    {
        MiWiPRO_TestCompleteActive(
            MIWI_UNICAST_FORWARDED_TO_SLEEPING_PARENT);
        return;
    }

    if(MiWiPROStateMachine.bits.MiWiPROAckInProgress)
    {
        transaction->status = MIWI_UNICAST_WAITING_ACK;
        transaction->stateTick = MiWi_TickGet();
        return;
    }

    MiWiPRO_TestCompleteActive(MIWI_UNICAST_MAC_ACCEPTED);
}


static void MiWiPRO_TestServiceQueue(void)
{
    BYTE i;
    BYTE delayMilliseconds;
    MIWI_TICK now;
    MIWI_UNICAST_TRANSACTION *transaction;

    now = MiWi_TickGet();

    if(MiWiActiveTxSlot < MIWI_UNICAST_QUEUE_SIZE)
    {
        transaction = &MiWiUnicastQueue[MiWiActiveTxSlot];

        switch(transaction->status)
        {
            case MIWI_UNICAST_WAITING_ACK:
                /*
                 * The vendor MAC cannot expose an ACK queued behind an
                 * application packet until that packet is discarded.  Pause
                 * the ACK timer instead of generating a false retry.
                 */
                if(MiWiPROStateMachine.bits.RxHasUserData)
                {
                    transaction->stateTick = now;
                }
                else if(MiWi_TickGetDiff(now, transaction->stateTick) >
                   MIWI_PRO_ACK_TIMEOUT)
                {
                    MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0u;

                    if(transaction->retryCount <
                       MIWI_UNICAST_RETRY_COUNT)
                    {
                        transaction->retryCount++;

                        delayMilliseconds =
                            MIWI_UNICAST_RETRY_MIN_MS +
                            (TMRL % MIWI_UNICAST_RETRY_RANGE_MS);

                        transaction->retryDelayTicks =
                            ((DWORD)ONE_MILI_SECOND) *
                            delayMilliseconds;

                        transaction->stateTick = now;
                        transaction->status = MIWI_UNICAST_RETRY_DELAY;
                    }
                    else
                    {
                        MiWiPRO_TestCompleteActive(
                            MIWI_UNICAST_ACK_TIMEOUT);
                    }
                }
                break;

            case MIWI_UNICAST_RETRY_DELAY:
                if(MiWi_TickGetDiff(now, transaction->stateTick) >
                   transaction->retryDelayTicks)
                {
                    MiWiPRO_TestStartQueuedUnicast(MiWiActiveTxSlot);
                }
                break;

            default:
                break;
        }

        return;
    }

    /* Pop the oldest accepted request from the FIFO. */
    if(MiWiQueueHead < MIWI_UNICAST_QUEUE_SIZE)
    {
        i = MiWiQueueHead;
        MiWiQueueHead = MiWiUnicastQueue[i].nextQueuedSlot;
        MiWiUnicastQueue[i].nextQueuedSlot = MIWI_INVALID_TX_SLOT;

        if(MiWiQueueHead >= MIWI_UNICAST_QUEUE_SIZE)
        {
            MiWiQueueTail = MIWI_INVALID_TX_SLOT;
        }

        MiWiPRO_TestStartQueuedUnicast(i);
    }
}


/*
 * Public task wrapper.  RX processing runs before timeout evaluation so an
 * ACK already buffered by the radio wins over a timeout occurring on the
 * same scheduler pass.
 */
void MiWiPROTasks(void)
{
    BOOL ackWasPending;
    BOOL userDataWasPending;

    ackWasPending = FALSE;
    userDataWasPending =
        MiWiPROStateMachine.bits.RxHasUserData ? TRUE : FALSE;

    if(MiWiActiveTxSlot < MIWI_UNICAST_QUEUE_SIZE &&
       MiWiUnicastQueue[MiWiActiveTxSlot].status ==
           MIWI_UNICAST_WAITING_ACK &&
       MiWiPROStateMachine.bits.MiWiPROAckInProgress)
    {
        ackWasPending = TRUE;
    }

    MiWiPROTasks_Vendor();

    if(userDataWasPending == FALSE &&
       MiWiPROStateMachine.bits.RxHasUserData)
    {
        MiWiPRO_TestFilterQueuedDuplicate();
    }

    /*
     * The vendor RX path clears MiWiPROAckInProgress only after matching the
     * MiWi sequence and source short address stored in AcknowledgementSeq /
     * AcknowledgementAddr.
     */
    if(ackWasPending &&
       MiWiActiveTxSlot < MIWI_UNICAST_QUEUE_SIZE &&
       MiWiUnicastQueue[MiWiActiveTxSlot].status ==
           MIWI_UNICAST_WAITING_ACK &&
       MiWiPROStateMachine.bits.MiWiPROAckInProgress == 0u)
    {
        MiWiPRO_TestCompleteActive(MIWI_UNICAST_DELIVERED);
    }

    MiWiPRO_TestServiceQueue();
}


BOOL MiApp_MessageAvailable(void)
{
    MiWiPROTasks();
    return MiWiPROStateMachine.bits.RxHasUserData;
}


BOOL MiApp_ProtocolInit(BOOL bNetworkFreezer)
{
    BOOL result;

    result = MiApp_ProtocolInit_Vendor(bNetworkFreezer);
    MiWiPRO_TestInitializeQueue();

    return result;
}


BOOL MiApp_UnicastConnection(BYTE connectionIndex, BOOL securityEnabled)
{
    BOOL result;

    if(MiWiLegacyTxInProgress || MiWiPRO_TestHasPendingQueuedTx())
    {
        return FALSE;
    }

    MiWiLegacyTxInProgress = TRUE;
    result = MiApp_UnicastConnection_Vendor(connectionIndex,
                                            securityEnabled);
    MiWiLegacyTxInProgress = FALSE;
    return result;
}


BOOL MiApp_UnicastAddress(BYTE *destinationAddress,
                          BOOL permanentAddress,
                          BOOL securityEnabled)
{
    BOOL result;

    if(MiWiLegacyTxInProgress || MiWiPRO_TestHasPendingQueuedTx())
    {
        return FALSE;
    }

    MiWiLegacyTxInProgress = TRUE;
    result = MiApp_UnicastAddress_Vendor(destinationAddress,
                                         permanentAddress,
                                         securityEnabled);
    MiWiLegacyTxInProgress = FALSE;
    return result;
}


BOOL MiApp_BroadcastPacket(BOOL securityEnabled)
{
    BOOL result;

    if(MiWiLegacyTxInProgress)
    {
        return FALSE;
    }

    MiWiLegacyTxInProgress = TRUE;
    result = MiApp_BroadcastPacket_Vendor(securityEnabled);
    MiWiLegacyTxInProgress = FALSE;
    return result;
}


BOOL MultiCast(BYTE multiCastMode, BOOL securityEnabled)
{
    BOOL result;

    if(MiWiLegacyTxInProgress)
    {
        return FALSE;
    }

    MiWiLegacyTxInProgress = TRUE;
    result = MultiCast_Vendor(multiCastMode, securityEnabled);
    MiWiLegacyTxInProgress = FALSE;
    return result;
}


BOOL MiApp_QueueUnicastConnection(BYTE connectionIndex,
                                  BOOL securityEnabled,
                                  BYTE *transactionHandle)
{
    BYTE slot;
    BYTE payloadIndex;
    BYTE payloadLength;
    MIWI_UNICAST_TRANSACTION *transaction;

    if(transactionHandle == NULL)
    {
        return FALSE;
    }

    if(connectionIndex >= CONNECTION_SIZE)
    {
        return FALSE;
    }

    if(ConnectionTable[connectionIndex].status.bits.isValid == 0u)
    {
        return FALSE;
    }

    if(MiWiLegacyTxInProgress)
    {
        return FALSE;
    }

    if(TxData < MIWI_PRO_HEADER_LEN)
    {
        return FALSE;
    }

    payloadLength = TxData - MIWI_PRO_HEADER_LEN;

    if(payloadLength == 0u || payloadLength > TX_BUFFER_SIZE)
    {
        return FALSE;
    }

    if(TxBuffer[MIWI_PRO_HEADER_LEN] != MIWI_PRO_STACK_REPORT_TYPE &&
       payloadLength >
           (TX_BUFFER_SIZE - MIWI_UNICAST_TRANSACTION_ID_SIZE))
    {
        return FALSE;
    }

    for(slot = 0u; slot < MIWI_UNICAST_QUEUE_SIZE; slot++)
    {
        if(MiWiUnicastQueue[slot].status == MIWI_UNICAST_FREE)
        {
            break;
        }
    }

    if(slot >= MIWI_UNICAST_QUEUE_SIZE)
    {
        return FALSE;
    }

    transaction = &MiWiUnicastQueue[slot];
    transaction->handle = MiWiPRO_TestAllocateHandle();
    transaction->connectionIndex = connectionIndex;
    transaction->nextQueuedSlot = MIWI_INVALID_TX_SLOT;
    transaction->destinationPAN.Val =
        ConnectionTable[connectionIndex].PANID.Val;
    transaction->destinationAddress.Val =
        ConnectionTable[connectionIndex].AltAddress.Val;
    transaction->payloadLength = payloadLength;
    transaction->securityEnabled = securityEnabled;
    transaction->transactionId = MiWiPRO_TestAllocateTransactionId();
    transaction->retryCount = 0u;
    transaction->miwiSequence = 0xFFu;
    transaction->retryDelayTicks = 0ul;

    for(payloadIndex = 0u;
        payloadIndex < payloadLength;
        payloadIndex++)
    {
        transaction->payload[payloadIndex] =
            TxBuffer[MIWI_PRO_HEADER_LEN + payloadIndex];
    }

    transaction->status = MIWI_UNICAST_QUEUED;

    if(MiWiQueueTail < MIWI_UNICAST_QUEUE_SIZE)
    {
        MiWiUnicastQueue[MiWiQueueTail].nextQueuedSlot = slot;
    }
    else
    {
        MiWiQueueHead = slot;
    }

    MiWiQueueTail = slot;
    *transactionHandle = transaction->handle;

    return TRUE;
}


BOOL MiApp_GetUnicastResult(BYTE transactionHandle,
                            MIWI_UNICAST_STATUS *result)
{
    BYTE i;

    if(transactionHandle == 0u || result == NULL)
    {
        return FALSE;
    }

    for(i = 0u; i < MIWI_UNICAST_QUEUE_SIZE; i++)
    {
        if(MiWiUnicastQueue[i].status != MIWI_UNICAST_FREE &&
           MiWiUnicastQueue[i].handle == transactionHandle)
        {
            *result = MiWiUnicastQueue[i].status;
            return TRUE;
        }
    }

    return FALSE;
}


BOOL MiApp_ReleaseUnicastResult(BYTE transactionHandle)
{
    BYTE i;

    if(transactionHandle == 0u)
    {
        return FALSE;
    }

    for(i = 0u; i < MIWI_UNICAST_QUEUE_SIZE; i++)
    {
        if(MiWiUnicastQueue[i].status != MIWI_UNICAST_FREE &&
           MiWiUnicastQueue[i].handle == transactionHandle)
        {
            if(MiWiPRO_TestIsTerminalStatus(
                   MiWiUnicastQueue[i].status) == FALSE)
            {
                return FALSE;
            }

            MiWiUnicastQueue[i].status = MIWI_UNICAST_FREE;
            MiWiUnicastQueue[i].handle = 0u;
            MiWiUnicastQueue[i].payloadLength = 0u;
            return TRUE;
        }
    }

    return FALSE;
}


BYTE MiApp_UnicastQueueDepth(void)
{
    BYTE i;
    BYTE count;

    count = 0u;

    for(i = 0u; i < MIWI_UNICAST_QUEUE_SIZE; i++)
    {
        if(MiWiUnicastQueue[i].status != MIWI_UNICAST_FREE)
        {
            count++;
        }
    }

    return count;
}

#endif /* PROTOCOL_MIWI_PRO */
