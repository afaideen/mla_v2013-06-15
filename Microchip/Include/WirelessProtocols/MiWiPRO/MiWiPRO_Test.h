/********************************************************************
 * FileName:        MiWiPRO_Test.h
 *
 * Purpose:
 *   Non-blocking queued-unicast extension for the MLA MiWi PRO stack.
 *
 * Integration:
 *   Compile MiWiPRO_Test.c instead of MiWiPRO.c.  Do not compile both.
 ********************************************************************/

#ifndef __MIWI_PRO_TEST_H_
#define __MIWI_PRO_TEST_H_

#include "GenericTypeDefs.h"
#include "WirelessProtocols/MiWiPRO/MiWiPRO.h"

#if defined(PROTOCOL_MIWI_PRO)

#define MIWI_UNICAST_QUEUE_SIZE          4u
#define MIWI_UNICAST_RETRY_COUNT         2u
#define MIWI_UNICAST_RETRY_MIN_MS        50u
#define MIWI_UNICAST_RETRY_RANGE_MS      101u
#define MIWI_UNICAST_RX_HISTORY_SIZE     16u

/*
 * Queued application unicasts carry a private two-byte transaction ID.
 * MiWiPRO_Test.c removes it before exposing the payload to the application.
 * Every node that sends or receives queued unicasts must therefore compile
 * MiWiPRO_Test.c instead of the vendor MiWiPRO.c.
 */
#define MIWI_UNICAST_TRANSACTION_ID_SIZE 2u

/*
 * QUEUED, WAITING_ACK, and RETRY_DELAY are non-terminal states.
 * All other non-FREE values are terminal results.
 */
typedef enum
{
    MIWI_UNICAST_FREE = 0,
    MIWI_UNICAST_QUEUED,
    MIWI_UNICAST_WAITING_ACK,
    MIWI_UNICAST_RETRY_DELAY,

    MIWI_UNICAST_MAC_ACCEPTED,
    MIWI_UNICAST_DELIVERED,
    MIWI_UNICAST_INDIRECT_QUEUED,
    MIWI_UNICAST_FORWARDED_TO_SLEEPING_PARENT,
    MIWI_UNICAST_ROUTE_FAILED,
    MIWI_UNICAST_ACK_TIMEOUT,
    MIWI_UNICAST_CONNECTION_INVALID
} MIWI_UNICAST_STATUS;

/*
 * Copies the application payload currently staged by MiApp_FlushTx() /
 * MiApp_WriteData() into an internal queue.  TRUE means accepted into the
 * queue, not delivered to the destination.  Queued application payloads are
 * limited to TX_BUFFER_SIZE - MIWI_UNICAST_TRANSACTION_ID_SIZE bytes.  The
 * connection entry is revalidated before every transmission attempt.
 *
 * Call queued and legacy transmit APIs only from the cooperative main-loop
 * context.  Legacy unicast calls return FALSE while queued work is pending so
 * the vendor stack's acknowledgement state has one owner.  Broadcast and
 * multicast remain available; queued retries reconstruct the copied payload.
 */
BOOL MiApp_QueueUnicastConnection(BYTE connectionIndex,
                                  BOOL securityEnabled,
                                  BYTE *transactionHandle);

/*
 * Returns the current state for a queued transaction.  A terminal result is
 * retained until MiApp_ReleaseUnicastResult() is called.
 */
BOOL MiApp_GetUnicastResult(BYTE transactionHandle,
                            MIWI_UNICAST_STATUS *result);

/* Releases a terminal transaction slot for reuse. */
BOOL MiApp_ReleaseUnicastResult(BYTE transactionHandle);

/* Returns the number of non-FREE transaction slots. */
BYTE MiApp_UnicastQueueDepth(void);

#endif /* PROTOCOL_MIWI_PRO */

#endif /* __MIWI_PRO_TEST_H_ */
