/********************************************************************
* FileName:		MiWiPRO.c
* Dependencies:    
* Processor:	PIC18, PIC24, PIC32, dsPIC30, dsPIC33
*               tested with 18F4620, dsPIC33FJ256GP710	
* Complier:     Microchip C18 v3.11 or higher
*				Microchip C30 v2.03 or higher
*               Microchip C32 v1.02 or higher		
* Company:		Microchip Technology, Inc.
*
* Copyright and Disclaimer Notice for MiWi PRO Software:
*
* Copyright © 2007-2010 Microchip Technology Inc.  All rights reserved.
*
* Microchip licenses to you the right to use, modify, copy and distribute 
* Software only when embedded on a Microchip microcontroller or digital 
* signal controller and used with a Microchip radio frequency transceiver, 
* which are integrated into your product or third party product (pursuant 
* to the terms in the accompanying license agreement). 
*
* You should refer to the license agreement accompanying this Software for 
* additional information regarding your rights and obligations.
*
* SOFTWARE AND DOCUMENTATION ARE PROVIDED �??AS IS�?? WITHOUT WARRANTY OF ANY 
* KIND, EITHER EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION, ANY 
* WARRANTY OF MERCHANTABILITY, TITLE, NON-INFRINGEMENT AND FITNESS FOR A 
* PARTICULAR PURPOSE. IN NO EVENT SHALL MICROCHIP OR ITS LICENSORS BE 
* LIABLE OR OBLIGATED UNDER CONTRACT, NEGLIGENCE, STRICT LIABILITY, 
* CONTRIBUTION, BREACH OF WARRANTY, OR OTHER LEGAL EQUITABLE THEORY ANY 
* DIRECT OR INDIRECT DAMAGES OR EXPENSES INCLUDING BUT NOT LIMITED TO 
* ANY INCIDENTAL, SPECIAL, INDIRECT, PUNITIVE OR CONSEQUENTIAL DAMAGES, 
* LOST PROFITS OR LOST DATA, COST OF PROCUREMENT OF SUBSTITUTE GOODS, 
* TECHNOLOGY, SERVICES, OR ANY CLAIMS BY THIRD PARTIES (INCLUDING BUT 
* NOT LIMITED TO ANY DEFENSE THEREOF), OR OTHER SIMILAR COSTS.
*
*********************************************************************
* File Description:
*
*
*
* Change History:
*  Rev   Date         Author	Description
*  4.0   08/09/2010   yfy       Initial release
*  4.1b  03/10/2011   yfy       MiWi DE 4.1 Beta
*  4.1   6/3/2011     yfy       MAL v2011-06
********************************************************************/

/************************ HEADERS **********************************/

#include "ConfigApp.h"
#include <string.h>

#if defined(PROTOCOL_MIWI_PRO)
    #include "WirelessProtocols/MSPI.h"
    #include "WirelessProtocols/SymbolTime.h"
    #include "WirelessProtocols/MiWiPRO/MiWiPRO.h"
    #include "Compiler.h"
    #include "GenericTypeDefs.h"
    #include "WirelessProtocols/Console.h"
    #include "TCPIP Stack/Delay.h" //#include "TimeDelay.h"
    #include "WirelessProtocols/NVM.h"
    #include "WirelessProtocols/NVMAsync.h"
    #include "WirelessProtocols/NVMFault.h"
    #include "Transceivers/MCHP_MAC.h"
    #include "Transceivers/Transceivers.h"
    #include "Transceivers/MRF24J40/MRF24J40_IRQ.h"
    #include "WirelessProtocols/MCHP_API.h"
    #include "WirelessProtocols/EEPROM.h"
    
    /************************ VARIABLES ********************************/
    /*
     At PBCLK3=100Mhz
     * ScanDuration	Symbols     Time (s)	Ticks (PBCLK3 = 100MHz)
            0           120     0.00192             192000
            1           180     0.00288             288000
            2           300     0.00480             480000
            3           540     0.00864             864000
            4           1020	0.01632             1632000
            5           1980	0.03168             3168000
            6           3900	0.06240             6240000
            7           7740	0.12384             12384000
            8           15420	0.24672             24672000
            9           30780	0.49248             49248000
            10          61500	0.98400             98400000
            11          122940	1.96704             196704000
            12          245820	3.93312             393312000
            13          491580	7.86528             786528000
            14          983100	15.72960            1572960000
     * 
     * PBCLK3=16MHz
     * ScanDuration	Symbols	Time (s)	Ticks (PBCLK3 = 16MHz)
            0       120     0.00192         30720
            1       180     0.00288         46080
            2       300     0.00480         76800
            3       540     0.00864         138240
            4       1020	0.01632         261120
            5       1980	0.03168         507840
            6       3900	0.06240         1008000
            7       7740	0.12384         2000640
            8       15420	0.24672         3987840
            9       30780	0.49248         7956480
            10      61500	0.98400         15936000
            11      122940	1.96704         31856640
            12      245820	3.93312         63729920
            13      491580	7.86528         127011840
            14      983100	15.72960        254502400
     */
    // Scan Duration formula 
    //  60 * (2 ^ n + 1) symbols, where one symbol equals 16us
//    #define SCAN_DURATION(n) SYMBOLS_TO_TICKS(60 * ((1 << (n)) + 1))
    #define SCAN_DURATION_0 SYMBOLS_TO_TICKS(120)
    #define SCAN_DURATION_1 SYMBOLS_TO_TICKS(180)
    #define SCAN_DURATION_2 SYMBOLS_TO_TICKS(300)
    #define SCAN_DURATION_3 SYMBOLS_TO_TICKS(540)
    #define SCAN_DURATION_4 SYMBOLS_TO_TICKS(1020)
    #define SCAN_DURATION_5 SYMBOLS_TO_TICKS(1980)
    #define SCAN_DURATION_6 SYMBOLS_TO_TICKS(3900)
    #define SCAN_DURATION_7 SYMBOLS_TO_TICKS(7740)
    #define SCAN_DURATION_8 SYMBOLS_TO_TICKS(15420)
    #define SCAN_DURATION_9 SYMBOLS_TO_TICKS(30780)
    #define SCAN_DURATION_10 SYMBOLS_TO_TICKS(61500)
    #define SCAN_DURATION_11 SYMBOLS_TO_TICKS(122940)
    #define SCAN_DURATION_12 SYMBOLS_TO_TICKS(245820)
    #define SCAN_DURATION_13 SYMBOLS_TO_TICKS(491580)
    #define SCAN_DURATION_14 SYMBOLS_TO_TICKS(983100)
#if defined(__XC8)
    const DWORD ScanTime[15] = {SCAN_DURATION_0,SCAN_DURATION_1,SCAN_DURATION_2,SCAN_DURATION_3,
        SCAN_DURATION_4,SCAN_DURATION_5,SCAN_DURATION_6,SCAN_DURATION_7,SCAN_DURATION_8,SCAN_DURATION_9,
        SCAN_DURATION_10, SCAN_DURATION_11, SCAN_DURATION_12, SCAN_DURATION_13,SCAN_DURATION_14
    };
#else
    const ROM DWORD ScanTime[15] = {SCAN_DURATION_0,SCAN_DURATION_1,SCAN_DURATION_2,SCAN_DURATION_3,
        SCAN_DURATION_4,SCAN_DURATION_5,SCAN_DURATION_6,SCAN_DURATION_7,SCAN_DURATION_8,SCAN_DURATION_9,
        SCAN_DURATION_10, SCAN_DURATION_11, SCAN_DURATION_12, SCAN_DURATION_13,SCAN_DURATION_14
    };
#endif
//    const DWORD ScanTime[15] = {
//        SCAN_DURATION(0),  SCAN_DURATION(1),  SCAN_DURATION(2),  SCAN_DURATION(3),
//        SCAN_DURATION(4),  SCAN_DURATION(5),  SCAN_DURATION(6),  SCAN_DURATION(7),
//        SCAN_DURATION(8),  SCAN_DURATION(9),  SCAN_DURATION(10), SCAN_DURATION(11),
//        SCAN_DURATION(12), SCAN_DURATION(13), SCAN_DURATION(14)
//    };
    
    // permanent address definition
    #if MY_ADDRESS_LENGTH == 8
        BYTE myLongAddress[MY_ADDRESS_LENGTH] = {EUI_0,EUI_1,EUI_2,EUI_3, EUI_4, EUI_5,EUI_6,EUI_7};
    #elif MY_ADDRESS_LENGTH == 7
        BYTE myLongAddress[MY_ADDRESS_LENGTH] = {EUI_0,EUI_1,EUI_2,EUI_3, EUI_4, EUI_5,EUI_6};
    #elif MY_ADDRESS_LENGTH == 6
        BYTE myLongAddress[MY_ADDRESS_LENGTH] = {EUI_0,EUI_1,EUI_2,EUI_3, EUI_4, EUI_5};
    #elif MY_ADDRESS_LENGTH == 5
        BYTE myLongAddress[MY_ADDRESS_LENGTH] = {EUI_0,EUI_1,EUI_2,EUI_3, EUI_4};        
    #elif MY_ADDRESS_LENGTH == 4
        BYTE myLongAddress[MY_ADDRESS_LENGTH] = {EUI_0,EUI_1,EUI_2,EUI_3};  
    #elif MY_ADDRESS_LENGTH == 3
        BYTE myLongAddress[MY_ADDRESS_LENGTH] = {EUI_0,EUI_1,EUI_2};    
    #elif MY_ADDRESS_LENGTH == 2
        BYTE myLongAddress[MY_ADDRESS_LENGTH] = {EUI_0,EUI_1};    
    #endif

    BYTE            currentChannel = 11;             // current operating channel for the device
//    BYTE            currentChannel = 25;             // current operating channel for the device
    BYTE            ConnMode = 0;
    typedef union
    {
        BYTE        Val;
        struct
        {
            BYTE    Sleep           :1;
            BYTE    Role            :2;
            BYTE    Security        :1;
            BYTE    ConnMode        :2;
            BYTE    CoordCap        :1;
        }bits;
    } MIWI_PRO_CAPACITY_INFO;    
    MIWI_PRO_CAPACITY_INFO MiWiPROCapacityInfo;        
    RECEIVED_MESSAGE  rxMessage;                    // structure to store information for the received packet

    BYTE    ActiveScanResultIndex;
    ACTIVE_SCAN_RESULT ActiveScanResults[ACTIVE_SCAN_RESULT_SIZE];  // The results for active scan, including
                                                                    // the PAN identifier, signal strength and 
                                                                    // operating channel
                                                               

    #ifdef ENABLE_SLEEP
        MIWI_TICK DataRequestTimer;
    #endif
    
    BYTE            TxData;    
    #if defined(__18CXX)
        #pragma udata TRX_BUFFER
    #endif
        #if (TX_BUFFER_SIZE + MIWI_PRO_HEADER_LEN) > 112
            BYTE TxBuffer[112];
        #else
            BYTE TxBuffer[TX_BUFFER_SIZE+MIWI_PRO_HEADER_LEN];
        #endif
        
        #if defined(ENABLE_SECURITY)
            DWORD_VAL IncomingFrameCounter[CONNECTION_SIZE];
        #endif
    #if defined(__18CXX)
        #pragma udata
    #endif
    
    WORD_VAL myShortAddress;
    WORD_VAL myPANID;
    BYTE myParent;
    
    // temporary global variables
    BYTE tempLongAddress[MY_ADDRESS_LENGTH];
    WORD_VAL tempShortAddress;
    WORD_VAL tempPANID;

    // MiWiPRO acknowledgement related
    BYTE AcknowledgementSeq = 0xFF;
    WORD_VAL AcknowledgementAddr;
    BYTE MiWiPROSeqNum;
#ifdef MIWI_PRO_ASYNC_TX
    static struct
    {
        MIWI_SCAN_STATUS status;
        DWORD remaining;
        MIWI_TICK started;
        BYTE home, duration;
        BOOL transmitting, cancel, restorePending, associating;
    } activeScan;
    #define DIRECT_TX_IDLE 0
    #define DIRECT_TX_MAC  1
    #define DIRECT_TX_ACK  2
    typedef struct
    {
        WORD_VAL pan, address, localAddress;
        BYTE peerEui[MY_ADDRESS_LENGTH];
        BYTE routeHop;
        BYTE connectionIndex, retries;
        BYTE length;
        BOOL secure;
        BYTE payload[TX_BUFFER_SIZE];
    } DIRECT_TX_ENTRY;
    static DIRECT_TX_ENTRY directTx[MIWI_ASYNC_TX_DEPTH];
    static BYTE directHead, directTail, directCount, directState;
    static BYTE directSequence;
    static BOOL directAckSeen, directAckRequired;
    static MIWI_TICK directAckStart, directStartTick;
    static BOOL directStartWaiting;
    static MIWI_ASYNC_TX_STATS directStats;
    static MIWI_ASYNC_MAC_INFO macHistory[MIWI_ASYNC_TX_DEPTH];
    static BYTE macOldest, macCount;
    static DWORD macDrops;
    static BYTE directFrame[TX_BUFFER_SIZE + MIWI_PRO_HEADER_LEN];
    #if defined(ENABLE_INDIRECT_MESSAGE)
        static BOOL asyncIndirectOwned[INDIRECT_MESSAGE_SIZE];
        static BYTE asyncIndirectPeer[INDIRECT_MESSAGE_SIZE];
        static BYTE asyncIndirectEui[INDIRECT_MESSAGE_SIZE][MY_ADDRESS_LENGTH];
        static BYTE asyncIndirectActive = 0xFF, asyncIndirectPending = 0xFF;
        static BYTE asyncIndirectFrame[TX_BUFFER_SIZE + MIWI_PRO_HEADER_LEN + 5];
        static BYTE asyncIndirectLength, asyncIndirectType;
        static MIWI_TICK asyncIndirectPollTick;
        static BOOL AsyncIndirectPoll(BYTE index, BYTE packetType);
        static BOOL AsyncIndirectTask(void);
    #endif
#endif
    #if defined(ENABLE_MIWI_PRO_ACKNOWLEDGEMENT)
        BOOL MiWiPROAckRequired = TRUE;
    #else
        BOOL MiWiPROAckRequired = FALSE;
    #endif
    
    
    BYTE defaultHops = MAX_HOPS;

    MIWI_PRO_STATE_MACHINE MiWiPROStateMachine;
    CONNECTION_STATUS tempNodeStatus;
    
    // state machine to track saving of particluar
    // network related info into NVM
    union _MIWI_PRO_NVM_STATUS
    {
        BYTE Val;
        struct
        {
            BYTE    saveFamilyTree          :1;
            BYTE    saveRoutingTable        :1;
            BYTE    saveNeighborTable       :1;
            BYTE    saveConnectionTable     :1;
        } bits;        
    } MiWiPRONVMStatus;
    
    #ifdef NWK_ROLE_COORDINATOR
        MIWI_PRO_STATUS MiWiPROStatus; 
    
        MIWI_TICK backgroundTaskTick;
        
        #if defined(ENABLE_INDIRECT_MESSAGE)
            #if defined(__18CXX)
                #pragma udata INDIRECT_BUFFER
            #endif
            INDIRECT_MESSAGE indirectMessages[INDIRECT_MESSAGE_SIZE];
            #if defined(__18CXX)
                #pragma udata
            #endif
        #endif

        // Random send buffer for broadcast
        #if defined(__18CXX)
            #pragma udata RANDOM_SEND_BUFFER
        #endif
        struct
        {
            MIWI_TICK StartTick;
            MAC_TRANS_PARAM MTP;
            BYTE RandomDelayInMilliSecond;
            BYTE RandomSendTxData;
            #if (TX_BUFFER_SIZE + MIWI_PRO_HEADER_LEN) > 112
                BYTE RandomSendTxBuffer[112];
            #else
                BYTE RandomSendTxBuffer[TX_BUFFER_SIZE+MIWI_PRO_HEADER_LEN];
            #endif
        } RandomSendInfo;        
        
        #if defined(ENABLE_FREQUENCY_AGILITY)
            BYTE EnergyScanResults[32];
        #endif
        
        // Routing related information
        BYTE RoutingTable[NUM_COORDINATOR/8];
        BYTE RouterFailures[NUM_COORDINATOR];
        BYTE FamilyTree[NUM_COORDINATOR];
        BYTE NeighborRoutingTable[NUM_COORDINATOR][NUM_COORDINATOR/8];
        #if defined(__18CXX)
            #pragma udata
        #endif
        
        #if defined(ENABLE_ROUTING_UPDATE)
            MIWI_TICK RoutingUpdateTick;
            BYTE RoutingUpdateCounter[NUM_COORDINATOR];
        #endif
        
        BYTE role;
        
    #endif
    
    BOOL    security = TRUE;
    #if defined(ENABLE_FREQUENCY_AGILITY) 
        struct
        {
            union
            {
                BYTE Val;
                struct
                {
                    BYTE EnergyScan         :1;
                    BYTE ChangeChannel      :1;
                    BYTE DisputeChannel     :1;
                    BYTE SuggestChannel     :5;
                } bits;    
            } status;    
            DWORD_VAL   ChannelMap;
            MIWI_TICK FA_StatTick;
        } FrequencyAgilityInfo;    
    #endif
    
    
    OPEN_SOCKET openSocketInfo;

    MAC_TRANS_PARAM MTP;
    MAC_RECEIVED_PACKET MACRxPacket;
 
    #if defined(__18CXX)
        #pragma udata __CONNECTION_TABLE
    #endif
    CONNECTION_ENTRY    ConnectionTable[CONNECTION_SIZE]; 
    #if defined(__18CXX)
        #pragma udata
    #endif

    struct _PACKET_RECORD
    {
        WORD_VAL    AltSourceAddr;
        BYTE        MiWiPROSeq;
        BYTE        RxCounter;
        MIWI_TICK   StartTick;
    } PacketRecords[PACKET_RECORD_SIZE];

    MIWI_TICK nvmDelayTick;
    
    #if defined(ENABLE_TIME_SYNC)
        #if defined(ENABLE_SLEEP)
            WORD_VAL WakeupTimes;
            WORD_VAL CounterValue;
        #elif defined(ENABLE_INDIRECT_MESSAGE)
            BYTE TimeSyncSlot = 0;
            MIWI_TICK TimeSyncTick;
            MIWI_TICK TimeSlotTick;
        #endif
    #endif
    
    BYTE     AdditionalNodeID[ADDITIONAL_NODE_ID_SIZE];             // the additional information regarding the device
//    extern BYTE     AdditionalNodeID[];             // the additional information regarding the device
                                                    // that would like to share with the peer on the 
                                                    // other side of P2P connection. This information 
                                                    // is applicaiton specific. 

    
    /************************ FUNCTIONS ********************************/
    
    #if defined(IEEE_802_15_4)
        BOOL SendMACPacket(BYTE *PANID, BYTE *Address, BYTE PacketType, BYTE ModeMask);
    #else
        BOOL SendMACPacket(BYTE *Address, BYTE PacketType);
    #endif
    
    BOOL RouteMessage(WORD_VAL PANID, WORD_VAL ShortAddress, BOOL SecEn);
    void StartChannelHopping(INPUT BYTE OptimalChannel);
    void SendBeacon(void);
    BOOL MultiCast( INPUT BYTE MultiCastMode, INPUT BOOL SecEn );
    
    #if defined(IEEE_802_15_4)
        BOOL SaveIndirectMessage(INPUT BOOL Broadcast, 
                                 INPUT WORD_VAL DestinationPANID, 
                                 INPUT BYTE *DestinationAddress, 
                                 INPUT BOOL isAltAddr, 
                                 INPUT BOOL SecurityEnabled);
    #else
        BOOL SaveIndirectMessage(INPUT BOOL Broadcast, 
                                 INPUT BYTE *DestinationAddress, 
                                 INPUT BOOL isAltAddr, 
                                 INPUT BOOL SecurityEnabled);
    #endif  
    
    /******************************************************************/
    // C18 compiler cannot optimize the code with a macro. Instead of 
    // calling macro Nop in a big function, we define a wrapper to call
    // Nop in order to be able to optimize the code efficiently.
    /******************************************************************/
    void MacroNop(void)
    {
        Nop();
    }   
    
    #if !defined(TARGET_SMALL)
        /******************************************************************/
        // Function:        void BroadcastJitter(BYTE range)
        //
        // PreCondition:    None
        //  
        // Input:           range   - The range of random delay in milli 
        //                            second.
        // 
        // Output:          None
        //
        // Side Effect:     A random delay between 0 to range in milli
        //                  second
        //
        // Overview:        This function introduce a random delay between
        //                  0 to range in millisecond. This delay helps
        //                  multiple devices to rebroadcast the message 
        //                  at different time, thus lower the possibility
        //                  of packet collision in rebroadcast.
        /******************************************************************/
        void BroadcastJitter(BYTE range)
        {
            BYTE jitter = TMRL % range;
            MIWI_TICK t1, t2;

            while( jitter > 0 )
            {
                jitter--;
                t1 = MiWi_TickGet();
                while(1)
                {
                    t2 = MiWi_TickGet();
                    if( MiWi_TickGetDiff(t2, t1) > ONE_MILI_SECOND )
                    {
                        break;
                    }
                }        
            }  
        }
    #endif
    
#ifdef MIWI_PRO_ASYNC_TX
static BOOL legacyJoining;
#ifdef NVM_ASYNC_ENABLED
static struct {
    MIWI_REJOIN_STATUS status;
    MIWI_TICK since;
    DWORD delay;
    BYTE exponent, choice, token;
    BOOL joining;
} recovery;

static BOOL Recovering(void)
{
    return recovery.status == MIWI_REJOIN_BUSY;
}

/* Follow at most one full tree. Unknown ancestry cannot prove that a
 * potential parent is outside this coordinator's own subtree. */
static BOOL SafeAncestor(BYTE child, BYTE parent)
{
    BYTE depth;
    if (!child || child >= NUM_COORDINATOR) return FALSE;
    for (depth = 0; depth < NUM_COORDINATOR; ++depth)
    {
        if (!parent) return TRUE;
        if (parent >= NUM_COORDINATOR || parent == child) return FALSE;
        parent = FamilyTree[parent];
    }
    return FALSE;
}

static BOOL RejoinCandidate(WORD pan, BYTE parent)
{
    BYTE i;
    if (pan != myPANID.Val || parent >= NUM_COORDINATOR) return FALSE;
    if (role == ROLE_COORDINATOR && !SafeAncestor(myShortAddress.v[1], parent))
        return FALSE;
    /* Never alias a second live slot or overwrite a child. */
    for (i = 0; i < CONNECTION_SIZE; ++i)
        if (i != myParent && ConnectionTable[i].status.bits.isValid &&
            ConnectionTable[i].status.bits.shortAddressValid &&
            ConnectionTable[i].PANID.Val == pan &&
            ConnectionTable[i].AltAddress.Val == ((WORD)parent << 8))
            return FALSE;
    return TRUE;
}
#endif
/* Only fresh, direct, open coordinators on the selected channel. A
 * previous-connections-only beacon cannot prove admission after reset. */
static BOOL ParentEligible(BYTE index)
{
    ACTIVE_SCAN_RESULT *r;
    if (activeScan.status != MIWI_SCAN_DONE || index >= ActiveScanResultIndex ||
        index >= ACTIVE_SCAN_RESULT_SIZE || currentChannel >= 32 ||
        !(FULL_CHANNEL_MAP & ((DWORD)1 << currentChannel)))
        return FALSE;
    r = &ActiveScanResults[index];
#ifdef NVM_ASYNC_ENABLED
    if (Recovering() && !RejoinCandidate(r->PANID.Val, r->Address[1])) return FALSE;
#endif
    return r->Channel == currentChannel && r->PANID.Val != 0xFFFF &&
        r->Capability.bits.Direct && r->Capability.bits.AllowJoin &&
        r->Capability.bits.altSrcAddr && !r->Address[0] &&
        r->Address[1] < NUM_COORDINATOR &&
        (r->Address[1] ? r->Capability.bits.Role == ROLE_COORDINATOR :
                         r->Capability.bits.Role == ROLE_PAN_COORDINATOR) &&
        r->Capability.bits.SecurityEn == MiWiPROCapacityInfo.bits.Security;
}

/* Descending LQI, then raw MRF RSSI. Scan order breaks exact ties. */
static BOOL BetterParent(BYTE a, BYTE b)
{
    ACTIVE_SCAN_RESULT *x = &ActiveScanResults[a], *y = &ActiveScanResults[b];
    if (x->LQIValue != y->LQIValue) return x->LQIValue > y->LQIValue;
    if (x->RSSIValue != y->RSSIValue) return x->RSSIValue > y->RSSIValue;
    return a < b;
}

BYTE MiWiPRO_SelectParent(WORD pan, BYTE after)
{
    BYTE i, best = 0xFF;
    if (after != 0xFF && !ParentEligible(after)) return 0xFF;
    for (i = 0; i < ActiveScanResultIndex && i < ACTIVE_SCAN_RESULT_SIZE; ++i)
    {
        if (!ParentEligible(i) || (pan != 0xFFFF && ActiveScanResults[i].PANID.Val != pan))
            continue;
        if (after != 0xFF && !BetterParent(after, i)) continue;
        if (best == 0xFF || BetterParent(i, best)) best = i;
    }
    return best;
}

/* No tentative connection or freezer writes. The RX buffer belongs to
 * the MAC, so copy a response even if TX completion has not been polled. */
static struct
{
    MIWI_ASSOC_STATUS status;
    MIWI_TICK started;
    WORD_VAL pan, parent, assigned;
    BYTE source[MY_ADDRESS_LENGTH];
#if ADDITIONAL_NODE_ID_SIZE > 0
    BYTE peer[ADDITIONAL_NODE_ID_SIZE];
#endif
    BOOL transmitting, received, denied;
#ifdef NVM_ASYNC_ENABLED
    BOOL saving;
    CONNECTION_ENTRY entry;
    NVM_JOIN_STATE snapshot;
#endif
} association;

static void AssociationResponse(void)
{
    if (!activeScan.associating || association.received ||
        MACRxPacket.PayloadLen < 4 + ADDITIONAL_NODE_ID_SIZE ||
        !MACRxPacket.flags.bits.sourcePrsnt || MACRxPacket.altSourceAddress ||
        !MACRxPacket.SourceAddress || MACRxPacket.SourcePANID.Val != association.pan.Val ||
        MiWi_TickGetDiff(MiWi_TickGet(), association.started) >= ONE_SECOND)
        return;
    association.denied = MACRxPacket.Payload[3] != ASSOCIATION_SUCCESSFUL;
    if (!association.denied)
    {
        association.assigned.v[0] = MACRxPacket.Payload[1];
        association.assigned.v[1] = MACRxPacket.Payload[2];
        if (!association.assigned.Val || association.assigned.v[1] >= NUM_COORDINATOR ||
            association.assigned.Val == association.parent.Val ||
            (association.assigned.v[0] && association.assigned.v[1] != association.parent.v[1]))
            return;
#ifdef NVM_ASYNC_ENABLED
        if (Recovering())
        {
            BYTE i;
            /* A coordinator must retain its whole address prefix. The
             * extended response identifies the approving parent, even
             * when a delayed response arrives during a later attempt. */
            if (role == ROLE_COORDINATOR &&
                (association.assigned.Val != myShortAddress.Val ||
                 MACRxPacket.PayloadLen != 6 + ADDITIONAL_NODE_ID_SIZE ||
                 MACRxPacket.Payload[4 + ADDITIONAL_NODE_ID_SIZE] != association.parent.v[1] ||
                 MACRxPacket.Payload[5 + ADDITIONAL_NODE_ID_SIZE] != recovery.token))
                return;
            if (role == ROLE_FFD_END_DEVICE &&
                (!association.assigned.v[0] || association.assigned.v[0] >= 0x80))
                return;
            if (!memcmp(myLongAddress, MACRxPacket.SourceAddress, MY_ADDRESS_LENGTH)) return;
            for (i = 0; i < CONNECTION_SIZE; ++i)
                if (i != myParent && ConnectionTable[i].status.bits.isValid &&
                    ConnectionTable[i].status.bits.longAddressValid &&
                    !memcmp(ConnectionTable[i].Address, MACRxPacket.SourceAddress, MY_ADDRESS_LENGTH))
                    return;
        }
#endif
        memcpy(association.source, MACRxPacket.SourceAddress, MY_ADDRESS_LENGTH);
#if ADDITIONAL_NODE_ID_SIZE > 0
        memcpy(association.peer, MACRxPacket.Payload + 4, ADDITIONAL_NODE_ID_SIZE);
#endif
    }
    association.received = TRUE;
}

static MIWI_ASSOC_STATUS AssociationFinish(MIWI_ASSOC_STATUS status)
{
    if (status == MIWI_ASSOC_JOINED) activeScan.status = MIWI_SCAN_IDLE;
    else if (!MiMAC_SetAltAddress(myShortAddress.v, myPANID.v))
        status = MIWI_ASSOC_FAILED;
    activeScan.associating = FALSE;
    association.status = status;
    return status;
}

static BYTE AssociationSlot(void)
{
#ifdef NVM_ASYNC_ENABLED
    if (Recovering()) return myParent;
#endif
    return findNextNetworkEntry();
}

BOOL MiWiPRO_AssociationStart(BYTE index)
{
    BYTE request[4 + ADDITIONAL_NODE_ID_SIZE];
    BYTE length = 2 + ADDITIONAL_NODE_ID_SIZE;
    WORD_VAL unassigned;
    if (activeScan.associating || legacyJoining || MiWiPROStateMachine.bits.memberOfNetwork ||
        MiWiPROStateMachine.bits.searchingForNetwork || directCount ||
        MRF24J40_SpiFaultActive() || !ParentEligible(index) ||
        AssociationSlot() >= CONNECTION_SIZE) return FALSE;
#ifdef ENABLE_INDIRECT_MESSAGE
    if (asyncIndirectActive != 0xFF || asyncIndirectPending != 0xFF) return FALSE;
#endif
    association.pan.Val = ActiveScanResults[index].PANID.Val;
    association.parent.v[0] = 0;
    association.parent.v[1] = ActiveScanResults[index].Address[1];
    association.received = FALSE;
    unassigned.Val = 0xFFFF;
    request[0] = MAC_COMMAND_ASSOCIATION_REQUEST;
    request[1] = MiWiPROCapacityInfo.Val;
#ifdef NVM_ASYNC_ENABLED
    association.saving = FALSE;
    if (Recovering())
    {
        if (role == ROLE_FFD_END_DEVICE) request[1] &= ~0x40u;
        else
        {
            request[length++] = myShortAddress.v[1];
            request[length++] = ++recovery.token;
        }
    }
#endif
#if ADDITIONAL_NODE_ID_SIZE > 0
    memcpy(request + 2, AdditionalNodeID, ADDITIONAL_NODE_ID_SIZE);
#endif
    if (!MiMAC_SetAltAddress(unassigned.v, association.pan.v) ||
        !MRF24J40_StartAssociation(association.parent.v, association.pan, request, length))
    {
        if (MRF24J40_SpiFaultActive()) MRF24J40_ReleaseTx();
        AssociationFinish(MIWI_ASSOC_FAILED);
        return FALSE;
    }
    association.started = MiWi_TickGet();
    association.transmitting = activeScan.associating = TRUE;
    association.status = MIWI_ASSOC_BUSY;
    return TRUE;
}

#ifdef NVM_ASYNC_ENABLED
/* Prepare a single redo before making a new identity visible to RX or
 * application code. The table may be completely full during recovery. */
static BOOL StageMembership(BYTE slot)
{
    NVM_JOIN_STATE *state = &association.snapshot;
    CONNECTION_ENTRY *entry = &association.entry;
    BYTE parent = association.parent.v[1], old;
    memset(entry, 0, sizeof(*entry));
    entry->PANID = association.pan;
    entry->AltAddress = association.parent;
    entry->status.Val = 0xBF;
    memcpy(entry->Address, association.source, MY_ADDRESS_LENGTH);
#if ADDITIONAL_NODE_ID_SIZE > 0
    memcpy(entry->PeerInfo, association.peer, ADDITIONAL_NODE_ID_SIZE);
#endif
    memset(state, 0, sizeof(*state));
    memcpy(state->pan, association.pan.v, 2);
    memcpy(state->address, association.assigned.v, 2);
    state->channel = currentChannel;
    state->mode = ConnMode;
    state->security = security;
    state->parent = slot;
    state->role = association.assigned.v[0] ? ROLE_FFD_END_DEVICE : ROLE_COORDINATOR;
    memset(state->family, 0xFF, sizeof(state->family));
    if (Recovering() && role == ROLE_COORDINATOR)
    {
        old = ConnectionTable[slot].AltAddress.v[1];
        state->routes = RoutingTable[0] & ~(1u << old);
        memcpy(state->neighbors, NeighborRoutingTable, sizeof(state->neighbors));
        state->neighbors[old] = 0;
        memcpy(state->family, FamilyTree, sizeof(state->family));
    }
    if (state->role == ROLE_COORDINATOR)
        state->family[association.assigned.v[1]] = parent;
    state->routes |= 1u << parent;
    return NVMAsyncScheduleJoin(slot, (const BYTE *)entry, state);
}

static MIWI_ASSOC_STATUS PublishMembership(void)
{
    NVM_JOIN_STATE *state = &association.snapshot;
    BYTE parent = association.parent.v[1];
    if (NVMAsyncBusy()) return MIWI_ASSOC_BUSY;
    if (NVMFaultActive()) return AssociationFinish(MIWI_ASSOC_FAILED);
    myParent = state->parent;
    myPANID = association.pan;
    myShortAddress = association.assigned;
    ConnectionTable[myParent] = association.entry;
#ifdef ENABLE_SECURITY
    IncomingFrameCounter[myParent].Val = 0;
#endif
    role = state->role;
    MiWiPROCapacityInfo.bits.Role = role;
    RoutingTable[0] = state->routes;
    memcpy(NeighborRoutingTable, state->neighbors, sizeof(state->neighbors));
    memcpy(FamilyTree, state->family, sizeof(state->family));
    memset(RouterFailures, 0, sizeof(RouterFailures));
#ifdef ENABLE_ROUTING_UPDATE
    RoutingUpdateCounter[parent] = ROUTING_UPDATE_EXPIRATION;
#else
    (void)parent;
#endif
    MiWiPROStatus.Val = 0;
    MiWiPROStatus.bits.COMM_ROUTING_TABLE = ROUTING_TABLE_BROADCAST;
    backgroundTaskTick = MiWi_TickGet();
#if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP) && defined(ENABLE_INDIRECT_MESSAGE)
    TimeSyncTick = backgroundTaskTick;
#endif
    MiWiPROStateMachine.bits.memberOfNetwork = 1;
    return AssociationFinish(MIWI_ASSOC_JOINED);
}
#endif

MIWI_ASSOC_STATUS MiWiPRO_AssociationTask(void)
{
    BYTE slot, result;
    if (!activeScan.associating) return association.status;
#ifdef NVM_ASYNC_ENABLED
    if (association.saving) return PublishMembership();
#endif
    if (association.transmitting)
    {
        result = MRF24J40_PollTx();
        if (result == MRF_TX_PENDING) return MIWI_ASSOC_BUSY;
        MRF24J40_ReleaseTx();
        association.transmitting = FALSE;
        if (result != MRF_TX_OK) return AssociationFinish(MIWI_ASSOC_FAILED);
    }
    if (MRF24J40_SpiFaultActive()) return AssociationFinish(MIWI_ASSOC_FAILED);
    if (!association.received)
    {
        if (MiWi_TickGetDiff(MiWi_TickGet(), association.started) >= ONE_SECOND)
            return AssociationFinish(MIWI_ASSOC_TIMEOUT);
        return MIWI_ASSOC_BUSY;
    }
    if (association.denied) return AssociationFinish(MIWI_ASSOC_DENIED);
#ifdef NVM_ASYNC_ENABLED
    if (NVMAsyncBusy()) return MIWI_ASSOC_BUSY;
#endif
    slot = AssociationSlot();
    if (slot >= CONNECTION_SIZE || !MiMAC_SetAltAddress(association.assigned.v, association.pan.v))
        return AssociationFinish(MIWI_ASSOC_FAILED);

#ifdef NVM_ASYNC_ENABLED
    if (!StageMembership(slot)) return AssociationFinish(MIWI_ASSOC_FAILED);
    association.saving = TRUE;
    return MIWI_ASSOC_BUSY;
#else
    myParent = slot;
    myPANID.Val = association.pan.Val;
    myShortAddress.Val = association.assigned.Val;
    ConnectionTable[slot].PANID.Val = myPANID.Val;
    ConnectionTable[slot].AltAddress.Val = association.parent.Val;
    memcpy(ConnectionTable[slot].Address, association.source, MY_ADDRESS_LENGTH);
#if ADDITIONAL_NODE_ID_SIZE > 0
    memcpy(ConnectionTable[slot].PeerInfo, association.peer, ADDITIONAL_NODE_ID_SIZE);
#endif
    ConnectionTable[slot].status.Val = 0xBF; /* Same family flags as legacy join. */
#ifdef ENABLE_SECURITY
    IncomingFrameCounter[slot].Val = 0;
#endif
    role = myShortAddress.v[0] ? ROLE_FFD_END_DEVICE : ROLE_COORDINATOR;
    MiWiPROCapacityInfo.bits.Role = role;
    MiWiPROStatus.bits.COMM_ROUTING_TABLE = ROUTING_TABLE_BROADCAST;
    backgroundTaskTick = MiWi_TickGet();
#if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP) && defined(ENABLE_INDIRECT_MESSAGE)
    TimeSyncTick = backgroundTaskTick;
#endif
    MiWiPROStateMachine.bits.memberOfNetwork = 1;
#ifdef ENABLE_NETWORK_FREEZER
    nvmPutRole(&role);
    nvmPutMyPANID(myPANID.v);
    nvmPutMyShortAddress(myShortAddress.v);
    nvmPutMyParent(&myParent);
    nvmPutConnectionTableIndex(&ConnectionTable[slot], slot);
#endif
    return AssociationFinish(MIWI_ASSOC_JOINED);
#endif
}

#endif

#if defined(MIWI_PRO_ASYNC_TX) && defined(NVM_ASYNC_ENABLED)
/* Reparenting is distinct from allocating a new coordinator ID. The PAN
 * owns the tree. A relay may accept a child only after the PAN confirms
 * its existing EUI and prefix. One outstanding request per serving node. */
#define REPARENT_REQUEST  0xA5
#define REPARENT_APPROVED 0xA6
#define REPARENT_LENGTH (4 + MY_ADDRESS_LENGTH)
enum { RP_IDLE, RP_WAIT_PAN, RP_SAVE_TREE, RP_SAVE_CHILD };
static struct {
    BYTE phase, child, parent, token, eui[MY_ADDRESS_LENGTH];
    MIWI_TICK since;
    CONNECTION_ENTRY entry;
    BYTE slot;
} serving;

static BYTE CoordinatorSlot(BYTE id)
{
    BYTE i;
    for (i = 0; i < CONNECTION_SIZE; ++i)
        if (ConnectionTable[i].status.bits.isValid &&
            ConnectionTable[i].status.bits.shortAddressValid &&
            ConnectionTable[i].PANID.Val == myPANID.Val &&
            ConnectionTable[i].AltAddress.Val == ((WORD)id << 8))
            return i;
    return 0xFF;
}

/* The receiving node also journals the affected slot and its route in
 * one transaction. Its own upstream slot is independent of the child. */
static BOOL SaveSubtree(BYTE slot, const CONNECTION_ENTRY *entry, BYTE child, BYTE parent)
{
    BYTE i;
    NVM_JOIN_STATE state;
    memset(&state, 0, sizeof(state));
    memcpy(state.pan, myPANID.v, 2);
    memcpy(state.address, myShortAddress.v, 2);
    state.channel = currentChannel;
    state.mode = ConnMode;
    state.security = security;
    state.parent = role == ROLE_PAN_COORDINATOR ? 0xFF : myParent;
    state.role = role;
    state.routes = RoutingTable[0];
    memcpy(state.neighbors, NeighborRoutingTable, sizeof(state.neighbors));
    memcpy(state.family, FamilyTree, sizeof(state.family));
    state.family[child] = parent;
    if (myShortAddress.v[1] == parent)
        state.routes |= 1u << child;
    else
    {
        state.routes &= ~(1u << child);
        for (i = 0; i < NUM_COORDINATOR; ++i)
            if (i != parent) state.neighbors[i] &= ~(1u << child);
        state.neighbors[parent] |= 1u << child;
    }
    if (!NVMAsyncScheduleJoin(slot, (const BYTE *)entry, &state)) return FALSE;
    ConnectionTable[slot] = *entry;
    FamilyTree[child] = parent;
    RoutingTable[0] = state.routes;
    memcpy(NeighborRoutingTable, state.neighbors, sizeof(state.neighbors));
    RouterFailures[child] = 0;
    return TRUE;
}

static void ApproveSubtree(BYTE parent, BYTE child, BYTE token, const BYTE *eui)
{
    BYTE slot = CoordinatorSlot(child);
    if (serving.phase || role != ROLE_PAN_COORDINATOR || NVMAsyncBusy() ||
        !SafeAncestor(child, parent) || slot >= CONNECTION_SIZE ||
        (parent && CoordinatorSlot(parent) >= CONNECTION_SIZE) ||
        !ConnectionTable[slot].status.bits.longAddressValid ||
        memcmp(ConnectionTable[slot].Address, eui, MY_ADDRESS_LENGTH)) return;
    serving.entry = ConnectionTable[slot];
    serving.entry.status.Val = parent ? 0x9D : 0xBF;
    if (!SaveSubtree(slot, &serving.entry, child, parent)) return;
    serving.phase = RP_SAVE_TREE;
    serving.parent = parent;
    serving.child = child;
    serving.token = token;
    memcpy(serving.eui, eui, MY_ADDRESS_LENGTH);
}

static void RequestSubtree(void)
{
    BYTE i, slot, child = MACRxPacket.Payload[2 + ADDITIONAL_NODE_ID_SIZE];
    BYTE token = MACRxPacket.Payload[3 + ADDITIONAL_NODE_ID_SIZE];
    WORD_VAL panAddress;
    if (serving.phase || MiWiPROStateMachine.bits.MiWiPROAckInProgress || ConnMode != ENABLE_ALL_CONN || !child || child >= NUM_COORDINATOR)
        return;
    if (role == ROLE_PAN_COORDINATOR)
    {
        ApproveSubtree(0, child, token, MACRxPacket.SourceAddress);
        return;
    }
    if (role != ROLE_COORDINATOR || !SafeAncestor(child, myShortAddress.v[1])) return;
    slot = CoordinatorSlot(child);
    memcpy(tempLongAddress, MACRxPacket.SourceAddress, MY_ADDRESS_LENGTH);
    i = SearchForLongAddress();
    if (slot != i) return;
    if (slot == 0xFF) slot = findNextNetworkEntry();
    if (slot >= CONNECTION_SIZE || slot == myParent || !MiApp_CB_AllowConnection(slot))
        return;
    serving.slot = slot;
    serving.child = child;
    serving.parent = myShortAddress.v[1];
    serving.token = token;
    memcpy(serving.eui, tempLongAddress, MY_ADDRESS_LENGTH);
    memset(&serving.entry, 0, sizeof(serving.entry));
    serving.entry.PANID = myPANID;
    serving.entry.AltAddress.v[1] = child;
    serving.entry.status.Val = 0xBF;
    memcpy(serving.entry.Address, serving.eui, MY_ADDRESS_LENGTH);
#if ADDITIONAL_NODE_ID_SIZE > 0
    memcpy(serving.entry.PeerInfo, MACRxPacket.Payload+2, ADDITIONAL_NODE_ID_SIZE);
#endif
    MiApp_FlushTx();
    MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);
    MiApp_WriteData(REPARENT_REQUEST);
    MiApp_WriteData(child);
    MiApp_WriteData(token);
    for (i = 0; i < MY_ADDRESS_LENGTH; ++i) MiApp_WriteData(serving.eui[i]);
    panAddress.Val = 0;
    serving.since = MiWi_TickGet();
    if (MiApp_UnicastAddress(panAddress.v, FALSE, security))
        serving.phase = RP_WAIT_PAN;
}

static void SubtreeReport(WORD_VAL source, WORD_VAL pan)
{
    BYTE *data = MACRxPacket.Payload + MIWI_PRO_HEADER_LEN;
    BYTE slot = serving.slot;
    if (MACRxPacket.PayloadLen != MIWI_PRO_HEADER_LEN + REPARENT_LENGTH ||
        (security && !MACRxPacket.flags.bits.secEn) ||
        pan.Val != myPANID.Val || source.v[0] || source.v[1] >= NUM_COORDINATOR ||
        !MiWiPROStateMachine.bits.memberOfNetwork) return;
    if (data[1] == REPARENT_REQUEST)
    {
        if (source.Val) ApproveSubtree(source.v[1], data[2], data[3], data+4);
        return;
    }
    if (source.Val || role != ROLE_COORDINATOR || serving.phase != RP_WAIT_PAN ||
        serving.child != data[2] || serving.token != data[3] ||
        memcmp(serving.eui, data+4, MY_ADDRESS_LENGTH) ||
        MiWi_TickGetDiff(MiWi_TickGet(), serving.since) >= ONE_SECOND ||
        slot >= CONNECTION_SIZE || slot == myParent || NVMAsyncBusy()) return;
    if (ConnectionTable[slot].status.bits.isValid &&
        (ConnectionTable[slot].AltAddress.Val != serving.entry.AltAddress.Val ||
         memcmp(ConnectionTable[slot].Address, serving.eui, MY_ADDRESS_LENGTH))) return;
    if (!SaveSubtree(slot, &serving.entry, serving.child, serving.parent)) return;
#ifdef ENABLE_SECURITY
    IncomingFrameCounter[slot].Val = 0;
#endif
    serving.phase = RP_SAVE_CHILD;
}

static void SubtreeTask(void)
{
    BYTE slot, reply[REPARENT_LENGTH];
    if (!serving.phase) return;
    if (serving.phase == RP_WAIT_PAN)
    {
        if (MiWi_TickGetDiff(MiWi_TickGet(), serving.since) >= ONE_SECOND)
            serving.phase = RP_IDLE;
        return;
    }
    if (NVMAsyncBusy()) return;
    if (NVMFaultActive() || !MiWiPROStateMachine.bits.memberOfNetwork ||
        FamilyTree[serving.child] != serving.parent)
    {
        serving.phase = RP_IDLE;
        return;
    }
    if (serving.phase == RP_SAVE_TREE)
    {
        MiWiPROStatus.bits.COMM_FAMILY_TREE = FAMILY_TREE_BROADCAST;
        backgroundTaskTick = MiWi_TickGet();
        if (serving.parent)
        {
            slot = CoordinatorSlot(serving.parent);
            reply[0] = MIWI_PRO_STACK_REPORT_TYPE;
            reply[1] = REPARENT_APPROVED;
            reply[2] = serving.child;
            reply[3] = serving.token;
            memcpy(reply+4, serving.eui, MY_ADDRESS_LENGTH);
            if (slot < CONNECTION_SIZE)
                (void)MiWiPRO_QueueUnicast(slot, security, reply, sizeof(reply));
            serving.phase = RP_IDLE;
            return;
        }
    }
    /* Direct PAN or approved relay. The child retries a lost response. */
    if (directCount || MiWiPROStateMachine.bits.MiWiPROAckInProgress) return;
#ifdef ENABLE_INDIRECT_MESSAGE
    if (asyncIndirectActive != 0xFF || asyncIndirectPending != 0xFF) return;
#endif
    serving.phase = RP_IDLE;
    slot = CoordinatorSlot(serving.child);
    if (slot >= CONNECTION_SIZE ||
        memcmp(ConnectionTable[slot].Address, serving.eui, MY_ADDRESS_LENGTH)) return;
#ifdef ENABLE_ROUTING_UPDATE
    RoutingUpdateCounter[serving.child] = ROUTING_UPDATE_EXPIRATION;
#endif
    MiWiPROStatus.bits.COMM_ROUTING_TABLE = ROUTING_TABLE_BROADCAST;
    TxBuffer[0] = MAC_COMMAND_ASSOCIATION_RESPONSE;
    TxBuffer[1] = 0;
    TxBuffer[2] = serving.child;
    TxBuffer[3] = ASSOCIATION_SUCCESSFUL;
#if ADDITIONAL_NODE_ID_SIZE > 0
    memcpy(TxBuffer+4, AdditionalNodeID, ADDITIONAL_NODE_ID_SIZE);
#endif
    TxBuffer[4 + ADDITIONAL_NODE_ID_SIZE] = serving.parent;
    TxBuffer[5 + ADDITIONAL_NODE_ID_SIZE] = serving.token;
    TxData = 6 + ADDITIONAL_NODE_ID_SIZE;
    SendMACPacket(myPANID.v, serving.eui, PACKET_TYPE_COMMAND, 0);
}
#endif

    /*********************************************************************
     * Function:        void MiWiPROTasks( void )
     *
     * PreCondition:    None
     *
     * Input:           None
     *
     * Output:          None
     *
     * Side Effects:    The stack receives, handles, buffers, and transmits 
     *                  packets.  It also handles all of the joining 
     *
     * Overview:        This function maintains the operation of the stack
     *                  It should be called as often as possible.  
     ********************************************************************/
    void MiWiPROTasks(void)
    {
        BYTE i;
        MIWI_TICK t1, t2;
        
        /* Service just one EEPROM command on each foreground stack pass.
         * Even under heavy RF traffic, pending persistence can progress. */
        #if defined(NVM_ASYNC_ENABLED)
            NVMAsyncTask();
#ifdef MIWI_PRO_ASYNC_TX
            SubtreeTask();
#endif
        #endif

        /* Never claim another MAC bank while the application owns one. */
        if (!MiWiPROStateMachine.bits.RxHasUserData && MiMAC_ReceivedPacket())
        {
            
#ifdef MIWI_PRO_ASYNC_TX
            /* Unassociated commissioning owns the radio. Unrelated data
             * and commands must not trigger forwarding or change the table. */
            if (!MiWiPROStateMachine.bits.memberOfNetwork && !legacyJoining &&
                (activeScan.status == MIWI_SCAN_BUSY || activeScan.status == MIWI_SCAN_DONE) &&
                MACRxPacket.flags.bits.packetType != PACKET_TYPE_BEACON)
            {
                if (activeScan.associating && MACRxPacket.flags.bits.packetType == PACKET_TYPE_COMMAND &&
                    MACRxPacket.PayloadLen && MACRxPacket.Payload[0] == MAC_COMMAND_ASSOCIATION_RESPONSE)
                    AssociationResponse();
                MiMAC_DiscardPacket();
                return;
            }
#endif
            rxMessage.flags.Val = 0;
            rxMessage.flags.bits.broadcast = MACRxPacket.flags.bits.broadcast;
            rxMessage.flags.bits.secEn = MACRxPacket.flags.bits.secEn;
            rxMessage.flags.bits.command = (MACRxPacket.flags.bits.packetType == PACKET_TYPE_COMMAND) ? 1:0;
            rxMessage.flags.bits.srcPrsnt = MACRxPacket.flags.bits.sourcePrsnt;
            if( MACRxPacket.flags.bits.sourcePrsnt )
            {
                #if defined(IEEE_802_15_4)
                    rxMessage.flags.bits.altSrcAddr = MACRxPacket.altSourceAddress;
                #else
                    rxMessage.flags.bits.altSrcAddr = 1;
                #endif
                rxMessage.SourceAddress = MACRxPacket.SourceAddress;
            }
            #if defined(IEEE_802_15_4) 
                rxMessage.SourcePANID.Val = MACRxPacket.SourcePANID.Val;
            #endif
            rxMessage.PacketLQI = MACRxPacket.LQIValue;
            rxMessage.PacketRSSI = MACRxPacket.RSSIValue;
            
            MiWiPROStateMachine.bits.RxHasUserData = 0;
    
            //determine what type of packet it is.
            switch(MACRxPacket.flags.bits.packetType)
            {
                //if it is a data packet
                case PACKET_TYPE_DATA:
                    //The guts of MiWi PRO ...
                    {                      
                        WORD_VAL destPANID;
                        WORD_VAL sourcePANID;
                        WORD_VAL sourceShortAddress;
                        WORD_VAL destShortAddress;
HANDLE_DATA_PACKET:  
                        #if defined(ENABLE_SLEEP)
                            #if defined(ENABLE_BROADCAST_TO_SLEEP_DEVICE)
                                for(i = 0; i < PACKET_RECORD_SIZE; i++)
                                {
                                    if( PacketRecords[i].RxCounter > 0)
                                    {
                                        PacketRecords[i].RxCounter--;
                                    }
                                }
                            #endif
                            
                            // If it is just an empty packet, ignore here.
                            if( MACRxPacket.PayloadLen == 0 )
                            {
                                MiWiPROStateMachine.bits.DataRequesting = 0;
                                break;
                            }
                        #endif
                        
                        if( MACRxPacket.PayloadLen < MIWI_PRO_HEADER_LEN + 1 )
                        {
                            break;
                        }
                        
                        // Load the source and destination address information.
                        destPANID.v[0] = MACRxPacket.Payload[2];
                        destPANID.v[1] = MACRxPacket.Payload[3];
                        destShortAddress.v[0] = MACRxPacket.Payload[4];
                        destShortAddress.v[1] = MACRxPacket.Payload[5];
                        sourcePANID.v[0] = MACRxPacket.Payload[6];
                        sourcePANID.v[1] = MACRxPacket.Payload[7];
                        sourceShortAddress.v[0] = MACRxPacket.Payload[8];
                        sourceShortAddress.v[1] = MACRxPacket.Payload[9];                 
                        
                        //rxMessage.flags.Val = 0;
                        rxMessage.flags.bits.secEn = MACRxPacket.flags.bits.secEn;
                        // if this is a broadcast
                        if(rxMessage.flags.bits.broadcast || destShortAddress.Val > 0xFFFC)
                        {
                            // if this broadcast is from myself
                            if( sourceShortAddress.Val == myShortAddress.Val && 
                                sourcePANID.Val == myPANID.Val )
                            {
                                break;   
                            }
   
                            #if defined(NWK_ROLE_END_DEVICE)
                                #if defined(ENABLE_SLEEP)
                                    if( destShortAddress.Val != 0xFFFF )
                                    {
                                        break;
                                    }
                                #else
                                    if( destShortAddress.Val < 0xFFFE )
                                    {
                                        break;
                                    }
                                #endif
                            #endif    
   
                            //check if this broadcast has been received before
                            for(i = 0; i < PACKET_RECORD_SIZE; i++)
                            {
                                if( PacketRecords[i].RxCounter && 
                                    PacketRecords[i].AltSourceAddr.Val == sourceShortAddress.Val &&
                                    PacketRecords[i].MiWiPROSeq == MACRxPacket.Payload[10] )
                                {
                                    break;
                                }
                            }
                            
                            // if the broadcast is already in the broadcast record
                            if( i < PACKET_RECORD_SIZE )
                            {
                                #if defined(ENABLE_SLEEP)
                                    MiWiPROStateMachine.bits.DataRequesting = 0;
                                #endif
                                break;
                            }
                            
                            
                            // save the broadcast information into the broadcast record.
                            for(i = 0; i < PACKET_RECORD_SIZE; i++)
                            {
                                if( PacketRecords[i].RxCounter == 0 )
                                {
                                    break;
                                }
                            }
                            
                            if( i < PACKET_RECORD_SIZE )
                            {
                                PacketRecords[i].AltSourceAddr.Val = sourceShortAddress.Val;
                                PacketRecords[i].MiWiPROSeq = MACRxPacket.Payload[10];
                                PacketRecords[i].RxCounter = INDIRECT_MESSAGE_TIMEOUT_CYCLE + 1;
                                #if !defined(ENABLE_SLEEP)
                                    PacketRecords[i].StartTick = MiWi_TickGet();
                                #endif
                            }
                            
                            if( destShortAddress.Val == 0xFFFF )
                            {
                                rxMessage.flags.bits.broadcast = BROADCAST_TO_ALL;
                            }
                            else if( destShortAddress.Val == 0xFFFE )
                            {
                                rxMessage.flags.bits.broadcast = MULTICAST_TO_FFDS;
                            }    
                            else if( destShortAddress.Val == 0xFFFD )    
                            {
                                rxMessage.flags.bits.broadcast = MULTICAST_TO_COORDINATORS;
                            } 

                            #ifdef NWK_ROLE_COORDINATOR
                                // Consider to rebroadcast the message
                                if(MACRxPacket.Payload[0]>1)
                                {
                                    MACRxPacket.Payload[0]--;
                                    
                                    if( MiWiPROStatus.bits.COMM_RANDOM_SEND )
                                    {
                                        MiMAC_SendPacket(RandomSendInfo.MTP, RandomSendInfo.RandomSendTxBuffer, RandomSendInfo.RandomSendTxData);
                                    }    
                                    
                                    RandomSendInfo.RandomSendTxData = 0;
                                    for(i = 0; i < MACRxPacket.PayloadLen; i++)
                                    {
                                        RandomSendInfo.RandomSendTxBuffer[RandomSendInfo.RandomSendTxData++] = MACRxPacket.Payload[i];
                                    }    
                                    RandomSendInfo.MTP.flags.Val = MACRxPacket.flags.Val;
                                    #if defined(IEEE_802_15_4)
                                        RandomSendInfo.MTP.altSrcAddr = MACRxPacket.altSourceAddress;
                                        RandomSendInfo.MTP.DestPANID.Val = MACRxPacket.SourcePANID.Val;
                                    #endif
                                    RandomSendInfo.StartTick = MiWi_TickGet();
                                    RandomSendInfo.RandomDelayInMilliSecond = (TMRL % RANDOM_DELAY_RANGE);
                                    MiWiPROStatus.bits.COMM_RANDOM_SEND = 1;
                                    
                                    #if defined(ENABLE_INDIRECT_MESSAGE)
                                        if( (destShortAddress.Val == 0xFFFF) && (MACRxPacket.Payload[0]>1))
                                        {
                                            for(i = 0; i < CONNECTION_SIZE; i++)
                                            {
                                                if( ConnectionTable[i].status.bits.isValid && (ConnectionTable[i].status.bits.RXOnWhenIdle == 0) &&
                                                    ConnectionTable[i].status.bits.isFamily )    
                                                {
                                                    break;
                                                }
                                            }
                                            if( i < CONNECTION_SIZE )
                                            {
                                                BYTE j;
                                                
                                                MACRxPacket.Payload[0]--;
                                                
                                                TxData = MACRxPacket.PayloadLen;
                                                for(j = 0; j < TxData; j++)
                                                {
                                                    TxBuffer[j] = MACRxPacket.Payload[j];
                                                }
                                                #if defined(IEEE_802_15_4)
                                                    SaveIndirectMessage(TRUE, destPANID, NULL, FALSE, MACRxPacket.flags.bits.secEn);   
                                                #else
                                                    SaveIndirectMessage(TRUE, NULL, FALSE, MACRxPacket.flags.bits.secEn);
                                                #endif
                                            }
                                        }    
                                    #endif
                                }

                            #endif
                            
                            
                            goto ThisPacketIsForMe;
                        }
    
                        // this is unicast
                        if((destPANID.Val == myPANID.Val) && (destShortAddress.Val == myShortAddress.Val))
                        {                        
                            //need to check to see if the MiWi PRO Ack is set
                            if(MACRxPacket.Payload[1] & MIWI_PRO_ACK_REQ)
                            { 
                                TxBuffer[0] = defaultHops;		    //number of hops
                                TxBuffer[1] = 0x02;		            //Frame Control
                                TxBuffer[2] = sourcePANID.v[0];		
                                TxBuffer[3] = sourcePANID.v[1];
                                TxBuffer[4] = sourceShortAddress.v[0]; 
                                TxBuffer[5] = sourceShortAddress.v[1];
                                TxBuffer[6] = myPANID.v[0];			//source PANID LSB
                                TxBuffer[7] = myPANID.v[1];			//source PANID MSB
                                TxBuffer[8] = myShortAddress.v[0];	//source address LSB
                                TxBuffer[9] = myShortAddress.v[1];	//source address MSB
                                TxBuffer[10] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-1];   //sequence number
                                TxBuffer[11] = MIWI_PRO_STACK_REPORT_TYPE;
                                TxBuffer[12] = ACK_REPORT_TYPE;
                                TxData = 13;
                                
                                #if defined(NWK_ROLE_COORDINATOR)
                                    if( sourceShortAddress.v[1] != myShortAddress.v[1] )
                                    {
                                        RouteMessage(sourcePANID, sourceShortAddress, FALSE);
                                    }
                                    else 
                                    {
                                        MTP.flags.Val = 0;
                                        MTP.flags.bits.ackReq = 1;
                                            
                                        #if defined(IEEE_802_15_4)
                                            MTP.altDestAddr = TRUE;
                                            MTP.altSrcAddr = TRUE;
                                            MTP.DestAddress = sourceShortAddress.v;
                                            MTP.DestPANID.Val = sourcePANID.Val;
                                        #else
                                            tempShortAddress.Val = sourceShortAddress.Val;
                                            tempPANID.Val = sourcePANID.Val;
                                            if( (i = SearchForShortAddress()) != 0xFF )
                                            {
                                                MTP.DestAddress = ConnectionTable[i].Address;
                                            }    
                                        #endif
                                       
                                        MiMAC_SendPacket(MTP, TxBuffer, TxData);
                                    }   
                                #else
                                
                                    // for end device, always send the message to its parent
                                    MTP.flags.Val = 0;
                                    MTP.flags.bits.ackReq = 1;
                                        
                                    #if defined(IEEE_802_15_4)
                                        MTP.altDestAddr = TRUE;
                                        MTP.altSrcAddr = TRUE;
                                        MTP.DestAddress = ConnectionTable[myParent].AltAddress.v;
                                        MTP.DestPANID.Val = myPANID.Val;
                                    #else
                                        MTP.DestAddress = ConnectionTable[myParent].Address;
                                    #endif
                                   
                                    MiMAC_SendPacket(MTP, TxBuffer, TxData);
                                #endif

                                rxMessage.flags.bits.ackReq = 1;
                            }
                            
ThisPacketIsForMe:
    						//if the packet is a MiWi PRO stack packet 
                            if(MACRxPacket.Payload[MIWI_PRO_HEADER_LEN] == MIWI_PRO_STACK_REPORT_TYPE)
                            {
                                if (MACRxPacket.PayloadLen < MIWI_PRO_HEADER_LEN + 2) break;
                                if( MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+1] != ACK_REPORT_TYPE)
                                {
                                    //determine which stack report it was
                                    switch(MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+1])
                                    {                                
                                        #if defined(SUPPORT_EUI_ADDRESS_SEARCH)
                                        #if defined(NWK_ROLE_COORDINATOR)       
                                        case EUI_ADDRESS_SEARCH_REQUEST:
                                            {
                                                BYTE handle,j;
                                                BOOL ItsMe;
            
                                                if(sourceShortAddress.Val == myShortAddress.Val)
                                                {
                                                    if(sourcePANID.Val == myPANID.Val)
                                                    {
                                                        //I started this message.  I don't need to re-broadcast it.
                                                        break;
                                                    }
                                                }
                                                
                                                //copy the address into tempLongAddress
                                                ConsolePutROMString((ROM char*)"\r\nEUI address search request\r\n");
                                                for(j = 0; j < MY_ADDRESS_LENGTH; j++)
                                                {
                                                    tempLongAddress[j] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+j];
                                                }
            
                                                
                                                ItsMe = TRUE;
                                                for(j=0;j<MY_ADDRESS_LENGTH;j++)
                                                {
                                                    //see if the address in question is my own
                                                    if(tempLongAddress[j] != myLongAddress[j])
                                                    {
                                                        ItsMe = FALSE;
                                                        break;
                                                    }
                                                }
                                                
                                                //load up the TX Buffer with the results
                                                MiApp_FlushTx();
                                                MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);      //Report Type
                                                MiApp_WriteData(EUI_ADDRESS_SEARCH_RESPONSE);      //Report ID
                                                for(j = 0; j < MY_ADDRESS_LENGTH; j++)
                                                {
                                                    MiApp_WriteData(tempLongAddress[j]);      //Data byte 0
                                                }
                                                
                                                //if it wasn't me
                                                if(ItsMe == FALSE)
                                                {
                                                    //search the network table for the device
                                                    handle = SearchForLongAddress();
                                                    
                                                    //if we found the device
                                                    if(handle!=0xFF)
                                                    {
                                                        //check to see if the short address is valid for that device
                                                        if(ConnectionTable[handle].status.bits.shortAddressValid)
                                                        {
                                                            //I know the device in question so I will send back a response
                                                            MiApp_WriteData(ConnectionTable[handle].PANID.v[0]);
                                                            MiApp_WriteData(ConnectionTable[handle].PANID.v[1]);
                                                            MiApp_WriteData(ConnectionTable[handle].AltAddress.v[0]);
                                                            MiApp_WriteData(ConnectionTable[handle].AltAddress.v[1]);
                                                             
                                                            //if everything is cool then send the response back
                                                            RouteMessage(sourcePANID, sourceShortAddress, FALSE);   
                                                            //SendReportByShortAddress(sourcePANID,sourceShortAddress,FALSE);
                                                        }
                                                        else
                                                        {
                                                            //if we didn't have the short address then we can't
                                                            //respond to this packet even though we know the long address
                                                            ConsolePutROMString((ROM char*)"found long address but short address not valid\r\n");
                                                            //clear out the data I already wrote
                                                            TxData = 0;     
                                                        }
                
                                                    }
                                                    else
                                                    {
                                                        //if we couldn't find the long address of the device then forget it
                                                        ConsolePutROMString((ROM char*)"couldn't find the device");
                                                        TxData = 0;     
                                                    }
                                                }
                                                else
                                                {
                                                    //The node in question is me
                                                    TxBuffer[TxData++] = myPANID.v[0];
                                                    TxBuffer[TxData++] = myPANID.v[1];
                                                    TxBuffer[TxData++] = myShortAddress.v[0];
                                                    TxBuffer[TxData++] = myShortAddress.v[1];
                                                       
                                                    //send a response back with my own information
                                                    RouteMessage(sourcePANID, sourceShortAddress, FALSE);
                                                }
                                            }
                                            break;
                                        #endif //COORDINATOR_CAPABLE
                                        #endif //SUPPORT_EUI_ADDRESS_SEARCH
                                        
                                        
                                        #if defined(SUPPORT_EUI_ADDRESS_SEARCH)
                                        case EUI_ADDRESS_SEARCH_RESPONSE:
                                            {
                                                //got a response back from the IEEE address search
                                                //record all of the information in the packet
                                                //long address
                                                
                                                MiWiPROStateMachine.bits.EUISearching = 0;
                                                for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                                {
                                                    tempLongAddress[i] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+i];
                                                }
                                                //PANID and short address
                                                tempPANID.v[0] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+MY_ADDRESS_LENGTH];
                                                tempPANID.v[1] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+3+MY_ADDRESS_LENGTH];
                                                tempShortAddress.v[0] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+4+MY_ADDRESS_LENGTH];
                                                tempShortAddress.v[1] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+5+MY_ADDRESS_LENGTH];
                                                
                                                if( (SearchForLongAddress() == 0xFF) && (SearchForShortAddress() == 0xFF ) )
                                                {
                                                    //create a new Status entry for the network table
                                                    tempNodeStatus.Val = 0x8D;
                                                    if( tempShortAddress.v[0] & 0x80 )
                                                    {
                                                        tempNodeStatus.bits.RXOnWhenIdle = 0;
                                                    }
                                                    if((tempShortAddress.Val == sourceShortAddress.Val) 
                                                        #if defined(IEEE_802_15_4)
                                                            && (tempPANID.Val == sourcePANID.Val)
                                                        #endif
                                                       )
                                                    {
                                                        tempNodeStatus.bits.directConnection = 1;
                                                    }
                                                    //add the node to the network table
                                                    i = AddNodeToNetworkTable();
                                                    #if defined(ENABLE_NETWORK_FREEZER)
                                                        if( i < 0xFF )
                                                        {
                                                            nvmPutConnectionTableIndex(&(ConnectionTable[i]), i);
                                                        }    
                                                    #endif
                                                }    
                                            }    
                                            break;
                                        #endif
        
                                        #ifdef NWK_ROLE_COORDINATOR
                                            case OPEN_SOCKET_REQUEST:
                                                {
                                                    BYTE j;
                                                    
                                                    //if we have a socket request open
                                                    if(openSocketInfo.status.bits.requestIsOpen == 0)
                                                    {
                                                        //if there isn't a request already open
                                                        //get the current time and the source address
                                                        openSocketInfo.socketStart = MiWi_TickGet();
                                                        openSocketInfo.ShortAddress1.v[0] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-3];
                                                        openSocketInfo.ShortAddress1.v[1] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-2];
            
                                                        //copy the long address
                                                        for(j=0;j<MY_ADDRESS_LENGTH;j++)
                                                        {
                                                            openSocketInfo.LongAddress1[j] = MACRxPacket.Payload[j+2+MIWI_PRO_HEADER_LEN];
                                                        }
                                                        //mark a request as open
                                                        openSocketInfo.status.bits.requestIsOpen = 1;
                                                        openSocketInfo.status.bits.matchFound = 0;
                                                        
                                                        #if ADDITIONAL_NODE_ID_SIZE > 0
                                                            for(j = 0; j < ADDITIONAL_NODE_ID_SIZE; j++)
                                                            {
                                                                openSocketInfo.AdditionalNodeID1[j] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+MY_ADDRESS_LENGTH+j];
                                                            }
                                                        #endif
                                                    }
                                                    else
                                                    {
                                                        //if there was already a request open
    
                                                        if( (MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-3] == openSocketInfo.ShortAddress1.v[0]) && 
                                                            (MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-2] == openSocketInfo.ShortAddress1.v[1]))
                                                        {
                                                            //if we get a request from the same guy twice,
                                                            //just throw away the second request
                                                            //ConsolePutROMString((ROM char*)"got request from same guy twice\r\n");
                                                        }
                                                        else if(openSocketInfo.ShortAddress1.Val == 0x0000)
                                                        {                                                
                                                            //I am the PAN coordinator and I initiated the request so don't send back a response to myself
                                                            //copy the long and short address from the Rx Buffer
                                                            for(j=0;j<MY_ADDRESS_LENGTH;j++)
                                                            {
                                                                openSocketInfo.LongAddress2[j] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+j];      //Data byte
                                                                tempLongAddress[j] = openSocketInfo.LongAddress2[j];
                                                            }
                                                            
                                                            //save the important information about the node sending 
                                                            //the request
                                                            openSocketInfo.ShortAddress2.v[0] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-3];
                                                            openSocketInfo.ShortAddress2.v[1] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-2];
    
                                                            tempShortAddress.v[0] = openSocketInfo.ShortAddress2.v[0];
                                                            tempShortAddress.v[1] = openSocketInfo.ShortAddress2.v[1];
                                                            tempPANID.Val = myPANID.Val;
                                                            
                                                            //look to see if that device exists in our network table
                                                            openSocketInfo.socketHandle = SearchForShortAddress();
                                                            
                                                            if(openSocketInfo.socketHandle == 0xFF)
                                                            {
                                                                //otherwise create it
                                                                //Family, RxOnWHenIdle, Neighbor/Network, P2P, ShortVal, LongVal, Direct, Valid
                                                                tempNodeStatus.Val = 0x8D;
                                                                if(tempShortAddress.v[0] & 0x80)
                                                                {
                                                                    tempNodeStatus.bits.RXOnWhenIdle = 0;
                                                                }
                                                                  
                                                                openSocketInfo.socketHandle = AddNodeToNetworkTable();
                                                                if( openSocketInfo.socketHandle < 0xFF )
                                                                {
                                                                    #if ADDITIONAL_NODE_ID_SIZE > 0 
                                                                        for(j = 0; j < ADDITIONAL_NODE_ID_SIZE; j++)
                                                                        {
                                                                            ConnectionTable[openSocketInfo.socketHandle].PeerInfo[j] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+MY_ADDRESS_LENGTH+j];
                                                                        }    
                                                                    #endif
                                                                    #if defined(ENABLE_NETWORK_FREEZER)
                                                                        nvmPutConnectionTableIndex(&(ConnectionTable[openSocketInfo.socketHandle]), openSocketInfo.socketHandle);
                                                                    #endif
                                                                }    
                                                            }
    
                                                                                              
                                                            openSocketInfo.status.bits.requestIsOpen = 1;
                                                            openSocketInfo.status.bits.matchFound = 1; 
                                                        }
                                                        else
                                                        {                                            
                                                            ConsolePutROMString((ROM char*)"sending out response\r\n");
                                                            
                                                            //we got a match so let's send out the response
                                                            
                                                            MiApp_FlushTx();
                                                            MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);          //Report Type
                                                            MiApp_WriteData(OPEN_SOCKET_RESPONSE);    //Report ID
            
                                                            //copy the long and short address from the Rx Buffer
                                                            for(j=0;j<MY_ADDRESS_LENGTH;j++)
                                                            {
                                                                openSocketInfo.LongAddress2[j] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+j];      //Data byte
                                                                MiApp_WriteData(openSocketInfo.LongAddress2[j]); 
                                                            }
    
                                                            openSocketInfo.ShortAddress2.v[0] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-3];
                                                            openSocketInfo.ShortAddress2.v[1] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-2];
                                                            /*#if ADDITIONAL_NODE_ID_SIZE > 0
                                                                for(j = 0; j < ADDITIONAL_NODE_ID_SIZE; j++)
                                                                {
                                                                    openSocketInfo.AdditionalNodeID2[j] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+10+j];
                                                                }    
                                                            #endif
                                                            */
                                                            
                                                            MiApp_WriteData(openSocketInfo.ShortAddress2.v[0]);
                                                            MiApp_WriteData(openSocketInfo.ShortAddress2.v[1]);
                                                            #if ADDITIONAL_NODE_ID_SIZE > 0
                                                                for(j = 0; j < ADDITIONAL_NODE_ID_SIZE; j++)
                                                                {
                                                                    MiApp_WriteData(MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+MY_ADDRESS_LENGTH+j]);
                                                                }
                                                            #endif
                                                            
                                                            
                                                            MiApp_UnicastAddress(openSocketInfo.ShortAddress1.v, FALSE, FALSE);
                                                            openSocketInfo.status.bits.requestIsOpen = 1;
                                                            openSocketInfo.status.bits.matchFound = 1;    
                                                        }
    
                                                    }
                                                }
                                                break;
                                                
                                                
#if defined(MIWI_PRO_ASYNC_TX) && defined(NVM_ASYNC_ENABLED)
                                            case REPARENT_REQUEST:
                                            case REPARENT_APPROVED:
                                                if (destShortAddress.Val == myShortAddress.Val)
                                                    SubtreeReport(sourceShortAddress, sourcePANID);
                                                break;
#endif
                                            case COORDINATOR_REPORT:
                                                {
                                                    if( role == ROLE_PAN_COORDINATOR )
                                                    {          
                                                        BYTE entry;
                                                        
                                                        if(MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2] == COORDINATOR_REPORT_STATUS_JOIN )
                                                        {                                          
                                                            //load up the TX Buffer with the results
                                                            MiApp_FlushTx();
                                                            MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);        //Report Type
                                                            MiApp_WriteData(COORDINATOR_RESPONSE);          //Report ID
                                                            for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                                            {
                                                                tempLongAddress[i] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+3+i];
                                                                MiApp_WriteData(MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+3+i]);
                                                            }
                                                            if( (entry = SearchForLongAddress()) == 0xFF )
                                                            {
ASSIGN_COORDINATOR_SHORT_ADDRESS:                                                            
                                                                tempShortAddress.v[0] = 0;
                                                                for(i = 1; i < NUM_COORDINATOR; i++)
                                                                {
                                                                    tempShortAddress.v[1] = i;
                                                                    if( (entry = SearchForShortAddress()) == 0xFF )
                                                                    {
                                                                        break;
                                                                    }    
                                                                }    
                                                                
                                                                if( i < NUM_COORDINATOR )
                                                                {
                                                                    // update family tree
                                                                    FamilyTree[i] = sourceShortAddress.v[1];
                                                                    MiApp_WriteData(i);
                                                                    
                                                                    tempNodeStatus.Val = 0x9D;
                                                                    tempPANID.Val = myPANID.Val;
                                                                    entry = AddNodeToNetworkTable();
                                                                    
                                                                    if( entry < CONNECTION_SIZE )
                                                                    {
                                                                        #if ADDITIONAL_NODE_ID_SIZE > 0
                                                                            for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                                                                            {
                                                                                ConnectionTable[entry].PeerInfo[i] = MACRxPacket.Payload[14+MY_ADDRESS_LENGTH+i];
                                                                            }
                                                                        #endif
                                                                        #if defined(ENABLE_NETWORK_FREEZER)
                                                                            if( entry < CONNECTION_SIZE )
                                                                            {
                                                                                nvmPutConnectionTableIndex(&(ConnectionTable[entry]), entry);
                                                                            }    
                                                                        #endif
                                                                    }
                                                                    else
                                                                    {
                                                                        FamilyTree[i] = 0xFF;
                                                                        MiApp_WriteData(0xFF);
                                                                    }

                                                                }
                                                                else
                                                                {
                                                                    // no more Coordinator available. Use 0xFF
                                                                    // to indicate that the joining device must
                                                                    // be an end device
                                                                    MiApp_WriteData(0xFF);
                                                                }
                                                            }
                                                            else
                                                            {
                                                                if( ConnectionTable[entry].AltAddress.v[0] == 0 )
                                                                {
                                                                    // check the loop in family tree
                                                                    BYTE loopCheckTarget = sourceShortAddress.v[1];
                                                                    
                                                                    while( loopCheckTarget )
                                                                    {
                                                                        if( FamilyTree[loopCheckTarget] == ConnectionTable[entry].AltAddress.v[1] )
                                                                        {
                                                                            // potential parent is the children of joining coordinator 
                                                                            // under current topology 
                                                                            break;
                                                                        }
                                                                        loopCheckTarget = FamilyTree[loopCheckTarget];
                                                                    }
                                                                    
                                                                    if( loopCheckTarget == 0 )
                                                                    {
                                                                        FamilyTree[ConnectionTable[entry].AltAddress.v[1]] = sourceShortAddress.v[1];
                                                                    }    
                                                                    MiApp_WriteData( ConnectionTable[entry].AltAddress.v[1] );
                                                                }
                                                                else
                                                                {
                                                                    ConnectionTable[entry].status.Val = 0;
                                                                    goto ASSIGN_COORDINATOR_SHORT_ADDRESS;
                                                                }        
                                                            }        
                                                            
                                                            MiApp_UnicastAddress(sourceShortAddress.v, FALSE, FALSE);
                                                            
                                                            MiWiPROStatus.bits.COMM_FAMILY_TREE = FAMILY_TREE_BROADCAST;
                                                            backgroundTaskTick = MiWi_TickGet();
                                                            backgroundTaskTick.Val -= (ONE_SECOND/2);
                                                            
                                                            MiWiPRONVMStatus.bits.saveFamilyTree = 1;
                                                        }
                                                        else
                                                        {
                                                            // Coordinator report status leave
                                                            for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                                            {
                                                                tempLongAddress[i] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+3+i];
                                                            }
                                                            if( (entry = SearchForLongAddress()) != 0xFF )
                                                            {
                                                                // remove all its children coordinators
                                                                for(i = (NUM_COORDINATOR-1); i > 0; i--)
                                                                {
                                                                    BYTE index;
                                                                    BYTE loopCheck;
                                                                    
                                                                    index = i;
                                                                    loopCheck = 0;
                                                                    while(index > 0)
                                                                    {
                                                                        if( FamilyTree[index] == 0xFF )
                                                                        {
                                                                            break;
                                                                        }
                                                                        
                                                                        if( FamilyTree[index] == ConnectionTable[entry].AltAddress.v[1] )
                                                                        {
                                                                            BYTE entry2;
                                                                            
                                                                            FamilyTree[i] = 0xFF;
                                                                            tempShortAddress.v[0] = 0;
                                                                            tempShortAddress.v[1] = i;
                                                                            if( (entry2 = SearchForShortAddress()) != 0xFF )
                                                                            {
                                                                                ConnectionTable[entry2].status.Val = 0;
                                                                            }
                                                                            break;
                                                                        }
                                                                        
                                                                        index = FamilyTree[index];
                                                                        if( loopCheck++ > NUM_COORDINATOR )
                                                                        {
                                                                            break;
                                                                        }
                                                                    }
                                                                }

                                                                FamilyTree[ConnectionTable[entry].AltAddress.v[1]] = 0xFF;
                                                                ConnectionTable[entry].status.Val = 0;
                                                                #if defined(ENABLE_NETWORK_FREEZER)
                                                                    nvmPutConnectionTableIndex(&(ConnectionTable[entry]), entry);  
                                                                #endif
                                                                
                                                                MiWiPROStatus.bits.COMM_FAMILY_TREE = FAMILY_TREE_BROADCAST;
                                                                backgroundTaskTick = MiWi_TickGet();
                                                                backgroundTaskTick.Val -= (ONE_SECOND/2);
                                                            }
                                                                  
                                                        }        
                                                    }
                                                }
                                                break;
                                                
                                                
                                            case COORDINATOR_RESPONSE:
                                                {
                                                    BYTE handle;
                                                    BYTE entry;
                                                    BYTE associateStatus = ASSOCIATION_SUCCESSFUL;
                                                    
                                                    for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                                    {
                                                        tempLongAddress[i] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+i];
                                                    }
                                                    tempNodeStatus.Val = 0xBF;
                                                    
                                                    if( MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+MY_ADDRESS_LENGTH] == 0xFF )
                                                    {
                                                        // PAN Coord has run out of Coordinators, assign
                                                        // this device as end device
                                                        handle = SearchForLongAddress();
                                                        if( handle < CONNECTION_SIZE )
                                                        {
                                                            tempShortAddress.v[1] = myShortAddress.v[1];
                                                            entry = 1;
                                                            for(i = 0; i < CONNECTION_SIZE; i++)
                                                            {
                                                                tempShortAddress.v[0] = entry;
                                                                if( SearchForShortAddress() == 0xFF )
                                                                {
                                                                    tempShortAddress.v[0] = entry + 0x80;
                                                                    if( SearchForShortAddress() == 0xFF )
                                                                    {
                                                                        break;
                                                                    }
                                                                } 
                                                                entry++;       
                                                            }
                                                            if( i < CONNECTION_SIZE )
                                                            {
                                                                if( entry < 128 )
                                                                {
                                                                    tempShortAddress.v[0] = entry;
                                                                }
                                                                else
                                                                {
                                                                    associateStatus = ASSOCIATION_PAN_FULL;
                                                                }        
                                                            } 
                                                        } 
                                                        else
                                                        {
                                                            break;
                                                        }       
                                                    }
                                                    else
                                                    {
                                                        tempShortAddress.v[0] = 0;
                                                        tempShortAddress.v[1] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+MY_ADDRESS_LENGTH];
                                                    }    
                                                    
                                                    tempPANID.Val = myPANID.Val;
                                                    handle = AddNodeToNetworkTable();
                                                    
                                                    // send back the association response
                                                    TxBuffer[0] = MAC_COMMAND_ASSOCIATION_RESPONSE;
                                                    TxBuffer[1] = tempShortAddress.v[0];
                                                    TxBuffer[2] = tempShortAddress.v[1];
                                                    TxBuffer[3] = associateStatus;
                                                    #if ADDITIONAL_NODE_ID_SIZE > 0
                                                        for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                                                        {
                                                            TxBuffer[4+i] = AdditionalNodeID[i];
                                                        }
                                                    #endif
                                                    #if defined(IEEE_802_15_4)
                                                        TxData = 4+ADDITIONAL_NODE_ID_SIZE;
                                                    #else
                                                        TxBuffer[4+ADDITIONAL_NODE_ID_SIZE] = myShortAddress.v[1];
                                                        TxData = 5 + ADDITIONAL_NODE_ID_SIZE;
                                                    #endif
                                                    
                                                    #if defined(ENABLE_SECURITY)
                                                        IncomingFrameCounter[handle].Val = 0;
                        					        #endif        
                                                    
                                                    #if defined(IEEE_802_15_4)
                                                        SendMACPacket(myPANID.v, ConnectionTable[handle].Address, PACKET_TYPE_COMMAND, 0);
                                                    #else
                                                        SendMACPacket(ConnectionTable[handle].Address, PACKET_TYPE_COMMAND);
                                                    #endif
                                                    
                                                    #if defined(ENABLE_NETWORK_FREEZER)
                                                        if( handle < CONNECTION_SIZE )
                                                        {
                                                            nvmPutConnectionTableIndex(&(ConnectionTable[handle]), handle);
                                                        }    
                                                    #endif
                                                }
                                                break;
                                                
                                                        
                                            case FAMILY_TREE_REQUEST:
                                                {
                                                    MiApp_FlushTx();
                                                    MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);
                                                    MiApp_WriteData(FAMILY_TREE_REPORT);
                                                    for(i = 0; i < NUM_COORDINATOR; i++)
                                                    {
                                                        MiApp_WriteData(FamilyTree[i]);
                                                    }    
                                                    MiApp_UnicastAddress(sourceShortAddress.v, FALSE, FALSE);
                                                }
                                                break;
                                                
                                                
                                            case FAMILY_TREE_REPORT:
                                                {
#if defined(MIWI_PRO_ASYNC_TX) && defined(NVM_ASYNC_ENABLED)
                                                    /* Only association can move the local upstream edge.
                                                     * Late broadcasts must not roll back a committed join. */
                                                    if (role == ROLE_PAN_COORDINATOR ||
                                                        MACRxPacket.PayloadLen < MIWI_PRO_HEADER_LEN+2+NUM_COORDINATOR)
                                                        break;
#endif
                                                    for(i = 0; i < NUM_COORDINATOR; i++)
                                                    {
#if defined(MIWI_PRO_ASYNC_TX) && defined(NVM_ASYNC_ENABLED)
                                                        if (role == ROLE_COORDINATOR && i == myShortAddress.v[1] &&
                                                            myParent < CONNECTION_SIZE && ConnectionTable[myParent].status.bits.isValid)
                                                            continue;
#endif
                                                        FamilyTree[i] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+i];
                                                    } 
                                                    
                                                    backgroundTaskTick = MiWi_TickGet();
                                                    #if defined(ENABLE_NETWORK_FREEZER)
                                                        MiWiPRONVMStatus.bits.saveFamilyTree = 1;
                                                    #endif   
                                                }
                                                break;
                                                
                                                
                                            case ROUTING_TABLE_REPORT:
                                                {
                                                    if( MACRxPacket.RSSIValue > COMM_RSSI_THRESHOLD )
                                                    {
                                                        #if defined(IEEE_802_15_4)
                                                            BYTE index = MIWI_PRO_HEADER_LEN+2;
                                                        #else
                                                            BYTE index = MIWI_PRO_HEADER_LEN+3;
                                                        #endif
                                                        BYTE initiator = MACRxPacket.Payload[index];
                                                        
                                                        for(i = 0; i < NUM_COORDINATOR/8; i++)
                                                        {
                                                            #if defined(ENABLE_ROUTING_UPDATE)
                                                                if( NeighborRoutingTable[sourceShortAddress.v[1]][i] != MACRxPacket.Payload[index+1+i] )
                                                                {
                                                                    NeighborRoutingTable[sourceShortAddress.v[1]][i] = MACRxPacket.Payload[index+1+i];
                                                                    MiWiPRONVMStatus.bits.saveNeighborTable = 1; 
                                                                } 
                                                            #else
                                                                NeighborRoutingTable[sourceShortAddress.v[1]][i] = MACRxPacket.Payload[index+1+i];
                                                            #endif   
                                                        }    
                                                        #if defined(IEEE_802_15_4)
                                                            #if defined(ENABLE_ROUTING_UPDATE)
                                                                if( (RoutingTable[ MACRxPacket.SourceAddress[1]/8] & (0x01 << (MACRxPacket.SourceAddress[1]%8))) == 0 )
                                                                {
                                                                    RoutingTable[ MACRxPacket.SourceAddress[1]/8] |= (0x01 << (MACRxPacket.SourceAddress[1]%8));
                                                                    MiWiPRONVMStatus.bits.saveRoutingTable = 1;
                                                                }   
                                                            #else
                                                                RoutingTable[ MACRxPacket.SourceAddress[1]/8] |= (0x01 << (MACRxPacket.SourceAddress[1]%8));
                                                            #endif 
                                                            
                                                            if( initiator == MACRxPacket.SourceAddress[1] ) 
                                                        #else
                                                            #if defined(ENABLE_ROUTING_UPDATE)
                                                                if( (RoutingTable[sourceShortAddress.v[1]/8] & (0x01 << (MACRxPacket.Payload[index-1]%8))) == 0 )
                                                                {
                                                                    RoutingTable[sourceShortAddress.v[1]/8] |= (0x01 << (MACRxPacket.Payload[index-1]%8));
                                                                    MiWiPRONVMStatus.bits.saveRoutingTable = 1;
                                                                }
                                                            #else
                                                                RoutingTable[sourceShortAddress.v[1]/8] |= (0x01 << (MACRxPacket.Payload[index-1]%8));
                                                            #endif
                                                            
                                                            for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                                            {
                                                                tempLongAddress[i] = MACRxPacket.SourceAddress[i];
                                                            }    
                                                            tempShortAddress.v[0] = 0;
                                                            tempShortAddress.v[1] = MACRxPacket.Payload[index-1];
                                                            tempNodeStatus.Val = 0x8F;
                                                            tempPANID.Val = myPANID.Val;
                                                            
                                                            if( (i = SearchForLongAddress()) < CONNECTION_SIZE )
                                                            {
                                                                if( ConnectionTable[i].AltAddress.Val != tempShortAddress.Val )
                                                                {
                                                                    ConnectionTable[i].AltAddress.Val = tempShortAddress.Val;
                                                                    ConnectionTable[i].status.bits.shortAddressValid = 1;
                                                                    MiWiPRONVMStatus.bits.saveConnectionTable = 1;
                                                                }
                                                                ConnectionTable[i].status.bits.directConnection = 1;
                                                            }
                                                            else
                                                            {
                                                                if( AddNodeToNetworkTable() < CONNECTION_SIZE )
                                                                {
                                                                    MiWiPRONVMStatus.bits.saveConnectionTable = 1;
                                                                }    
                                                            }
  
                                                            if( initiator == MACRxPacket.Payload[index-1] )
                                                        #endif
                                                        {
                                                            // broadcast my routing table
                                                            if( MiWiPROStatus.bits.COMM_RANDOM_SEND )
                                                            {
                                                                MiMAC_SendPacket(RandomSendInfo.MTP, RandomSendInfo.RandomSendTxBuffer, RandomSendInfo.RandomSendTxData);
                                                                MiWiPROStatus.bits.COMM_RANDOM_SEND = 0;    
                                                            }   
                                                            
                                                            RandomSendInfo.RandomSendTxBuffer[0] = 1;
                                                            RandomSendInfo.RandomSendTxBuffer[1] = 0x02;
                                                            RandomSendInfo.RandomSendTxBuffer[2] = myPANID.v[0];
                                                            RandomSendInfo.RandomSendTxBuffer[3] = myPANID.v[1];
                                                            RandomSendInfo.RandomSendTxBuffer[4] = 0xFD; 
                                                            RandomSendInfo.RandomSendTxBuffer[5] = 0xFF;
                                                            RandomSendInfo.RandomSendTxBuffer[6] = myPANID.v[0];
                                                            RandomSendInfo.RandomSendTxBuffer[7] = myPANID.v[1];
                                                            RandomSendInfo.RandomSendTxBuffer[8] = myShortAddress.v[0];
                                                            RandomSendInfo.RandomSendTxBuffer[9] = myShortAddress.v[1];
                                                            RandomSendInfo.RandomSendTxBuffer[10] = MiWiPROSeqNum++;
                                                            RandomSendInfo.RandomSendTxBuffer[11] = MIWI_PRO_STACK_REPORT_TYPE;
                                                            RandomSendInfo.RandomSendTxBuffer[12] = ROUTING_TABLE_REPORT;
                                                            RandomSendInfo.RandomSendTxData = 13;
                                                            #if !defined(IEEE_802_15_4)
                                                                RandomSendInfo.RandomSendTxBuffer[RandomSendInfo.RandomSendTxData++] = myShortAddress.v[1];
                                                            #endif
                                                            RandomSendInfo.RandomSendTxBuffer[RandomSendInfo.RandomSendTxData++] = initiator;
                                                            for(i = 0; i < NUM_COORDINATOR/8; i++)
                                                            {
                                                                RandomSendInfo.RandomSendTxBuffer[RandomSendInfo.RandomSendTxData++] = RoutingTable[i];
                                                            }
                                                            RandomSendInfo.MTP.flags.Val = 0;
                                                            RandomSendInfo.MTP.flags.bits.broadcast = 1;
                                                            #if defined(IEEE_802_15_4)
                                                                RandomSendInfo.MTP.altSrcAddr = TRUE;
                                                                RandomSendInfo.MTP.DestPANID.Val = myPANID.Val;
                                                            #else
                                                                RandomSendInfo.MTP.flags.bits.sourcePrsnt = 1;
                                                            #endif    
                                                            RandomSendInfo.RandomDelayInMilliSecond = (TMRL % RANDOM_DELAY_RANGE);
                                                            RandomSendInfo.StartTick = MiWi_TickGet();
                                                            MiWiPROStatus.bits.COMM_RANDOM_SEND = 1;
                                                        } 
                                                        
                                                        #if defined(ENABLE_ROUTING_UPDATE)
                                                            if( RoutingUpdateCounter[sourceShortAddress.v[1]] == 0 )
                                                            {
                                                        #endif
                                                                MiWiPRONVMStatus.bits.saveRoutingTable = 1;
                                                                MiWiPRONVMStatus.bits.saveNeighborTable = 1; 
                                                        
                                                        #if defined(ENABLE_ROUTING_UPDATE)
                                                            }
                                                            RoutingUpdateCounter[sourceShortAddress.v[1]] = ROUTING_UPDATE_EXPIRATION;
                                                        #endif
                                                        backgroundTaskTick = MiWi_TickGet();
                                                    }    
                                                }
                                                break;                
                                                
                                                
                                                
                                        #endif
                                        
                                        case OPEN_SOCKET_RESPONSE:
                                            {
                                                BYTE j;
                                                
                                                //save the long address of the device
                                                for(j=0;j<MY_ADDRESS_LENGTH;j++)
                                                {
                                                    tempLongAddress[j] = MACRxPacket.Payload[j+MIWI_PRO_HEADER_LEN+2];
                                                }
                                                
                                                //create a new status for the device
                                                tempNodeStatus.Val = 0x8D;
                                                //check the RxOnWhenIdle bit
                                                if(MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2+MY_ADDRESS_LENGTH] & 0x80)
                                                {
                                                    tempNodeStatus.bits.RXOnWhenIdle = 0;
                                                }
                                                
                                                //copy the short address
                                                tempShortAddress.v[0] = MACRxPacket.Payload[MY_ADDRESS_LENGTH+MIWI_PRO_HEADER_LEN+2];
                                                tempShortAddress.v[1] = MACRxPacket.Payload[MY_ADDRESS_LENGTH+MIWI_PRO_HEADER_LEN+3];
                                                
                                                //use my PANID since this version of MiWi PRO only supports single PANIDs
                                                tempPANID.Val = myPANID.Val;
                                                
                                                //see if this node already exists in my table
                                                openSocketInfo.socketHandle = SearchForShortAddress();
                                               
                                                if(openSocketInfo.socketHandle != 0xFF)
                                                {
                                                    //if it does then get the status of the node already in the table
                                                    tempNodeStatus.Val = ConnectionTable[openSocketInfo.socketHandle].status.Val;
                                                    tempNodeStatus.bits.longAddressValid = 1;
                                                    tempNodeStatus.bits.shortAddressValid = 1;
                                                }
                                                else
                                                {
                                                    //Family, RxOnWHenIdle, Neighbor/Network, P2P, ShortVal, LongVal, Direct, Valid
                                                    tempNodeStatus.Val = 0x8D;
                                                    if(tempShortAddress.v[0] & 0x80)
                                                    {
                                                        tempNodeStatus.bits.RXOnWhenIdle = 0;
                                                    }
                                                }
                                                //update the network information
                                                openSocketInfo.socketHandle = AddNodeToNetworkTable();
                                                if( openSocketInfo.socketHandle < 0xFF )
                                                {
                                                    #if ADDITIONAL_NODE_ID_SIZE > 0
                                                        for(j = 0; j < ADDITIONAL_NODE_ID_SIZE; j++)
                                                        {
                                                            ConnectionTable[openSocketInfo.socketHandle].PeerInfo[j] = MACRxPacket.Payload[MY_ADDRESS_LENGTH+4+MIWI_PRO_HEADER_LEN+j];
                                                        }
                                                    #endif
                                                    #if defined(ENABLE_NETWORK_FREEZER)
                                                        nvmPutConnectionTableIndex(&(ConnectionTable[openSocketInfo.socketHandle]), openSocketInfo.socketHandle);
                                                    #endif
                                                    openSocketInfo.status.bits.matchFound = 1;
                                                }  
                                                else
                                                {
                                                    openSocketInfo.status.bits.matchFound = 0;
                                                }      
                                                
                                                //clear out out request
                                                openSocketInfo.status.bits.requestIsOpen = 0;
                                                
                                            }
                                            break;


                                        #if defined(ENABLE_FREQUENCY_AGILITY)
                                        
                                            #if defined(NWK_ROLE_COORDINATOR)
                                            
                                                case FA_COORDINATOR_REQUEST:
                                                    {
                                                        DWORD_VAL ChannelMap;
                                                        
                                                        ChannelMap.v[0] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2];
                                                        ChannelMap.v[1] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+3];
                                                        ChannelMap.v[2] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+4];
                                                        ChannelMap.v[3] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+5];
                                                        MiApp_InitChannelHopping(ChannelMap.Val);
                                                    }
                                                    break;    
                                            
                                            
                                                case FA_ENERGY_SCAN_REQUEST:
                                                    {  
                                                        FrequencyAgilityInfo.ChannelMap.v[0] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2];
                                                        FrequencyAgilityInfo.ChannelMap.v[1] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+3];
                                                        FrequencyAgilityInfo.ChannelMap.v[2] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+4];
                                                        FrequencyAgilityInfo.ChannelMap.v[3] = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+5];
                                                        FrequencyAgilityInfo.status.Val = 0;
                                                        FrequencyAgilityInfo.status.bits.EnergyScan = 1;
                                                        FrequencyAgilityInfo.FA_StatTick = MiWi_TickGet();
                                                    }
                                                    break;
                                                    
                                                    
                                                case FA_SUGGEST_CHANNEL:
                                                    {
                                                        if( FA_MAX_NOISE_THRESHOLD < EnergyScanResults[MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2]] )
                                                        {
                                                            MiApp_FlushTx();
                                                            MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);
                                                            MiApp_WriteData(FA_DISPUTE_CHANNEL);
                                                            MiApp_WriteData(MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2]);
                                                            tempShortAddress.Val = 0;
                                                            MiApp_UnicastAddress(tempShortAddress.v, FALSE, FALSE);
                                                        } 
                                                    }
                                                    break;
                                                    
                                                    
                                                case FA_DISPUTE_CHANNEL:
                                                    {
                                                        if( MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2] == FrequencyAgilityInfo.status.bits.SuggestChannel )
                                                        {
                                                            FrequencyAgilityInfo.status.bits.DisputeChannel = 1;
                                                        }    
                                                    }
                                                    break;            
                                                
                                                case RESYNCHRONIZATION_REQUEST:
                                                    {
                                                        if( MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2] != currentChannel )
                                                        {
                                                            break;
                                                        }
                                                        MAC_FlushTx();
                                                        TxBuffer[0] = defaultHops;
                                                        TxBuffer[1] = 0x02;
                                                        TxBuffer[2] = myPANID.v[0];
                                                        TxBuffer[3] = myPANID.v[1];
                                                        TxBuffer[4] = MACRxPacket.Payload[8];
                                                        TxBuffer[5] = MACRxPacket.Payload[9];
                                                        TxBuffer[6] = myPANID.v[0];
                                                        TxBuffer[7] = myPANID.v[1];
                                                        TxBuffer[8] = myShortAddress.v[0];
                                                        TxBuffer[9] = myShortAddress.v[1];
                                                        TxBuffer[10] = MiWiPROSeqNum++;
                                                        TxBuffer[11] = MIWI_PRO_STACK_REPORT_TYPE;
                                                        TxBuffer[12] = RESYNCHRONIZATION_RESPONSE;
                                                        
                                                        MTP.flags.Val = 0;
                                                        MTP.flags.bits.ackReq = 1;
                                                        #if defined(IEEE_802_15_4)
                                                            MTP.altDestAddr = TRUE;
                                                            MTP.altSrcAddr = TRUE;
                                                            MTP.DestPANID.Val = myPANID.Val;
                                                            MTP.DestAddress = &(MACRxPacket.Payload[8]);
                                                        #else
                                                            tempShortAddress.v[0] = MACRxPacket.Payload[8];
                                                            tempShortAddress.v[1] = MACRxPacket.Payload[9];
                                                            i = SearchForShortAddress();
                                                            if( i == 0xFF )
                                                            {
                                                                break;
                                                            }
                                                            MTP.DestAddress = ConnectionTable[i].Address;
                                                        #endif
                                                        
                                                        MiMAC_SendPacket(MTP, TxBuffer, 13);
                                                    }
                                                    break;
                                            #endif
                                        
                                            case CHANNEL_HOPPING_REQUEST:
                                                {
                                                    if( MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+2] == currentChannel )
                                                    {
                                                        FrequencyAgilityInfo.FA_StatTick = MiWi_TickGet();
                                                        FrequencyAgilityInfo.status.bits.ChangeChannel = 1;
                                                        FrequencyAgilityInfo.status.bits.SuggestChannel = MACRxPacket.Payload[MIWI_PRO_HEADER_LEN+3];
                                                    }    
                                                }
                                                break;
                                                    
                                            case RESYNCHRONIZATION_RESPONSE:
                                                {
                                                    MiWiPROStateMachine.bits.Resynning = 0;
                                                }
                                                break;
                                        
                                        
                                        #endif

                                        default:
                                            //unknown stack request.  don't do anything
                                            //just let this packet die
                                            break;
                                    }
                                }
                                else
                                {
#ifdef MIWI_PRO_ASYNC_TX
                                    /* Independent correlation; legacy synchronous ACKs
                                     * cannot overwrite the asynchronous transaction. */
                                    if (directState != DIRECT_TX_IDLE && directAckRequired &&
                                        directCount != 0 &&
                                        MACRxPacket.PayloadLen >= MIWI_PRO_HEADER_LEN + 2 &&
                                        destPANID.Val == myPANID.Val &&
                                        destShortAddress.Val == myShortAddress.Val &&
                                        sourcePANID.Val == directTx[directHead].pan.Val &&
                                        sourceShortAddress.Val == directTx[directHead].address.Val &&
                                        MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-1] == directSequence)
                                        directAckSeen = TRUE;
#endif
                                    // in case receive acknowledgement 
                                    if( (AcknowledgementSeq == MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-1]) &&
                                        (sourceShortAddress.Val == AcknowledgementAddr.Val) )
                                    {
                                        MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
                                    }    
                                    if( sourceShortAddress.v[0] > 0x80 )
                                    {
                                        MiApp_CB_RFDAcknowledgement(sourceShortAddress.Val, MACRxPacket.Payload[MIWI_PRO_HEADER_LEN-1]);
                                    }
                                    break;
                                }
                            }
                            else
                            {
                                //This data is for the user, pass it up to them
                                #if defined(ENABLE_SLEEP)
                                    MiWiPROStateMachine.bits.DataRequesting = 0;
                                #endif
                                rxMessage.PayloadSize = MACRxPacket.PayloadLen - 11;
                                rxMessage.Payload = &MACRxPacket.Payload[11];
                                rxMessage.SourcePANID.Val = sourcePANID.Val;
                                if( MACRxPacket.Payload[8] == 0xFF && MACRxPacket.Payload[9] == 0xFF )
                                {
                                    #if defined(IEEE_802_15_4)
                                        rxMessage.flags.bits.altSrcAddr = MACRxPacket.altSourceAddress;
                                        rxMessage.SourceAddress = MACRxPacket.SourceAddress; 
                                    #else
                                        if( MACRxPacket.flags.bits.sourcePrsnt )
                                        {
                                            rxMessage.SourceAddress = MACRxPacket.SourceAddress; 
                                        }
                                        else
                                        {
                                            rxMessage.flags.bits.altSrcAddr = 1;
                                            rxMessage.SourceAddress = &(MACRxPacket.Payload[8]);
                                        }
                                    #endif  
                                }
                                else
                                {
                                    rxMessage.flags.bits.altSrcAddr = 1;
                                    rxMessage.SourceAddress = &(MACRxPacket.Payload[8]);
                                }
                                rxMessage.flags.bits.srcPrsnt = 1;

                                if( rxMessage.PayloadSize > 0 )
                                {
                                    MiWiPROStateMachine.bits.RxHasUserData = 1;
                                }
                                
                            }
                        }
                        else
                        {
                            //if this packet wasn't for me
                            #ifdef NWK_ROLE_COORDINATOR
                                //then if I am a coordinator pass it along to the
                                //next hop, decrementing the number of hops available
                                if( MACRxPacket.Payload[0] > 0 )
                                {
                                    MACRxPacket.Payload[0]--;      //decrement the hops counter
                                    MAC_FlushTx();
                                    for(i = 0; i < MACRxPacket.PayloadLen; i++)
                                    {
                                        MiApp_WriteData(MACRxPacket.Payload[i]);
                                    }
//                                    LED_1 ^= 1;
                                    if( (destShortAddress.v[1] == myShortAddress.v[1]) &&
                                        (TxBuffer[11] == MIWI_PRO_STACK_REPORT_TYPE) &&
                                        (TxBuffer[12] == ACK_REPORT_TYPE) )
                                    {
                                        MTP.flags.Val = 0;
                                        MTP.flags.bits.ackReq = 1;
                                            
                                        #if defined(IEEE_802_15_4)
                                            MTP.altDestAddr = TRUE;
                                            MTP.altSrcAddr = TRUE;
                                            MTP.DestAddress = destShortAddress.v;
                                            MTP.DestPANID.Val = destPANID.Val;
                                            MiMAC_SendPacket(MTP, TxBuffer, TxData);
                                        #else
                                            tempShortAddress.Val = destShortAddress.Val;
                                            if( (i = SearchForShortAddress()) != 0xFF )
                                            {
                                                MTP.DestAddress = ConnectionTable[i].Address;
                                                MiMAC_SendPacket(MTP, TxBuffer, TxData);
                                            }    
                                        #endif
                                    }
                                    else
                                    {
//                                        LED_2 ^= 1;
                                        RouteMessage(destPANID, destShortAddress, MACRxPacket.flags.bits.secEn);
                                    }   
                                }
                            #endif    
                        }
    
                    }
                    break;
    
                //if it is a beacon packet
                case PACKET_TYPE_BEACON:
                    {
                        BYTE rxIndex;
                        
                        #if defined(IEEE_802_15_4)
                            rxIndex = 0;
                        #else
                            rxIndex = 4;
                        #endif


                        if (MACRxPacket.PayloadLen < rxIndex + 6 + ADDITIONAL_NODE_ID_SIZE)
                            break;
#if defined(IEEE_802_15_4)
                        if (!MACRxPacket.flags.bits.sourcePrsnt || MACRxPacket.SourceAddress == NULL)
                            break;
#endif
                        if(MACRxPacket.Payload[rxIndex+4] != MIWI_PRO_PROTOCOL_ID)
                        {
                            #if defined(NWK_ROLE_END_DEVICE)
                                if(MACRxPacket.Payload[rxIndex+4] != MIWI_PROTOCOL_ID)
                            #endif
                            {
                                break;
                            }    
                        } 
                     
                        //if we are looking for a network
                        if(MiWiPROStateMachine.bits.searchingForNetwork)
                        {
                            #if defined(IEEE_802_15_4)
                                tempPANID.Val = MACRxPacket.SourcePANID.Val;
                                tempShortAddress.v[0] = MACRxPacket.SourceAddress[0];
                                tempShortAddress.v[1] = MACRxPacket.SourceAddress[1];
                            #else
                                tempPANID.v[0] = MACRxPacket.Payload[0];
                                tempPANID.v[1] = MACRxPacket.Payload[1];
                                tempShortAddress.v[0] = MACRxPacket.Payload[2];
                                tempShortAddress.v[1] = MACRxPacket.Payload[3]; 
                            #endif                   
                   
                            //ignore all beacon networks
                            if(MACRxPacket.Payload[rxIndex] == 0xFF)
                            {
                                MIWI_PRO_CAPACITY_INFO CapacityByte;
                                CapacityByte.Val = MACRxPacket.Payload[rxIndex+1];
#ifdef MIWI_PRO_ASYNC_TX
                                if (activeScan.status == MIWI_SCAN_BUSY)
                                {
                                    /* Keep closed networks and repeated beacons from
                                     * exhausting the bounded commissioning list. */
                                    if (
#if defined(NVM_ASYNC_ENABLED)
                                        (Recovering() && !RejoinCandidate(tempPANID.Val, tempShortAddress.v[1])) ||
#endif
                                        !MACRxPacket.altSourceAddress || CapacityByte.bits.ConnMode != ENABLE_ALL_CONN ||
                                        CapacityByte.bits.Security != MiWiPROCapacityInfo.bits.Security ||
                                        tempPANID.Val == 0xFFFF || tempShortAddress.v[0] ||
                                        tempShortAddress.v[1] >= NUM_COORDINATOR ||
                                        CapacityByte.bits.Role != (tempShortAddress.Val ? ROLE_COORDINATOR : ROLE_PAN_COORDINATOR))
                                        break;
                                    for (i = 0; i < ActiveScanResultIndex; ++i)
                                        if (ActiveScanResults[i].Channel == currentChannel &&
                                            ActiveScanResults[i].PANID.Val == tempPANID.Val &&
                                            ActiveScanResults[i].Address[1] == tempShortAddress.v[1])
                                            break;
                                    if (i < ActiveScanResultIndex) break;
                                }
#endif
                                if( (ActiveScanResultIndex < ACTIVE_SCAN_RESULT_SIZE) && (CapacityByte.bits.ConnMode <= ENABLE_PREV_CONN) )
                                {
                                    
                                    ActiveScanResults[ActiveScanResultIndex].Channel = currentChannel;
                                    ActiveScanResults[ActiveScanResultIndex].RSSIValue = rxMessage.PacketRSSI;
                                    ActiveScanResults[ActiveScanResultIndex].LQIValue = rxMessage.PacketLQI;
                                    ActiveScanResults[ActiveScanResultIndex].PANID.Val = tempPANID.Val;
                                    
                                    ActiveScanResults[ActiveScanResultIndex].Capability.Val = 0;
                                    ActiveScanResults[ActiveScanResultIndex].Capability.bits.Direct = 1;
                                    ActiveScanResults[ActiveScanResultIndex].Capability.bits.Role = CapacityByte.bits.Role;
                                    if( CapacityByte.bits.Security )
                                    {
                                        ActiveScanResults[ActiveScanResultIndex].Capability.bits.SecurityEn = 1;
                                    }
                                    if( CapacityByte.bits.ConnMode <= ENABLE_PREV_CONN )
                                    {
                                        ActiveScanResults[ActiveScanResultIndex].Capability.bits.AllowJoin = 1;
                                    }    

                                    #if defined(IEEE_802_15_4)
                                        ActiveScanResults[ActiveScanResultIndex].Capability.bits.altSrcAddr = 1;
                                        ActiveScanResults[ActiveScanResultIndex].Address[0] = rxMessage.SourceAddress[0];
                                        ActiveScanResults[ActiveScanResultIndex].Address[1] = rxMessage.SourceAddress[1];
                                    #else
                                        for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                        {
                                            ActiveScanResults[ActiveScanResultIndex].Address[i] = rxMessage.SourceAddress[i];
                                        }
                                    #endif
                                    #if ADDITIONAL_NODE_ID_SIZE > 0
                                        for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                                        {
                                            ActiveScanResults[ActiveScanResultIndex].PeerInfo[i] = MACRxPacket.Payload[rxIndex+6+i];
                                        }
                                    #endif
                                    ActiveScanResultIndex++;
                                }
                            }
                        }
                    }
                    break;
  
                
                //if it is a command packet
                case PACKET_TYPE_COMMAND:
#if defined(ENABLE_TIME_SYNC) && defined(ENABLE_SLEEP)
HANDLE_COMMAND_PACKET:
#endif
                    if (!MACRxPacket.PayloadLen) break;
                        //figure out which command packet it is
                    switch(MACRxPacket.Payload[0])
                    {
                        #ifdef NWK_ROLE_COORDINATOR
                        case MAC_COMMAND_ASSOCIATION_REQUEST:
                            {
                                BYTE handle;
                                BYTE associateStatus = ASSOCIATION_SUCCESSFUL;
                                BYTE entry;
                                
                                if( ConnMode > ENABLE_PREV_CONN )
                                {
                                    break;
                                }
                                
                                if( MiWiPROStateMachine.bits.memberOfNetwork == 0 )
                                {
                                    break;
                                }
                    
#if defined(MIWI_PRO_ASYNC_TX) && defined(NVM_ASYNC_ENABLED)
                                if (!MACRxPacket.flags.bits.sourcePrsnt || MACRxPacket.altSourceAddress ||
                                    !MACRxPacket.SourceAddress ||
                                    MACRxPacket.PayloadLen < 2 + ADDITIONAL_NODE_ID_SIZE) break;
                                if (MACRxPacket.PayloadLen == 4 + ADDITIONAL_NODE_ID_SIZE &&
                                    (MACRxPacket.Payload[1] & 0x40))
                                {
                                    RequestSubtree();
                                    break;
                                }
                                if (MACRxPacket.PayloadLen != 2 + ADDITIONAL_NODE_ID_SIZE) break;
#endif
                                //get the long address of the device
                                for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                {
                                    tempLongAddress[i] = MACRxPacket.SourceAddress[i];
                                }
    
                                handle = SearchForLongAddress();
                                if( handle != 0xFF && ConnectionTable[handle].status.bits.isFamily && handle != myParent && 
                                    ConnectionTable[handle].status.bits.shortAddressValid )
                                {
                                    tempShortAddress.Val = ConnectionTable[handle].AltAddress.Val;
                                    if( ConnMode > ENABLE_PREV_CONN )
                                    {
                                        break;
                                    } 
                                    #if ADDITIONAL_NODE_ID_SIZE > 0
                                        for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                                        {
                                            ConnectionTable[handle].PeerInfo[i] = MACRxPacket.Payload[2+i];
                                        }    
                                    #endif
                                    goto START_ASSOCIATION_RESPONSE;
                                }  
                                

                                if( ConnMode > ENABLE_ALL_CONN )
                                {
                                    break;
                                }
                                tempNodeStatus.Val = 0xA7;
                                tempPANID.Val = myPANID.Val;
                                
                                //add this node to the network table
                                handle = AddNodeToNetworkTable();
                                if( handle == 0xFF )
                                {
                                    associateStatus = ASSOCIATION_PAN_FULL;
                                    tempShortAddress.Val = 0xFFFE;
                                    goto START_ASSOCIATION_RESPONSE;
                                }    
                                
                                #if ADDITIONAL_NODE_ID_SIZE > 0
                                    for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                                    {
                                        ConnectionTable[handle].PeerInfo[i] = MACRxPacket.Payload[2+i];
                                    }    
                                #endif
                                
                                                  
                                //if entry was successful then assign the device a short address
                                if( MACRxPacket.Payload[1] & 0x40 )
                                {
                                    // if this device is a potential coordinator                                        
                                    if( role != ROLE_PAN_COORDINATOR )    //original 
//                                    if( role == ROLE_FFD_END_DEVICE )
                                    {
                                        MiApp_FlushTx();
                                        MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);    //Report Type
                                        MiApp_WriteData(COORDINATOR_REPORT);        //Report ID
                                        MiApp_WriteData(COORDINATOR_REPORT_STATUS_JOIN);
                                        for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                        {
                                            MiApp_WriteData(tempLongAddress[i]);        
                                        }    
                                        #if ADDITIONAL_NODE_ID_SIZE > 0
                                            for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                                            {
                                                MiApp_WriteData(AdditionalNodeID[i]);
                                            }
                                        #endif
                                        
                                        tempShortAddress.Val = 0;
                                        MiApp_UnicastAddress(tempShortAddress.v, FALSE, FALSE);
                                        break;
                                    } 
                                    else
                                    {
                                        BYTE j;
                                        tempShortAddress.v[0] = 0;
                                        
                                        //search to see if there is a coordinator address available
                                        for(j=1;j<NUM_COORDINATOR;j++)
                                        {
                                            tempShortAddress.v[1] = j;                                        
                                            entry = SearchForShortAddress();
                                            
                                            if(entry == 0xFF)
                                            {
                                                tempShortAddress.v[0] = 0x00;
                                                tempShortAddress.v[1] = j;
                                                FamilyTree[j] = 0;
                                                MiWiPROStatus.bits.COMM_FAMILY_TREE = FAMILY_TREE_BROADCAST;
                                                backgroundTaskTick = MiWi_TickGet();
                                                backgroundTaskTick.Val -= (ONE_SECOND/2);
                                                
                                                MiWiPRONVMStatus.bits.saveFamilyTree = 1;
                                                break;
                                            }
                                        }

                                        if(j==NUM_COORDINATOR)
                                        {
                                            // no more coordinator available
                                            tempShortAddress.v[1] = 0;
                                            for(i = 1; i < 128; i++)
                                            {
                                                tempShortAddress.v[0] = i;
                                                if( SearchForShortAddress() == 0xFF )
                                                {
                                                    tempShortAddress.v[0] = i + 0x80;
                                                    if( SearchForShortAddress() == 0xFF )
                                                    {
                                                        tempShortAddress.v[0] = i;
                                                        break;
                                                    }    
                                                }    
                                            }
                                            
                                            if( i > 127 )
                                            {
                                                associateStatus = ASSOCIATION_PAN_FULL;
                                                tempShortAddress.Val = 0xFFFE;
                                                goto START_ASSOCIATION_RESPONSE;
                                            }    
                                        }
                                    }       
                                    
                                } 
                                else
                                {
                                    tempShortAddress.v[1] = myShortAddress.v[1];
                                    
                                    for(i = 1; i < 128; i++)
                                    {
                                        tempShortAddress.v[0] = i;
                                        if( SearchForShortAddress() == 0xFF )
                                        {
                                            tempShortAddress.v[0] = i + 0x80;
                                            if( SearchForShortAddress() == 0xFF )
                                            {
                                                tempShortAddress.v[0] = i;  
                                                break;
                                            }    
                                        }       
                                    }
                                    
                                    if( i > 127 )
                                    {
                                        associateStatus = ASSOCIATION_PAN_FULL;
                                        tempShortAddress.Val = 0xFFFE;
                                        goto START_ASSOCIATION_RESPONSE;
                                    }    
                                }       

                                //create a new status entry for the device
                                tempNodeStatus.Val = 0xBF;
                                
                                //mark if the Rx is on when idle
                                if((MACRxPacket.Payload[1] & 0x01) == 0)
                                {
                                    tempNodeStatus.bits.RXOnWhenIdle = 0;
                                    tempShortAddress.v[0] |= 0x80;                                   
                                }

                                if( MiApp_CB_AllowConnection(handle) == FALSE )
                                {
                                    ConnectionTable[handle].status.Val = 0;
                                    associateStatus = ASSOCIATION_ACCESS_DENIED;
                                }     
                                
                                //update the information in the network table
                                if( associateStatus == ASSOCIATION_SUCCESSFUL )
                                {
                                    tempPANID.Val = myPANID.Val;
                                    handle = AddNodeToNetworkTable();
                                    
                                    if( handle < CONNECTION_SIZE )
                                    {
                                        ConnectionTable[handle].status.bits.FinishJoin = 1;    
        
                                        #if ADDITIONAL_NODE_ID_SIZE > 0
                                            for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                                            {
                                                ConnectionTable[handle].PeerInfo[i] = MACRxPacket.Payload[2+i];
                                            }
                                        #endif
                                        
                                        #if defined(ENABLE_NETWORK_FREEZER)
                                            nvmPutConnectionTableIndex(&(ConnectionTable[handle]), handle);  //device join the network
                                        #endif
                                    }     
                                }    
 
    
START_ASSOCIATION_RESPONSE:
                                if (handle >= CONNECTION_SIZE) break;
                                //send back the asociation response
                                TxBuffer[0] = MAC_COMMAND_ASSOCIATION_RESPONSE;
                                TxBuffer[1] = tempShortAddress.v[0];
                                TxBuffer[2] = tempShortAddress.v[1];
                                TxBuffer[3] = associateStatus;
                                #if ADDITIONAL_NODE_ID_SIZE > 0
                                    for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                                    {
                                        TxBuffer[4+i] = AdditionalNodeID[i];
                                    }
                                #endif
                                #if defined(IEEE_802_15_4)
                                    TxData = 4+ADDITIONAL_NODE_ID_SIZE;
                                #else
                                    TxBuffer[4+ADDITIONAL_NODE_ID_SIZE] = myShortAddress.v[1];
                                    TxData = 5 + ADDITIONAL_NODE_ID_SIZE;
                                #endif
                                
                                #if defined(ENABLE_SECURITY)
                                    IncomingFrameCounter[handle].Val = 0;
    					        #endif
                                
                                #if defined(IEEE_802_15_4)
                                    SendMACPacket(myPANID.v, ConnectionTable[handle].Address, PACKET_TYPE_COMMAND, 0);
                                #else
                                    SendMACPacket(ConnectionTable[handle].Address, PACKET_TYPE_COMMAND);
                                #endif
                            }
                            break;
                        #endif
                        
                        case MAC_COMMAND_ASSOCIATION_RESPONSE:
#ifdef MIWI_PRO_ASYNC_TX
                            if (!legacyJoining) break;
                            if (MACRxPacket.PayloadLen < 4 + ADDITIONAL_NODE_ID_SIZE ||
                                !MACRxPacket.flags.bits.sourcePrsnt || MACRxPacket.altSourceAddress ||
                                !MACRxPacket.SourceAddress || MACRxPacket.SourcePANID.Val != myPANID.Val ||
                                myParent >= CONNECTION_SIZE) break;
#endif
                            {
                                if(MACRxPacket.Payload[3] == ASSOCIATION_SUCCESSFUL)
                                {
                                    //The join was successful
                                    //assign myself the correct short address
                                    myShortAddress.v[0] = MACRxPacket.Payload[1];
                                    myShortAddress.v[1] = MACRxPacket.Payload[2];
                                                                
                                    #ifdef NWK_ROLE_COORDINATOR
                                        if(myShortAddress.v[0] == 0x00)
                                        {
                                            ConsolePutROMString((ROM char*)"\r\nI am a coordinator\r\n");
                                            role = ROLE_COORDINATOR;
                                            MiWiPROCapacityInfo.bits.Role = role;
                                        }
                                        else
                                        {
                                            ConsolePutROMString((ROM char*)"\r\nI am an end device\r\n");
                                            role = ROLE_FFD_END_DEVICE;
                                            MiWiPROCapacityInfo.bits.Role = role;
                                        }
                                        nvmPutRole(&role);
                                    #endif
                                    
                                    //set the short address of the device
                                    MiMAC_SetAltAddress(myShortAddress.v, myPANID.v);
        
                                    //mark as having joined a network
                                    MiWiPROStateMachine.bits.memberOfNetwork = 1;
                                    
                                    //record the parents information
                                    tempNodeStatus.Val = 0xBF;
                                    for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                    {
                                        tempLongAddress[i] = MACRxPacket.SourceAddress[i];
                                    }
                                    
                                    
                                    #if defined(IEEE_802_15_4)
                                        tempShortAddress.Val = ConnectionTable[myParent].AltAddress.Val;
                                    #else
                                        tempShortAddress.v[0] = 0;
                                        tempShortAddress.v[1] = MACRxPacket.Payload[4+ADDITIONAL_NODE_ID_SIZE];
                                    #endif
                                    tempPANID.Val = myPANID.Val;
                                    
                                    //and add the parents information to the network table
                                    myParent = AddNodeToNetworkTable();
                                    #if defined(ENABLE_SECURITY)
        						        IncomingFrameCounter[myParent].Val = 0;
        					        #endif                            
        					        
        					        #if ADDITIONAL_NODE_ID_SIZE > 0
        					            for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
        					            {
            					            ConnectionTable[myParent].PeerInfo[i] = MACRxPacket.Payload[4+i];
            					        }
        					        #endif
        					        
        					        #if defined(NWK_ROLE_COORDINATOR)
                                        MiWiPROStatus.bits.COMM_ROUTING_TABLE = ROUTING_TABLE_BROADCAST;
                                        backgroundTaskTick = MiWi_TickGet();
                                    #endif
        					        
        					        #if defined(ENABLE_NETWORK_FREEZER)
        					            nvmPutMyPANID(myPANID.v);
        					            nvmPutMyShortAddress(myShortAddress.v);
        					            nvmPutMyParent(&myParent);
                                        nvmPutConnectionTableIndex(&(ConnectionTable[myParent]), myParent);
                                    #endif    					        
    
                                    ConsolePutROMString((ROM char *)"\r\nJoin the network successfully\r\n");                            
                                }
                                else
                                {
                                    //Access denied, remove this as my parent
                                    myParent = 0xFF;
                                    myPANID.Val = 0xFFFF;
                                    tempShortAddress.Val = 0xFFFF;
                                    MiMAC_SetAltAddress(tempShortAddress.v, myPANID.v);
                                    #if defined(ENABLE_NETWORK_FREEZER)
                                        nvmPutMyParent(&myParent);
                                        nvmPutMyPANID(myPANID.v);
                                    #endif
                                }
                            }    
                            break;
                            
                        #if !defined(TARGET_SMALL)
                            case MAC_COMMAND_DISASSOCIATION_NOTIFICATION:
                                {
                                    BYTE cIndex;
                                    
                                    if( MiWiPROStateMachine.bits.memberOfNetwork == 0 )
                                    {
                                        break;
                                    }
                                    
                                    #if defined(IEEE_802_15_4)
                                        if( MACRxPacket.altSourceAddress )
                                        {
                                            tempShortAddress.v[0] = MACRxPacket.SourceAddress[0];
                                            tempShortAddress.v[1] = MACRxPacket.SourceAddress[1];
                                            
                                            if( (cIndex = SearchForShortAddress()) == 0xFF )
                                            {
                                                break;
                                            }
                                        }
                                        else
                                    #endif
                                    {
                                        for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                        {
                                            tempLongAddress[i] = MACRxPacket.SourceAddress[i];
                                        }
                                        if( (cIndex = SearchForLongAddress()) == 0xFF )
                                        {
                                            break;
                                        }
                                    }
                                    
                                    #if defined(NWK_ROLE_COORDINATOR)
                                        if( ConnectionTable[cIndex].status.bits.isFamily )
                                        {
                                            if( cIndex != myParent ) // it is from my child
                                            {
                                                if( ConnectionTable[cIndex].AltAddress.v[0] == 0 )
                                                {
                                                    if( role == ROLE_PAN_COORDINATOR )
                                                    {
                                                        // remove all its children coordinators
                                                        for(i = (NUM_COORDINATOR-1); i > 0; i--)
                                                        {
                                                            BYTE index;
                                                            BYTE loopCheck;
                                                            
                                                            index = i;
                                                            loopCheck = 0;
                                                            while(index > 0)
                                                            {
                                                                if( FamilyTree[index] == 0xFF )
                                                                {
                                                                    break;
                                                                }
                                                                
                                                                if( FamilyTree[index] == ConnectionTable[cIndex].AltAddress.v[1] )
                                                                {
                                                                    BYTE entry2;
                                                                    
                                                                    FamilyTree[i] = 0xFF;
                                                                    tempShortAddress.v[0] = 0;
                                                                    tempShortAddress.v[1] = i;
                                                                    if( (entry2 = SearchForShortAddress()) != 0xFF )
                                                                    {
                                                                        ConnectionTable[entry2].status.Val = 0;
                                                                    }
                                                                    break;
                                                                }
                                                                
                                                                index = FamilyTree[index];
                                                                if( loopCheck++ > NUM_COORDINATOR )
                                                                {
                                                                    break;
                                                                }
                                                            }
                                                        }
                                                        FamilyTree[ConnectionTable[cIndex].AltAddress.v[1]] = 0xFF;
                                                        ConnectionTable[cIndex].status.Val = 0;
                                                        #if defined(ENABLE_NETWORK_FREEZER)
                                                            nvmPutConnectionTableIndex(&(ConnectionTable[cIndex]), cIndex);  
                                                        #endif
                                                        
                                                        MiWiPROStatus.bits.COMM_FAMILY_TREE = FAMILY_TREE_BROADCAST;
                                                        backgroundTaskTick = MiWi_TickGet();
                                                        backgroundTaskTick.Val -= (ONE_SECOND/2);                                                        
                                                    }
                                                    else
                                                    {
                                                        MiApp_FlushTx();
                                                        MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);    //Report Type
                                                        MiApp_WriteData(COORDINATOR_REPORT);        //Report ID
                                                        MiApp_WriteData(COORDINATOR_REPORT_STATUS_LEAVE);
                                                        for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                                        {
                                                            MiApp_WriteData(ConnectionTable[cIndex].Address[i]);
                                                        }
                                                        
                                                        tempShortAddress.Val = 0;
                                                        MiApp_UnicastAddress(tempShortAddress.v, FALSE, FALSE);
                                                    }
                                                }    
                                                ConnectionTable[cIndex].status.Val = 0;
                                                #if defined(ENABLE_NETWORK_FREEZER)
                                                    nvmPutConnectionTableIndex(&(ConnectionTable[cIndex]), cIndex);
                                                #endif
                                            }
                                            else // it is from my parent
                                            {
                                                // notify my children
                                                for(i = 0; i < CONNECTION_SIZE; i++)
                                                {
                                                    if( ConnectionTable[i].status.bits.isValid &&
                                                        ConnectionTable[i].status.bits.isFamily && (i != myParent ))
                                                    {
                                                        MAC_FlushTx();
                                                        MiApp_WriteData(MAC_COMMAND_DISASSOCIATION_NOTIFICATION);
                                                        MTP.flags.Val = 0;
                                                        MTP.flags.bits.ackReq = 1;
                                                        MTP.flags.bits.packetType = PACKET_TYPE_COMMAND;                                                
                                                        #if defined(IEEE_802_15_4)
                                                            MTP.altDestAddr = TRUE;
                                                            MTP.altSrcAddr = TRUE;
                                                            MTP.DestPANID.Val = myPANID.Val;
                                                            MTP.DestAddress = ConnectionTable[i].AltAddress.v;
                                                        #else
                                                            MTP.flags.bits.sourcePrsnt = 1;
                                                            MTP.DestAddress = ConnectionTable[i].Address;
                                                        #endif
                                                        MiMAC_SendPacket(MTP, TxBuffer, TxData);
                                                        DelayMs(100);
                                                    }
                                                    ConnectionTable[i].status.Val = 0;
                                                }
                                                MiApp_FlushTx();
                                                MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);    //Report Type
                                                MiApp_WriteData(COORDINATOR_REPORT);        //Report ID
                                                MiApp_WriteData(COORDINATOR_REPORT_STATUS_LEAVE);
                                                for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                                                {
                                                    MiApp_WriteData(ConnectionTable[cIndex].Address[i]);
                                                }
                                                
                                                tempShortAddress.Val = 0;
                                                MiApp_UnicastAddress(tempShortAddress.v, FALSE, FALSE);
                                                
                                                myParent = 0xFF;
                                                myShortAddress.Val = 0xFFFF;
                                                myPANID.Val = 0xFFFF;
                                                MiMAC_SetAltAddress(myShortAddress.v, myPANID.v);
                                                MiWiPROStateMachine.bits.memberOfNetwork = 0;
                                                for(i = 0; i < NUM_COORDINATOR; i++)
                                                {
                                                    FamilyTree[i] = 0xFF;
                                                    for(cIndex = 0; cIndex < NUM_COORDINATOR/8; cIndex++)
                                                    {
                                                        NeighborRoutingTable[i][cIndex] = 0;
                                                    }    
                                                }
                                                for(i = 0; i < NUM_COORDINATOR/8; i++)
                                                {
                                                    RoutingTable[i] = 0;
                                                }    
                                                #if defined(ENABLE_NETWORK_FREEZER)
                                                    nvmPutMyParent(&myParent);
                                                    nvmPutMyShortAddress(myShortAddress.v);
                                                    nvmPutMyPANID(myPANID.v);
                                                    nvmPutFamilyTree(FamilyTree);
                                                    nvmPutRoutingTable(RoutingTable);
                                                    nvmPutNeighborRoutingTable(NeighborRoutingTable);
                                                    nvmPutConnectionTable(ConnectionTable);
                                                #endif
                                            }
                                        }
                                    #else
                                        if( ConnectionTable[cIndex].status.bits.isFamily ) // it is from my parent
                                        {
                                            for(i = 0; i < CONNECTION_SIZE; i++)
                                            {
                                                ConnectionTable[i].status.Val = 0;
                                            }
                                            myParent = 0xFF;
                                            myShortAddress.Val = 0xFFFF;
                                            myPANID.Val = 0xFFFF;
                                            MiMAC_SetAltAddress(myShortAddress.v, myPANID.v);
                                            MiWiPROStateMachine.bits.memberOfNetwork = 0;
                                            #if defined(ENABLE_NETWORK_FREEZER)
                                                nvmPutMyParent(&myParent);
                                                nvmPutMyShortAddress(myShortAddress.v);
                                                nvmPutMyPANID(myPANID.v);
                                                nvmPutConnectionTable(ConnectionTable);
                                            #endif
                                        }
                                    #endif
    
                                }
                                break;
                        #endif

                        
                        
                        #if defined(NWK_ROLE_COORDINATOR) && defined(ENABLE_INDIRECT_MESSAGE)
                        case MAC_COMMAND_DATA_REQUEST:
                        {
//                            BYTE handle;
                            
                            #if defined(IEEE_802_15_4)                              
                                
                                if( MACRxPacket.altSourceAddress )
                                {
                                    SendIndirectPacket(NULL, MACRxPacket.SourceAddress, TRUE);
                                }
                                else
                                {
                                    SendIndirectPacket(MACRxPacket.SourceAddress, NULL, FALSE);
                                }         
                             
                            #else

                                SendIndirectPacket(MACRxPacket.SourceAddress, &(MACRxPacket.Payload[1]), TRUE);

                            #endif

                            #if defined(ENABLE_ENHANCED_DATA_REQUEST)
                                #if defined(IEEE_802_15_4)
                                    if( MACRxPacket.PayloadLen > 1 )
                                    {
                                        goto HANDLE_DATA_PACKET;
                                    }    
                                #else

                                    if( MACRxPacket.PayloadLen > 3 )
                                    {
                                        for(i = 1; i < MACRxPacket.PayloadLen-2; i++)
                                        {
                                            MACRxPacket.Payload[i] = MACRxPacket.Payload[i+2];
                                        }   
                                        MACRxPacket.PayloadLen -= 2;
                                        goto HANDLE_DATA_PACKET; 
                                    }    
                                #endif
                            #endif

                            
                            break;
                        }
                        #endif
                        
                        #ifdef NWK_ROLE_COORDINATOR
                            case MAC_COMMAND_BEACON_REQUEST:
                                {
                                    if( ConnMode > ENABLE_ACTIVE_SCAN_RSP )
                                    {
                                        break;
                                    }
                                                    
                                    //if we are a member of a network
                                    if(MiWiPROStateMachine.bits.memberOfNetwork)
                                    {
                                        if( MACRxPacket.Payload[1] != currentChannel )
                                        {
                                            break;
                                        }
                                        
                                        //send out a beacon as long as we are not
                                        //currently acting as an FFD end device
                                        if(role != ROLE_FFD_END_DEVICE)
                                        {
                                            #if !defined(TARGET_SMALL)
                                                BroadcastJitter(RANDOM_DELAY_RANGE);
                                            #endif
                                            SendBeacon();
                                        }
                                    }
                                }    
                                break;
                        #endif
                        
                        
                        #if defined(ENABLE_TIME_SYNC) && defined(ENABLE_SLEEP)
                            case MAC_COMMAND_TIME_SYNC_DATA_PACKET:
                            case MAC_COMMAND_TIME_SYNC_COMMAND_PACKET:
                                {                    
                                    WakeupTimes.v[0] = MACRxPacket.Payload[1];
                                    WakeupTimes.v[1] = MACRxPacket.Payload[2];
                                    CounterValue.v[0] = MACRxPacket.Payload[3];
                                    CounterValue.v[1] = MACRxPacket.Payload[4];

                                    if( MACRxPacket.PayloadLen > 5 )
                                    {
                                        if( MACRxPacket.Payload[0] == MAC_COMMAND_TIME_SYNC_DATA_PACKET )
                                        {
                                            for(i = 0; i < MACRxPacket.PayloadLen-5; i++)
                                            {
                                                MACRxPacket.Payload[i] = MACRxPacket.Payload[5+i];
                                            }  
                                            MACRxPacket.PayloadLen -= 5;
                                           
                                            goto HANDLE_DATA_PACKET;
                                        }
                                        else
                                        {
                                            for(i = 0; i < MACRxPacket.PayloadLen-5; i++)
                                            {
                                                MACRxPacket.Payload[i] = MACRxPacket.Payload[5+i];
                                            }  
                                            MACRxPacket.PayloadLen -= 5;
                                           
                                            goto HANDLE_COMMAND_PACKET;
                                        }    
                                    }    
                                    else
                                    {
                                        MiWiPROStateMachine.bits.DataRequesting = 0;
                                    }    
                                }
                                break;
                        #endif    
                        
                        default:
                            break;
                      }
                    break;
                    
                default:
                    break;

            }
            
            if ( MiWiPROStateMachine.bits.RxHasUserData == 0 )
            {
                MiMAC_DiscardPacket();
            }   
        }   

#if defined(NVM_ASYNC_ENABLED) && defined(MIWI_PRO_ASYNC_TX)
        /* Do not transmit stale routes or persist the old tree while the
         * foreground association owns the MAC and the EEPROM snapshot. */
        if (Recovering() || activeScan.associating) return;
#endif
        t1 = MiWi_TickGet();

        //if there really isn't anything going on 
        #if defined(NWK_ROLE_COORDINATOR) && defined(ENABLE_INDIRECT_MESSAGE)
            // check indirect message periodically. If an indirect message is not acquired within
            // time of INDIRECT_MESSAGE_TIMEOUT
            for(i = 0; i < INDIRECT_MESSAGE_SIZE; i++)
            {
                if( indirectMessages[i].flags.bits.isValid )
                {
                    if( MiWi_TickGetDiff(t1, indirectMessages[i].TickStart) > INDIRECT_MESSAGE_TIMEOUT )
                    {
#ifdef MIWI_PRO_ASYNC_TX
                        if (asyncIndirectOwned[i])
                        {
                            if (asyncIndirectActive == i)
                                continue;
                            if (asyncIndirectPending == i)
                                asyncIndirectPending = 0xFF;
                            asyncIndirectOwned[i] = FALSE;
                            ++directStats.indirectExpired;
                        }
#endif
                        indirectMessages[i].flags.Val = 0x00;   
                    }    
                }    
            }
        #endif //COORDINATOR_CAPABLE

        #if !defined(ENABLE_SLEEP)
            for(i = 0; i < PACKET_RECORD_SIZE; i++)
            {
                if( PacketRecords[i].RxCounter > 0 )
                {
                    if( MiWi_TickGetDiff(t1, PacketRecords[i].StartTick) > PACKET_RECORD_TIMEOUT )
                    {
                        PacketRecords[i].RxCounter = 0;
                    }    
                }
            }
            
        #else
        
            //if we are an RFD and a member of the network
            if(MiWiPROStateMachine.bits.memberOfNetwork)
            {
                if(MiWiPROStateMachine.bits.DataRequesting)
                {
                    t2.Val = MiWi_TickGetDiff(t1, DataRequestTimer);
                    if(t2.Val > RFD_DATA_WAIT)
                    {
                        MiWiPROStateMachine.bits.DataRequesting = 0;
                        #if defined(ENABLE_TIME_SYNC)
                            WakeupTimes.Val = RFD_WAKEUP_INTERVAL / 16;
                            CounterValue.Val = 0xFFFF - ((WORD)4000*(RFD_WAKEUP_INTERVAL % 16));
                        #endif
                    }
                }
            }
        #endif
        
        #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP) && defined(ENABLE_INDIRECT_MESSAGE)
            if( MiWi_TickGetDiff(t1, TimeSyncTick) > ((ONE_SECOND) * RFD_WAKEUP_INTERVAL) )
            {
                TimeSyncTick.Val += ((DWORD)(ONE_SECOND) * RFD_WAKEUP_INTERVAL);
                if( TimeSyncTick.Val > t1.Val )
                {
                    //Printf("   avoid waterfall");
                    TimeSyncTick.Val = t1.Val;
                }    
                TimeSyncSlot = 0;
            }    
        #endif
        
        
        #if defined(NWK_ROLE_COORDINATOR)
            t2.Val = t1.Val - backgroundTaskTick.Val;
 
            if( MiWiPROStatus.bits.COMM_FAMILY_TREE > 0 )
            {

                if( t2.Val > COMM_INTERVAL )
                {
                    MiWiPROStatus.bits.COMM_FAMILY_TREE--;
                    MiApp_FlushTx();
                    MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);
                    MiApp_WriteData(FAMILY_TREE_REPORT);
                    for(i = 0; i < NUM_COORDINATOR; i++)
                    {
                        MiApp_WriteData(FamilyTree[i]);
                    }
                    MultiCast(MULTICAST_TO_COORDINATORS, FALSE);
                    backgroundTaskTick.Val = t1.Val;
                }  
            }       
            else if( MiWiPROStatus.bits.COMM_ROUTING_TABLE > 0 )
            {
                if( t2.Val > COMM_INTERVAL )
                {
                    MiWiPROStatus.bits.COMM_ROUTING_TABLE--;
                    
                    MiApp_FlushTx();
                    MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);
                    MiApp_WriteData(ROUTING_TABLE_REPORT);
                    #if !defined(IEEE_802_15_4)
                        MiApp_WriteData(myShortAddress.v[1]);
                    #endif
                    MiApp_WriteData(myShortAddress.v[1]);
                    for(i = 0; i < NUM_COORDINATOR/8; i++)
                    {
                        MiApp_WriteData(RoutingTable[i]);
                    }
                    defaultHops = 1;
                    MultiCast(MULTICAST_TO_COORDINATORS, FALSE);
                    defaultHops = MAX_HOPS;
                    backgroundTaskTick.Val = t1.Val;
                }      
            }
            else if( (FamilyTree[0] == 0xFF) && (role == ROLE_COORDINATOR) && 
                    MiWiPROStateMachine.bits.memberOfNetwork )
            {
                if( t2.Val > COMM_INTERVAL )
                {
                    MiApp_FlushTx();
                    MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);
                    MiApp_WriteData(FAMILY_TREE_REQUEST);
                    MiApp_UnicastConnection(myParent, FALSE);
                    backgroundTaskTick.Val = t1.Val;
                }    
            }      
   
             
            #if defined(ENABLE_NETWORK_FREEZER)

                else if( MiWiPRONVMStatus.bits.saveFamilyTree )
                {
                    if( t2.Val > COMM_INTERVAL * (FAMILY_TREE_BROADCAST+1))
                    {
                        #if defined(NVM_ASYNC_ENABLED)
                        if (role == ROLE_PAN_COORDINATOR)
                        {
                            /* Keep the dirty bit set until a snapshot is accepted. */
                            if (!NVMAsyncBusy() &&
                                NVMAsyncSchedule((const BYTE *)FamilyTree, nvmFamilyTree, NUM_COORDINATOR))
                                MiWiPRONVMStatus.bits.saveFamilyTree = 0;
                        }
                        else
                        #endif
                        {
                            MiWiPRONVMStatus.bits.saveFamilyTree = 0;

                            // verify the family relationship
                            if( role == ROLE_COORDINATOR && myShortAddress.v[1] < NUM_COORDINATOR &&
                                FamilyTree[myShortAddress.v[1]] < NUM_COORDINATOR &&
                                (myParent >= CONNECTION_SIZE || !ConnectionTable[myParent].status.bits.isValid ||
                                 FamilyTree[myShortAddress.v[1]] != ConnectionTable[myParent].AltAddress.v[1]) )
                            {
                                tempShortAddress.v[0] = 0;
                                tempShortAddress.v[1] = FamilyTree[ myShortAddress.v[1] ];
                                if( (i = SearchForShortAddress()) < CONNECTION_SIZE )
                                {
                                    myParent = i;
                                }
                                else
                                {
                                    tempNodeStatus.Val = 0xBB;
                                    tempPANID.Val = myPANID.Val;
                                    myParent = AddNodeToNetworkTable();
                                }   
                        }
                        
                        nvmPutFamilyTree(FamilyTree);
                        } 
                    }    
                }
                else if( MiWiPRONVMStatus.bits.saveRoutingTable )
                {
                    if( t2.Val > COMM_INTERVAL * (FAMILY_TREE_BROADCAST+1))
                    {
                        #if defined(NVM_ASYNC_ENABLED)
                        if (role == ROLE_PAN_COORDINATOR)
                        {
                            /* Keep the dirty bit set until a snapshot is accepted. */
                            if (!NVMAsyncBusy() &&
                                NVMAsyncSchedule((const BYTE *)RoutingTable, nvmRoutingTable, NUM_COORDINATOR/8))
                                MiWiPRONVMStatus.bits.saveRoutingTable = 0;
                        }
                        else
                        #endif
                        {
                            MiWiPRONVMStatus.bits.saveRoutingTable = 0;
                            nvmPutRoutingTable(RoutingTable);
                        }
                    }    
                }
                else if( MiWiPRONVMStatus.bits.saveNeighborTable )
                {
                    if( t2.Val > COMM_INTERVAL * (FAMILY_TREE_BROADCAST+1))
                    {
                        #if defined(NVM_ASYNC_ENABLED)
                        if (role == ROLE_PAN_COORDINATOR)
                        {
                            /* Keep the dirty bit set until a snapshot is accepted. */
                            if (!NVMAsyncBusy() &&
                                NVMAsyncSchedule((const BYTE *)NeighborRoutingTable, nvmNeighborRoutingTable, ((WORD)NUM_COORDINATOR/8)*(WORD)NUM_COORDINATOR))
                                MiWiPRONVMStatus.bits.saveNeighborTable = 0;
                        }
                        else
                        #endif
                        {
                            MiWiPRONVMStatus.bits.saveNeighborTable = 0;
                            nvmPutNeighborRoutingTable(NeighborRoutingTable);
                        }
                    }    
                } 
                else if( MiWiPRONVMStatus.bits.saveConnectionTable )
                {
                    if( t2.Val > COMM_INTERVAL * (FAMILY_TREE_BROADCAST+1))
                    {
                        #if defined(NVM_ASYNC_ENABLED)
                        if (role == ROLE_PAN_COORDINATOR)
                        {
                            /* Keep the dirty bit set until a snapshot is accepted. */
                            if (!NVMAsyncBusy() &&
                                NVMAsyncSchedule((const BYTE *)ConnectionTable, nvmConnectionTable, (WORD)CONNECTION_SIZE*sizeof(CONNECTION_ENTRY)))
                                MiWiPRONVMStatus.bits.saveConnectionTable = 0;
                        }
                        else
                        #endif
                        {
                            MiWiPRONVMStatus.bits.saveConnectionTable = 0;
                            nvmPutConnectionTable(ConnectionTable);
                        }
                    }    
                }           
            #endif
            
            
            if( MiWiPROStatus.bits.COMM_RANDOM_SEND )
            {
                if( MiWi_TickGetDiff(t1, RandomSendInfo.StartTick) > ((ONE_MILI_SECOND) * RandomSendInfo.RandomDelayInMilliSecond) )
                {
                    MiWiPROStatus.bits.COMM_RANDOM_SEND = 0;
                    MiMAC_SendPacket(RandomSendInfo.MTP, RandomSendInfo.RandomSendTxBuffer, RandomSendInfo.RandomSendTxData);
                }    
            }    
            

            #if defined(ENABLE_ROUTING_UPDATE)

                if( role != ROLE_FFD_END_DEVICE )
                {
                    if( MiWi_TickGetDiff(t1, RoutingUpdateTick) > ROUTING_UPDATE_INTERVAL )
                    {
                        MiWiPROStatus.bits.COMM_ROUTING_TABLE = 1;
                        backgroundTaskTick = MiWi_TickGet();
                        RoutingUpdateTick.Val = backgroundTaskTick.Val;
                        for(i = 0; i < NUM_COORDINATOR; i++)
                        {
                            if( RoutingUpdateCounter[i] > 0 )
                            {
                                RoutingUpdateCounter[i]--;
                                if( RoutingUpdateCounter[i] == 0 )
                                {
                                    BYTE j;
                                    RoutingTable[i/8] = RoutingTable[i/8] & ((0x01 << (i%8))^0xFF);
                                    for(j = 0; j < NUM_COORDINATOR/8; j++)
                                    {
                                        NeighborRoutingTable[i][j] = 0;
                                    } 
                                    MiWiPRONVMStatus.bits.saveRoutingTable = 1;
                                    MiWiPRONVMStatus.bits.saveNeighborTable = 1;   
                                }
                            }
                        }
                    }
                }
                
            #endif
            
        #endif
        
 
        
        #if defined(ENABLE_FREQUENCY_AGILITY)      
            if( FrequencyAgilityInfo.status.bits.ChangeChannel )
            {
                if( MiWi_TickGetDiff(t1, FrequencyAgilityInfo.FA_StatTick) > FA_WAIT_TIMEOUT )
                {
                    MiApp_SetChannel( FrequencyAgilityInfo.status.bits.SuggestChannel );
                    FrequencyAgilityInfo.status.Val = 0;
                }    
            }
            #if defined(ENABLE_ED_SCAN) && defined(NWK_ROLE_COORDINATOR)   
                else if( FrequencyAgilityInfo.status.bits.EnergyScan )
                {
                    if( MiWi_TickGetDiff(t1, FrequencyAgilityInfo.FA_StatTick) > FA_WAIT_TIMEOUT )
                    {
                        BYTE backupChannel = currentChannel;
                        MiApp_NoiseDetection(FrequencyAgilityInfo.ChannelMap.Val, 10, NOISE_DETECT_ENERGY, &i);
                        MiApp_SetChannel(backupChannel);
                        FrequencyAgilityInfo.status.bits.EnergyScan = 0;
                    }    
                } 
            #endif 
        #endif
        
        //clean up an old socket if one still exists
        if(openSocketInfo.status.bits.requestIsOpen)
        {
            if(openSocketInfo.status.bits.matchFound)
            {  
                #ifdef NWK_ROLE_COORDINATOR
                    BYTE j;
        
                    ConsolePutROMString((ROM char*)"sending out second response\r\n");

                    MiApp_FlushTx();
                    TxBuffer[TxData++] = MIWI_PRO_STACK_REPORT_TYPE;      //Report Type
                    TxBuffer[TxData++] = OPEN_SOCKET_RESPONSE;      //Report ID

                
                    //copy the long and short address from the Rx Buffer
                    for(j=0;j<MY_ADDRESS_LENGTH;j++)
                    {
                        TxBuffer[TxData++] = openSocketInfo.LongAddress1[j]; 
                    }
                
                    TxBuffer[TxData++] = openSocketInfo.ShortAddress1.v[0];
                    TxBuffer[TxData++] = openSocketInfo.ShortAddress1.v[1];
                    
                    #if ADDITIONAL_NODE_ID_SIZE > 0
                        for(j = 0; j < ADDITIONAL_NODE_ID_SIZE; j++)
                        {
                            TxBuffer[TxData++] = openSocketInfo.AdditionalNodeID1[j];    
                        }
                    #endif
                    
                    MiApp_UnicastAddress(openSocketInfo.ShortAddress2.v, FALSE, FALSE);
                    openSocketInfo.status.bits.requestIsOpen = 0;
                #endif

                //openSocketInfo.status.bits.requestIsOpen = 0;
            }
            else
            {
                t2.Val = MiWi_TickGetDiff(t1, openSocketInfo.socketStart);
                
                if(t2.Val > OPEN_SOCKET_TIMEOUT)
                {
                    //invalidate the expired socket request
                    openSocketInfo.status.bits.requestIsOpen = 0;
                }
            }
        }
    }


    #ifdef NWK_ROLE_COORDINATOR
        BYTE FindDepth(BYTE nodeMSB)
        {
            BYTE depth;
            BYTE target;
            BYTE loopCheck;
            
            if( nodeMSB == 0 || nodeMSB >= NUM_COORDINATOR )
            {
                return 0;
            }
            if( FamilyTree[nodeMSB] >= NUM_COORDINATOR )
            {
                return 0;
            }

            depth = 1;
            target = nodeMSB;
            loopCheck = 0;
            while( FamilyTree[target] )
            {
                target = FamilyTree[target];
                if (target >= NUM_COORDINATOR) return 0;
                depth++;
                if( loopCheck++ > NUM_COORDINATOR )
                {
                    break;
                }
            }
            return depth;   
        }
    
        #define DEST_NULL   0        
        #define DEST_PARENT 1
        #define DEST_CHILD  2
        #define DEST_PEER   3
        
        BYTE FindRoutingPath(BYTE destMSB)
        {
            BYTE i;
            BYTE j;
            BYTE target;
            BYTE treeSteps;
            BYTE loopCheck;
            BYTE destRole = DEST_NULL;
            
            // house keeping check
            if( myShortAddress.v[1] >= NUM_COORDINATOR || (destMSB >= NUM_COORDINATOR) || (FamilyTree[0] == 0 && FamilyTree[destMSB] >= NUM_COORDINATOR) )
            {
                return 0xFF;
            }
            
            // first check if I know this guy directly
            if( RoutingTable[destMSB/8] & (0x01 << (destMSB % 8)) )
            {
                // yes, I know this guy directly
                return destMSB;
            }  
            
            // second, check if my neighbor know this guy
            for(i = 0; i < NUM_COORDINATOR; i++)
            {
                if( i != myShortAddress.v[1] && (RoutingTable[i/8] & (1u << (i%8))) &&
                    (NeighborRoutingTable[i][destMSB/8] & (0x01 << (destMSB % 8))) )
                {
                    return i;
                }    
            }

            // check the maximum steps I need to rout insted of tree routing
            target = destMSB;
            loopCheck = 0;
            while(target)
            {
                if( FamilyTree[target] == myShortAddress.v[1] )
                {
                    destRole = DEST_CHILD;
                    treeSteps = FindDepth(destMSB) - FindDepth(myShortAddress.v[1]);
                    break;
                }
                target = FamilyTree[target];
                    if (target >= NUM_COORDINATOR) return 0xFF;   
                if( loopCheck++ > NUM_COORDINATOR )
                {
                    break;
                } 
            }
                      
            if ( destRole == DEST_NULL )
            {
                target = myShortAddress.v[1];
                loopCheck = 0;
                while(target)
                {
                    if( FamilyTree[target] == destMSB )
                    {
                        destRole = DEST_PARENT;
                        treeSteps = FindDepth(myShortAddress.v[1]) - FindDepth(destMSB);
                        break;
                    }  
                    target = FamilyTree[target];
                    if (target >= NUM_COORDINATOR) return 0xFF;  
                    if( loopCheck++ > NUM_COORDINATOR )
                    {
                        break;
                    }  
                } 
            } 
                
            if( destRole == DEST_NULL )
            {
                destRole = DEST_PEER;
                treeSteps = FindDepth(destMSB);
            }
                      
            for(i = 1; i < treeSteps; i++)
            {
                BYTE k;
                
                // check if I know this guy along with the parent path
                target = destMSB;
                for(j = 0; j < i; j++)
                {
                    target = FamilyTree[target];
                    if (target >= NUM_COORDINATOR) return 0xFF;
                }    
                if( RoutingTable[target/8] & (0x01 << (target % 8)) )
                {
                    /* A newly joined coordinator may know its parent before
                 * receiving the first routing advertisement. */
                if (target == myShortAddress.v[1])
                    return 0xFF;
                return target;
                }    
                
                // check if I know this guy along with the child path
                for(k = 0; k < NUM_COORDINATOR; k++)
                {
                    if( FamilyTree[k] < NUM_COORDINATOR )
                    {
                        target = k;
                        for(j = 0; j < i; j++)
                        {
                            target = FamilyTree[target];
                            if (target >= NUM_COORDINATOR) break;
                        }    
                        if( (target == destMSB) && (RoutingTable[k/8] & (0x01 << (k%8))) )
                        {
                            return k;
                        }    
                    }    
                }
                
                // check if my neighbor know this guy along the parent path
                target = destMSB;
                for(j = 0; j < i; j++)
                {
                    target = FamilyTree[target];
                    if (target >= NUM_COORDINATOR) return 0xFF;
                }
                for(k = 0; k < NUM_COORDINATOR; k++)
                {
                    if( k != myShortAddress.v[1] && (RoutingTable[k/8] & (1u << (k%8))) &&
                        (NeighborRoutingTable[k][target/8] & (0x01 << (target%8))) )
                    {
                        return k;
                    }    
                }    
                
                // check if my neighbor know this guy along the child path
                for(k = 0; k < NUM_COORDINATOR; k++)
                {
                    if( FamilyTree[k] < NUM_COORDINATOR )
                    {
                        target = k;
                        for(j = 0; j < i; j++)
                        {
                            target = FamilyTree[target];
                            if (target >= NUM_COORDINATOR) break;
                        }    
                        if( target == destMSB )
                        {
                            for(j = 0; j < NUM_COORDINATOR; j++)
                            {
                                if( j != myShortAddress.v[1] && (RoutingTable[j/8] & (1u << (j%8))) &&
                                    (NeighborRoutingTable[j][k/8] & (0x01 << (k%8))) )
                                {
                                    return j;
                                }    
                            }    
                        }    
                    }    
                }        
                
            } 
                      
            // I have looked forward for three steps, now I need to go tree routing
            // check if the destination is my child
            if( destRole == DEST_CHILD )
            {
                i = destMSB;
                loopCheck = 0;
                while( FamilyTree[i] != myShortAddress.v[1] )
                {
                    i = FamilyTree[i];
                    if (i >= NUM_COORDINATOR) return 0xFF;
                    if( loopCheck++ > NUM_COORDINATOR )
                    {
                        return 0xFF;
                    }
                }
                return (RoutingTable[i/8] & (1u << (i%8))) ? i : 0xFF;  
            }
            else
            {
                i = FamilyTree[myShortAddress.v[1]];
                if (i >= NUM_COORDINATOR) return 0xFF;
                target = i;
                loopCheck = 0;
                while( (FamilyTree[i] != i) && (i != destMSB) )
                {
                    if( RoutingTable[i/8] & (0x01 << (i%8)) )
                    {
                        target = i;
                    }
                    i = FamilyTree[i];
                    if (i >= NUM_COORDINATOR) return 0xFF; 
                    if( loopCheck++ > NUM_COORDINATOR )
                    {
                        break;
                    }   
                }    
                /* A newly joined coordinator may know its parent before
                 * receiving the first routing advertisement. */
                if (target == myShortAddress.v[1])
                    return 0xFF;
                return target;
            }           
            return 0xFF;
        }    
    
    
        /*********************************************************************
         * Function:        BOOL RouteMessage(WORD_VAL PANID, 
         *                                    WORD_VAL ShortAddress, BOOL SecEn)
         *
         * PreCondition:    Coordinator has joined the network
         *
         * Input:           PANID           - PAN identifier of the destination 
         *                                    node
         *                  ShortAddress    - Network short address of the 
         *                                    destination node
         *                  SecEn           - Boolean to indicate if the message
         *                                    payload needs to be secured
         *
         * Output:          A boolean to indicate if routing successful
         *
         * Side Effects:    None
         *
         * Overview:        This function is the backbone of MiWi PRO routing
         *                  mechanism. MiWi PRO uses this function to route
         *                  the message across multiple hops to reach the
         *                  destination node.
         ********************************************************************/
#if defined(MIWI_PRO_ASYNC_TX)
        /* Copy the synchronous latch before MiWiPROTasks can send again. */
        static BOOL SendSyncHop(WORD hop, MIWI_SYNC_TX_INFO *info)
        {
            MRF24J40_TX_SNAPSHOT sample;
            BOOL sent = MiMAC_SendPacket(MTP, TxBuffer, TxData);
            if (info)
            {
                info->macResult = (BYTE)MRF24J40_GetTxDiagnostics(FALSE, &sample);
                info->txStatus = sample.txStatus;
                info->retryCount = sample.retryCount;
                info->nextHop = hop;
                info->macAttempted = TRUE;
                info->networkResult = sent ? MIWI_NET_HOP_OK : MIWI_NET_MAC_FAILED;
            }
            return sent;
        }

        static BOOL RouteMessageEx(WORD_VAL PANID, WORD_VAL ShortAddress,
                                   BOOL SecEn, MIWI_SYNC_TX_INFO *info);
        BOOL RouteMessage(WORD_VAL PANID, WORD_VAL ShortAddress, BOOL SecEn)
        {
            return RouteMessageEx(PANID, ShortAddress, SecEn, NULL);
        }

        static BOOL RouteMessageEx(WORD_VAL PANID, WORD_VAL ShortAddress,
                                   BOOL SecEn, MIWI_SYNC_TX_INFO *info)
#else
        BOOL RouteMessage(WORD_VAL PANID, WORD_VAL ShortAddress, BOOL SecEn)
#endif
        {
            BYTE i;
            BYTE parentNode = ShortAddress.v[1];
#if defined(MIWI_PRO_ASYNC_TX)
            /* Legacy callers also need the MAC cause for route accounting. */
            MIWI_SYNC_TX_INFO localInfo;
            if (!info) info = &localInfo;
            info->networkResult = MIWI_NET_NO_ROUTE;
#endif
            
            if( parentNode >= NUM_COORDINATOR )
            {
                return FALSE;
            }
            
            if( FamilyTree[0] == 0 && FamilyTree[parentNode] >= NUM_COORDINATOR )
            {
                // if the destination node has not join the network
                return FALSE;
            } 

            for(i = 0; i < PACKET_RECORD_SIZE; i++)
            {
                if( (PacketRecords[i].RxCounter > 0 ) &&
                    (PacketRecords[i].AltSourceAddr.Val == ShortAddress.Val) &&
                    (PacketRecords[i].MiWiPROSeq == TxBuffer[10]) 
                  )
                {
#if defined(MIWI_PRO_ASYNC_TX)
                    info->networkResult = MIWI_NET_DUPLICATE;
#endif
                    MiWiPROStatus.bits.COMM_ROUTING_TABLE = ROUTING_TABLE_BROADCAST;
                    backgroundTaskTick = MiWi_TickGet();
                    return FALSE;
                }
            }
            
            for(i = 0; i < PACKET_RECORD_SIZE; i++)
            {
                if( PacketRecords[i].RxCounter == 0 )
                {
                    PacketRecords[i].RxCounter = INDIRECT_MESSAGE_TIMEOUT_CYCLE + 1;
                    PacketRecords[i].MiWiPROSeq = TxBuffer[10];
                    PacketRecords[i].AltSourceAddr.Val = ShortAddress.Val;
                    PacketRecords[i].StartTick = MiWi_TickGet();
                    break;
                }    
            }        
            
            // first check if it is one of my end device children
            if( parentNode == myShortAddress.v[1] )
            {
                // destination is my child
                if( ShortAddress.v[0] > 0x80 )
                {
#if defined(MIWI_PRO_ASYNC_TX)
                    info->networkResult = MIWI_NET_INDIRECT_REJECTED;
#endif
                    #if defined(ENABLE_INDIRECT_MESSAGE)
                        // this is a sleeping device, need indirect message
                        #if defined(IEEE_802_15_4)
#if defined(MIWI_PRO_ASYNC_TX)
                            if (!SaveIndirectMessage(FALSE, PANID, ShortAddress.v, TRUE, SecEn))
                                return FALSE;
                            info->networkResult = MIWI_NET_INDIRECT_QUEUED;
                            return TRUE;
#else
                            return SaveIndirectMessage(FALSE, PANID, ShortAddress.v, TRUE, SecEn);
#endif
                        #else
                            tempShortAddress.Val = ShortAddress.Val;
                            if( (i = SearchForShortAddress()) == 0xFF )
                            {
                                return SaveIndirectMessage(FALSE, ShortAddress.v, TRUE, SecEn); 
                            }

                            return SaveIndirectMessage(FALSE, ConnectionTable[i].Address, FALSE, SecEn);
                        #endif
                    #else
                        return FALSE;
                    #endif
                }
                else
                {
                    MTP.flags.Val = 0;
                    MTP.flags.bits.ackReq = 1;
                    MTP.flags.bits.secEn = SecEn;
                    
                    tempShortAddress.Val = ShortAddress.Val;
                    
                    #if defined(IEEE_802_15_4)
                        MTP.altDestAddr = TRUE;
                        MTP.altSrcAddr = TRUE;
                        MTP.DestAddress = tempShortAddress.v;
                        MTP.DestPANID.Val = myPANID.Val;
                    #else
                        if( (i = SearchForShortAddress()) != 0xFF )
                        {
                            MTP.DestAddress = ConnectionTable[i].Address;
                        }
                        else
                        {
                            // the children's info is not in the connection table
                            // should not happen
                            return FALSE;
                        }
                    #endif
#if defined(MIWI_PRO_ASYNC_TX)
                    return SendSyncHop(ShortAddress.Val, info);
#else
                    return MiMAC_SendPacket(MTP, TxBuffer, TxData);
#endif
                }
            }
                    
            // now routing
            parentNode = FindRoutingPath(ShortAddress.v[1]);
            if( parentNode >= NUM_COORDINATOR )
            {
                return FALSE;
            }
            
            if( RouterFailures[parentNode] >= MAX_ROUTING_FAILURE )
            {
                BYTE i;

#if defined(MIWI_PRO_ASYNC_TX)
                info->networkResult = MIWI_NET_ROUTE_INVALIDATED;
#endif
                RouterFailures[parentNode] = 0;
                RoutingTable[parentNode/8] &= (0x01 << (parentNode % 8) ) ^ 0xFF;
                for(i = 0; i < NUM_COORDINATOR/8; i++)
                {
                    NeighborRoutingTable[parentNode][i] = 0;
                }
                /*
                if (parentNode == myParent)
                {
                    MiWiPROStateMachine.bits.memberOfNetwork = 0;
                    myParent = 0xFF;
                }  
                */
                #if defined(ENABLE_NETWORK_FREEZER)
                    nvmPutRoutingTable(RoutingTable);
                    nvmPutNeighborRoutingTable(NeighborRoutingTable);
                #endif
                
                MiWiPROStatus.bits.COMM_ROUTING_TABLE = ROUTING_TABLE_BROADCAST;
                backgroundTaskTick = MiWi_TickGet();
                return FALSE;
            }

            MTP.flags.Val = 0;
            MTP.flags.bits.ackReq = 1;
            MTP.flags.bits.secEn = SecEn;

            tempShortAddress.v[0] = 0;
            tempShortAddress.v[1] = parentNode;
            
            #if defined(IEEE_802_15_4)
                MTP.altDestAddr = TRUE;
                MTP.altSrcAddr = TRUE;
                MTP.DestAddress = tempShortAddress.v;
                MTP.DestPANID.Val = myPANID.Val;
            #else
                if( (i = SearchForShortAddress()) != 0xFF )
                {
                    MTP.DestAddress = ConnectionTable[i].Address;
                }
                else
                {
                    // highly impossible for none 15.4, where the
                    // access of Coordinators not through beacon
                    RouterFailures[parentNode]++;
                    return FALSE;
                }
            #endif
#if defined(MIWI_PRO_ASYNC_TX)
            if (!SendSyncHop(tempShortAddress.Val, info))
#else
            if( MiMAC_SendPacket(MTP, TxBuffer, TxData) == FALSE )
#endif
            {
#if defined(MIWI_PRO_ASYNC_TX)
                /* Local faults and channel contention say nothing about this hop. */
                if (info->macResult != MRF_MAC_NO_ACK_LIKELY)
                    return FALSE;
#endif
                RouterFailures[parentNode]++;
                return FALSE;
            }

            RouterFailures[parentNode] = 0;
            return TRUE;

        }
    #endif




    /*********************************************************************
     * Function:        BOOL SendMACPacket(BYTE *PANID, BYTE *Address, 
     *                                     BYTE PacketType, BYTE ModeMask)
     *
     * PreCondition:    Transceiver has been initialized properly
     *
     * Input:           PANID           - PAN identifier of the destination 
     *                                    node. (IEEE 802.15.4 only)
     *                  Address         - Address of the destination node. 
     *                                    Always long address for non-IEEE
     *                                    802.15.4, can be short or long
     *                                    address for IEEE 802.15.4.
     *                  PacketType      - The packet type, passed to
     *                                    transceiver driver directly
     *                  ModeMask        - The source and destination address
     *                                    mode (short or long) maks. 
     *                                    (IEEE 802.15.4 only)
     *
     * Output:          A boolean to indicate if packet sent successfully
     *
     * Side Effects:    None
     *
     * Overview:        This function is a bridge from MiWi PRO layer to 
     *                  transceiver MAC layer. It organizes the MiMAC
     *                  layer parameters and return  the status of
     *                  MiMAC transmission status.
     ********************************************************************/
    #if defined(IEEE_802_15_4)
        BOOL SendMACPacket(BYTE *PANID, BYTE *Address, BYTE PacketType, BYTE ModeMask)
    #else
        BOOL SendMACPacket(BYTE *Address, BYTE PacketType)
    #endif
    {   
        MTP.flags.Val = 0;
        
        MTP.flags.bits.packetType = PacketType;
        if( Address == NULL )
        {
            MTP.flags.bits.broadcast = 1;
        }
        MTP.flags.bits.ackReq = (MTP.flags.bits.broadcast) ? 0:1;
        MTP.flags.bits.sourcePrsnt = 1;
        
        MTP.DestAddress = Address;
        
        #if defined(IEEE_802_15_4)
            if( (ModeMask & MSK_ALT_DST_ADDR) > 0)
            {
                MTP.altDestAddr = TRUE;
            }
            else
            {
                MTP.altDestAddr = FALSE;
            }
            if( (ModeMask & MSK_ALT_SRC_ADDR) > 0)
            {
                MTP.altSrcAddr = TRUE;
            }
            else
            {
                MTP.altSrcAddr = FALSE;
            }
            MTP.DestPANID.v[0] = PANID[0];
            MTP.DestPANID.v[1] = PANID[1];
        #endif
        
        return MiMAC_SendPacket(MTP, TxBuffer, TxData);
    }

    /*********************************************************************
     * Function:        void SendIndirectPacket(BYTE *Address, 
     *                                          BYTE *AltAddress, 
     *                                          BOOL isAltAddress)
     *
     * PreCondition:    Node has joined the network
     *
     * Input:           Address         - Pointer to the long address
     *                  AltAddress      - Pointer to the short address
     *                  isAltAddress    - Boolean to indicate if use long
     *                                    or short address
     *
     * Output:          None
     *
     * Side Effects:    None
     *
     * Overview:        This function is used to send an indirect message
     *                  to a sleeping device
     ********************************************************************/
    #if defined(NWK_ROLE_COORDINATOR) && defined(ENABLE_INDIRECT_MESSAGE)
        MIWI_TICK tmpTick;
        void SendIndirectPacket(BYTE *Address, BYTE *AltAddress, BOOL isAltAddress)
        {
            BYTE i,j;
            BYTE index;
            BYTE packetType = PACKET_TYPE_DATA;
            #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP)
                WORD_VAL tmpW;
            #endif
            
            MAC_FlushTx();
            #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP)
                MiApp_WriteData(MAC_COMMAND_TIME_SYNC_DATA_PACKET);
                packetType = PACKET_TYPE_COMMAND;
                tmpTick = MiWi_TickGet();
                if( (tmpTick.Val - TimeSyncTick.Val) < ((ONE_SECOND) * RFD_WAKEUP_INTERVAL) )
                {
                    tmpW.Val = (((ONE_SECOND) * RFD_WAKEUP_INTERVAL) - (tmpTick.Val - TimeSyncTick.Val) + ( TimeSlotTick.Val * TimeSyncSlot ) ) / (ONE_SECOND * 16);
//                    tmpW.Val = (((ONE_SECOND) * RFD_WAKEUP_INTERVAL) - (tmpTick.Val - TimeSyncTick.Val) + ( TimeSlotTick.Val * TimeSyncSlot ) ) / SYMBOLS_TO_TICKS((DWORD)0xFFFF * MICRO_SECOND_PER_COUNTER_TICK / 16);
                    MiApp_WriteData(tmpW.v[0]);
                    MiApp_WriteData(tmpW.v[1]);
                    //tmpW.Val = 0xFFFF - (WORD)((TICKS_TO_SYMBOLS((((ONE_SECOND) * RFD_WAKEUP_INTERVAL) - (tmpTick.Val - TimeSyncTick.Val)  + ( TimeSlotTick.Val * TimeSyncSlot ) + TimeSlotTick.Val/2 - (ONE_SECOND * tmpW.Val * 16) )) * 16 / 250));
                    //tmpW2.Val = 0xFFFF - (WORD)((TICKS_TO_SYMBOLS((((ONE_SECOND) * RFD_WAKEUP_INTERVAL) - (tmpTick.Val - TimeSyncTick.Val)  + ( TimeSlotTick.Val * TimeSyncSlot ) + TimeSlotTick.Val/2 - ((DWORD)0xFFFF * tmpW.Val) )) * 16 / MICRO_SECOND_PER_COUNTER_TICK));
                    //tmpW.Val = 0xFFFF - (WORD)((TICKS_TO_SYMBOLS((((ONE_SECOND) * RFD_WAKEUP_INTERVAL) - (tmpTick.Val - TimeSyncTick.Val)  + ( TimeSlotTick.Val * TimeSyncSlot ) + TimeSlotTick.Val/2 - SYMBOLS_TO_TICKS((DWORD)0xFFFF * MICRO_SECOND_PER_COUNTER_TICK / 16 * tmpW.Val) )) * 16 / MICRO_SECOND_PER_COUNTER_TICK));
                    tmpW.Val = 0xFFFF - (WORD)((TICKS_TO_SYMBOLS(( ((ONE_SECOND) * RFD_WAKEUP_INTERVAL) - (tmpTick.Val - TimeSyncTick.Val)  + ( TimeSlotTick.Val * TimeSyncSlot ) + TimeSlotTick.Val/2)) - ((DWORD)0xFFFF * MICRO_SECOND_PER_COUNTER_TICK / 16 * tmpW.Val) ) * 16 / MICRO_SECOND_PER_COUNTER_TICK);
                    if( TimeSyncSlot < TIME_SYNC_SLOTS )
                    {
                        TimeSyncSlot++;
                    }    
                    MiApp_WriteData(tmpW.v[0]);
                    MiApp_WriteData(tmpW.v[1]);
                }
                else
                {
                    MiApp_WriteData(0);
                    MiApp_WriteData(0);
                    MiApp_WriteData(0x5F);
                    MiApp_WriteData(0xF0);
                }        

            #endif
            
            
            if( isAltAddress )
            {
                tempShortAddress.v[0] = AltAddress[0];
                tempShortAddress.v[1] = AltAddress[1];
                if( (index = SearchForShortAddress()) == 0xFF )
                {
                    goto NO_INDIRECT_MESSAGE;
                }       
            }
            else
            {
                for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                {
                    tempLongAddress[i] = Address[i];
                }
                if( (index = SearchForLongAddress()) == 0xFF )
                {
                    goto NO_INDIRECT_MESSAGE;
                }        
            }        
    
#ifdef MIWI_PRO_ASYNC_TX
            if (role == ROLE_PAN_COORDINATOR && AsyncIndirectPoll(index, packetType))
                return;
#endif
            for(i = 0; i < INDIRECT_MESSAGE_SIZE; i++)
            {
#ifdef MIWI_PRO_ASYNC_TX
                if (asyncIndirectOwned[i])
                    continue;
#endif
                if( indirectMessages[i].flags.bits.isValid )
                {
                    if( (indirectMessages[i].flags.bits.isBroadcast == 0) && 
                        indirectMessages[i].flags.bits.isAltAddr &&
                        (ConnectionTable[index].AltAddress.v[0] == indirectMessages[i].DestAddress[0]) && 
                        (ConnectionTable[index].AltAddress.v[1] == indirectMessages[i].DestAddress[1]) )
                    {
                        for(j = 0; j < indirectMessages[i].PayLoadSize; j++)
                        {
                            MiApp_WriteData(indirectMessages[i].PayLoad[j]);
                        }
                        
                        #if defined(IEEE_802_15_4)
                            if( indirectMessages[i].flags.bits.isCommand )
                            {
                                #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP)
                                    TxBuffer[0] = MAC_COMMAND_TIME_SYNC_COMMAND_PACKET;
                                #endif
                                SendMACPacket(myPANID.v, ConnectionTable[index].AltAddress.v, PACKET_TYPE_COMMAND, MSK_ALT_DST_ADDR | MSK_ALT_SRC_ADDR);
                            }
                            else
                            { 
                                MTP.flags.Val = 0;
                                MTP.flags.bits.packetType = packetType;
                                MTP.flags.bits.ackReq = 1;
                                MTP.flags.bits.secEn = indirectMessages[i].flags.bits.isSecured;
                                MTP.DestAddress = ConnectionTable[index].AltAddress.v;
                                MTP.altDestAddr = TRUE;
                                MTP.altSrcAddr = TRUE;
                                MTP.DestPANID.Val = indirectMessages[i].DestPANID.Val;
                                MiMAC_SendPacket(MTP, TxBuffer, TxData);
                                //SendMACPacket(myPANID.v, AltAddress, PACKET_TYPE_DATA, MSK_ALT_DST_ADDR | MSK_ALT_SRC_ADDR);
                            }
                        #else
                            MTP.flags.Val = 0;
                            MTP.flags.bits.packetType = packetType;
                            MTP.flags.bits.ackReq = 1;
                            MTP.flags.bits.secEn = indirectMessages[i].flags.bits.isSecured;
                            MTP.DestAddress = ConnectionTable[index].Address;
                            if( indirectMessages[i].flags.bits.isCommand )
                            {
                                MTP.flags.bits.packetType = PACKET_TYPE_COMMAND;
                                MTP.flags.bits.sourcePrsnt = 1;
                                #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP)
                                    TxBuffer[0] = MAC_COMMAND_TIME_SYNC_COMMAND_PACKET;
                                #endif
                            }

                            MiMAC_SendPacket(MTP, TxBuffer, TxData);
                        #endif
                        
                        indirectMessages[i].flags.bits.isValid = 0;
                        return;
                    }
    
                    if( (indirectMessages[i].flags.bits.isBroadcast == 0) &&
                        (indirectMessages[i].flags.bits.isAltAddr == 0) &&
                        isSameAddress( ConnectionTable[index].Address, indirectMessages[i].DestAddress) )
                    {
                        for(j = 0; j < indirectMessages[i].PayLoadSize; j++)
                        {
                            MiApp_WriteData(indirectMessages[i].PayLoad[j]);
                        }
                        #if defined(IEEE_802_15_4)
                            if( indirectMessages[i].flags.bits.isCommand )
                            {
                                #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP)
                                    TxBuffer[0] = MAC_COMMAND_TIME_SYNC_COMMAND_PACKET;
                                #endif
                                SendMACPacket(myPANID.v, ConnectionTable[index].Address, PACKET_TYPE_COMMAND, 0);
                            }
                            else
                            {
                                MTP.flags.Val = 0;
                                MTP.flags.bits.packetType = packetType;
                                MTP.flags.bits.ackReq = 1;
                                MTP.flags.bits.secEn = indirectMessages[i].flags.bits.isSecured;
                                MTP.DestAddress = ConnectionTable[index].Address;
                                MTP.altDestAddr = FALSE;
                                MTP.altSrcAddr = TRUE;
                                MTP.DestPANID.Val = indirectMessages[i].DestPANID.Val;

                                MiMAC_SendPacket(MTP, TxBuffer, TxData);
                                //SendMACPacket(myPANID.v, Address, PACKET_TYPE_DATA, 0);
                            }
                        #else
                            MTP.flags.Val = 0;
                            MTP.flags.bits.packetType = packetType;
                            MTP.flags.bits.ackReq = 1;
                            MTP.flags.bits.secEn = indirectMessages[i].flags.bits.isSecured;
                            MTP.DestAddress = ConnectionTable[index].Address;
                            if( indirectMessages[i].flags.bits.isCommand )
                            {
                                MTP.flags.bits.packetType = PACKET_TYPE_COMMAND;
                                #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP)
                                    TxBuffer[0] = MAC_COMMAND_TIME_SYNC_COMMAND_PACKET;
                                #endif
                                MTP.flags.bits.sourcePrsnt = 1;
                            }

                            MiMAC_SendPacket(MTP, TxBuffer, TxData);
                        #endif
                        
                        indirectMessages[i].flags.bits.isValid = 0;
                        return;
                    }
                }
            }
            
            
            for(i = 0; i < INDIRECT_MESSAGE_SIZE; i++)
            {
#ifdef MIWI_PRO_ASYNC_TX
                if (asyncIndirectOwned[i])
                    continue;
#endif
                if( indirectMessages[i].flags.bits.isValid )
                {        
                    if( indirectMessages[i].flags.bits.isBroadcast )
                    {
                        for(j = 0; j < indirectMessages[i].PayLoadSize; j++)
                        {
                            MiApp_WriteData(indirectMessages[i].PayLoad[j]);
                        }
                        #if defined(IEEE_802_15_4)
                            MTP.flags.Val = 0;
                            MTP.flags.bits.packetType = packetType;
                            if( indirectMessages[i].flags.bits.isCommand )
                            {
                                MTP.flags.bits.packetType = PACKET_TYPE_COMMAND;
                                #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP)
                                    TxBuffer[0] = MAC_COMMAND_TIME_SYNC_COMMAND_PACKET;
                                #endif
                            }
                            MTP.flags.bits.ackReq = 1;
                            MTP.flags.bits.sourcePrsnt = 1;
                            MTP.flags.bits.secEn = indirectMessages[i].flags.bits.isSecured;
                            MTP.altSrcAddr = TRUE;
                            if( isAltAddress )
                            {
                                MTP.altDestAddr = TRUE;
                                MTP.DestAddress = ConnectionTable[index].AltAddress.v;
                            }
                            else
                            {
                                MTP.altDestAddr = FALSE;
                                MTP.DestAddress = ConnectionTable[index].Address;
                            }
                            MTP.DestPANID.Val = indirectMessages[i].DestPANID.Val;
                            
                            MiMAC_SendPacket(MTP, TxBuffer, TxData);
                        #else
                            MTP.flags.Val = 0;
                            MTP.flags.bits.packetType = packetType;
                            MTP.flags.bits.ackReq = 1;
                            MTP.flags.bits.secEn = indirectMessages[i].flags.bits.isSecured;
                            if( indirectMessages[i].flags.bits.isCommand )
                            {
                                MTP.flags.bits.packetType = PACKET_TYPE_COMMAND;
                                #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP)
                                    TxBuffer[0] = MAC_COMMAND_TIME_SYNC_COMMAND_PACKET;
                                #endif
                            }
                            MTP.DestAddress = ConnectionTable[index].Address;

                            MiMAC_SendPacket(MTP, TxBuffer, TxData);
                        #endif 
                        return;   
                    }
                }
            }

NO_INDIRECT_MESSAGE:            
            // no indirect message found
            #if defined(IEEE_802_15_4)
                if( isAltAddress )
                {
                    SendMACPacket(myPANID.v, AltAddress, packetType, MSK_ALT_DST_ADDR | MSK_ALT_SRC_ADDR );
                }
                else
                {
                    SendMACPacket(myPANID.v, Address, packetType, MSK_ALT_SRC_ADDR);
                }
            #else
                MTP.flags.Val = 0;
                MTP.flags.bits.packetType = packetType;
                MTP.flags.bits.ackReq = 1;
                MTP.DestAddress = Address;
                MiMAC_SendPacket(MTP, TxBuffer, TxData);
            #endif
        }
    #endif
    
    
    /*********************************************************************
     * Function:        BYTE findNextNetworkEntry(void)
     *
     * PreCondition:    None
     *
     * Input:           None
     *
     * Output:          BYTE 0xFF if there is no room in the network table
     *                  otherwise this function returns the index of the 
     *                  first blank entry in the table
     *
     * Side Effects:    None
     *
     * Overview:        This function is used to determine the next available
     *                  slot in the network table.  This function can be used
     *                  to manually create entries in the networkTable
     ********************************************************************/
    BYTE findNextNetworkEntry(void)
    {
        BYTE i;
        
        for(i=0;i<CONNECTION_SIZE;i++)
        {
            if(ConnectionTable[i].status.bits.isValid == 0)
            {
                return i;
            }
        }
        return 0xFF;
    }
    
    
    
    /*********************************************************************
     * Function:        void DumpNetworkTable(void)
     *
     * PreCondition:    None
     *
     * Input:           None
     *
     * Output:          None
     *
     * Side Effects:    None
     *
     * Overview:        This function dumps the contents of many tables to
     *                  the console.  This is a debugging\helper function only
     *                  and is not used by the stack
     ********************************************************************/
    #if defined(ENABLE_DUMP)
    void DumpConnection(BYTE index)
    {
        BYTE i, j;
        
        if( index == 0xFF )
        {
            Printf("\r\n\r\nAddress: 0x");
            for(i = 0; i < MY_ADDRESS_LENGTH; i++)
            {
                PrintChar(myLongAddress[MY_ADDRESS_LENGTH-1-i]);
            }
            Printf("  Short Addr: ");
            PrintChar(myShortAddress.v[1]);
            PrintChar(myShortAddress.v[0]);
            Printf("  PANID: ");
            PrintChar(myPANID.v[1]);
            PrintChar(myPANID.v[0]);
            Printf("  Channel: ");
            PrintDec(currentChannel);
        }    
        
        ConsolePutROMString((ROM char*)"\r\nAvailable nodes\r\nHandle RX DC PANID ADDR LONG_ADDR        PEER_INFO\r\n");
        if( index == 0xFF )
        {
            for(i=0;i<CONNECTION_SIZE;i++)
            {
                if(ConnectionTable[i].status.bits.isValid)
                {
                    PrintChar(i);
                    ConsolePut(' ');
                    ConsolePut(' ');
                    ConsolePut(' ');
                    ConsolePut(' ');
                    ConsolePut(' ');
                    
                    if(ConnectionTable[i].status.bits.RXOnWhenIdle == 1)
                    {
                        ConsolePut('Y');
                    }
                    else
                    {
                        ConsolePut('N');
                    }
                    ConsolePut(' ');
                    ConsolePut(' ');
                    
                    if(ConnectionTable[i].status.bits.directConnection == 1)
                    {
                        ConsolePut('Y');
                    }
                    else
                    {
                        ConsolePut('N');
                    }
                    ConsolePut(' ');
                    ConsolePut(' ');
                                  
                    if(ConnectionTable[i].status.bits.shortAddressValid)
                    {
                        //this is a neighbor
                        PrintChar(ConnectionTable[i].PANID.v[1]);
                        PrintChar(ConnectionTable[i].PANID.v[0]);
                        ConsolePut(' ');
                        ConsolePut(' ');
                        PrintChar(ConnectionTable[i].AltAddress.v[1]);
                        PrintChar(ConnectionTable[i].AltAddress.v[0]);
                        ConsolePut(' ');
                    }
                    else
                    {
                        ConsolePut('?');
                        ConsolePut('?');
                        ConsolePut('?');
                        ConsolePut('?');
                        ConsolePut(' ');
                        ConsolePut(' ');
                        ConsolePut('?');
                        ConsolePut('?');
                        ConsolePut('?');
                        ConsolePut('?');
                        ConsolePut(' ');
                    }
                    
                    if(ConnectionTable[i].status.bits.longAddressValid)
                    {
                        
                        for(j = 0; j < MY_ADDRESS_LENGTH; j++)
                        {
                            PrintChar(ConnectionTable[i].Address[MY_ADDRESS_LENGTH-1-j]);
                        }
                    }
                    
                    #if ADDITIONAL_NODE_ID_SIZE > 0
                        ConsolePut(' ');
                        for(j = 0; j < (8-MY_ADDRESS_LENGTH); j++)
                        {
                            Printf("  ");
                        }
                        for(j = 0; j < ADDITIONAL_NODE_ID_SIZE; j++)
                        {
                            PrintChar(ConnectionTable[i].PeerInfo[j]);
                        }
                    #endif
                    
                    ConsolePut('\r');
                    ConsolePut('\n');
                }
            }
        }
        else
        {
            if(ConnectionTable[index].status.bits.isValid)
            {
                PrintChar(index);
                ConsolePut(' ');
                ConsolePut(' ');
                ConsolePut(' ');
                ConsolePut(' ');
                ConsolePut(' ');
                
                if(ConnectionTable[index].status.bits.RXOnWhenIdle == 1)
                {
                    ConsolePut('Y');
                }
                else
                {
                    ConsolePut('N');
                }
                ConsolePut(' ');
                ConsolePut(' ');
                
                if(ConnectionTable[index].status.bits.directConnection == 1)
                {
                    ConsolePut('Y');
                }
                else
                {
                    ConsolePut('N');
                }
                ConsolePut(' ');
                ConsolePut(' ');
                              
                if(ConnectionTable[index].status.bits.shortAddressValid)
                {
                    //this is a neighbor
                    PrintChar(ConnectionTable[index].PANID.v[1]);
                    PrintChar(ConnectionTable[index].PANID.v[0]);
                    ConsolePut(' ');
                    ConsolePut(' ');
                    PrintChar(ConnectionTable[index].AltAddress.v[1]);
                    PrintChar(ConnectionTable[index].AltAddress.v[0]);
                    ConsolePut(' ');
                }
                else
                {
                    ConsolePut('?');
                    ConsolePut('?');
                    ConsolePut('?');
                    ConsolePut('?');
                    ConsolePut(' ');
                    ConsolePut(' ');
                    ConsolePut('?');
                    ConsolePut('?');
                    ConsolePut('?');
                    ConsolePut('?');
                    ConsolePut(' ');
                }
                
                if(ConnectionTable[index].status.bits.longAddressValid)
                {
                    
                    for(j = 0; j < MY_ADDRESS_LENGTH; j++)
                    {
                        PrintChar(ConnectionTable[index].Address[MY_ADDRESS_LENGTH-1-j]);
                    }
                }
                
                #if ADDITIONAL_NODE_ID_SIZE > 0
                    ConsolePut(' ');
                    for(j = 0; j < (8-MY_ADDRESS_LENGTH); j++)
                    {
                        Printf("  ");
                    }
                    for(j = 0; j < ADDITIONAL_NODE_ID_SIZE; j++)
                    {
                        PrintChar(ConnectionTable[index].PeerInfo[j]);
                    }
                #endif
                
                ConsolePut('\r');
                ConsolePut('\n');
            }
        }
    }
    #else
    void DumpNetworkTable(void){}
    #endif
    
    
    /*********************************************************************
     * Function:        void DiscoverNodeByEUI(void)
     *
     * PreCondition:    tempLongAddress[0-7] need to be set to the address
     *                  that needs to be discovered
     *
     * Input:           None
     *
     * Output:          None
     *
     * Side Effects:    None
     *
     * Overview:        This function constructs and sends out the from to
     *                  discover a device by their EUI address
     ********************************************************************/

    #if defined(SUPPORT_EUI_ADDRESS_SEARCH)
    void DiscoverNodeByEUI(void)
    {
        BYTE i;
        
        MiWiPROStateMachine.bits.EUISearching = 1;
        #ifndef NWK_ROLE_COORDINATOR
            //if we a member of the network
            if(MiWiPROStateMachine.bits.memberOfNetwork == 1)
            {
                MAC_FlushTx();
    
                TxBuffer[TxData++] = defaultHops;
                TxBuffer[TxData++] = 0x06;                          //Frame Control
                TxBuffer[TxData++] = 0xFF;                          //dest PANID LSB
                TxBuffer[TxData++] = 0xFF;                          //dest PANID MSB
                TxBuffer[TxData++] = 0xFF;                          //dest address LSB
                TxBuffer[TxData++] = 0xFF;                          //dest address MSB
                TxBuffer[TxData++] = myPANID.v[0];                  //source PANID LSB
                TxBuffer[TxData++] = myPANID.v[1];                  //source PANID MSB
                TxBuffer[TxData++] = myShortAddress.v[0];           //source address LSB
                TxBuffer[TxData++] = myShortAddress.v[1];           //source address MSB
                TxBuffer[TxData++] = MiWiPROSeqNum++;               //seq num
                TxBuffer[TxData++] = MIWI_PRO_STACK_REPORT_TYPE;        //Report Type
                TxBuffer[TxData++] = EUI_ADDRESS_SEARCH_REQUEST;    //Report ID
                for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                {
                    TxBuffer[TxData++] = tempLongAddress[i];            //Data byte 0
                }
                
                MTP.flags.Val = 0;
                MTP.flags.bits.ackReq = 1;
                MTP.flags.bits.sourcePrsnt = 1;
                
                #if defined(IEEE_802_15_4)
                    MTP.DestAddress = ConnectionTable[myParent].AltAddress.v;
                    MTP.DestPANID.Val = ConnectionTable[myParent].PANID.Val;
                    MTP.altDestAddr = TRUE;
                    MTP.altSrcAddr = TRUE;
                #else
                    MTP.DestAddress = ConnectionTable[myParent].LongAddress;
                #endif
                
                MiMAC_SendPacket(MTP, TxBuffer, TxData);
            }
        #else
            //if I am a coordinator capable device
            if(MiWiPROStateMachine.bits.memberOfNetwork == 1)
            {
                MAC_FlushTx();
                TxBuffer[TxData++] = defaultHops;      
                TxBuffer[TxData++] = 0x06;      //Frame Control
                TxBuffer[TxData++] = 0xFF;      //dest PANID LSB
                TxBuffer[TxData++] = 0xFF;      //dest PANID MSB
                TxBuffer[TxData++] = 0xFF;      //dest address LSB
                TxBuffer[TxData++] = 0xFF;      //dest address MSB
                TxBuffer[TxData++] = myPANID.v[0];      //source PANID LSB
                TxBuffer[TxData++] = myPANID.v[1];      //source PANID MSB
                TxBuffer[TxData++] = myShortAddress.v[0];      //source address LSB
                TxBuffer[TxData++] = myShortAddress.v[1];      //source address MSB
                TxBuffer[TxData++] = MiWiPROSeqNum++;      //seq num
                TxBuffer[TxData++] = MIWI_PRO_STACK_REPORT_TYPE;      //Report Type
                TxBuffer[TxData++] = EUI_ADDRESS_SEARCH_REQUEST;      //Report ID
                for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                {
                    TxBuffer[TxData++] = tempLongAddress[i];      //Data byte 0
                }
                
                MTP.flags.Val = 0;
                MTP.flags.bits.broadcast = 1;
                
                #if defined(IEEE_802_15_4)
                    MTP.DestAddress = NULL;
                    MTP.altDestAddr = TRUE;
                    MTP.altSrcAddr = TRUE;
                    MTP.DestPANID.Val = myPANID.Val;
                #else
                    MTP.DestAddress = NULL;
                #endif
                
                MiMAC_SendPacket(MTP, TxBuffer, TxData);

            }
        #endif
    }
    #endif

    /*********************************************************************
     * Function:        void OpenSocket(void)
     *
     * PreCondition:    None
     *
     * Input:           BYTE socketType - either CLUSTER_SOCKET for a cluster
     *                  socket or P2P_SOCKET for a P2P socket.
     *
     * Output:          None
     *
     * Side Effects:    This will send out a packet trying to create a socket
     *
     * Overview:        This will send out a packet to the PAN coordinator 
     *                  that is trying to link this device to another device.
     *                  the socket operation is complete when OpenSocketComplete()
     *                  returns TRUE.  The status of the operation is retreived through
     *                  the OpenSocketSuccessful() function.  If it returns TRUE
     *                  then OpenSocketHandle() returns the handle of the created
     *                  socket.  This value is valid until openSocket() is called
     *                  again.  If OpenSocketComplete() returns FALSE then the 
     *                  scan in still in progress.
     ********************************************************************/
    void OpenSocket(void)
    {
        BYTE i;
        
        openSocketInfo.status.bits.matchFound = 0;
        
        #ifdef NWK_ROLE_COORDINATOR
        
        //If I am the PAN coordinator
        if(role == ROLE_PAN_COORDINATOR)
        {
            //if there isn't a request currently open
            if(openSocketInfo.status.bits.requestIsOpen == 0)
            {
                //I am the PAN coordinator, there is no reason to send a request out
                openSocketInfo.socketStart = MiWi_TickGet();
                openSocketInfo.ShortAddress1.Val = 0x0000;
                for(i=0;i<MY_ADDRESS_LENGTH;i++)
                {
                    openSocketInfo.LongAddress1[i] = myLongAddress[i];
                }
                openSocketInfo.status.bits.requestIsOpen = 1;
                openSocketInfo.status.bits.matchFound = 0;
                #if ADDITIONAL_NODE_ID_SIZE > 0 
                    for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                    {
                        openSocketInfo.AdditionalNodeID1[i] = AdditionalNodeID[i];
                    }
                #endif
            }
            else
            {
                if(openSocketInfo.ShortAddress1.Val == 0x0000)
                {
                    //I am the PAN coordinator and I don't want to talk to myself so lets forget we even tried
                    return;
                }

                if(openSocketInfo.ShortAddress1.Val != myShortAddress.Val)
                {
	                MiApp_FlushTx();
                    TxBuffer[TxData++] = MIWI_PRO_STACK_REPORT_TYPE;      //Report Type
                    TxBuffer[TxData++] = OPEN_SOCKET_RESPONSE;      //Report ID
                    for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                    {
                        TxBuffer[TxData++] = myLongAddress[i];     
                    }
                    TxBuffer[TxData++] = myShortAddress.v[0];
                    TxBuffer[TxData++] = myShortAddress.v[1];
                    #if ADDITIONAL_NODE_ID_SIZE > 0
                        for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                        {
                            TxBuffer[TxData++] = AdditionalNodeID[i];    
                        }
                    #endif
                    
                    for(i=0;i<MY_ADDRESS_LENGTH;i++)
                    {
                        tempLongAddress[i] = openSocketInfo.LongAddress1[i];
                    }
                    tempShortAddress.Val = openSocketInfo.ShortAddress1.Val;

                    openSocketInfo.socketHandle = SearchForShortAddress();
                
                    if(openSocketInfo.socketHandle != 0xFF)
                    {
                        tempNodeStatus.Val = ConnectionTable[openSocketInfo.socketHandle].status.Val;
                    }
                    else
                    {
                        //Family, RxOnWHenIdle, Neighbor/Network, P2P, ShortVal, LongVal, Direct, Valid
                        //tempNodeStatus.Val = 0x2D;
                        tempNodeStatus.Val = 0x8C;
                        if((tempShortAddress.v[0] & 0x80) == 0)
                        {
                            tempNodeStatus.bits.RXOnWhenIdle = 1;
                        }
                    }
                    tempPANID.Val = myPANID.Val;
                                                    
                    openSocketInfo.socketHandle = AddNodeToNetworkTable();
                    
                    if( openSocketInfo.socketHandle < 0xFF )
                    {
                        #if ADDITIONAL_NODE_ID_SIZE > 0
                            for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                            {
                                ConnectionTable[openSocketInfo.socketHandle].PeerInfo[i] = openSocketInfo.AdditionalNodeID1[i];
                            }    
                        #endif
                    }    
                    
                    //RouteMessage(myPANID,openSocketInfo.ShortAddress1,FALSE);
                    MiApp_UnicastAddress(openSocketInfo.ShortAddress1.v, FALSE, FALSE);
                    openSocketInfo.status.bits.requestIsOpen = 0;
                    openSocketInfo.status.bits.matchFound = 1;    
                    
                    if( openSocketInfo.socketHandle < 0xFF )
                    {
                        #if defined(ENABLE_NETWORK_FREEZER)
                            nvmPutConnectionTableIndex(&(ConnectionTable[openSocketInfo.socketHandle]), openSocketInfo.socketHandle);
                        #endif
                    }
                    
                }            
            }
            return;
        }
        else
        {
            //take a record of when you started to send the socket request
            //and send it to the PAN coordinator
            openSocketInfo.socketStart = MiWi_TickGet();
        }
        
        #else
            openSocketInfo.socketStart = MiWi_TickGet();
        #endif
           
        tempShortAddress.Val = 0x0000;

		MiApp_FlushTx();
        TxBuffer[TxData++] = MIWI_PRO_STACK_REPORT_TYPE;      //Report Type
        TxBuffer[TxData++] = OPEN_SOCKET_REQUEST;      //Report ID
        for(i = 0; i < MY_ADDRESS_LENGTH; i++)
        {
            TxBuffer[TxData++] = myLongAddress[i];      
        }
        #if ADDITIONAL_NODE_ID_SIZE > 0
            for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
            {
                TxBuffer[TxData++] = AdditionalNodeID[i];    
            }
        #endif
        
        MiApp_UnicastAddress(tempShortAddress.v, FALSE, FALSE);
        
        openSocketInfo.status.bits.requestIsOpen = 1;
    

    }

    #if defined(NWK_ROLE_COORDINATOR) && defined(ENABLE_INDIRECT_MESSAGE)
    /*********************************************************************
     * BOOL IndirectPacket(BOOL Broadcast, 
     *                     WORD_VAL DestinationPANID, 
     *                     BYTE *DestinationAddress, 
     *                     BOOL isCommand, 
     *                     BOOL SecurityEnabled)
     *
     * Overview:        This function store the indirect message for node
     *                  that turns off radio when idle     
     *
     * PreCondition:    None
     *
     * Input:           Broadcast           - Boolean to indicate if the indirect
     *                                        message a broadcast message
     *                  DestinationPANID    - The PAN Identifier of the 
     *                                        destination node
     *                  DestinationAddress  - The pointer to the destination
     *                                        long address
     *                  isCommand           - The boolean to indicate if the packet
     *                                        is command
     *                  SecurityEnabled     - The boolean to indicate if the 
     *                                        packet needs encryption
     *
     * Output:          boolean to indicate if operation successful
     *
     * Side Effects:    An indirect message stored and waiting to deliever
     *                  to sleeping device. An indirect message timer
     *                  has started to expire the indirect message in case
     *                  RFD does not acquire data in predefined interval
     *
     ********************************************************************/
    #if defined(IEEE_802_15_4)
        BOOL SaveIndirectMessage(INPUT BOOL Broadcast, 
                                 INPUT WORD_VAL DestinationPANID, 
                                 INPUT BYTE *DestinationAddress, 
                                 INPUT BOOL isAltAddress, 
                                 INPUT BOOL SecurityEnabled)
    #else
        BOOL SaveIndirectMessage(INPUT BOOL Broadcast, 
                                 INPUT BYTE *DestinationAddress, 
                                 INPUT BOOL isAltAddress, 
                                 INPUT BOOL SecurityEnabled)
    #endif    
    {
        BYTE i;
        BYTE j;
        
        for(i = 0; i < INDIRECT_MESSAGE_SIZE; i++)
        {
            if( indirectMessages[i].flags.bits.isValid == 0)
            {
                indirectMessages[i].flags.Val = 0;
                indirectMessages[i].flags.bits.isBroadcast = Broadcast;
                indirectMessages[i].flags.bits.isSecured = SecurityEnabled;
                indirectMessages[i].flags.bits.isValid = 1;
                indirectMessages[i].flags.bits.isAltAddr = isAltAddress;
                #if defined(IEEE_802_15_4)
                    if( isAltAddress == FALSE )
                    {
                        if( Broadcast == FALSE )
                        {
                            for(j = 0; j < MY_ADDRESS_LENGTH; j++)
                            {
                                indirectMessages[i].DestAddress[j] = DestinationAddress[j];
                            }
                        }
                    }
                    else
                    {
                        if( Broadcast == FALSE )
                        {
                            indirectMessages[i].DestAddress[0] = DestinationAddress[0];
                            indirectMessages[i].DestAddress[1] = DestinationAddress[1];
                        }
                    }
                    indirectMessages[i].DestPANID.Val = DestinationPANID.Val;
                #else
                    if( Broadcast == FALSE )
                    {
                        if( isAltAddress )
                        {
                            indirectMessages[i].DestAddress[0] = DestinationAddress[0];
                            indirectMessages[i].DestAddress[1] = DestinationAddress[1]; 
                        }
                        else
                        {
                            for(j = 0; j < MY_ADDRESS_LENGTH; j++)
                            {
                                indirectMessages[i].DestAddress[j] = DestinationAddress[j];
                            }
                        }     
                    }
                #endif
                
                #if defined(ENABLE_SECURITY) && defined(ENABLE_NETWORK_FREEZER) && !defined(TARGET_SMALL)
                    if( SecurityEnabled )
                    {  
                        if( isAltAddress )
                        {
                            tempShortAddress.v[0] = DestinationAddress[0];
                            tempShortAddress.v[1] = DestinationAddress[1];
                            j = SearchForShortAddress();
                        }
                        else
                        {
                            for(j = 0; j < MY_ADDRESS_LENGTH; j++)
                            {
                                tempLongAddress[j] = DestinationAddress[j];
                            }
                            j = SearchForLongAddress();
                        }
                    }
                #endif
                indirectMessages[i].PayLoadSize = TxData;
                for(j = 0; j < TxData; j++)
                {
                    indirectMessages[i].PayLoad[j] = TxBuffer[j];
                }
                indirectMessages[i].TickStart = MiWi_TickGet();
                return TRUE;
            }
        }
        
        return FALSE;
    }
    #endif
    

    
    /*********************************************************************
     * Function:        BYTE SearchForShortAddress(void)
     *
     * PreCondition:    tempShortAddress and tempPANID are set to the device
     *                  that you are looking for
     *
     * Input:           BYTE entryType - this is set to NEIGHBOR if you
     *                  want to find a Node on the network.  This value
     *                  is set to NETWORK if you are looking for a specific network
     *                  and not a node on the current operating network
     *
     * Output:          BYTE - the index of the network table entry of the
     *                  requested device.  0xFF indicates that the requested
     *                  device doesn't exist in the network table
     *
     * Side Effects:    None
     *
     * Overview:        This function looks up the index of a node or network
     *                  in the network table by short address.
     ********************************************************************/
    BYTE SearchForShortAddress(void)
    {
        BYTE i;   
        
        for(i=0;i<CONNECTION_SIZE;i++)
        {
            if(ConnectionTable[i].status.bits.isValid && ConnectionTable[i].status.bits.shortAddressValid)
            {
                if(ConnectionTable[i].AltAddress.Val == tempShortAddress.Val)
                {
                    return i;
                }
            }
        }
        return 0xFF;
    }

    #if defined(NWK_ROLE_COORDINATOR)
        /*********************************************************************
         * Function:        void SendBeacon(void)
         *
         * PreCondition:    Coordinator has joined the network
         *
         * Input:           None
         *
         * Output:          None
         *
         * Side Effects:    None
         *
         * Overview:        This function sends a beacon frame.
         ********************************************************************/
        void SendBeacon(void)
        {
            BYTE i;
            
            MAC_FlushTx();
            #if !defined(IEEE_802_15_4)
                MiApp_WriteData(myPANID.v[0]);
                MiApp_WriteData(myPANID.v[1]);
                MiApp_WriteData(myShortAddress.v[0]);
                MiApp_WriteData(myShortAddress.v[1]);
            #endif
            MiApp_WriteData(0xFF);    //superframe specification (BO = 0xF, SO = 0xF)
    		MiApp_WriteData(MiWiPROCapacityInfo.Val);
            MiApp_WriteData(0x00);    // GTS
            MiApp_WriteData(0x00);    // Pending addresses
            MiApp_WriteData(MIWI_PRO_PROTOCOL_ID);    // Protocol ID
            MiApp_WriteData(MIWI_PRO_VERSION_NUM);    // Version Number
            #if ADDITIONAL_NODE_ID_SIZE > 0 
                for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
                {
                    MiApp_WriteData(AdditionalNodeID[i]);
                }
            #endif
           
            #if defined(IEEE_802_15_4)
                SendMACPacket(myPANID.v, NULL, PACKET_TYPE_RESERVE, MSK_ALT_SRC_ADDR);
            #else
                SendMACPacket(NULL, PACKET_TYPE_RESERVE);
            #endif   
        }    
    #endif
    
    /*********************************************************************
     * Function:        BYTE SearchForLongAddress(void)
     *
     * PreCondition:    tempLongAddress is set to the device
     *                  that you are looking for
     *
     * Input:           None
     *
     * Output:          BYTE - the index of the network table entry of the
     *                  requested device.  0xFF indicates that the requested
     *                  device doesn't exist in the network table
     *
     * Side Effects:    None
     *
     * Overview:        This function looks up the index of a node or network
     *                  in the network table by long address.
     ********************************************************************/
    BYTE SearchForLongAddress(void)
    {
        BYTE i,j;   
        
        for(i=0;i<CONNECTION_SIZE;i++)
        {
            if(ConnectionTable[i].status.bits.isValid && ConnectionTable[i].status.bits.longAddressValid)
            {
                for(j=0;j<MY_ADDRESS_LENGTH;j++)
                {
                    if(ConnectionTable[i].Address[j] != tempLongAddress[j])
                    {
                        goto EndOfSearchLoop;
                    }
                }
                return i;
            }
EndOfSearchLoop:
            ;
        }
        return 0xFF;
    }

    
    
    /*********************************************************************
     * Function:        BYTE AddNodeToNetworkTable(void)
     *
     * PreCondition:    tempLongAddress, tempShortAddress, tempPANID, and 
     *                  tempNodeStatus are set to the correct values.  If 
     *                  tempNodeStatus.bits.longAddressValid is set then
     *                  tempLongAddress needs to be set.  If 
     *                  tempNodeStatus.bits.shortAddressValid is set then
     *                  tempShortAddress and tempPANID need to be set.
     *
     * Input:           None
     *
     * Output:          BYTE - the index of the network table entry 
     *                  where the device was inserted.  0xFF indicates that
     *                  the requested device couldn't be inserted into the table
     *
     * Side Effects:    Network table is updated with the devices info
     *
     * Overview:        This function is used to insert new device into the 
     *                  network table (or update already existing entries)
     ********************************************************************/
    BYTE AddNodeToNetworkTable(void)
    {
        BYTE handle = 0xFF;
        
        if(tempNodeStatus.bits.longAddressValid)
        {
            handle = SearchForLongAddress();
        }
        else
        {
            if(tempNodeStatus.bits.shortAddressValid)
            {
                handle = SearchForShortAddress();
            }
        }
                                       
        if(handle==0xFF)
        {
            handle = findNextNetworkEntry();
        }
        
        if(handle != 0xFF)
        { 
            //isFamily = 1, RxOnWhenIdle = 1, Is a neighbor and not a network,
            //not a P2P connection, short and long addresses valid as well 
            //as the entire entry
            
            //If it is not family then update the node information
            ConnectionTable[handle].status.Val = tempNodeStatus.Val;
            if(tempNodeStatus.bits.longAddressValid)
            {
                BYTE i;
                for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                {
                    ConnectionTable[handle].Address[i] = tempLongAddress[i];
                }
            }
                   
            if(tempNodeStatus.bits.shortAddressValid)
            {        
                ConnectionTable[handle].AltAddress.Val = tempShortAddress.Val;
            }
            
            ConnectionTable[handle].PANID.Val = tempPANID.Val;
            #if defined(ENABLE_SECURITY)
                IncomingFrameCounter[handle].Val = 0;
            #endif
        }

        return handle;
    }

    /*********************************************************************
     * BOOL    isSameAddress(BYTE *Address1, BYTE *Address2)
     *
     * Overview:        This function compares two long addresses and returns
     *                  the boolean to indicate if they are the same
     *
     * PreCondition:    
     *
     * Input:  
     *          Address1    - Pointer to the first long address to be compared
     *          Address2    - Pointer to the second long address to be compared
     *                  
     * Output: 
     *          If the two address are the same
     *
     * Side Effects:    
     *
     ********************************************************************/
    BOOL    isSameAddress(INPUT BYTE *Address1, INPUT BYTE *Address2)
    {
        BYTE i;
        
        for(i = 0; i < MY_ADDRESS_LENGTH; i++)
        {
            if( Address1[i] != Address2[i] )
            {
                return FALSE;
            }
        }
        return TRUE;
    }
    

    #if defined(ENABLE_SLEEP)
     /*********************************************************************
     * BOOL CheckForData(void)
     *
     * Overview:        This function sends out a Data Request to the peer
     *                  device of the first P2P connection. 
     *
     * PreCondition:    Transceiver is initialized and fully waken up
     *
     * Input:           None
     *
     * Output:          None
     *
     * Side Effects:    The P2P stack is waiting for the response from
     *                  the peer device. A data request timer has been
     *                  started. In case there is no response from the
     *                  peer device, the data request will time-out itself
     *
     ********************************************************************/
     BOOL CheckForData(void)
     {
        BYTE tmpTxData = TxData;    

        MAC_FlushTx();
        MiApp_WriteData(MAC_COMMAND_DATA_REQUEST);
        
        #if defined(ENABLE_ENHANCED_DATA_REQUEST)
            if( tmpTxData > PAYLOAD_START )
            {
                TxData = tmpTxData;
                
                MTP.flags.Val = 0;
                MTP.flags.bits.packetType = PACKET_TYPE_COMMAND;
                MTP.flags.bits.ackReq = 1;
                MTP.flags.bits.sourcePrsnt = 1;
                if( (TxBuffer[1] & 0x01) > 0 )
                {
                    MTP.flags.bits.secEn = 1;
                    TxBuffer[1] &= 0xFE;
                }
                    
                #if defined(IEEE_802_15_4)
                    MTP.altDestAddr = TRUE;
                    MTP.altSrcAddr = TRUE;

                    MTP.DestPANID.Val = ConnectionTable[myParent].PANID.Val;
                    MTP.DestAddress = ConnectionTable[myParent].AltAddress.v;
                #else
                
                    {
                        BYTE i;
                        for(i = tmpTxData; i > 1; i--)
                        {
                            TxBuffer[i+1] = TxBuffer[i-1];
                        }  
                        TxData += 2;  
                    }    
                    TxBuffer[1] = myShortAddress.v[0];
                    TxBuffer[2] = myShortAddress.v[1];
                    MTP.DestAddress = ConnectionTable[myParent].Address;
                #endif
                if( MiMAC_SendPacket(MTP, TxBuffer, TxData) )
                {
                    MiWiPROStateMachine.bits.DataRequesting = 1;
                    DataRequestTimer = MiWi_TickGet();
                    return TRUE;
                }
                return FALSE;    
            }    
        #endif
        
        #if defined(IEEE_802_15_4)
            if( SendMACPacket(ConnectionTable[0].PANID.v, ConnectionTable[0].AltAddress.v, PACKET_TYPE_COMMAND, MSK_ALT_DST_ADDR|MSK_ALT_SRC_ADDR) )
        #else
            MiApp_WriteData(myShortAddress.v[0]);
            MiApp_WriteData(myShortAddress.v[1]);
            
            if( SendMACPacket(ConnectionTable[0].Address, PACKET_TYPE_COMMAND) )
        #endif           
        {
            MiWiPROStateMachine.bits.DataRequesting = 1;
            DataRequestTimer = MiWi_TickGet();
            TxData = tmpTxData;
            #if defined(ENABLE_TIME_SYNC)
                #if defined(__18CXX)
                    TMR3H = 0;
                    TMR3L = 0;
                #elif defined(__dsPIC33F__) || defined(__PIC24F__) || defined(__PIC24FK__) || defined(__PIC24H__)
                    PR1 = 0xFFFF;
                    TMR1 = 0;
                #elif defined(__PIC32MX__)
                    PR1 = 0xFFFF;
                    while(T1CONbits.TWIP) ;
                    TMR1 = 0;
                #endif
            #endif
            return TRUE;
        }
        TxData = tmpTxData;
        return FALSE;
    }
    #endif


    
    
    BOOL MiApp_ProtocolInit(BOOL bNetworkFreezer)
    {
        MACINIT_PARAM MIP;
        BYTE i;

        #if defined(NVM_ASYNC_ENABLED)
            /* Recovery may read the factory EUI before NVMInit runs. */
            NVMAsyncFlush();
        #endif

        #if defined(ENABLE_NVM_MAC)
            #include "MAC_EEProm.h"
//            if( MY_ADDRESS_LENGTH > 6 )
            #if MY_ADDRESS_LENGTH > 6
            {
                for(i = 0; i < 3; i++)
                {
                    EEPROMRead(&(myLongAddress[MY_ADDRESS_LENGTH-1-i]), EEPROM_MAC_ADDR+i, 1);
                }
                myLongAddress[4] = 0xFF;
                if( MY_ADDRESS_LENGTH > 7 )
                {
                    myLongAddress[3] = 0xFE;
                }
                for(i = 0; i < 3; i++)
                {
                    EEPROMRead(&(myLongAddress[2-i]), EEPROM_MAC_ADDR+3+i, 1);
                }
            }
            #else
            {
                for(i = 0; i < MY_ADDRESS_LENGTH; i++)
                {
                    EEPROMRead(&(myLongAddress[MY_ADDRESS_LENGTH-1-i]), EEPROM_MAC_ADDR+i, 1);
                }   
            }
            #endif
        
        #endif
        
        #if defined(NVM_FAULT_ENABLED)
            if (NVMFaultActive()) return FALSE;
        #endif
        #if defined(ENABLE_NETWORK_FREEZER)
            #if defined(NVM_FAULT_ENABLED)
                if (!NVMInit()) return FALSE;
            #else
                NVMInit();
            #endif
        #endif

        myShortAddress.Val = 0xFFFF;
        myPANID.Val = MY_PAN_ID;
    
        //clear the network table
        for(i = 0; i < CONNECTION_SIZE; i++)
        {
            ConnectionTable[i].status.Val = 0;
        }
        
        #ifdef NWK_ROLE_COORDINATOR
            for(i=0;i< NUM_COORDINATOR/8;i++)
            {
                RoutingTable[i] = 0;
            }
            for(i=0; i < NUM_COORDINATOR; i++)
            {
                RouterFailures[i] = 0;
            }
//            role = ROLE_FFD_END_DEVICE;
            MiWiPROStatus.Val = 0;
        #endif
        MiWiPROStateMachine.Val = 0;
#ifdef MIWI_PRO_ASYNC_TX
        activeScan.status = MIWI_SCAN_IDLE;
        activeScan.associating = legacyJoining = FALSE;
        association.status = MIWI_ASSOC_IDLE;
#ifdef NVM_ASYNC_ENABLED
            memset(&recovery, 0, sizeof(recovery));
        serving.phase = RP_IDLE;
#endif
        directHead = directTail = directCount = directState = 0;
        macOldest = macCount = 0;
        macDrops = 0;
        directAckSeen = FALSE;
        directStartWaiting = FALSE;
#if defined(ENABLE_INDIRECT_MESSAGE)
        memset(asyncIndirectOwned, 0, sizeof(asyncIndirectOwned));
        asyncIndirectActive = asyncIndirectPending = 0xFF;
#endif
        memset(&directStats, 0, sizeof(directStats));
#endif
        MiWiPRONVMStatus.Val = 0;
        
        openSocketInfo.status.Val = 0;
        MiWiPROCapacityInfo.Val = 0;
        
        InitSymbolTimer();
        
        TxData = 0;
        #ifdef ENABLE_INDIRECT_MESSAGE
            for(i = 0; i < INDIRECT_MESSAGE_SIZE; i++)
            {
                indirectMessages[i].flags.Val = 0;
            }
        #endif 
        
        #if defined(ENABLE_SLEEP) && defined(ENABLE_BROADCAST_TO_SLEEP_DEVICE)
            for(i = 0; i < PACKET_RECORD_SIZE; i++)
            {
                PacketRecords[i].RxCounter = 0;
            }
        #endif
        
        #if defined(ENABLE_SECURITY)
            for(i = 0; i < CONNECTION_SIZE; i++)
            {
                IncomingFrameCounter[i].Val = 0;
            }
        #endif
                
        #if defined(ENABLE_NETWORK_FREEZER)

            if( bNetworkFreezer )
            {
                nvmGetCurrentChannel(&currentChannel);
                if( currentChannel >= 32 )
                {
                    return FALSE;
                }
                
                nvmGetMyShortAddress(myShortAddress.v);
                if( myShortAddress.Val == 0xFFFF )
                {
                    return FALSE;
                }
                
                nvmGetMyPANID(myPANID.v);
                nvmGetConnMode(&ConnMode);
                MiWiPROCapacityInfo.bits.ConnMode = ConnMode;
                nvmGetConnectionTable(ConnectionTable);
//                nvmGetMyShortAddress(myShortAddress.v);
                nvmGetMyParent(&myParent);
                nvmGetSecurity(&security);
                #if defined(NWK_ROLE_COORDINATOR)
                    nvmGetRoutingTable(RoutingTable);
                    nvmGetNeighborRoutingTable(NeighborRoutingTable);
                    nvmGetFamilyTree(FamilyTree);
                    nvmGetRole(&role);
#if defined(MIWI_PRO_ASYNC_TX) && defined(NVM_ASYNC_ENABLED)
                    if (role == ROLE_PAN_COORDINATOR)
                        myParent = 0xFF;
                    else if (myParent < CONNECTION_SIZE && myShortAddress.v[1] < NUM_COORDINATOR &&
                             ConnectionTable[myParent].status.bits.isValid &&
                             ConnectionTable[myParent].status.bits.shortAddressValid &&
                             ConnectionTable[myParent].PANID.Val == myPANID.Val &&
                             !ConnectionTable[myParent].AltAddress.v[0] &&
                             ConnectionTable[myParent].AltAddress.v[1] < NUM_COORDINATOR)
                    {
                        BYTE parent = ConnectionTable[myParent].AltAddress.v[1];
                        /* A cut just after journal commit can precede the
                         * first routing advertisement. Resume it on boot. */
                        RoutingTable[0] |= 1u << parent;
                        if (role == ROLE_COORDINATOR)
                            FamilyTree[myShortAddress.v[1]] = parent;
                        MiWiPROStatus.bits.COMM_ROUTING_TABLE = ROUTING_TABLE_BROADCAST;
                    }
#endif
                #endif
//                Printf("Channel:");
//                PrintDec(currentChannel);
//                Printf(" PANID:");
//                PrintChar(myPANID.v[1]);
//                PrintChar(myPANID.v[0]);
//                Printf("ShortAddr:");
//                PrintChar(myShortAddress.v[1]);
//                PrintChar(myShortAddress.v[0]);
            
//                MiApp_SetChannel(currentChannel);
//                MiMAC_SetAltAddress(myShortAddress.v, myPANID.v);
                MiWiPROStateMachine.bits.memberOfNetwork = 1;
            }
            else
            {
                nvmPutMyPANID(myPANID.v);
                nvmPutCurrentChannel(&currentChannel);
                nvmPutConnMode(&ConnMode);
                nvmPutConnectionTable(ConnectionTable);
                
                nvmPutMyShortAddress(myShortAddress.v);
                #if !defined(ENABLE_NVM_MAC)
                    nvmPutMyLongAddress(myLongAddress);
                #endif
                nvmPutMyParent(&myParent);
                nvmPutRole(&role);
                nvmPutSecurity(&security);
                #if defined(NWK_ROLE_COORDINATOR)
                    for(i = 0; i < NUM_COORDINATOR/8; i++)
                    {
                        RoutingTable[i] = 0;
                    }    
                    for(i = 0; i < NUM_COORDINATOR; i++)
                    {
                        BYTE j;
                        for(j = 0; j < NUM_COORDINATOR/8; j++)
                        {
                            NeighborRoutingTable[i][j] = 0;
                        }    
                        FamilyTree[i] = 0xFF;
                    }    
                #endif
            }
        #endif
        

        #if defined(NVM_FAULT_ENABLED)
            if (NVMFaultActive()) return FALSE;
        #endif
        MIP.actionFlags.Val = 0;
        MIP.actionFlags.bits.PAddrLength = MY_ADDRESS_LENGTH;
        MIP.actionFlags.bits.CCAEnable = 1;
        MIP.actionFlags.bits.NetworkFreezer = bNetworkFreezer;
        MIP.PAddress = myLongAddress;
        if (!MiMAC_Init(MIP)) {
//            Printf("ERROR: MiMAC Initialization Failed!\n");
            return FALSE;
        }

        MiMAC_SetAltAddress(myShortAddress.v, myPANID.v);
        MiApp_SetChannel(currentChannel);
        #if defined(NVM_FAULT_ENABLED)
            if (NVMFaultActive()) return FALSE;
        #endif
        #if !defined(ENABLE_SLEEP)
            MiWiPROCapacityInfo.bits.Sleep = 1;
        #endif
        #if defined(ENABLE_SECURITY)
            MiWiPROCapacityInfo.bits.Security = 1;
        #endif
        MiWiPROCapacityInfo.bits.ConnMode = ConnMode;
        #ifdef NWK_ROLE_COORDINATOR
            MiWiPROCapacityInfo.bits.CoordCap = 1;
            MiWiPROCapacityInfo.bits.Role = role;
            MiWiPRONVMStatus.Val = 0;
            backgroundTaskTick = MiWi_TickGet();
            #if defined(ENABLE_ROUTING_UPDATE)
                RoutingUpdateTick.Val = backgroundTaskTick.Val;
                for(i = 0; i < NUM_COORDINATOR; i++)
                {
                    RoutingUpdateCounter[i] = 0;
                }
            #endif
        #endif
        
        #if defined(ENABLE_TIME_SYNC)
            #if defined(ENABLE_SLEEP)
                WakeupTimes.Val = 0;
                CounterValue.Val = 61535;   // (0xFFFF - 4000) one second
            #elif defined(ENABLE_INDIRECT_MESSAGE)
                TimeSlotTick.Val = ((ONE_SECOND) * RFD_WAKEUP_INTERVAL) / TIME_SYNC_SLOTS;
            #endif
        #endif
        
        #if defined(ENABLE_FREQUENCY_AGILITY) && defined(NWK_ROLE_COORDINATOR)
            FrequencyAgilityInfo.status.Val = 0;
        #endif
        
        MiWiPROSeqNum = TMRL;
        
        #if defined(__PIC32MX__) && defined(WIRELESS_EVAL_BOARD) && defined(HARDWARE_SPI) && defined(MRF24J40)
            /* Preserve a pending edge and never enable a faulted radio. */
            RFIE = 0;
            MRF24J40_RestoreInterrupt(1);
            if (MRF24J40_SpiFaultActive()) return FALSE;
        #else
            RFIF = 0;
            RFIE = 1;
        #endif
//        printf("\r\nMiWi Pro initialization succeeded!\r\n");
        
        return TRUE;        
    
    }
    
    #if defined(ENABLE_SLEEP)
    /************************************************************************************
     * Function:
     *      BYTE    MiApp_TransceiverPowerState(BYTE Mode)
     *
     * Summary:
     *      This function put the RF transceiver into different power state. i.e. Put the 
     *      RF transceiver into sleep or wake it up.
     *
     * Description:        
     *      This is the primary user interface functions for the application layer to 
     *      put RF transceiver into sleep or wake it up. This function is only available
     *      to those wireless nodes that may have to disable the transceiver to save 
     *      battery power.
     *
     * PreCondition:    
     *      Protocol initialization has been done. 
     *
     * Parameters: 
     *      BYTE Mode - The mode of power state for the RF transceiver to be set. The possible
     *                  power states are following
     *                  * POWER_STATE_SLEEP     The deep sleep mode for RF transceiver
     *                  * POWER_STATE_WAKEUP    Wake up state, or operating state for RF transceiver
     *                  * POWER_STATE_WAKEUP_DR Put device into wakeup mode and then transmit a 
     *                                          data request to the device's associated device
     *
     * Returns: 
     *      The status of the operation. The following are the possible status
     *      * SUCCESS           Operation successful
     *      * ERR_TRX_FAIL      Transceiver fails to go to sleep or wake up
     *      * ERR_TX_FAIL       Transmission of Data Request command failed. Only available if the
     *                          input mode is POWER_STATE_WAKEUP_DR.
     *      * ERR_RX_FAIL       Failed to receive any response to Data Request command. Only available
     *                          if input mode is POWER_STATE_WAKEUP_DR.
     *      * ERR_INVLAID_INPUT Invalid input mode. 
     *
     * Example:
     *      <code>
     *      // put RF transceiver into sleep
     *      MiApp_TransceiverPowerState(POWER_STATE_SLEEP;
     *
     *      // Put the MCU into sleep
     *      Sleep();    
     *
     *      // wakes up the MCU by WDT, external interrupt or any other means
     *      
     *      // make sure that RF transceiver to wake up and send out Data Request
     *      MiApp_TransceiverPowerState(POWER_STATE_WAKEUP_DR);
     *      </code>
     *
     * Remarks:    
     *      None
     *
     *****************************************************************************************/
    BYTE MiApp_TransceiverPowerState(BYTE Mode)
    {
        BYTE status;
        
        switch(Mode)
        {
            case POWER_STATE_SLEEP:
                {
                    #if defined(NVM_ASYNC_ENABLED)
                        NVMAsyncFlush();
                    #endif
                    #if defined(ENABLE_NETWORK_FREEZER)
                        if( MiWiPRONVMStatus.bits.saveConnectionTable )
                        {
                            nvmPutConnectionTable(ConnectionTable);
                            MiWiPRONVMStatus.bits.saveConnectionTable = 0;
                        }
                    #endif
                    if( MiMAC_PowerState(POWER_STATE_DEEP_SLEEP) )
                    {
                        MiWiPROStateMachine.bits.Sleeping = 1;
                        return SUCCESS;
                    }
                    return ERR_TRX_FAIL;
                }
                
            case POWER_STATE_WAKEUP:
                {
                    if( MiMAC_PowerState(POWER_STATE_OPERATE) )
                    {
                        MiWiPROStateMachine.bits.Sleeping = 0;
                        return SUCCESS;
                    }
                    return ERR_TRX_FAIL;
                }
               
            case POWER_STATE_WAKEUP_DR:
                {
                    if( FALSE == MiMAC_PowerState(POWER_STATE_OPERATE) )
                    {
                        return ERR_TRX_FAIL;
                    } 
                    
                    MiWiPROStateMachine.bits.Sleeping = 0;
                    if( CheckForData() == FALSE )
                    {
                        return ERR_TX_FAIL;
                    }
                    while( MiWiPROStateMachine.bits.DataRequesting ) 
                    {
                        MiWiPROTasks();
                    }
                    return SUCCESS;
                }
                
             default:
                break;
        }
        
        return ERR_INVALID_INPUT;    
    }    
    #endif
    
    
BYTE MiApp_GetChannel(void)
{
    return currentChannel;  // Returns the last set channel
}    
BOOL MiApp_SetChannel(BYTE channel)
{
    if( MiMAC_SetChannel(channel, 0) )
    {
        currentChannel = channel;
        #if defined(ENABLE_NETWORK_FREEZER)
            nvmPutCurrentChannel(&currentChannel);
        #endif
        return TRUE;
    }
    return FALSE;
}    
    
    
/************************************************************************************
 * Function:
 *      void    MiApp_ConnectionMode(BYTE Mode)
 *
 * Summary:
 *      This function set the current connection mode.
 *
 * Description:        
 *      This is the primary user interface function for the application layer to 
 *      configure the way that the host device accept connection request.
 *
 * PreCondition:    
 *      Protocol initialization has been done. 
 *
 * Parameters:           
 *      BYTE Mode -     The mode to accept connection request. The privilege for those modes
 *                      decreases gradually as defined. The higher privilege mode has all the 
 *                      rights of the lower privilege modes.
 *                      The possible modes are
 *                      * ENABLE_ALL_CONN       Enable response to all connection request
 *                      * ENABLE_PREV_CONN      Enable response to connection request
 *                                              from device already in the connection
 *                                              table.
 *                      * ENABLE_ACTIVE_SCAN_RSP    Enable response to active scan only
 *                      * DISABLE_ALL_CONN      Disable response to connection request, including
 *                                              an acitve scan request.
 *
 * Returns: 
 *      None
 *
 * Example:
 *      <code>
 *      // Enable all connection request
 *      MiApp_ConnectionMode(ENABLE_ALL_CONN);
 *      </code>
 *
 * Remarks:    
 *      None
 *
 *****************************************************************************************/ 
void MiApp_ConnectionMode(INPUT BYTE Mode)
{
    if( Mode > 3 )
    {
        return;
    }
    ConnMode = Mode;
    MiWiPROCapacityInfo.bits.ConnMode = ConnMode;
    
    #if defined(ENABLE_NETWORK_FREEZER)
        nvmPutConnMode(&ConnMode);
    #endif
}    
    


#ifdef MIWI_PRO_ASYNC_TX
BOOL MiWiPRO_ScanStart(BYTE duration, DWORD channels)
{
    BYTE i;
    channels &= FULL_CHANNEL_MAP;
    if (!channels || duration < 1 || duration > 14 ||
        activeScan.associating || activeScan.status == MIWI_SCAN_BUSY || MiWiPROStateMachine.bits.searchingForNetwork ||
        MiWiPROStateMachine.bits.memberOfNetwork || directCount || MRF24J40_SpiFaultActive())
        return FALSE;
#if defined(ENABLE_INDIRECT_MESSAGE)
    if (asyncIndirectActive != 0xFF || asyncIndirectPending != 0xFF)
        return FALSE;
#endif
    activeScan.home = currentChannel;
    activeScan.duration = duration;
    activeScan.remaining = channels;
    activeScan.restorePending = activeScan.cancel = activeScan.transmitting = FALSE;
    ActiveScanResultIndex = 0;
    for (i = 0; i < ACTIVE_SCAN_RESULT_SIZE; ++i)
        ActiveScanResults[i].Channel = 0xFF;
    activeScan.status = MIWI_SCAN_BUSY;
    return TRUE;
}

void MiWiPRO_ScanCancel(void)
{
    if (activeScan.status == MIWI_SCAN_BUSY)
        activeScan.cancel = TRUE;
}

static MIWI_SCAN_STATUS ScanFinish(MIWI_SCAN_STATUS status, BYTE *count)
{
    MiWiPROStateMachine.bits.searchingForNetwork = 0;
    /* Temporary tuning must never write the network freezer. */
    if (currentChannel != activeScan.home)
    {
        if (MiMAC_SetChannel(activeScan.home, 0))
            currentChannel = activeScan.home;
        else
        {
            /* Let the foreground SPI recovery task repair the bus first. */
            if (MRF24J40_SpiFaultActive())
            {
                activeScan.restorePending = TRUE;
                return MIWI_SCAN_BUSY;
            }
            status = MIWI_SCAN_FAILED;
        }
    }
    if (status != MIWI_SCAN_DONE)
        ActiveScanResultIndex = 0;
    if (count) *count = ActiveScanResultIndex;
    activeScan.status = status;
    return status;
}

MIWI_SCAN_STATUS MiWiPRO_ScanTask(BYTE *count)
{
    BYTE channel, result;
    DWORD mask;
    if (count) *count = activeScan.status == MIWI_SCAN_DONE ? ActiveScanResultIndex : 0;
    if (activeScan.status != MIWI_SCAN_BUSY)
        return activeScan.status;

    if (activeScan.restorePending)
        return ScanFinish(MIWI_SCAN_FAILED, count);
    if (activeScan.transmitting)
    {
        result = MRF24J40_PollTx();
        if (result == MRF_TX_PENDING) return MIWI_SCAN_BUSY;
        MRF24J40_ReleaseTx();
        activeScan.transmitting = FALSE;
        if (result != MRF_TX_OK)
            return ScanFinish(MIWI_SCAN_FAILED, count);
        activeScan.started = MiWi_TickGet();
    }
    if (MRF24J40_SpiFaultActive()) return ScanFinish(MIWI_SCAN_FAILED, count);
    if (activeScan.cancel) return ScanFinish(MIWI_SCAN_CANCELLED, count);
    if (MiWiPROStateMachine.bits.searchingForNetwork)
    {
        if (ActiveScanResultIndex >= ACTIVE_SCAN_RESULT_SIZE)
            return ScanFinish(MIWI_SCAN_DONE, count);
        if (MiWi_TickGetDiff(MiWi_TickGet(), activeScan.started) < ScanTime[activeScan.duration])
            return MIWI_SCAN_BUSY;
        MiWiPROStateMachine.bits.searchingForNetwork = 0;
    }
    if (!activeScan.remaining) return ScanFinish(MIWI_SCAN_DONE, count);

    for (channel = 0, mask = 1; !(activeScan.remaining & mask); ++channel)
        mask <<= 1;
    activeScan.remaining &= ~mask;
    if (!MiMAC_SetChannel(channel, 0))
        return ScanFinish(MIWI_SCAN_FAILED, count);
    currentChannel = channel;
    if (!MRF24J40_StartBeaconRequest(MAC_COMMAND_BEACON_REQUEST, channel))
    {
        /* A trigger SPI fault can leave a failed result latched. */
        if (MRF24J40_SpiFaultActive()) MRF24J40_ReleaseTx();
        return ScanFinish(MIWI_SCAN_FAILED, count);
    }
    activeScan.transmitting = TRUE;
    MiWiPROStateMachine.bits.searchingForNetwork = 1;
    return MIWI_SCAN_BUSY;
}

#endif

#ifdef MIWI_PRO_ASYNC_TX
#ifdef NVM_ASYNC_ENABLED
/* One scan on the commissioned channel per round. Keep the old table
 * until a replacement is durable. Between rounds, service the subtree. */
static MIWI_REJOIN_STATUS RejoinWait(void)
{
    BYTE i;
    DWORD seed, window;
    recovery.since = MiWi_TickGet();
    seed = recovery.since.Val;
    for (i = 0; i < MY_ADDRESS_LENGTH; ++i)
        seed = (seed ^ myLongAddress[i]) * 16777619UL;
    window = (DWORD)ONE_SECOND << recovery.exponent;
    recovery.delay = window + seed % (window / 2u + 1u);
    if (recovery.exponent < 4) ++recovery.exponent;
    recovery.status = MIWI_REJOIN_WAIT;
    return recovery.status;
}

static BOOL RejoinEligible(void)
{
    return (role == ROLE_FFD_END_DEVICE || role == ROLE_COORDINATOR) &&
        MiWiPROStateMachine.bits.memberOfNetwork && myShortAddress.Val &&
        myShortAddress.v[1] < NUM_COORDINATOR &&
        ((role == ROLE_COORDINATOR) == (myShortAddress.v[0] == 0)) &&
        currentChannel < 32 && (FULL_CHANNEL_MAP & ((DWORD)1 << currentChannel)) &&
        myPANID.Val != 0xFFFF && myParent < CONNECTION_SIZE &&
        ConnectionTable[myParent].status.bits.isValid &&
        ConnectionTable[myParent].status.bits.shortAddressValid &&
        ConnectionTable[myParent].PANID.Val == myPANID.Val &&
        ConnectionTable[myParent].AltAddress.Val != myShortAddress.Val &&
        !ConnectionTable[myParent].AltAddress.v[0] &&
        ConnectionTable[myParent].AltAddress.v[1] < NUM_COORDINATOR;
}

MIWI_REJOIN_STATUS MiWiPRO_RejoinTask(BOOL parentLost)
{
    MIWI_SCAN_STATUS scan;
    MIWI_ASSOC_STATUS result;
    if (!Recovering())
    {
        if (!parentLost || !RejoinEligible())
        {
            recovery.exponent = 0;
            return recovery.status = MIWI_REJOIN_IDLE;
        }
        if (NVMFaultActive()) return MIWI_REJOIN_FAULT;
        if (recovery.status != MIWI_REJOIN_WAIT) return RejoinWait();
        if (MiWi_TickGetDiff(MiWi_TickGet(), recovery.since) < recovery.delay ||
            serving.phase || NVMAsyncBusy() || MRF24J40_SpiFaultActive() ||
            MiWiPROStateMachine.bits.RxHasUserData ||
            MiWiPROStateMachine.bits.MiWiPROAckInProgress)
            return MIWI_REJOIN_WAIT;
        MiWiPROStateMachine.bits.memberOfNetwork = 0;
        if (!MiWiPRO_ScanStart(9, (DWORD)1 << currentChannel))
        {
            MiWiPROStateMachine.bits.memberOfNetwork = 1;
            return MIWI_REJOIN_WAIT;
        }
        recovery.joining = FALSE;
        recovery.choice = 0xFF;
        return recovery.status = MIWI_REJOIN_BUSY;
    }

    if (MiApp_MessageAvailable()) MiApp_DiscardMessage();
    if (recovery.joining)
    {
        result = MiWiPRO_AssociationTask();
        if (result == MIWI_ASSOC_BUSY) return MIWI_REJOIN_BUSY;
        if (NVMFaultActive()) return MIWI_REJOIN_FAULT;
        if (result == MIWI_ASSOC_JOINED)
        {
            recovery.exponent = 0;
            recovery.status = MIWI_REJOIN_IDLE;
            return MIWI_REJOIN_DONE;
        }
        recovery.joining = FALSE;
    }
    scan = MiWiPRO_ScanTask(NULL);
    if (scan == MIWI_SCAN_BUSY) return MIWI_REJOIN_BUSY;
    if (scan == MIWI_SCAN_DONE && !MRF24J40_SpiFaultActive())
    {
        recovery.choice = MiWiPRO_SelectParent(myPANID.Val, recovery.choice);
        if (recovery.choice != 0xFF)
        {
            recovery.joining = MiWiPRO_AssociationStart(recovery.choice);
            return MIWI_REJOIN_BUSY;
        }
    }
    /* A failed radio restore cannot authorize old-network traffic. */
    if (MRF24J40_SpiFaultActive() || !MiMAC_SetAltAddress(myShortAddress.v, myPANID.v))
        return MIWI_REJOIN_BUSY;
    activeScan.status = MIWI_SCAN_IDLE;
    MiWiPROStateMachine.bits.memberOfNetwork = 1;
    return RejoinWait();
}
#else
MIWI_REJOIN_STATUS MiWiPRO_RejoinTask(BOOL parentLost)
{
    (void)parentLost;
    return MIWI_REJOIN_IDLE;
}
#endif
#endif

/************************************************************************************
 * Function:
 *      BYTE    MiApp_SearchConnection(BYTE ScanDuartion, DWORD ChannelMap)
 *
 * Summary:
 *      This function perform an active scan to locate operating PANs in the
 *      neighborhood.
 *
 * Description:        
 *      This is the primary user interface function for the application layer to 
 *      perform an active scan. After this function call, all active scan response
 *      will be stored in the global variable ActiveScanResults in the format of 
 *      structure ACTIVE_SCAN_RESULT. The return value indicates the total number
 *      of valid active scan response in the active scan result array.
 *
 * PreCondition:    
 *      Protocol initialization has been done.
 *
 * Parameters:           
 *      BYTE ScanDuration - The maximum time to perform scan on single channel. The
 *                          value is from 5 to 14. The real time to perform scan can
 *                          be calculated in following formula from IEEE 802.15.4 
 *                          specification 
 *                              960 * (2^ScanDuration + 1) * 10^(-6) second
 *      DWORD ChannelMap -  The bit map of channels to perform noise scan. The 32-bit
 *                          double word parameter use one bit to represent corresponding
 *                          channels from 0 to 31. For instance, 0x00000003 represent to 
 *                          scan channel 0 and channel 1. 
 *                  
 * Returns: 
 *      The number of valid active scan response stored in the global variable ActiveScanResults.
 *
 * Example:
 *      <code>
 *      // Perform an active scan on all possible channels
 *      NumOfActiveScanResponse = MiApp_SearchConnection(10, 0xFFFFFFFF);
 *      </code>
 *
 * Remarks:    
 *      None
 *
 *****************************************************************************************/
BYTE MiApp_SearchConnection(INPUT BYTE ScanDuration, INPUT DWORD ChannelMap)
{
    BYTE i;
    DWORD channelMask = 0x00000001;  
    BYTE backupChannel = currentChannel;
    MIWI_TICK t1;
//    MIWI_TICK t2;
#ifdef MIWI_PRO_ASYNC_TX
    if (activeScan.associating || activeScan.status == MIWI_SCAN_BUSY) return 0;
    activeScan.status = MIWI_SCAN_IDLE;
#endif

        
    if (ScanDuration < 1 || ScanDuration > 14) {
        //printf("ERROR: Invalid ScanDuration (%d). Must be between 1-14.\n", ScanDuration);
        return 0;  // Return immediately to avoid crashes
    }
        
    for(i = 0; i < ACTIVE_SCAN_RESULT_SIZE; i++)
    {
        ActiveScanResults[i].Channel = 0xFF;
    }
    ActiveScanResultIndex = 0;
    MiWiPROStateMachine.bits.searchingForNetwork = 1;
    
    i = 0;
    while(i < 32 )
    {
        if( ChannelMap & FULL_CHANNEL_MAP & (channelMask << i) )
        {
            Printf("\r\nScan Channel ");
            PrintDec(i);
            /* choose appropriate channel */
            MiApp_SetChannel( i );
 
            MAC_FlushTx();
            MiApp_WriteData(MAC_COMMAND_BEACON_REQUEST);
            MiApp_WriteData(currentChannel);
            #if defined(IEEE_802_15_4)
                tempPANID.Val = 0xFFFF;
                SendMACPacket(tempPANID.v, NULL, PACKET_TYPE_COMMAND, 0);
            #else
                SendMACPacket(NULL, PACKET_TYPE_COMMAND);
            #endif
            
            t1 = MiWi_TickGet();
            // ? Use Non-blocking Delay Instead of Busy Waiting
            while (MiWi_TickGetDiff(MiWi_TickGet(), t1) < ScanTime[ScanDuration])
            {
                if (MiApp_MessageAvailable()) {
//                    MiWiPROTasks();
                    MiApp_DiscardMessage();  // ? Process messages if available
                }
            }
            //ORIGINAL
//            while(1)
//            {
//                if( MiApp_MessageAvailable())
//                {
//                    MiApp_DiscardMessage();
//                }                
//                MiWiPROTasks();
//                t2 = MiWi_TickGet();
//                if( MiWi_TickGetDiff(t2, t1) > ((DWORD)(ScanTime[ScanDuration])) )
//                {
//                    // if scan time exceed scan duration, prepare to scan the next channel
//                    break;
//                }
//            } 
        
        }  
        i++;
    }
    
    MiApp_SetChannel(backupChannel);
    MiWiPROStateMachine.bits.searchingForNetwork = 0;

    return ActiveScanResultIndex;
}







    
/************************************************************************************
 * Function:
 *      BYTE    MiApp_EstablishConnection(BYTE ActiveScanIndex, BYTE Mode)
 *
 * Summary:
 *      This function establish a connection with one or more nodes in an existing
 *      PAN.
 *
 * Description:        
 *      This is the primary user interface function for the application layer to 
 *      start communication with an existing PAN. For P2P protocol, this function
 *      call can establish one or more connections. For network protocol, this 
 *      function can be used to join the network, or establish a virtual socket
 *      connection with a node out of the radio range. There are multiple ways to
 *      establish connection(s), all depends on the input parameters.
 *
 * PreCondition:    
 *      Protocol initialization has been done. If only to establish connection with
 *      a predefined device, an active scan must be performed before and valid active
 *      scan result has been saved.
 *
 * Parameters:           
 *      BYTE ActiveScanIndex -  The index of the target device in the ActiveScanResults
 *                              array, if a predefined device is targeted. If the 
 *                              value of ActiveScanIndex is 0xFF, the protocol stack will
 *                              try to establish a connection with any device.
 *      BYTE Mode - The mode to establish a connection. This parameter is generally valid in
 *                  a network protocol. The possible modes are:
 *                  * CONN_MODE_DIRECT      Establish a connection without radio range.
 *                  * CONN_MODE_INDIRECT    Establish a virtual connection with a device 
 *                                          that may be in or out of the radio range. This
 *                                          mode sometimes is called cluster socket, which
 *                                          is only valid for network protocol. The PAN 
 *                                          Coordinator will be involved to establish a 
 *                                          virtual indirect socket connection.
 *                  
 * Returns: 
 *      The index of the peer device on the connection table.
 *
 * Example:
 *      <code>
 *      // Establish one or more connections with any device
 *      PeerIndex = MiApp_EstablishConnection(0xFF, CONN_MODE_DIRECT);
 *      </code>
 *
 * Remarks:    
 *      If more than one connections have been established through this function call, the
 *      return value points to the index of one of the peer devices.
 *
 *****************************************************************************************/  
#define MAX_ASSOCIATION_RETRIES 3
volatile BOOL JoiningNetwork = FALSE;  // ? Track if device is trying to join
//BYTE MiApp_EstablishConnection(INPUT BYTE ActiveScanIndex, INPUT BYTE Mode) {
//    BYTE retry = CONNECTION_RETRY_TIMES;
//    BYTE i, j;
//    BYTE attempt;
//    MIWI_TICK t1, t2;
////    uint32_t selected_channels;
//
//    JoiningNetwork = TRUE;
//    if (Mode == CONN_MODE_INDIRECT) {
//        #if defined(ENABLE_SLEEP)
//            t1 = MiWi_TickGet();
//        #endif
//        OpenSocket();
//        while (openSocketInfo.status.bits.requestIsOpen) {
//            if (MiApp_MessageAvailable()) {
//                MiApp_DiscardMessage();
//            }
//            MiWiPROTasks(); // Ensure network tasks continue
//
//            #if defined(ENABLE_SLEEP) && defined(NWK_ROLE_END_DEVICE)
//                t2 = MiWi_TickGet();
//                if (MiWi_TickGetDiff(t2, t1) > OPEN_SOCKET_POLL_INTERVAL) {
//                    CheckForData();
//                    t1.Val = t2.Val;
//                }
//            #endif
//        }
//        if (openSocketInfo.status.bits.matchFound)
//		{
//            JoiningNetwork = FALSE;
//            return openSocketInfo.socketHandle;
//        }
//        JoiningNetwork = FALSE;
//        return 0xFF;
//    }
//
//    else if (Mode == CONN_MODE_DIRECT) {
//        if (ActiveScanIndex == 0xFF) {
//            BYTE bestNetworkIndex = 0xFF;
//            int8_t bestRSSI = -127;
//            // Ensure bit shifting works correctly else shifting operation is abnormal with C18
////            if(currentChannel < 8)
////                selected_channels = 0x0001 << currentChannel;
////            else if(currentChannel < 16)
////                selected_channels = 0x0100 << currentChannel-8;
////            else if(currentChannel < 24)
////                selected_channels = 0x010000 << currentChannel-16;
////            else if(currentChannel < 32)
////                selected_channels = 0x01000000 << currentChannel-24;
//            // Perform Active Scan
////            while ((i = MiApp_SearchConnection(11, ((DWORD)0x00000001) << currentChannel)) == 0) {
//            while ((i = MiApp_SearchConnection(10, ((DWORD)0x00000001) << currentChannel)) == 0) {
////            while ((i = MiApp_SearchConnection(10, selected_channels)) == 0) {
//                if (--retry == 0) {
//                    printf("ERROR: No PAN found after %d attempts.\n", CONNECTION_RETRY_TIMES);
//                    JoiningNetwork = FALSE;
//                    return 0xFF;
//                }
//                printf("Retrying PAN search... %d attempts left\n", retry);
//            }
//            if( i > 0 )
//                bestNetworkIndex = 0;
//            // Select PAN with the best RSSI
//            for (j = 0; j < i; j++) {
//                if (ActiveScanResults[j].RSSIValue > bestRSSI) {  // Ensure correct RSSI field is used
//                    bestRSSI = ActiveScanResults[j].RSSIValue;
//                    bestNetworkIndex = j;
//                }
//            }
//
//            if (bestNetworkIndex != 0xFF) {
//                ActiveScanIndex = bestNetworkIndex;
//                printf("Selected PAN with best RSSI: %d dBm\n", bestRSSI);
//            } else {
//                printf("ERROR: No valid PANs found!\n");
//                JoiningNetwork = FALSE;
//                return 0xFF;
//            }
//        }
//
//        #if defined(IEEE_802_15_4)
//            tempPANID.Val = ActiveScanResults[ActiveScanIndex].PANID.Val;
//            tempShortAddress.v[0] = ActiveScanResults[ActiveScanIndex].Address[0];
//            tempShortAddress.v[1] = ActiveScanResults[ActiveScanIndex].Address[1];
//            myParent = SearchForShortAddress();
//        #else
//            tempPANID.Val = ActiveScanResults[ActiveScanIndex].PANID.Val;
//            for (i = 0; i < MY_ADDRESS_LENGTH; i++) {
//                tempLongAddress[i] = ActiveScanResults[ActiveScanIndex].Address[i];
//            }
//            myParent = SearchForLongAddress();
//        #endif
//
//        if (myParent == 0xFF) {
//            if ((myParent = findNextNetworkEntry()) == 0xFF) {
//                JoiningNetwork = FALSE;
//                return 0xFF;
//            }
//        }
//
//        // Update Connection Table
//        ConnectionTable[myParent].status.Val = 0;
//        ConnectionTable[myParent].PANID.Val = ActiveScanResults[ActiveScanIndex].PANID.Val;
//        #if defined(IEEE_802_15_4)
//            ConnectionTable[myParent].AltAddress.v[0] = ActiveScanResults[ActiveScanIndex].Address[0];
//            ConnectionTable[myParent].AltAddress.v[1] = ActiveScanResults[ActiveScanIndex].Address[1];
//            ConnectionTable[myParent].status.bits.shortAddressValid = 1;
//        #else
//            for (i = 0; i < MY_ADDRESS_LENGTH; i++)
//			{
//                ConnectionTable[myParent].Address[i] = ActiveScanResults[ActiveScanIndex].Address[i];
//            }
//            ConnectionTable[myParent].status.bits.longAddressValid = 1;
//        #endif
//        #if ADDITIONAL_NODE_ID_SIZE > 0
//            for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
//            {
//                ConnectionTable[myParent].PeerInfo[i] = ActiveScanResults[ActiveScanIndex].PeerInfo[i];
//            }
//        #endif
//
//        ConnectionTable[myParent].status.bits.directConnection = 1;
//        ConnectionTable[myParent].status.bits.isFamily = 1;
//        ConnectionTable[myParent].status.bits.RXOnWhenIdle = 1;
//
//        MiApp_SetChannel(ActiveScanResults[ActiveScanIndex].Channel);
//
//        /* Program the PANID to the attempted network */
//        myPANID.Val = ConnectionTable[myParent].PANID.Val;
//        tempShortAddress.Val = 0xFFFF;
//        MiMAC_SetAltAddress(tempShortAddress.v, myPANID.v);
//
//        // Attempt PAN Association
//        attempt = 0;
//        while (attempt < MAX_ASSOCIATION_RETRIES) {
//            printf("Attempting PAN association... (Attempt %d)\n", attempt + 1);
//
//            /* Prepare and send MAC Association Request */
//            MAC_FlushTx();
//            MiApp_WriteData(MAC_COMMAND_ASSOCIATION_REQUEST);
//            MiApp_WriteData(MiWiPROCapacityInfo.Val);
//
//            #if ADDITIONAL_NODE_ID_SIZE > 0
//                for (i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++) {
//                    MiApp_WriteData(AdditionalNodeID[i]);
//                }
//            #endif
//
//            #if defined(IEEE_802_15_4)
//                SendMACPacket(ConnectionTable[myParent].PANID.v, ConnectionTable[myParent].AltAddress.v, PACKET_TYPE_COMMAND, MSK_ALT_DST_ADDR);
//            #else
//                SendMACPacket(ConnectionTable[myParent].Address, PACKET_TYPE_COMMAND);
//            #endif
//
//            t1 = MiWi_TickGet();
//            while (ConnectionTable[myParent].status.bits.FinishJoin == 0) {
//                if (MiApp_MessageAvailable()) {
//                    printf("Processing join response...\n");
//                    MiApp_DiscardMessage();
//                }
//
//                MiWiPROTasks();  // Process background tasks
//
//                t2 = MiWi_TickGet();
//                if (MiWi_TickGetDiff(t2, t1) > ONE_SECOND) {
//                    printf("ERROR: Join timeout, retrying...\n");
//                    attempt++;
//                    break;
//                }
//            }
//
//            if (ConnectionTable[myParent].status.bits.FinishJoin) {
//                printf("Successfully joined PAN!\n");
//                break;
//            }
//        }
//
//        if (attempt == MAX_ASSOCIATION_RETRIES) {
//            printf("ERROR: Failed to join PAN after %d attempts.\n", MAX_ASSOCIATION_RETRIES);
//            JoiningNetwork = FALSE;
//            return 0xFF;
//        }
//
//        #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP) && defined(ENABLE_INDIRECT_MESSAGE)
//            TimeSyncTick = MiWi_TickGet();
//            printf("Time synchronization updated successfully!\n");
//        #endif
//        JoiningNetwork = FALSE;
//        return myParent;
//    }
//    JoiningNetwork = FALSE;
//    return 0xFF;
//}

BYTE    MiApp_EstablishConnection(INPUT BYTE ActiveScanIndex, INPUT BYTE Mode)
{
    BYTE retry = CONNECTION_RETRY_TIMES;
    BYTE i, j;
//    BYTE targetIndex;
    MIWI_TICK t1, t2;
	BYTE bestNetworkIndex = 0xFF;
	BYTE bestRSSI = -127;
#ifdef MIWI_PRO_ASYNC_TX
    if (activeScan.associating || activeScan.status == MIWI_SCAN_BUSY) return 0xFF;
    activeScan.status = MIWI_SCAN_IDLE;
#endif

    if( Mode == CONN_MODE_INDIRECT )
    {
        #if defined(ENABLE_SLEEP)
            t1 = MiWi_TickGet();
        #endif
        OpenSocket();
        while(openSocketInfo.status.bits.requestIsOpen)
        {
            if( MiApp_MessageAvailable())
            {
                MiApp_DiscardMessage();
            }            
            //MiWiPROTasks();
            #if defined(ENABLE_SLEEP) && defined(NWK_ROLE_END_DEVICE)
                t2 = MiWi_TickGet();
                if( MiWi_TickGetDiff(t2, t1) > OPEN_SOCKET_POLL_INTERVAL )
                {
                    CheckForData();
                    t1.Val = t2.Val;
                }
            #endif
        }
        if( openSocketInfo.status.bits.matchFound )
        {
            return openSocketInfo.socketHandle;
        }
        return 0xFF;
    }
    else if( Mode == CONN_MODE_DIRECT)
    {
        if( ActiveScanIndex == 0xFF )
        {
//            while( i = MiApp_SearchConnection(10, ((DWORD)0x00000001)<<currentChannel) == 0 )
            while( (i = MiApp_SearchConnection(11, ((DWORD)0x00000001) << currentChannel)) == 0 )
            {
                if( --retry == 0 )
                {
//                    printf("ERROR: No PAN found after %d attempts.\n", CONNECTION_RETRY_TIMES);
                    return 0xFF;
                }
//                printf("Retrying PAN search... %d attempts left\n", retry);
            }
            ActiveScanIndex = 0;
                
            // Select PAN with best RSSI
            for ( j = 0; j < i; j++) {
                if (ActiveScanResults[j].RSSIValue > bestRSSI) {
                    bestRSSI = ActiveScanResults[j].RSSIValue;
                    bestNetworkIndex = j;
        }
            }
        
            if (bestNetworkIndex != 0xFF) {
                ActiveScanIndex = bestNetworkIndex;
//                printf("Selected PAN with best RSSI: %d dBm\n", bestRSSI);
            } else {
//                printf("ERROR: No valid PANs found!\n");
                return 0xFF;
            }

        }

        #if defined(IEEE_802_15_4)
            tempPANID.Val = ActiveScanResults[ActiveScanIndex].PANID.Val;
            tempShortAddress.v[0] = ActiveScanResults[ActiveScanIndex].Address[0];
            tempShortAddress.v[1] = ActiveScanResults[ActiveScanIndex].Address[1];
            myParent = SearchForShortAddress();
        #else
            tempPANID.Val = ActiveScanResults[ActiveScanIndex].PANID.Val;
            for(i = 0; i < MY_ADDRESS_LENGTH; i++)
            {
                tempLongAddress[i] = ActiveScanResults[ActiveScanIndex].Address[i];
            }    
            myParent = SearchForLongAddress();
        #endif
        
        if( myParent == 0xFF )
        {
            if( (myParent = findNextNetworkEntry()) == 0xFF )
            {
                return 0xFF;
            }
        }        

        ConnectionTable[myParent].status.Val = 0;
        ConnectionTable[myParent].PANID.Val = ActiveScanResults[ActiveScanIndex].PANID.Val;
        #if defined(IEEE_802_15_4)
            ConnectionTable[myParent].AltAddress.v[0] = ActiveScanResults[ActiveScanIndex].Address[0];
            ConnectionTable[myParent].AltAddress.v[1] = ActiveScanResults[ActiveScanIndex].Address[1];
            ConnectionTable[myParent].status.bits.shortAddressValid = 1;
        #else
            for(i = 0; i < MY_ADDRESS_LENGTH; i++)
            {
                ConnectionTable[myParent].Address[i] = ActiveScanResults[ActiveScanIndex].Address[i];
            }
            ConnectionTable[myParent].status.bits.longAddressValid = 1;
        #endif
        #if ADDITIONAL_NODE_ID_SIZE > 0
            for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
            {
                ConnectionTable[myParent].PeerInfo[i] = ActiveScanResults[ActiveScanIndex].PeerInfo[i];
            }
        #endif
        
        ConnectionTable[myParent].status.bits.directConnection = 1;
        ConnectionTable[myParent].status.bits.isFamily = 1;
        ConnectionTable[myParent].status.bits.RXOnWhenIdle = 1;
        
        MiApp_SetChannel(ActiveScanResults[ActiveScanIndex].Channel);
        
        /* Program the PANID to the attempted network */
        myPANID.Val = ConnectionTable[myParent].PANID.Val;
        tempShortAddress.Val = 0xFFFF;
        MiMAC_SetAltAddress(tempShortAddress.v, myPANID.v);
        
    
        MAC_FlushTx();
        MiApp_WriteData(MAC_COMMAND_ASSOCIATION_REQUEST);   
        MiApp_WriteData(MiWiPROCapacityInfo.Val);
        #if ADDITIONAL_NODE_ID_SIZE > 0
            for(i = 0; i < ADDITIONAL_NODE_ID_SIZE; i++)
            {
                MiApp_WriteData(AdditionalNodeID[i]);
            }
        #endif
        
        #if defined(IEEE_802_15_4)
            SendMACPacket(ConnectionTable[myParent].PANID.v, ConnectionTable[myParent].AltAddress.v, PACKET_TYPE_COMMAND, MSK_ALT_DST_ADDR);
        #else
            SendMACPacket(ConnectionTable[myParent].Address, PACKET_TYPE_COMMAND);
        #endif
        
        t1 = MiWi_TickGet();
#ifdef MIWI_PRO_ASYNC_TX
        legacyJoining = TRUE;
#endif
        while(myParent < CONNECTION_SIZE && !ConnectionTable[myParent].status.bits.FinishJoin)
        {
            if( MiApp_MessageAvailable())
            {
                MiApp_DiscardMessage();
            }            
            //MiWiPROTasks();
            t2 = MiWi_TickGet();
            if( MiWi_TickGetDiff(t2, t1) > ONE_SECOND )
            {
                break;
            }
        }
#ifdef MIWI_PRO_ASYNC_TX
        legacyJoining = FALSE;
#endif
        if (myParent >= CONNECTION_SIZE || !ConnectionTable[myParent].status.bits.FinishJoin)
            return 0xFF;

        #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP) && defined(ENABLE_INDIRECT_MESSAGE)
            TimeSyncTick = MiWi_TickGet();
        #endif
        
//        FamilyTree[myShortAddress.v[1]] = ConnectionTable[myParent].AltAddress.v[1];
//        targetIndex = ConnectionTable[myParent].AltAddress.v[1];  // assume 0x00
//        RoutingTable[targetIndex / 8] |= (1 << (targetIndex % 8));

        return myParent;
    }
    return 0xFF;
}

BOOL MiApp_MessageAvailable(void)
{
    MiWiPROTasks();

    return MiWiPROStateMachine.bits.RxHasUserData;
}
    
void MiApp_DiscardMessage(void)
{
    MiWiPROStateMachine.bits.RxHasUserData = 0;
    MiMAC_DiscardPacket();    
}    
    


/************************************************************************************
 * Function:
 *      BOOL MiApp_BroadcastPacket(BOOL SecEn )
 *
 * Summary:
 *      This function broadcast a message in the TxBuffer.
 *
 * Description:        
 *      This is the primary user interface function for the application layer to 
 *      broadcast a message. The application payload is filled in the global char
 *      array TxBuffer.
 *
 * PreCondition:    
 *      Protocol initialization has been done. 
 *
 * Parameters:           
 *      BOOL SecEn -    The boolean indicates if the application payload needs to be
 *                      secured before transmission.
 *
 * Returns: 
 *      A boolean to indicates if the broadcast procedure is succcessful.
 *
 * Example:
 *      <code>
 *      // Secure and then broadcast the message stored in TxBuffer
 *      MiApp_BroadcastPacket(TRUE);
 *      </code>
 *
 * Remarks:    
 *      None
 *
 *****************************************************************************************/ 
BOOL MiApp_BroadcastPacket( INPUT BOOL SecEn )   
{
    return MultiCast(BROADCAST_TO_ALL, SecEn);
}


BOOL MultiCast( INPUT BYTE MultiCastMode, INPUT BOOL SecEn )
{
    TxBuffer[0] = defaultHops;
    TxBuffer[1] = 0x02;
    TxBuffer[2] = myPANID.v[0];
    TxBuffer[3] = myPANID.v[1];
    switch( MultiCastMode )
    {
        case BROADCAST_TO_ALL:
            TxBuffer[4] = 0xFF;
            break;
        
        case MULTICAST_TO_FFDS:
            TxBuffer[4] = 0xFE;
            break;
            
        case MULTICAST_TO_COORDINATORS:
            TxBuffer[4] = 0xFD;
            break;
            
        default:
            return FALSE;
    }    
    TxBuffer[5] = 0xFF;
    TxBuffer[6] = myPANID.v[0];
    TxBuffer[7] = myPANID.v[1];
    TxBuffer[8] = myShortAddress.v[0];
    TxBuffer[9] = myShortAddress.v[1];
    TxBuffer[10] = MiWiPROSeqNum++;
    
    #if defined(ENABLE_INDIRECT_MESSAGE) && defined(NWK_ROLE_COORDINATOR)
        if( MultiCastMode == BROADCAST_TO_ALL )
        {
            BYTE i;
            
            for(i = 0; i < CONNECTION_SIZE; i++)
            {
                if( ConnectionTable[i].status.bits.isValid && ConnectionTable[i].status.bits.RXOnWhenIdle == 0 )
                {
                    break;
                }     
            }
            
            if( i < CONNECTION_SIZE )
            {
                #if defined(IEEE_802_15_4)
                    SaveIndirectMessage(TRUE, myPANID, NULL, FALSE, SecEn);
//                    SaveIndirectMessage(TRUE, myPANID, &ConnectionTable[i].Address, FALSE, SecEn);
                #else
                    SaveIndirectMessage(TRUE, NULL, FALSE, SecEn);
                #endif
            }
        }    
    #endif
        
    #if defined(ENABLE_ENHANCED_DATA_REQUEST) && defined(ENABLE_SLEEP)
        if( MiWiPROStateMachine.bits.Sleeping )
        {
            if( SecEn )
            {
                TxBuffer[1] |= 1;
            }    
            return TRUE;
        }    
    #endif
    
    MTP.flags.Val = 0;
    MTP.flags.bits.broadcast = 1;
    MTP.flags.bits.secEn = SecEn;

        
    #if defined(IEEE_802_15_4)
        MTP.altSrcAddr = TRUE;
        MTP.DestPANID.Val = myPANID.Val;
    #else
        if(MultiCastMode == MULTICAST_TO_COORDINATORS)
        {
            MTP.flags.bits.sourcePrsnt = 1;
        }    
    #endif    

    return MiMAC_SendPacket(MTP, TxBuffer, TxData);    
}    

void MiApp_WriteDataBuffer(const BYTE *buf, BYTE len)
{
    BYTE i;
    for (i = 0; i < len; i++)
        TxBuffer[TxData++] = buf[i];
}

/************************************************************************************
 * Function:
 *      BOOL MiApp_UnicastConnection(BYTE ConnectionIndex, BOOL SecEn)
 *
 * Summary:
 *      This function unicast a message in the TxBuffer to the device with the input 
 *      ConnectionIndex in the connection table. 
 *
 * Description:        
 *      This is one of the primary user interface functions for the application layer to 
 *      unicast a message. The destination device is in the connection table specified by 
 *      the input parameter ConnectionIndex. The application payload is filled in the 
 *      global char array TxBuffer.
 *
 * PreCondition:    
 *      Protocol initialization has been done. The input parameter ConnectionIndex points to
 *      a valid peer device in the connection table.
 *
 * Parameters: 
 *      BYTE ConnectionIndex -  The index of the destination device in the connection table.          
 *      BOOL SecEn -    The boolean indicates if the application payload needs to be
 *                      secured before transmission.
 *
 * Returns: 
 *      A boolean to indicates if the unicast procedure is succcessful.
 *
 * Example:
 *      <code>
 *      // Secure and then unicast the message stored in TxBuffer to the first device in 
 *      // the connection table
 *      MiApp_UnicastConnection(0, TRUE);
 *      </code>
 *
 * Remarks:    
 *      None
 *
 *****************************************************************************************/  
#ifdef MIWI_PRO_ASYNC_TX
/* Existing direct-only API retains its original eligibility contract. */
static BOOL AsyncPeerValid(BYTE index)
{
    return index < CONNECTION_SIZE &&
        role == ROLE_PAN_COORDINATOR &&
        MiWiPROStateMachine.bits.memberOfNetwork &&
        ConnectionTable[index].status.bits.isValid &&
        ConnectionTable[index].status.bits.shortAddressValid &&
        ConnectionTable[index].PANID.Val == myPANID.Val &&
        ConnectionTable[index].AltAddress.v[1] < NUM_COORDINATOR &&
        ConnectionTable[index].AltAddress.v[0] != 0x80 &&
        ConnectionTable[index].AltAddress.Val != myShortAddress.Val;
}

BOOL MiWiPRO_CanQueueDirect(BYTE index)
{
    return AsyncPeerValid(index) &&
        ConnectionTable[index].status.bits.isFamily &&
        ConnectionTable[index].AltAddress.v[1] == myShortAddress.v[1] &&
        ConnectionTable[index].AltAddress.v[0] < 0x80;
}

static BOOL AsyncPeerMatches(DIRECT_TX_ENTRY *entry)
{
    return AsyncPeerValid(entry->connectionIndex) &&
        ConnectionTable[entry->connectionIndex].AltAddress.Val == entry->address.Val &&
        memcmp(ConnectionTable[entry->connectionIndex].Address, entry->peerEui,
               MY_ADDRESS_LENGTH) == 0 &&
        entry->pan.Val == myPANID.Val && entry->localAddress.Val == myShortAddress.Val;
}

BOOL MiWiPRO_QueueUnicast(BYTE index, BOOL secure, const BYTE *payload, BYTE length)
{
    DIRECT_TX_ENTRY *entry;
    BYTE i;
#if defined(ENABLE_INDIRECT_MESSAGE)
    BYTE reserved, pos;
#endif
    if (!AsyncPeerValid(index) || payload == NULL ||
        length == 0 || length > TX_BUFFER_SIZE || directCount == MIWI_ASYNC_TX_DEPTH)
    {
        ++directStats.rejected;
        return FALSE;
    }
    /* Local destinations must be actual children; 0x80 is reserved. */
    if (ConnectionTable[index].AltAddress.v[1] == myShortAddress.v[1] &&
        (!ConnectionTable[index].status.bits.isFamily ||
         ConnectionTable[index].AltAddress.v[0] == 0x80))
    {
        ++directStats.rejected;
        return FALSE;
    }
#if !defined(ENABLE_INDIRECT_MESSAGE)
    if (ConnectionTable[index].AltAddress.v[0] > 0x80 &&
        ConnectionTable[index].AltAddress.v[1] == myShortAddress.v[1])
    {
        ++directStats.rejected;
        return FALSE;
    }
#endif
#if defined(ENABLE_INDIRECT_MESSAGE)
    if (ConnectionTable[index].AltAddress.v[1] == myShortAddress.v[1] &&
        ConnectionTable[index].AltAddress.v[0] > 0x80)
    {
        reserved = 0;
        for (i = 0; i < INDIRECT_MESSAGE_SIZE; ++i)
            if (indirectMessages[i].flags.bits.isValid)
                ++reserved;
        pos = directHead;
        for (i = 0; i < directCount; ++i)
        {
            if (directTx[pos].address.v[1] == myShortAddress.v[1] &&
                directTx[pos].address.v[0] > 0x80)
                ++reserved;
            if (++pos == MIWI_ASYNC_TX_DEPTH)
                pos = 0;
        }
        if (reserved >= INDIRECT_MESSAGE_SIZE)
        {
            ++directStats.indirectFull;
            ++directStats.rejected;
            return FALSE;
        }
    }
#endif
    entry = &directTx[directTail];
    entry->connectionIndex = index;
    entry->retries = 0;
    entry->routeHop = 0xFF;
    entry->pan.Val = myPANID.Val;
    entry->address.Val = ConnectionTable[index].AltAddress.Val;
    entry->localAddress.Val = myShortAddress.Val;
    memcpy(entry->peerEui, ConnectionTable[index].Address, MY_ADDRESS_LENGTH);
    entry->secure = secure;
    entry->length = length;
    for (i = 0; i < length; ++i)
        entry->payload[i] = payload[i];
    if (++directTail == MIWI_ASYNC_TX_DEPTH)
        directTail = 0;
    ++directCount;
    ++directStats.queuedTotal;
    if (directCount > directStats.peak)
        directStats.peak = directCount;
    return TRUE;
}

BOOL MiWiPRO_QueueDirect(BYTE index, BOOL secure, const BYTE *payload, BYTE length)
{
    if (!MiWiPRO_CanQueueDirect(index))
    {
        ++directStats.rejected;
        return FALSE;
    }
    return MiWiPRO_QueueUnicast(index, secure, payload, length);
}

BOOL MiWiPRO_PopAsyncMacInfo(MIWI_ASYNC_MAC_INFO *out)
{
    if (!out || !macCount)
        return FALSE;
    *out = macHistory[macOldest];
    macOldest = (macOldest + 1u) % MIWI_ASYNC_TX_DEPTH;
    --macCount;
    return TRUE;
}

DWORD MiWiPRO_AsyncMacDrops(void)
{
    return macDrops;
}

/* Both MAC owners call this before releasing the driver's async latch.
 * A slow reader loses the oldest diagnostic without blocking radio traffic. */
static BYTE RecordAsyncMac(BYTE result, BYTE path, BYTE index, BYTE sequence,
                           WORD destination, WORD nextHop)
{
    MRF24J40_TX_SNAPSHOT sample;
    MIWI_ASYNC_MAC_INFO *info;
    if (macCount == MIWI_ASYNC_TX_DEPTH)
    {
        macOldest = (macOldest + 1u) % MIWI_ASYNC_TX_DEPTH;
        --macCount;
        ++macDrops;
    }
    info = &macHistory[(macOldest + macCount) % MIWI_ASYNC_TX_DEPTH];
    info->macResult = (BYTE)MRF24J40_GetTxDiagnostics(TRUE, &sample);
    info->txStatus = sample.txStatus;
    info->retryCount = sample.retryCount;
    info->radioResult = result;
    info->path = path;
    info->connectionIndex = index;
    info->sequence = sequence;
    info->destination = destination;
    info->nextHop = nextHop;
    ++macCount;
    return info->macResult;
}

/* Only a likely missing hop ACK contributes to route eviction. */
static void AsyncRouteFailure(BYTE hop)
{
    BYTE i;
    if (hop >= NUM_COORDINATOR)
        return;
    if (RouterFailures[hop] < MAX_ROUTING_FAILURE)
        ++RouterFailures[hop];
    if (RouterFailures[hop] >= MAX_ROUTING_FAILURE)
    {
        ++directStats.routeInvalidated;
        RouterFailures[hop] = 0;
        RoutingTable[hop/8] &= (BYTE)~(1u << (hop % 8));
        for (i = 0; i < NUM_COORDINATOR/8; ++i)
            NeighborRoutingTable[hop][i] = 0;
        MiWiPRONVMStatus.bits.saveRoutingTable = 1;
        MiWiPRONVMStatus.bits.saveNeighborTable = 1;
        MiWiPROStatus.bits.COMM_ROUTING_TABLE = ROUTING_TABLE_BROADCAST;
        backgroundTaskTick = MiWi_TickGet();
    }
}

#if defined(ENABLE_INDIRECT_MESSAGE)
static BOOL AsyncIndirectStore(DIRECT_TX_ENTRY *entry)
{
    BYTE i;
    INDIRECT_MESSAGE *message;
    for (i = 0; i < INDIRECT_MESSAGE_SIZE; ++i)
    {
        message = &indirectMessages[i];
        if (!message->flags.bits.isValid)
        {
            message->flags.Val = 0;
            message->flags.bits.isAltAddr = 1;
            message->flags.bits.isSecured = entry->secure;
            message->DestPANID.Val = entry->pan.Val;
            memcpy(message->DestAddress, entry->address.v, 2);
            message->PayLoadSize = entry->length + MIWI_PRO_HEADER_LEN;
            memcpy(message->PayLoad, directFrame, message->PayLoadSize);
            message->TickStart = MiWi_TickGet();
            asyncIndirectPeer[i] = entry->connectionIndex;
            memcpy(asyncIndirectEui[i], entry->peerEui, MY_ADDRESS_LENGTH);
            asyncIndirectOwned[i] = TRUE;
            message->flags.bits.isValid = 1;
            ++directStats.indirectStored;
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL AsyncIndirectValid(BYTE slot)
{
    BYTE peer;
    INDIRECT_MESSAGE *message;
    peer = asyncIndirectPeer[slot];
    message = &indirectMessages[slot];
    return asyncIndirectOwned[slot] && message->flags.bits.isValid &&
        AsyncPeerValid(peer) && ConnectionTable[peer].status.bits.isFamily &&
        ConnectionTable[peer].AltAddress.v[1] == myShortAddress.v[1] &&
        ConnectionTable[peer].AltAddress.v[0] > 0x80 &&
        message->DestPANID.Val == myPANID.Val &&
        memcmp(message->DestAddress, ConnectionTable[peer].AltAddress.v, 2) == 0 &&
        memcmp(asyncIndirectEui[slot], ConnectionTable[peer].Address, MY_ADDRESS_LENGTH) == 0 &&
        message->PayLoad[8] == myShortAddress.v[0] &&
        message->PayLoad[9] == myShortAddress.v[1];
}

static void AsyncIndirectClear(BYTE slot)
{
    indirectMessages[slot].flags.Val = 0;
    asyncIndirectOwned[slot] = FALSE;
}

/* Called from the existing data-request path after the legacy time-sync
 * prefix has been prepared. Never retain a pointer into the RX bank. */
static BOOL AsyncIndirectPoll(BYTE index, BYTE packetType)
{
    BYTE i, selected;
    MIWI_TICK now;
    selected = 0xFF;
    now = MiWi_TickGet();
    for (i = 0; i < INDIRECT_MESSAGE_SIZE; ++i)
    {
        if (!asyncIndirectOwned[i] || asyncIndirectPeer[i] != index)
            continue;
        if (i == asyncIndirectActive)
            return TRUE;
        if (!AsyncIndirectValid(i) ||
            MiWi_TickGetDiff(now, indirectMessages[i].TickStart) > INDIRECT_MESSAGE_TIMEOUT)
        {
            if (asyncIndirectPending == i)
                asyncIndirectPending = 0xFF;
            AsyncIndirectClear(i);
            ++directStats.indirectExpired;
            continue;
        }
        if (selected == 0xFF ||
            MiWi_TickGetDiff(now, indirectMessages[i].TickStart) >
            MiWi_TickGetDiff(now, indirectMessages[selected].TickStart))
            selected = i;
    }
    if (selected == 0xFF)
        return FALSE;
    /* One pending poll snapshot; a different child's outstanding window
     * is not overwritten. The unserved child can poll again. */
    if (asyncIndirectPending != 0xFF && asyncIndirectPending != selected)
    {
        ++directStats.indirectDeferred;
        return TRUE;
    }
    asyncIndirectPending = selected;
    asyncIndirectPollTick = now;
    asyncIndirectType = packetType;
    if (TxData > 5)
    {
        asyncIndirectPending = 0xFF;
        ++directStats.indirectDeferred;
        return TRUE;
    }
    asyncIndirectLength = TxData;
    memcpy(asyncIndirectFrame, TxBuffer, TxData);
    memcpy(asyncIndirectFrame + TxData, indirectMessages[selected].PayLoad,
           indirectMessages[selected].PayLoadSize);
    asyncIndirectLength += indirectMessages[selected].PayLoadSize;
    return TRUE;
}

/* Separate poll mailbox shares the same MAC owner. Sleep traffic does not
 * occupy the ordinary FIFO while the child is asleep. */
static BOOL AsyncIndirectTask(void)
{
    BYTE slot, result;
    INDIRECT_MESSAGE *message;
    if (asyncIndirectActive != 0xFF)
    {
        result = MRF24J40_PollTx();
        if (result == MRF_TX_PENDING)
            return TRUE;
        slot = asyncIndirectActive;
        message = &indirectMessages[slot];
        {
            WORD_VAL child;
            memcpy(child.v, message->DestAddress, 2);
            RecordAsyncMac(result, MIWI_MAC_INDIRECT, asyncIndirectPeer[slot],
                           message->PayLoad[10], child.Val, child.Val);
        }
        MRF24J40_ReleaseTx();
        asyncIndirectActive = 0xFF;
        if (result == MRF_TX_OK)
        {
            ++directStats.indirectMacOK;
            AsyncIndirectClear(slot);
        }
        else
        {
            ++directStats.indirectMacFailed;
            /* Explicit failure may retry at next poll; uncertain timeout
             * is retired rather than risking a duplicate application command. */
            if (result != MRF_TX_FAILED)
                AsyncIndirectClear(slot);
        }
        return TRUE;
    }
    if (asyncIndirectPending == 0xFF || directState == DIRECT_TX_MAC)
        return FALSE;
    slot = asyncIndirectPending;
    if (!AsyncIndirectValid(slot) ||
        MiWi_TickGetDiff(MiWi_TickGet(), asyncIndirectPollTick) > RFD_DATA_WAIT)
    {
        asyncIndirectPending = 0xFF;
        ++directStats.indirectDeferred;
        return FALSE;
    }
    message = &indirectMessages[slot];
    if (MRF24J40_StartAsyncTx(message->DestAddress, message->DestPANID,
                              message->flags.bits.isSecured, asyncIndirectType,
                              asyncIndirectFrame, asyncIndirectLength))
    {
        asyncIndirectActive = slot;
        asyncIndirectPending = 0xFF;
    }
    return TRUE;
}
#endif

static void DirectTxAdvance(void)
{
    if (++directHead == MIWI_ASYNC_TX_DEPTH)
        directHead = 0;
    --directCount;
    directState = DIRECT_TX_IDLE;
    directAckSeen = FALSE;
    directStartWaiting = FALSE;
}

/* Called from the cooperative application loop, never from the ISR.
 * Each invocation makes bounded progress; no software ACK wait loop. */
void MiWiPRO_DirectTxTask(void)
{
    DIRECT_TX_ENTRY *entry;
    BYTE i, result, macResult;
    WORD_VAL nextHop;

#if defined(ENABLE_INDIRECT_MESSAGE)
    if (AsyncIndirectTask())
        return;
#endif
    if (directCount == 0)
        return;
    entry = &directTx[directHead];
    if (directState == DIRECT_TX_MAC)
    {
        result = MRF24J40_PollTx();
        if (result == MRF_TX_PENDING)
            return;
        nextHop.Val = entry->address.Val;
        if (entry->routeHop < NUM_COORDINATOR)
        {
            nextHop.v[0] = 0;
            nextHop.v[1] = entry->routeHop;
        }
        macResult = RecordAsyncMac(result, entry->routeHop < NUM_COORDINATOR ?
                       MIWI_MAC_ROUTED : MIWI_MAC_DIRECT, entry->connectionIndex,
                       directSequence, entry->address.Val, nextHop.Val);
        MRF24J40_ReleaseTx();
        /* A matching network ACK proves delivery even if the radio missed
         * the lower-layer ACK. Do not retransmit that message. */
        if (directAckRequired && directAckSeen && entry->address.v[0] < 0x80)
        {
            if (entry->routeHop < NUM_COORDINATOR)
                RouterFailures[entry->routeHop] = 0;
            ++directStats.delivered;
            DirectTxAdvance();
            return;
        }
        if (result != MRF_TX_OK)
        {
            if (entry->routeHop < NUM_COORDINATOR)
            {
                if (result == MRF_TX_FAILED && macResult == MRF_MAC_NO_ACK_LIKELY)
                    AsyncRouteFailure(entry->routeHop);
                else
                    ++directStats.routeFailuresIgnored;
            }
            /* Hardware already retries. Permit one additional attempt on
             * explicit MAC failure, but never retry uncertain ACK timeouts. */
            if (result == MRF_TX_FAILED && entry->retries < MIWI_ASYNC_TX_MAC_RETRIES)
            {
                ++entry->retries;
                ++directStats.retries;
                directState = DIRECT_TX_IDLE;
                directAckSeen = FALSE;
                directStartWaiting = FALSE;
                return;
            }
            if (result == MRF_TX_TIMEOUT)
                ++directStats.macTimeout;
            else
                ++directStats.macFailed;
            DirectTxAdvance();
            return;
        }
        if (entry->routeHop < NUM_COORDINATOR)
            RouterFailures[entry->routeHop] = 0;
        if (entry->address.v[0] > 0x80)
        {
            ++directStats.routedSleepHopOK;
            DirectTxAdvance();
            return;
        }
        if (!directAckRequired)
        {
            if (entry->routeHop < NUM_COORDINATOR)
                ++directStats.routedHopOK;
            else
                ++directStats.delivered;
            DirectTxAdvance();
            return;
        }
        directState = DIRECT_TX_ACK;
        directAckStart = MiWi_TickGet();
    }
    if (directState == DIRECT_TX_ACK)
    {
        if (directAckSeen)
        {
            ++directStats.delivered;
            DirectTxAdvance();
        }
        else if (MiWi_TickGetDiff(MiWi_TickGet(), directAckStart) > MIWI_PRO_ACK_TIMEOUT)
        {
            ++directStats.ackTimeout;
            DirectTxAdvance();
        }
        return;
    }

    /* A queued destination can disappear or be reassigned before sending. */
    if (!AsyncPeerMatches(entry) ||
        (entry->address.v[1] == myShortAddress.v[1] &&
         !ConnectionTable[entry->connectionIndex].status.bits.isFamily))
    {
        ++directStats.stale;
        DirectTxAdvance();
        return;
    }

    directAckRequired = MiWiPROAckRequired && entry->payload[0] != 0;
    directAckSeen = FALSE;
    directSequence = MiWiPROSeqNum;
    directFrame[0] = defaultHops;
    directFrame[1] = directAckRequired ? 0x06 : 0x02;
    directFrame[2] = entry->pan.v[0];
    directFrame[3] = entry->pan.v[1];
    directFrame[4] = entry->address.v[0];
    directFrame[5] = entry->address.v[1];
    directFrame[6] = myPANID.v[0];
    directFrame[7] = myPANID.v[1];
    directFrame[8] = myShortAddress.v[0];
    directFrame[9] = myShortAddress.v[1];
    directFrame[10] = directSequence;
    for (i = 0; i < entry->length; ++i)
        directFrame[MIWI_PRO_HEADER_LEN + i] = entry->payload[i];

    nextHop.Val = entry->address.Val;
    entry->routeHop = 0xFF;
    if (entry->address.v[1] == myShortAddress.v[1])
    {
#if defined(ENABLE_INDIRECT_MESSAGE)
        if (entry->address.v[0] > 0x80)
        {
            if (AsyncIndirectStore(entry))
                ++MiWiPROSeqNum;
            else
                ++directStats.indirectFull;
            DirectTxAdvance();
            return;
        }
#endif
    }
    else
    {
        entry->routeHop = FindRoutingPath(entry->address.v[1]);
        if (entry->routeHop >= NUM_COORDINATOR ||
            entry->routeHop == myShortAddress.v[1] ||
            !(RoutingTable[entry->routeHop/8] & (1u << (entry->routeHop % 8))))
        {
            ++directStats.noRoute;
            DirectTxAdvance();
            return;
        }
        nextHop.v[0] = 0;
        nextHop.v[1] = entry->routeHop;
    }

    if (MRF24J40_StartDirectTx(nextHop.v, entry->pan, entry->secure,
                              directFrame, entry->length + MIWI_PRO_HEADER_LEN))
    {
        ++MiWiPROSeqNum;
        if (entry->routeHop < NUM_COORDINATOR)
            ++directStats.routedStarted;
        directState = DIRECT_TX_MAC;
        directStartWaiting = FALSE;
    }
    else if (!directStartWaiting)
    {
        directStartWaiting = TRUE;
        directStartTick = MiWi_TickGet();
    }
    else if (MiWi_TickGetDiff(MiWi_TickGet(), directStartTick) > MIWI_PRO_ACK_TIMEOUT)
    {
        ++directStats.startTimeout;
        ++directStats.macTimeout;
        DirectTxAdvance();
    }
}

void MiWiPRO_GetDirectTxStats(MIWI_ASYNC_TX_STATS *stats)
{
    *stats = directStats;
    stats->queued = directCount;
    stats->state = directState;
}
#endif

BOOL MiApp_UnicastConnection( INPUT BYTE ConnectionIndex,
                        INPUT BOOL SecEn)
#if defined(MIWI_PRO_ASYNC_TX)
{
    return MiApp_UnicastConnectionEx(ConnectionIndex, SecEn, NULL);
}

BOOL MiApp_UnicastConnectionEx(BYTE ConnectionIndex, BOOL SecEn, MIWI_SYNC_TX_INFO *info)
#endif
{
    BYTE MiWiPROFrameControl;

#if defined(MIWI_PRO_ASYNC_TX)
    if (info)
    {
        memset(info, 0, sizeof(*info));
        info->macResult = MRF_MAC_NO_SAMPLE;
        info->networkResult = MIWI_NET_INVALID_PEER;
    }
    if (ConnectionIndex >= CONNECTION_SIZE) return FALSE;
#endif
    if( ConnectionTable[ConnectionIndex].status.bits.isValid == 0 )
    {
        return FALSE;
    }
#if defined(MIWI_PRO_ASYNC_TX)
    if (info) info->destination = ConnectionTable[ConnectionIndex].AltAddress.Val;
#endif
    if( MiWiPROAckRequired && TxBuffer[MIWI_PRO_HEADER_LEN])
    {
        MiWiPROStateMachine.bits.MiWiPROAckInProgress = 1;
        AcknowledgementSeq = MiWiPROSeqNum;
        AcknowledgementAddr.Val = ConnectionTable[ConnectionIndex].AltAddress.Val;
        MiWiPROFrameControl = 0x06;
    }    
    else
    {
        MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
        MiWiPROFrameControl = 0x02;
    }
        
    TxBuffer[0] = defaultHops;				//number of hops
    TxBuffer[1] = MiWiPROFrameControl;		//Frame Control
    TxBuffer[2] = ConnectionTable[ConnectionIndex].PANID.v[0];			
    TxBuffer[3] = ConnectionTable[ConnectionIndex].PANID.v[1];
    TxBuffer[4] = ConnectionTable[ConnectionIndex].AltAddress.v[0];
    TxBuffer[5] = ConnectionTable[ConnectionIndex].AltAddress.v[1];
    TxBuffer[6] = myPANID.v[0];			//source PANID LSB
    TxBuffer[7] = myPANID.v[1];			//source PANID MSB
    TxBuffer[8] = myShortAddress.v[0];	//source address LSB
    TxBuffer[9] = myShortAddress.v[1];	//source address MSB
    TxBuffer[10] = MiWiPROSeqNum++;			    //sequence number
    
    #if defined(NWK_ROLE_COORDINATOR)
#if defined(MIWI_PRO_ASYNC_TX)
        if (!RouteMessageEx(ConnectionTable[ConnectionIndex].PANID,
                            ConnectionTable[ConnectionIndex].AltAddress, SecEn, info))
#else
        if( FALSE == RouteMessage(ConnectionTable[ConnectionIndex].PANID, ConnectionTable[ConnectionIndex].AltAddress, SecEn) )
#endif
        {
            MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
            return FALSE;
        }
        else if( MiWiPROStateMachine.bits.MiWiPROAckInProgress &&
                 (ConnectionTable[ConnectionIndex].AltAddress.v[0] < 0x80))
        {
            MIWI_TICK t1, t2;
            t1 = MiWi_TickGet();
            while(1)
            {
//                if( MiApp_MessageAvailable())
//                {
//                    MiApp_DiscardMessage();
//                }                
                MiWiPROTasks();
                if( MiWiPROStateMachine.bits.MiWiPROAckInProgress == 0 )
                {   
#if defined(MIWI_PRO_ASYNC_TX)
                    if (info) info->networkResult = MIWI_NET_ACKED;
#endif
                    Nop();
                    return TRUE;
                }    
                t2 = MiWi_TickGet();
                if( MiWi_TickGetDiff(t2, t1) > MIWI_PRO_ACK_TIMEOUT )
                {
                    MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
#if defined(MIWI_PRO_ASYNC_TX)
                    if (info) info->networkResult = MIWI_NET_ACK_TIMEOUT;
#endif
                    return FALSE;
                }    
            }    
        }        
        return TRUE;
    #else
        // for end device, always send the message to its parent
        #if defined(ENABLE_ENHANCED_DATA_REQUEST) && defined(ENABLE_SLEEP)
            if( MiWiPROStateMachine.bits.Sleeping )
            {
                if( SecEn )
                {
                    TxBuffer[1] |= 1;
                }
                return TRUE;
            }    
        #endif
        
        MTP.flags.Val = 0;
        MTP.flags.bits.ackReq = 1;
        MTP.flags.bits.secEn = SecEn;
            
        #if defined(IEEE_802_15_4)
            MTP.altDestAddr = TRUE;
            MTP.altSrcAddr = TRUE;
            MTP.DestAddress = ConnectionTable[myParent].AltAddress.v;
            MTP.DestPANID.Val = ConnectionTable[myParent].PANID.Val;
        #else
            MTP.DestAddress = ConnectionTable[myParent].Address;
        #endif
        
        if( MiMAC_SendPacket(MTP, TxBuffer, TxData) == FALSE )
        {
            MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
            return FALSE;
        }  
        
        if( MiWiPROStateMachine.bits.MiWiPROAckInProgress &&
            (ConnectionTable[ConnectionIndex].AltAddress.v[0] < 0x80) )
        {
            MIWI_TICK t1, t2;
            t1 = MiWi_TickGet();
            while(1)
            {
                if( MiApp_MessageAvailable())
                {
                    MiApp_DiscardMessage();
                }                
                //MiWiPROTasks();
                if( MiWiPROStateMachine.bits.MiWiPROAckInProgress == 0 )
                {
                    return TRUE;
                }    
                t2 = MiWi_TickGet();
                if( MiWi_TickGetDiff(t2, t1) > MIWI_PRO_ACK_TIMEOUT )
                {
                    MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
                    return FALSE;
                }    
            }    
        }
        return TRUE;
    #endif
}                        



BOOL MiApp_UnicastAddress(BYTE *DestAddress, BOOL PermanentAddr, BOOL SecEn)
{
    BYTE handle;
    BYTE i;
    BYTE MiWiPROFrameControl;
    
    if(PermanentAddr == FALSE) 
    {
        tempShortAddress.v[0] = DestAddress[0];
        tempShortAddress.v[1] = DestAddress[1];
        if( tempShortAddress.Val > 0xFFFC )
        {
            switch(tempShortAddress.Val)
            {
                case 0xFFFF:
                    return MultiCast(BROADCAST_TO_ALL, SecEn);
                   
                case 0xFFFE:
                    return MultiCast(MULTICAST_TO_FFDS, SecEn);
                    
                case 0xFFFD:
                    return MultiCast(MULTICAST_TO_COORDINATORS, SecEn);
                    
                default:
                    return FALSE;
            }
        }
    }
    
    
    if( MiWiPROAckRequired && TxBuffer[MIWI_PRO_HEADER_LEN])
    {
        MiWiPROStateMachine.bits.MiWiPROAckInProgress = 1;
        AcknowledgementSeq = MiWiPROSeqNum;
        MiWiPROFrameControl = 0x06;
    } 
    else
    {
        MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
        MiWiPROFrameControl = 0x02;
    }
           
    if( PermanentAddr )
    {
        for(i = 0; i < MY_ADDRESS_LENGTH; i++)
        {
            tempLongAddress[i] = DestAddress[i];
        }
        if( (handle = SearchForLongAddress()) == 0xFF )
        {
DIRECT_LONG_ADDRESS:

            TxBuffer[0] = defaultHops;          //number of hops
            TxBuffer[1] = 0x02;		            //Frame Control
            TxBuffer[2] = 0xFF;			
            TxBuffer[3] = 0xFF;
            TxBuffer[4] = 0xFF;
            TxBuffer[5] = 0xFF;
            TxBuffer[6] = myPANID.v[0];			//source PANID LSB
            TxBuffer[7] = myPANID.v[1];			//source PANID MSB
            TxBuffer[8] = myShortAddress.v[0];	//source address LSB
            TxBuffer[9] = myShortAddress.v[1];	//source address MSB
            TxBuffer[10] = MiWiPROSeqNum++;			    //sequence number

            #if defined(ENABLE_ENHANCED_DATA_REQUEST) && defined(ENABLE_SLEEP)
                if( MiWiPROStateMachine.bits.Sleeping )
                {
                    if( SecEn )
                    {
                        TxBuffer[1] |= 1;
                    }  
                    return TRUE;
                }    
            #endif
            
            MTP.flags.Val = 0;
            MTP.flags.bits.ackReq = 1;
            MTP.flags.bits.secEn = SecEn;   
            MTP.DestAddress = DestAddress;
            
            #if defined(IEEE_802_15_4)
                MTP.altDestAddr = FALSE;
                MTP.altSrcAddr = TRUE;
                MTP.DestPANID.Val = myPANID.Val;
            #endif
            MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
            return MiMAC_SendPacket(MTP, TxBuffer, TxData);
        }
        else
        {
            if( ConnectionTable[handle].status.bits.shortAddressValid == 0 )
            {
                goto DIRECT_LONG_ADDRESS;
            }
            
            if( MiWiPROAckRequired )
            {
                AcknowledgementAddr.Val = ConnectionTable[handle].AltAddress.Val;
            }    
            
            TxBuffer[0] = defaultHops;          //number of hops
            TxBuffer[1] = MiWiPROFrameControl;	    //Frame Control
            TxBuffer[2] = ConnectionTable[handle].PANID.v[0];			
            TxBuffer[3] = ConnectionTable[handle].PANID.v[1];
            TxBuffer[4] = ConnectionTable[handle].AltAddress.v[0];
            TxBuffer[5] = ConnectionTable[handle].AltAddress.v[1];
            TxBuffer[6] = myPANID.v[0];			//source PANID LSB
            TxBuffer[7] = myPANID.v[1];			//source PANID MSB
            TxBuffer[8] = myShortAddress.v[0];	//source address LSB
            TxBuffer[9] = myShortAddress.v[1];	//source address MSB
            TxBuffer[10] = MiWiPROSeqNum++;	    //sequence number
            #if defined(NWK_ROLE_COORDINATOR)
                if( FALSE == RouteMessage(ConnectionTable[handle].PANID, ConnectionTable[handle].AltAddress, SecEn) )
                {
                    MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
                    return FALSE;
                }
                
                if( MiWiPROStateMachine.bits.MiWiPROAckInProgress )
                {
                    MIWI_TICK t1, t2;
                    t1 = MiWi_TickGet();
                    while(1)
                    {
                        if( MiApp_MessageAvailable())
                        {
                            MiApp_DiscardMessage();
                        }                        
                        //MiWiPROTasks();
                        if( MiWiPROStateMachine.bits.MiWiPROAckInProgress == 0 )
                        {
                            return TRUE;
                        }    
                        t2 = MiWi_TickGet();
                        if( MiWi_TickGetDiff(t2, t1) > MIWI_PRO_ACK_TIMEOUT )
                        {
                            MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
                            return FALSE;
                        }    
                    }    
                }
                return TRUE;
            #else
                // for end device, always send data to its parent
                
                #if defined(ENABLE_ENHANCED_DATA_REQUEST) && defined(ENABLE_SLEEP)
                    if( MiWiPROStateMachine.bits.Sleeping )
                    {
                        if( SecEn )
                        {
                            TxBuffer[1] |= 1;
                        }  
                        return TRUE;
                    }    
                #endif
                
                MTP.flags.Val = 0;
                MTP.flags.bits.ackReq = 1;
                MTP.flags.bits.secEn = SecEn;   
                
                #if defined(IEEE_802_15_4)
                    MTP.DestPANID.Val = ConnectionTable[myParent].PANID.Val;
                    MTP.altDestAddr = TRUE;
                    MTP.altSrcAddr = TRUE;
                    MTP.DestAddress = ConnectionTable[myParent].AltAddress.v;
                #else
                    MTP.DestAddress = ConnectionTable[myParent].Address;
                #endif


                if( MiMAC_SendPacket(MTP, TxBuffer, TxData) == FALSE )
                {
                    MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
                    return FALSE;
                }
                    
                if( MiWiPROStateMachine.bits.MiWiPROAckInProgress )
                {
                    MIWI_TICK t1, t2;
                    t1 = MiWi_TickGet();
                    while(1)
                    {
                        if( MiApp_MessageAvailable())
                        {
                            MiApp_DiscardMessage();
                        }                        
                        //MiWiPROTasks();
                        if( MiWiPROStateMachine.bits.MiWiPROAckInProgress == 0 )
                        {
                            return TRUE;
                        }    
                        t2 = MiWi_TickGet();
                        if( MiWi_TickGetDiff(t2, t1) > MIWI_PRO_ACK_TIMEOUT )
                        {
                            MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
                            return FALSE;
                        }    
                    }    
                }
                return TRUE;
            #endif
        }
    }

    TxBuffer[0] = defaultHops;          //number of hops
    TxBuffer[1] = MiWiPROFrameControl;  //Frame Control
    TxBuffer[2] = myPANID.v[0];			
    TxBuffer[3] = myPANID.v[1];
    TxBuffer[4] = DestAddress[0];
    TxBuffer[5] = DestAddress[1];
    TxBuffer[6] = myPANID.v[0];			//source PANID LSB
    TxBuffer[7] = myPANID.v[1];			//source PANID MSB
    TxBuffer[8] = myShortAddress.v[0];	//source address LSB
    TxBuffer[9] = myShortAddress.v[1];	//source address MSB
    TxBuffer[10] = MiWiPROSeqNum++;	    //sequence number
    
    AcknowledgementAddr.v[0] = DestAddress[0];
    AcknowledgementAddr.v[1] = DestAddress[1];
    
    #if defined(NWK_ROLE_COORDINATOR)
        tempShortAddress.v[0] = DestAddress[0];
        tempShortAddress.v[1] = DestAddress[1];
        if( FALSE == RouteMessage(myPANID, tempShortAddress, SecEn) )
        {
            MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
            return FALSE;
        }
        else if( MiWiPROStateMachine.bits.MiWiPROAckInProgress && 
                    (DestAddress[0] < 0x80) )
        {
            MIWI_TICK t1, t2;

            t1 = MiWi_TickGet();
            while(1)
            {
                if( MiApp_MessageAvailable())
                {
                    MiApp_DiscardMessage();
                }                
                //MiWiPROTasks();
                if( MiWiPROStateMachine.bits.MiWiPROAckInProgress == 0 )
                {
                    return TRUE;
                }    
                t2 = MiWi_TickGet();
                if( MiWi_TickGetDiff(t2, t1) > MIWI_PRO_ACK_TIMEOUT )
                {
                    MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
                    return FALSE;
                }    
            }    
        }
        return TRUE;
    #else
        // for end device, always send data to its parent
        
        #if defined(ENABLE_ENHANCED_DATA_REQUEST) && defined(ENABLE_SLEEP)
            if( MiWiPROStateMachine.bits.Sleeping )
            {
                if( SecEn )
                {
                    TxBuffer[1] |= 1;
                }  
                return TRUE;
            }    
        #endif
        
        
        MTP.flags.Val = 0;
        MTP.flags.bits.ackReq = 1;
        MTP.flags.bits.secEn = SecEn;   
        
        #if defined(IEEE_802_15_4)
            MTP.DestPANID.Val = ConnectionTable[myParent].PANID.Val;
            MTP.altDestAddr = TRUE;
            MTP.altSrcAddr = TRUE;
            MTP.DestAddress = ConnectionTable[myParent].AltAddress.v;
        #else
            MTP.DestAddress = ConnectionTable[myParent].Address;
        #endif
        
        
        if( MiMAC_SendPacket(MTP, TxBuffer, TxData) == FALSE )
        {
            MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
            return FALSE;
        }    
        else if( MiWiPROStateMachine.bits.MiWiPROAckInProgress )
        {
            MIWI_TICK t1, t2;
            t1 = MiWi_TickGet();
            while(1)
            {
                if( MiApp_MessageAvailable())
                {
                    MiApp_DiscardMessage();
                }                
                //MiWiPROTasks();
                if( MiWiPROStateMachine.bits.MiWiPROAckInProgress == 0 )
                {
                    return TRUE;
                }    
                t2 = MiWi_TickGet();
                if( MiWi_TickGetDiff(t2, t1) > MIWI_PRO_ACK_TIMEOUT )
                {
                    MiWiPROStateMachine.bits.MiWiPROAckInProgress = 0;
                    return FALSE;
                }    
            }    
        }
        return TRUE;
    #endif
}



BOOL MiApp_StartConnection(BYTE Mode, BYTE ScanDuration, DWORD ChannelMap)
{
    switch(Mode)
    {
        #if defined(NWK_ROLE_COORDINATOR)
            case START_CONN_DIRECT:
                myShortAddress.Val = 0;
                myParent = 0xFF;
                #if MY_PAN_ID == 0xFFFF
                    myPANID.v[0] = TMRL;
                    myPANID.v[1] = TMRL+0x51;
                #else
//                    myPANID.Val = MY_PAN_ID;
                    nvmGetMyPANID(myPANID.v);
                #endif
                MiMAC_SetAltAddress(myShortAddress.v, myPANID.v);
                MiWiPROStateMachine.bits.memberOfNetwork = 1;
                role = ROLE_PAN_COORDINATOR;
                MiWiPROCapacityInfo.bits.Role = role;
                FamilyTree[0] = 0;
                RoutingTable[0] = 0;
                NeighborRoutingTable[0][0] = 0;
//                nvmGetFamilyTree(FamilyTree);
//                nvmGetRoutingTable(RoutingTable);
//                nvmGetNeighborRoutingTable(NeighborRoutingTable);
                #if defined(ENABLE_NETWORK_FREEZER)
                    nvmPutMyShortAddress(myShortAddress.v);
                    nvmPutMyPANID(myPANID.v);
                    nvmPutRole(&role);
                    nvmPutSecurity(&security);
                    nvmPutFamilyTree(FamilyTree);
                    nvmPutRoutingTable(RoutingTable);
                    nvmPutNeighborRoutingTable(NeighborRoutingTable);
                #endif
                #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP) && defined(ENABLE_INDIRECT_MESSAGE)
                    TimeSyncTick = MiWi_TickGet();
                #endif
                return TRUE;
        #endif
            
        case START_CONN_ENERGY_SCN:
            #if defined(ENABLE_ED_SCAN) && defined(NWK_ROLE_COORDINATOR)
            {
                BYTE channel;
                BYTE RSSIValue;
                
                channel = MiApp_NoiseDetection(ChannelMap, ScanDuration, NOISE_DETECT_ENERGY, &RSSIValue);
                MiApp_SetChannel(channel);
                Printf("\r\nStart Wireless Communication on Channel ");
                PrintDec(channel);
                Printf("\r\n");
                MiWiPROStateMachine.bits.memberOfNetwork = 1;
                myShortAddress.Val = 0;
                myParent = 0xFF;
                #if MY_PAN_ID == 0xFFFF
                    myPANID.v[0] = TMRL;
                    myPANID.v[1] = TMRL+0x51;
                #else
                    myPANID.Val = MY_PAN_ID;
                #endif
                MiMAC_SetAltAddress(myShortAddress.v, myPANID.v);
                role = ROLE_PAN_COORDINATOR;
                MiWiPROCapacityInfo.bits.Role = role;

                FamilyTree[0] = 0;
                RoutingTable[0] = 0;
                NeighborRoutingTable[0][0] = 0;
                #if defined(ENABLE_NETWORK_FREEZER)
                    nvmPutMyShortAddress(myShortAddress.v);
                    nvmPutMyPANID(myPANID.v);
                    nvmPutRole(&role);
                    nvmPutFamilyTree(FamilyTree);
                    nvmPutRoutingTable(RoutingTable);
                    nvmPutNeighborRoutingTable(NeighborRoutingTable);
                #endif
                #if defined(ENABLE_TIME_SYNC) && !defined(ENABLE_SLEEP) && defined(ENABLE_INDIRECT_MESSAGE)
                    TimeSyncTick = MiWi_TickGet();
                #endif
                return TRUE;
            }
            #else
                return FALSE;
            #endif
            
        case START_CONN_CS_SCN:
            // Carrier sense scan is not supported for current available transceivers
            return FALSE;         
        
        default:
            break;
    }    
    return FALSE;
}



    #ifdef ENABLE_ED_SCAN
        /************************************************************************************
         * Function:
         *      BYTE MiApp_NoiseDetection(  DWORD ChannelMap, BYTE ScanDuration, 
         *                                  BYTE DetectionMode, BYTE *NoiseLevel)
         *
         * Summary:
         *      This function perform a noise scan and returns the channel with least noise
         *
         * Description:        
         *      This is the primary user interface functions for the application layer to 
         *      perform noise detection on multiple channels.
         *
         * PreCondition:    
         *      Protocol initialization has been done. 
         *
         * Parameters: 
         *      DWORD ChannelMap -  The bit map of channels to perform noise scan. The 32-bit
         *                          double word parameter use one bit to represent corresponding
         *                          channels from 0 to 31. For instance, 0x00000003 represent to 
         *                          scan channel 0 and channel 1. 
         *      BYTE ScanDuration - The maximum time to perform scan on single channel. The
         *                          value is from 5 to 14. The real time to perform scan can
         *                          be calculated in following formula from IEEE 802.15.4 
         *                          specification 
         *                              960 * (2^ScanDuration + 1) * 10^(-6) second
         *      BYTE DetectionMode -    The noise detection mode to perform the scan. The two possible
         *                              scan modes are
         *                              * NOISE_DETECT_ENERGY   Energy detection scan mode
         *                              * NOISE_DETECT_CS       Carrier sense detection scan mode
         *      BYTE *NoiseLevel -  The noise level at the channel with least noise level 
         *
         * Returns: 
         *      The channel that has the lowest noise level
         *
         * Example:
         *      <code>
         *      BYTE NoiseLevel;
         *      OptimalChannel = MiApp_NoiseDetection(0xFFFFFFFF, 10, NOISE_DETECT_ENERGY, &NoiseLevel);
         *      </code>
         *
         * Remarks:    
         *      None
         *
         *****************************************************************************************/
        BYTE MiApp_NoiseDetection(INPUT DWORD ChannelMap, INPUT BYTE ScanDuration, INPUT BYTE DetectionMode, OUTPUT BYTE *RSSIValue)
        {
            BYTE i;
            BYTE OptimalChannel = 0xFF;
            BYTE minRSSI = 0xFF;
            DWORD channelMask = 0x00000001;
            MIWI_TICK t1, t2;
            
            if( DetectionMode != NOISE_DETECT_ENERGY )
            {
                return 0xFF;
            }
            
            ConsolePutROMString((ROM char*)"\r\nEnergy Scan Results:");
            i = 0;
            while( i < 32 )
            {
                #if defined(ENABLE_FREQUENCY_AGILITY)
                    EnergyScanResults[i] = 0xFF;
                #endif
                if( ChannelMap & FULL_CHANNEL_MAP & (channelMask << i) )
                {
                    BYTE RSSIcheck;
                    BYTE maxRSSI = 0;
                    BYTE j, k;
    
                    /* choose appropriate channel */
                    MiApp_SetChannel(i);
                    t2 = MiWi_TickGet();
                    while(1)
                    {
                        RSSIcheck = MiMAC_ChannelAssessment(CHANNEL_ASSESSMENT_ENERGY_DETECT);
                        if( RSSIcheck > maxRSSI )
                        {
                            maxRSSI = RSSIcheck;
                        }
                        
                        t1 = MiWi_TickGet();
                        if( MiWi_TickGetDiff(t1, t2) > ((DWORD)(ScanTime[ScanDuration])) )
                        {
                            // if scan time exceed scan duration, prepare to scan the next channel
                            break;
                        }
                    } 
                    
//                    Printf("\r\nChannel ");
//                    PrintDec(i);
//                    Printf(": ");
                    j = maxRSSI/5;
                    for(k = 0; k < j; k++)
                    {
                        ConsolePut('-');
                    }
//                    Printf(" ");
//                    PrintChar(maxRSSI);
                    
                    #if defined(ENABLE_FREQUENCY_AGILITY)
                        EnergyScanResults[i] = maxRSSI;
                    #endif
                    
                    if( maxRSSI < minRSSI )
                    {
                        minRSSI = maxRSSI;
                        OptimalChannel = i;
                        if( RSSIValue )
                        {
                            *RSSIValue = minRSSI;
                        }   
                    }              
                }  
                i++;
            }        
           
            return OptimalChannel;
        }
       
    #endif


    #if defined(ENABLE_FREQUENCY_AGILITY)
        /********************************************************************************************
         * Function:
         *      BOOL MiApp_ResyncConnection(BYTE ConnectionIndex, DWORD ChannelMap)
         *
         * Summary:
         *      This function tries to resynchronize the lost connection with 
         *      peers, probably due to channel hopping
         *
         * Description:        
         *      This is the primary user interface function for the application to resynchronize a 
         *      lost connection. For a RFD device that goes to sleep periodically, it may not 
         *      receive the channel hopping command that is sent when it is sleep. The sleeping 
         *      RFD device depends on this function to hop to the channel that the rest of
         *      the PAN has jumped to. This function call is usually triggered by continously 
         *      communication failure with the peers.
         *
         * PreCondition:    
         *      Transceiver has been initialized
         *
         * Parameters:      
         *      DWORD ChannelMap -  The bit map of channels to perform noise scan. The 32-bit
         *                          double word parameter use one bit to represent corresponding
         *                          channels from 0 to 31. For instance, 0x00000003 represent to 
         *                          scan channel 0 and channel 1. 
         *                  
         * Returns: 
         *                  a boolean to indicate if resynchronization of connection is successful
         *
         * Example:
         *      <code>
         *      // Sleeping RFD device resync with its associated device, usually the first peer
         *      // in the connection table
         *      MiApp_ResyncConnection(0, 0xFFFFFFFF);
         *      </code>
         *
         * Remark:          
         *      If operation is successful, the wireless node will be hopped to the channel that 
         *      the rest of the PAN is operating on.
         *
         *********************************************************************************************/ 
        BOOL MiApp_ResyncConnection(INPUT BYTE ConnectionIndex, INPUT DWORD ChannelMap)
        {
            BYTE i;
            BYTE j;
            BYTE backupChannel = currentChannel;
            MIWI_TICK t1, t2;
            
            t1 = MiWi_TickGet();
            MiWiPROStateMachine.bits.Resynning = 1;
            for(i = 0; i < RESYNC_TIMES; i++)
            {
                DWORD ChannelMask = 0x00000001;
                
                j = 0;
                while(MiWiPROStateMachine.bits.Resynning)
                {
                    t2 = MiWi_TickGet();
                    
                    if( MiWi_TickGetDiff(t2, t1) > SCAN_DURATION_9 )
//                    if( MiWi_TickGetDiff(t2, t1) > SCAN_DURATION(9) )
                    {
                        t1.Val = t2.Val;
                        
                        if( j > 31 )
                        {
                            break;
                        }
                        
                        while( (ChannelMap & FULL_CHANNEL_MAP & (ChannelMask << j)) == 0 )
                        {
                            if( ++j > 31 )
                            {
                                goto GetOutOfLoop;
                            }
                        }
                        
//                        Printf("\r\nChecking Channel ");
//                        PrintDec(j);
                        MiApp_SetChannel(j);
                        j++;
    
                    
                        MiApp_FlushTx();
                        MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);
                        MiApp_WriteData(RESYNCHRONIZATION_REQUEST);
                        MiApp_WriteData(currentChannel);
                        MiApp_UnicastConnection(ConnectionIndex, FALSE);
                    }
                    if( MiApp_MessageAvailable())
                    {
                        MiApp_DiscardMessage();
                    }                    
                    //MiWiPROTasks();
                }
                if( MiWiPROStateMachine.bits.Resynning == 0 )
                {
//                    Printf("\r\nResynchronized Connection to Channel ");
//                    PrintDec(currentChannel);
//                    Printf("\r\n");
                    return TRUE;
                }
GetOutOfLoop:
                MacroNop();         
            }
            
            MiApp_SetChannel(backupChannel);
            MiWiPROStateMachine.bits.Resynning = 0;
            return FALSE;
        }

        #if defined(NWK_ROLE_COORDINATOR)
            /*********************************************************************
             * void StartChannelHopping(BYTE OptimalChannel)
             *
             * Overview:        This function broadcast the channel hopping command
             *                  and after that, change operating channel to the 
             *                  input optimal channel     
             *
             * PreCondition:    Transceiver has been initialized
             *
             * Input:           OptimalChannel  - The channel to hop to
             *                  
             * Output: 
             *          None
             *
             * Side Effects:    The operating channel for current device will change
             *                  to the specified channel
             *
             ********************************************************************/
            void StartChannelHopping(INPUT BYTE OptimalChannel)
            {
                BYTE i;
                MIWI_TICK t1, t2;
                
                for( i = 0; i < FA_BROADCAST_TIME; i++)
                {
                    t1 = MiWi_TickGet();
                    while(1)
                    {
                        t2 = MiWi_TickGet();
                        if( MiWi_TickGetDiff(t2, t1) > FA_COMM_INTERVAL )
                        {
                            MiApp_FlushTx();
                            MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);
                            MiApp_WriteData(CHANNEL_HOPPING_REQUEST);
                            MiApp_WriteData(currentChannel);
                            MiApp_WriteData(OptimalChannel);
                            MultiCast(MULTICAST_TO_FFDS, FALSE);  
                            break;
                        }
                    }
                }
                FrequencyAgilityInfo.status.bits.ChangeChannel = 1;
                FrequencyAgilityInfo.FA_StatTick = MiWi_TickGet();
            }
        
            BOOL MiApp_InitChannelHopping( INPUT DWORD ChannelMap)
            {
                BYTE RSSIValue;
                BYTE backupChannel = currentChannel;
                BYTE backupConnMode = ConnMode;
                BYTE i;
                BYTE optimalChannel;
                MIWI_TICK t1, t2;
                
                if( role != ROLE_PAN_COORDINATOR )
                {
                    return FALSE;
                }
                
                for( i = 0; i < FA_BROADCAST_TIME; i++)
                {
                    t1 = MiWi_TickGet();
                    while(1)
                    {
                        t2 = MiWi_TickGet();
                        if( MiWi_TickGetDiff(t2, t1) > FA_COMM_INTERVAL )
                        {
                            MiApp_FlushTx();
                            MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);
                            MiApp_WriteData(FA_ENERGY_SCAN_REQUEST);
                            MiApp_WriteData(ChannelMap);
                            MiApp_WriteData(ChannelMap>>8);
                            MiApp_WriteData(ChannelMap>>16);
                            MiApp_WriteData(ChannelMap>>24);
                            MultiCast(MULTICAST_TO_COORDINATORS, FALSE);
                            break;
                        }
                    }
                }
                
                FrequencyAgilityInfo.status.Val = 0;
                MiApp_ConnectionMode(DISABLE_ALL_CONN);
                MiApp_NoiseDetection(ChannelMap, 10, NOISE_DETECT_ENERGY, &RSSIValue);
                MiApp_SetChannel(backupChannel);
                MiApp_ConnectionMode(backupConnMode);
                
                FrequencyAgilityInfo.FA_StatTick = MiWi_TickGet();
                while(1)
                {
                    t1 = MiWi_TickGet();
                    if( MiWi_TickGetDiff(t1, FrequencyAgilityInfo.FA_StatTick) > (FA_WAIT_TIMEOUT * 3) )
                    {
                        break;
                    }
                    if( MiApp_MessageAvailable())
                    {
                        MiApp_DiscardMessage();
                    }                    
                    //MiWiPROTasks();
                }
                
                while(1)
                {
                    RSSIValue = 0xFF;
                    optimalChannel = 0xFF;
                    for(i = 0; i < 32; i++)
                    {
                        if( EnergyScanResults[i] < RSSIValue )
                        {
                            RSSIValue = EnergyScanResults[i];
                            optimalChannel = i;
                        }    
                    }    
                                      
                    if( (optimalChannel < 0xFF) && (RSSIValue < FA_MAX_NOISE_THRESHOLD) )
                    {
                        EnergyScanResults[optimalChannel] = 0xFF;
                    } 
                    else
                    {
                        MiApp_SetChannel(backupChannel);
                        return FALSE;
                    }    
                    
                    // send out FA_SUGGEST_CHANNEL command
                    MiApp_FlushTx();
                    MiApp_WriteData(MIWI_PRO_STACK_REPORT_TYPE);
                    MiApp_WriteData(FA_SUGGEST_CHANNEL);
                    MiApp_WriteData(optimalChannel);
                    MultiCast(MULTICAST_TO_COORDINATORS, FALSE);
                    FrequencyAgilityInfo.status.bits.DisputeChannel = 0;
                    FrequencyAgilityInfo.status.bits.SuggestChannel = optimalChannel;
                    
                    FrequencyAgilityInfo.FA_StatTick = MiWi_TickGet();
                    while(1)
                    {
                        t1 = MiWi_TickGet();
                        if( MiWi_TickGetDiff(t1, FrequencyAgilityInfo.FA_StatTick) > FA_WAIT_TIMEOUT )
                        {
                            break;
                        } 
                        if( FrequencyAgilityInfo.status.bits.DisputeChannel )
                        {
                            break;
                        }
                        if( MiApp_MessageAvailable())
                        {
                            MiApp_DiscardMessage();
                        }       
                        //MiWiPROTasks();
                    }
                    
                    if( FrequencyAgilityInfo.status.bits.DisputeChannel == 0 )
                    {
                        break;
                    }     
                } 
                
                // send out FA_CHANGE_CHANNEL command
                StartChannelHopping(FrequencyAgilityInfo.status.bits.SuggestChannel);
                
                while(FrequencyAgilityInfo.status.bits.ChangeChannel)
                {
                    if( MiApp_MessageAvailable())
                    {
                        MiApp_DiscardMessage();
                    }
                    //MiWiPROTasks();
                }
                return TRUE;
            }
        #endif
    
    #endif
    
    
    #if !defined(TARGET_SMALL)
        /*********************************************************************
         * Function:
         *      void MiApp_RemoveConnection(BYTE ConnectionIndex)
         *
         * Summary:
         *      This function remove connection(s) in connection table
         *
         * Description:        
         *      This is the primary user interface function to disconnect connection(s).
         *      For a P2P protocol, it simply remove the connection. For a network protocol,
         *      if the device referred by the input parameter is the parent of the device
         *      calling this function, the calling device will get out of network along with
         *      its children. If the device referred by the input parameter is children of
         *      the device calling this function, the target device will get out of network.
         * 
         * PreCondition:    
         *      Transceiver has been initialized. Node has establish
         *      one or more connections
         *
         * Parameters:           
         *      BYTE ConnectionIndex -  The index of the connection in the 
         *                              connection table to be removed
         *                  
         * Returns: 
         *      None
         *
         * Example:
         *      <code>
         *      MiApp_RemoveConnection(0x00);
         *      </code>
         *
         * Remarks:    
         *      None
         *
         ********************************************************************/
        void MiApp_RemoveConnection(INPUT BYTE ConnectionIndex)
        {
            BYTE i;
                                
            if( ConnectionIndex == 0xFF )
            {
                for(i = 0; i < CONNECTION_SIZE; i++)
                {
                    if( ConnectionTable[i].status.bits.isValid )
                    {
                        if( ConnectionTable[i].status.bits.isFamily )
                        {
                            MAC_FlushTx();
                            MiApp_WriteData(MAC_COMMAND_DISASSOCIATION_NOTIFICATION);
                            MTP.flags.Val = 0;
                            MTP.flags.bits.ackReq = 1;
                            MTP.flags.bits.packetType = PACKET_TYPE_COMMAND;
                            #if defined(IEEE_802_15_4)
                                MTP.altDestAddr = TRUE;
                                MTP.altSrcAddr = TRUE;
                                MTP.DestPANID.Val = ConnectionTable[i].PANID.Val;
                                MTP.DestAddress = ConnectionTable[i].AltAddress.v;
                            #else
                                MTP.flags.bits.sourcePrsnt = 1;
                                MTP.DestAddress = ConnectionTable[i].Address;
                            #endif
                            MiMAC_SendPacket(MTP, TxBuffer, TxData);
                            DelayMs(100);
                        }
                    }
                    ConnectionTable[i].status.Val = 0;
                } 
                
                myParent = 0xFF;
                myShortAddress.Val = 0xFFFF;
                myPANID.Val = 0xFFFF;
                MiMAC_SetAltAddress(myShortAddress.v, myPANID.v);
                MiWiPROStateMachine.bits.memberOfNetwork = 0;
                #if defined(ENABLE_NETWORK_FREEZER)
                    nvmPutMyShortAddress(myShortAddress.v);
                    nvmPutMyPANID(myPANID.v);
                    nvmPutMyParent(&myParent);
                    nvmPutConnectionTable(ConnectionTable);
                #endif
            }
            else if( ConnectionTable[ConnectionIndex].status.bits.isValid )
            {    
                if( ConnectionTable[ConnectionIndex].status.bits.isFamily && (ConnectionIndex == myParent) ) // parent
                {
                    // first notify my parent
                    MAC_FlushTx();
                    MiApp_WriteData(MAC_COMMAND_DISASSOCIATION_NOTIFICATION);
                    MTP.flags.Val = 0;
                    MTP.flags.bits.ackReq = 1;
                    MTP.flags.bits.packetType = PACKET_TYPE_COMMAND;
                    #if defined(IEEE_802_15_4)
                        MTP.altDestAddr = TRUE;
                        MTP.altSrcAddr = TRUE;
                        MTP.DestPANID.Val = ConnectionTable[ConnectionIndex].PANID.Val;
                        MTP.DestAddress = ConnectionTable[ConnectionIndex].AltAddress.v;
                    #else
                        MTP.flags.bits.sourcePrsnt = 1;
                        MTP.DestAddress = ConnectionTable[ConnectionIndex].Address;
                    #endif
                    MiMAC_SendPacket(MTP, TxBuffer, TxData);
                    ConnectionTable[ConnectionIndex].status.Val = 0;
                    DelayMs(100);
                    

                    for(i = 0; i < CONNECTION_SIZE; i++)
                    {
                        #if defined(NWK_ROLE_COORDINATOR)
                            if( ConnectionTable[i].status.bits.isValid && 
                                ConnectionTable[i].status.bits.isFamily && (myParent != i) ) // children
                            {
                                #if defined(IEEE_802_15_4)
                                    MTP.DestPANID.Val = ConnectionTable[i].PANID.Val;
                                    MTP.DestAddress = ConnectionTable[i].AltAddress.v;
                                #else
                                    MTP.DestAddress = ConnectionTable[i].Address;
                                #endif 
                                MiMAC_SendPacket(MTP, TxBuffer, TxData);
                                DelayMs(100);     
                            }
                        #endif
                        ConnectionTable[i].status.Val = 0;
                    }

                    // get myself out of network
                    myParent = 0xFF;
                    myShortAddress.Val = 0xFFFF;
                    myPANID.Val = 0xFFFF;
                    MiMAC_SetAltAddress(myShortAddress.v, myPANID.v);
                    MiWiPROStateMachine.bits.memberOfNetwork = 0;
                    #if defined(ENABLE_NETWORK_FREEZER)
                        nvmPutMyShortAddress(myShortAddress.v);
                        nvmPutMyPANID(myPANID.v);
                        nvmPutMyParent(&myParent);
                        nvmPutConnectionTable(ConnectionTable);
                    #endif
                }
                #if defined(NWK_ROLE_COORDINATOR)                
                    else if( ConnectionTable[ConnectionIndex].status.bits.isFamily && (ConnectionIndex != myParent) ) // child
                    {
                        MAC_FlushTx();
                        MiApp_WriteData(MAC_COMMAND_DISASSOCIATION_NOTIFICATION);
                        MTP.flags.Val = 0;
                        MTP.flags.bits.ackReq = 1;
                        MTP.flags.bits.packetType = PACKET_TYPE_COMMAND;
                        #if defined(IEEE_802_15_4)
                            MTP.altDestAddr = TRUE;
                            MTP.altSrcAddr = TRUE;
                            MTP.DestPANID.Val = ConnectionTable[ConnectionIndex].PANID.Val;
                            MTP.DestAddress = ConnectionTable[ConnectionIndex].AltAddress.v;
                        #else
                            MTP.flags.bits.sourcePrsnt = 1;
                            MTP.DestAddress = ConnectionTable[ConnectionIndex].Address;
                        #endif
                        MiMAC_SendPacket(MTP, TxBuffer, TxData);
                        ConnectionTable[ConnectionIndex].status.Val = 0;
                        #if defined(ENABLE_NETWORK_FREEZER)
                            nvmPutConnectionTableIndex(&(ConnectionTable[ConnectionIndex]), ConnectionIndex);
                        #endif
                    }
                #endif
            }
        }
    #endif

    
#else
    // define a bogus variable to bypass limitation of C18 compiler not able to compile an empty file
    extern char bogusVar;
#endif

