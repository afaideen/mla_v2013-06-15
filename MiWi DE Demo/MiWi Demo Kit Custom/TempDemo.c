/********************************************************************
/********************************************************************
* FileName:		TempDemo.c
* Dependencies:    
* Processor:	PIC18	
* Complier:     Microchip C18 v3.04 or higher
* Company:		Microchip Technology, Inc.
*
* Copyright and Disclaimer Notice
*
* Copyright � 2007-2010 Microchip Technology Inc.  All rights reserved.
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
* SOFTWARE AND DOCUMENTATION ARE PROVIDED �AS IS� WITHOUT WARRANTY OF ANY 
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
*  This file runs the Temperature Demo
*
* Change History:
*  Rev   Date         Author    Description
*  1.0   2/02/2011    ccs       Initial revision
********************************************************************/

#include "TempDemo.h"
#include <string.h>
#include "Compiler.h"
#include "GenericTypeDefs.h"
#include "definitions.h"
#include "NVM.h"
#include "WirelessProtocols/NVMAsync.h"
#if defined(__PIC32MX__) && defined(MRF24J40)
#include "Transceivers/MRF24J40/MRF24J40.h"
#endif

//#define TEMP_SECOND_INTERVAL        5
#define DISPLAY_CYCLE_INTERVAL      1
#define EXIT_DEMO_TIMEOUT           1
#define NUM_TEMP_SAMPLES            4
#define MAX_TX_RETRY                2

unsigned short tempAverage = 0;
BYTE tempRemote = 255;
BYTE NodeIndex = 1;
BYTE CurrentNodeIndex = 0;


extern BOOL NetFreezerEnable;
extern BYTE         currentChannel;
extern BYTE         role;
extern BOOL         security;
extern WORD_VAL     myPANID;
extern WORD_VAL     myShortAddress;

struct TempPacket
{
	BYTE NodeAddress[2];
	float TempValue;
    float BattValue;
    BYTE    Rssi;
}; 
struct TempPacket NodeTemp[2];

/* Foreground-owned samples indexed by connection table entry. */
typedef struct
{
    BOOL valid;
    BOOL longAddressValid;
    BYTE longAddress[MY_ADDRESS_LENGTH];
    APP_TEMP_RECORD record;
} APP_TEMP_SLOT;
static APP_TEMP_SLOT tempSlots[CONNECTION_SIZE];
static DWORD tempAccepted, tempRejected;
/* One-byte hints only. Collisions and slot reuse always fall back to lookup. */
static BYTE tempHint[CONNECTION_SIZE];

static BOOL TempPeerMatches(BYTE i, WORD source)
{
    return i < CONNECTION_SIZE && ConnectionTable[i].status.bits.isValid &&
           ConnectionTable[i].status.bits.shortAddressValid &&
           ConnectionTable[i].PANID.Val == myPANID.Val &&
           ConnectionTable[i].AltAddress.Val == source;
}

void APP_TempReset(void)
{
    BYTE i;
    for (i = 0; i < CONNECTION_SIZE; ++i)
        tempSlots[i].valid = FALSE;
    tempAccepted = 0;
    tempRejected = 0;
}

static BOOL TempSlotMatches(BYTE index)
{
    APP_TEMP_SLOT *slot;
    BYTE j;
    if (index >= CONNECTION_SIZE)
        return FALSE;
    slot = &tempSlots[index];
    if (!slot->valid || !ConnectionTable[index].status.bits.isValid ||
        !ConnectionTable[index].status.bits.shortAddressValid ||
        slot->record.panId != myPANID.Val ||
        slot->record.panId != ConnectionTable[index].PANID.Val ||
        slot->record.shortAddress != ConnectionTable[index].AltAddress.Val ||
        slot->longAddressValid != ConnectionTable[index].status.bits.longAddressValid)
        return FALSE;
    if (slot->longAddressValid)
        for (j = 0; j < MY_ADDRESS_LENGTH; ++j)
            if (slot->longAddress[j] != ConnectionTable[index].Address[j])
                return FALSE;
    return TRUE;
}

BOOL APP_TempGetRecord(BYTE index, APP_TEMP_RECORD *record)
{
    if (index >= CONNECTION_SIZE || record == NULL)
        return FALSE;
    if (!TempSlotMatches(index))
    {
        tempSlots[index].valid = FALSE;
        return FALSE;
    }
    *record = tempSlots[index].record;
    return TRUE;
}

void APP_TempGetStats(DWORD *accepted, DWORD *rejected, BYTE *active)
{
    BYTE i;
    APP_TEMP_RECORD record;
    *accepted = tempAccepted;
    *rejected = tempRejected;
    *active = 0;
    for (i = 0; i < CONNECTION_SIZE; ++i)
        if (APP_TempGetRecord(i, &record) && !record.stale)
            ++(*active);
}

/* TRUE means TEMP_PKT consumed, including invalid samples.
 * Does not release the queue or retain packet pointers. */
BOOL APP_TempHandleMessage(const RECEIVED_MESSAGE *message)
{
    const BYTE *payload;
    WORD source, rawTemp;
    signed long decodedTemp;
    BYTE i, j;
    APP_TEMP_SLOT *slot;
    MIWI_TICK now;

    if (message == NULL || message->Payload == NULL ||
        message->PayloadSize == 0 || message->Payload[0] != TEMP_PKT)
        return FALSE;
    payload = message->Payload;
    if (message->PayloadSize != TEMP_PKT_LENGTH ||
        !message->flags.bits.srcPrsnt || !message->flags.bits.altSrcAddr ||
        message->SourceAddress == NULL ||
        message->SourcePANID.Val != myPANID.Val)
    {
        ++tempRejected;
        return TRUE;
    }
    source = ((WORD)message->SourceAddress[1] << 8) | message->SourceAddress[0];
    if (source == 0xFFFFu || source == myShortAddress.Val ||
        source != (((WORD)payload[9] << 8) | payload[10]))
    {
        ++tempRejected;
        return TRUE;
    }
    j = (BYTE)((source ^ (source >> 8)) % CONNECTION_SIZE);
    i = tempHint[j];
    if (!TempPeerMatches(i, source))
    {
        for (i = 0; i < CONNECTION_SIZE; ++i)
            if (TempPeerMatches(i, source))
                break;
        if (i == CONNECTION_SIZE)
        {
            ++tempRejected;
            return TRUE;
        }
        tempHint[j] = i;
    }
    slot = &tempSlots[i];
    if (!TempSlotMatches(i))
    {
        slot->record.packetCount = 0;
        slot->record.recoveries = 0;
    }
    else if (slot->record.stale)
        ++slot->record.recoveries;
    slot->record.stale = FALSE;
    slot->longAddressValid = ConnectionTable[i].status.bits.longAddressValid;
    if (slot->longAddressValid)
        for (j = 0; j < MY_ADDRESS_LENGTH; ++j)
            slot->longAddress[j] = ConnectionTable[i].Address[j];
    rawTemp = ((WORD)payload[5] << 8) | payload[6];
    decodedTemp = (signed long)rawTemp;
    if (rawTemp & 0x8000u)
        decodedTemp -= 65536L;
    now = MiWi_TickGet();
    slot->record.panId = message->SourcePANID.Val;
    slot->record.shortAddress = source;
    slot->record.timestamp = ((DWORD)payload[1] << 24) |
                             ((DWORD)payload[2] << 16) |
                             ((DWORD)payload[3] << 8) | payload[4];
    slot->record.temperatureTenths = (int16_t)decodedTemp;
    slot->record.batteryHundredths = ((WORD)payload[7] << 8) | payload[8];
    slot->record.rssi = message->PacketRSSI;
    slot->record.receivedTick = now.Val;
    ++slot->record.packetCount;
    slot->valid = TRUE;
    ++tempAccepted;
    return TRUE;
}

BOOL Run_Demo;

/* BEGIN APP_PACKET_DISPATCH */
static DWORD packetHandled, packetRejected, packetIgnored, packetReplyFailed;
static BOOL ProcessConfigPayloadFrom(const BYTE *payload, BYTE peerIndex);

/* Never fall back to blocking network ACK waits on the PAN coordinator.
 * QueueUnicast copies bytes and records rejected requests. */
BOOL APP_PanNonblocking(void)
{
#ifdef MIWI_PRO_ASYNC_TX
    return role == ROLE_PAN_COORDINATOR;
#else
    return FALSE;
#endif
}

BOOL APP_SendPacket(BYTE peer, BOOL secure, const BYTE *payload, BYTE length)
{
    BYTE i;
#ifdef MIWI_PRO_ASYNC_TX
    if (APP_PanNonblocking())
        return MiWiPRO_QueueUnicast(peer, secure, payload, length);
#endif
    MiApp_FlushTx();
    for (i = 0; i < length; ++i)
        MiApp_WriteData(payload[i]);
    return MiApp_UnicastConnection(peer, secure);
}

void APP_PacketResetStats(void)
{
    packetHandled = 0;
    packetRejected = 0;
    packetIgnored = 0;
    packetReplyFailed = 0;
}

void APP_PacketGetStats(DWORD *handled, DWORD *rejected, DWORD *ignored, DWORD *replyFailed)
{
    *handled = packetHandled;
    *rejected = packetRejected;
    *ignored = packetIgnored;
    *replyFailed = packetReplyFailed;
}

static BYTE PacketFindPeer(const RECEIVED_MESSAGE *message)
{
    BYTE i;
    if (!message->flags.bits.srcPrsnt || !message->flags.bits.altSrcAddr ||
        message->SourceAddress == NULL || message->SourcePANID.Val != myPANID.Val)
        return 0xFF;
    for (i = 0; i < CONNECTION_SIZE; ++i)
        if (ConnectionTable[i].status.bits.isValid &&
            ConnectionTable[i].status.bits.shortAddressValid &&
            ConnectionTable[i].PANID.Val == message->SourcePANID.Val &&
            ConnectionTable[i].AltAddress.Val != myShortAddress.Val &&
            ConnectionTable[i].AltAddress.Val != 0xFFFFu &&
            ConnectionTable[i].AltAddress.v[0] == message->SourceAddress[0] &&
            ConnectionTable[i].AltAddress.v[1] == message->SourceAddress[1])
            return i;
    return 0xFF;
}

static void PacketNotify(APP_PACKET_MODE mode, char *text)
{
    /* Do not redraw the LCD for every received control packet on the PAN. */
    if (!APP_PanNonblocking() && (mode == APP_PACKET_NORMAL || mode == APP_PACKET_TEMP_DEMO))
        LCDDisplay(text, 0, 0);
}

static APP_PACKET_EVENT PacketDispatch(const RECEIVED_MESSAGE *message,
                                       APP_PACKET_MODE mode, BYTE peerIndex,
                                       BYTE *rangeRssi)
{
    BYTE peer, cmd, rssi, ack = ACK_PKT;
    DWORD timestamp;
    BOOL success;
    const BYTE *payload;
    payload = message->Payload;
    cmd = payload[0];

    /* Phase 13 owns temperature acceptance/rejection statistics. */
    if (APP_TempHandleMessage(message))
    {
        ++packetHandled;
        return APP_PACKET_EVENT_NONE;
    }

    /* Classify unsupported messages explicitly; do not invent new behavior. */
    if (cmd != CONFIG_PKT && cmd != REQCONFIG_PKT && cmd != PING_PKT &&
        cmd != RTCCTIME_PKT && cmd != RANGE_PKT && cmd != EXIT_PKT &&
        cmd != ACK_PKT)
    {
        ++packetIgnored;
        return APP_PACKET_EVENT_NONE;
    }

    peer = PacketFindPeer(message);
    if (peer == 0xFF ||
        (cmd == CONFIG_PKT && (message->PayloadSize < 8 ||
         (((WORD)payload[2] << 8) | payload[1]) != myShortAddress.Val)) ||
        (cmd == RTCCTIME_PKT && message->PayloadSize < 5))
    {
        ++packetRejected;
        return APP_PACKET_EVENT_NONE;
    }

    switch (cmd)
    {
        case CONFIG_PKT:
            /* Live PAN reconfiguration and EEPROM persistence are maintenance
             * operations, not steady-state RX work. */
            if (APP_PanNonblocking())
            {
                ++packetRejected;
                return APP_PACKET_EVENT_NONE;
            }
            if (!ProcessConfigPayloadFrom(payload, peer))
                ++packetReplyFailed;
            PacketNotify(mode, (char *)"Set config");
            break;
        case REQCONFIG_PKT:
            if (!sendReplyConfigTo(message->SourceAddress))
                ++packetReplyFailed;
            PacketNotify(mode, (char *)"Read config");
            break;
        case PING_PKT:
            if (!sendPONGTo(message->SourceAddress))
                ++packetReplyFailed;
            PacketNotify(mode, (char *)"Ping? Pong!");
            break;
        case RTCCTIME_PKT:
            timestamp = ((DWORD)payload[1] << 24) | ((DWORD)payload[2] << 16) |
                        ((DWORD)payload[3] << 8) | payload[4];
            RTCC_SetFromMiWiTimestamp(timestamp);
            PacketNotify(mode, (char *)"RTCC updated!");
            break;
        case RANGE_PKT:
            if (mode != APP_PACKET_TEMP_DEMO && mode != APP_PACKET_RANGE_DEMO)
            {
                ++packetIgnored;
                return APP_PACKET_EVENT_NONE;
            }
            rssi = message->PacketRSSI;
#if defined(MRF89XA)
            rssi <<= 1;
#endif
            if (rangeRssi != NULL)
                *rangeRssi = rssi;
            if (mode == APP_PACKET_TEMP_DEMO)
            {
                NodeTemp[0].Rssi = rssi;
                if (!APP_PanNonblocking())
                {
                    LCDErase();
                    sprintf((char *)LCDText, "%s",
                            rssi > 120 ? "Strength: High" :
                            rssi > 60 ? "Strength: Medium" : "Strength: Low");
                    sprintf((char *)&LCDText[16], "Rcv RSSI: %3u", (unsigned int)rssi);
                    LCDUpdate();
                }
            }
            ++packetHandled;
            return APP_PACKET_EVENT_RANGE;
        case EXIT_PKT:
            if (mode != APP_PACKET_TEMP_DEMO && mode != APP_PACKET_RANGE_DEMO &&
                mode != APP_PACKET_EXIT_WAIT && mode != APP_PACKET_RANGE_EXIT_WAIT)
            {
                ++packetIgnored;
                return APP_PACKET_EVENT_NONE;
            }
            /* Respond to the actual source, never a hard-coded connection. */
            success = APP_SendPacket(peer,
                (mode == APP_PACKET_RANGE_DEMO || mode == APP_PACKET_RANGE_EXIT_WAIT) ? FALSE : security,
                &ack, 1);
            if (!success)
                ++packetReplyFailed;
            else if (mode == APP_PACKET_TEMP_DEMO && !APP_PanNonblocking())
                LED1 ^= 1;
            ++packetHandled;
            return APP_PACKET_EVENT_EXIT;
        case ACK_PKT:
            /* An unrelated packet cannot terminate a local exit wait. */
            if ((mode != APP_PACKET_EXIT_WAIT && mode != APP_PACKET_RANGE_EXIT_WAIT) || peer != peerIndex)
            {
                ++packetIgnored;
                return APP_PACKET_EVENT_NONE;
            }
            ++packetHandled;
            return APP_PACKET_EVENT_ACK;
        default:
            break;
    }
    ++packetHandled;
    return APP_PACKET_EVENT_NONE;
}

/* At most one application packet per call. Hardware and stack can run
 * again between calls. Release the queue before invoking any reply API. */
APP_PACKET_EVENT APP_PacketDispatchTask(APP_PACKET_MODE mode, BYTE peerIndex, BYTE *rangeRssi)
{
    RECEIVED_MESSAGE message;
    BYTE payload[RX_BUFFER_SIZE], source[MY_ADDRESS_LENGTH];
    BYTE i, sourceLength;
    APP_PACKET_EVENT event = APP_PACKET_EVENT_NONE;

#if defined(__PIC32MX__) && defined(MRF24J40)
    if (!MRF24J40_SpiRecoveryTask())
    {
        APP_RX_DiagnosticsTask();
        return event;
    }
#endif
    if (APP_RX_MessageAvailable())
    {
        message = appRxMessage;
        if (message.Payload == NULL || message.PayloadSize == 0 ||
            message.PayloadSize > sizeof(payload) ||
            (message.flags.bits.srcPrsnt && message.SourceAddress == NULL))
        {
            APP_RX_DiscardMessage();
            ++packetRejected;
        }
        else
        {
            for (i = 0; i < message.PayloadSize; ++i)
                payload[i] = message.Payload[i];
            message.Payload = payload;
            sourceLength = message.flags.bits.srcPrsnt ?
                (message.flags.bits.altSrcAddr ? 2 : MY_ADDRESS_LENGTH) : 0;
            for (i = 0; i < sourceLength; ++i)
                source[i] = message.SourceAddress[i];
            message.SourceAddress = sourceLength ? source : NULL;
            APP_RX_DiscardMessage();
            APP_RX_RecordPacket();
            event = PacketDispatch(&message, mode, peerIndex, rangeRssi);
        }
    }
    APP_RX_DiagnosticsTask();
    return event;
}
/* END APP_PACKET_DISPATCH */

#if defined(__PIC32MX__) && defined(MRF24J40)
/* BEGIN APP_REPORT */
static APP_REPORT_STATS reportStats;
static APP_REPORT_DIAGNOSTICS reportDiag;
static BYTE ageIndex;
#ifdef MIWI_PRO_ASYNC_TX
extern BYTE myParent;
static MIWI_TICK lastReport;
static DWORD reportDelay;
static BOOL reportDeferred;
static WORD streakParent, streakPan;
#endif

void APP_ReportReset(void)
{
    ageIndex = 0;
    memset(&reportStats, 0, sizeof(reportStats));
    memset(&reportDiag, 0, sizeof(reportDiag));
#ifdef MIWI_PRO_ASYNC_TX
    reportDeferred = FALSE;
    lastReport = MiWi_TickGet();
    /* Spread the first transmissions of nodes joining together. */
    reportDelay = ONE_SECOND + ((myShortAddress.v[0] ^ myShortAddress.v[1]) % 32UL) *
                  (ONE_SECOND / 4UL);
#endif
}

/* Keep the lifetime counters. Only the first successful report confirms
 * end-to-end recovery and clears failedStreak. */
void APP_ReportRejoined(void)
{
    reportStats.consecutive = 0;
#ifdef MIWI_PRO_ASYNC_TX
    reportDeferred = FALSE;
    lastReport = MiWi_TickGet();
    reportDelay = ONE_SECOND;
#endif
}

void APP_ReportGetStats(APP_REPORT_STATS *out)
{
    if (out != NULL)
        *out = reportStats;
}

void APP_ReportGetDiagnostics(APP_REPORT_DIAGNOSTICS *out)
{
    if (out != NULL)
        *out = reportDiag;
}

#ifdef MIWI_PRO_ASYNC_TX
/* A failed attempt through a relay is evidence about that relay only.
 * A direct MAC ACK breaks the miss streak even if the network ACK expires. */
static void CountReportResult(const MIWI_SYNC_TX_INFO *info, BOOL sent)
{
    if (info->macAttempted)
        reportDiag.hardwareRetries += info->retryCount;
    if (sent || (info->macAttempted && info->nextHop == info->destination &&
                 info->macResult == MRF_MAC_SUCCESS))
        reportStats.consecutive = 0;
    if (sent) return;

    switch (info->networkResult)
    {
        case MIWI_NET_INVALID_PEER: ++reportDiag.invalidParent; break;
        case MIWI_NET_NO_ROUTE: ++reportDiag.noRoute; break;
        case MIWI_NET_ROUTE_INVALIDATED: ++reportDiag.routeInvalidated; break;
        case MIWI_NET_DUPLICATE: ++reportDiag.duplicate; break;
        case MIWI_NET_ACK_TIMEOUT: ++reportDiag.networkAckTimeout; break;
        case MIWI_NET_MAC_FAILED:
            switch (info->macResult)
            {
                case MRF_MAC_CHANNEL_BUSY: ++reportDiag.channelBusy; break;
                case MRF_MAC_SPI_FAULT: ++reportDiag.spiFault; break;
                case MRF_MAC_TIMEOUT: ++reportDiag.macTimeout; break;
                case MRF_MAC_NO_ACK_LIKELY:
                    if (!info->macAttempted)
                        ++reportDiag.unknown;
                    else if (info->nextHop != info->destination)
                        ++reportDiag.otherHopNoAck;
                    else
                    {
                        ++reportDiag.parentNoAck;
                        if (reportStats.consecutive < APP_PARENT_LIMIT)
                            ++reportStats.consecutive;
                    }
                    break;
                default: ++reportDiag.unknown; break;
            }
            break;
        default: ++reportDiag.unknown; break;
    }
}

static BOOL ReportToParent(void)
{
    BYTE peer = myParent;
    BYTE data[TEMP_PKT_LENGTH];
    WORD sample;
    DWORD stamp;
    MIWI_SYNC_TX_INFO info;
    BYTE i;
    BOOL sent;
    if (!MiWiPROStateMachine.bits.memberOfNetwork)
    {
        ++reportDiag.invalidNetwork;
        reportStats.consecutive = 0;
        return FALSE;
    }
    if (peer >= CONNECTION_SIZE ||
        !ConnectionTable[peer].status.bits.isValid ||
        !ConnectionTable[peer].status.bits.shortAddressValid ||
        ConnectionTable[peer].PANID.Val != myPANID.Val ||
        ConnectionTable[peer].AltAddress.Val == myShortAddress.Val ||
        ConnectionTable[peer].AltAddress.v[0] != 0 ||
        ConnectionTable[peer].AltAddress.v[1] >= NUM_COORDINATOR)
    {
        ++reportDiag.invalidParent;
        reportStats.consecutive = 0;
        return FALSE;
    }
    if (streakParent != ConnectionTable[peer].AltAddress.Val || streakPan != myPANID.Val)
    {
        reportStats.consecutive = 0;
        streakParent = ConnectionTable[peer].AltAddress.Val;
        streakPan = myPANID.Val;
    }

    sample = (WORD)ReadTempSensor_WirelessEvalBoard() * 10u;
    stamp = RTCC_GetTimestamp();
    data[0] = TEMP_PKT;
    data[1] = (BYTE)(stamp >> 24);
    data[2] = (BYTE)(stamp >> 16);
    data[3] = (BYTE)(stamp >> 8);
    data[4] = (BYTE)stamp;
    data[5] = (BYTE)(sample >> 8);
    data[6] = (BYTE)sample;
    data[7] = data[8] = 0; /* No battery input on the eval board. */
    data[9] = myShortAddress.v[1];
    data[10] = myShortAddress.v[0];
    /* APP_ReportTask excludes the PAN. Preserve the synchronous payload. */
    MiApp_FlushTx();
    for (i = 0; i < sizeof(data); ++i)
        MiApp_WriteData(data[i]);
    sent = MiApp_UnicastConnectionEx(peer, security, &info);
    CountReportResult(&info, sent);
    return sent;
}
#endif

void APP_ReportTask(void)
{
    MIWI_TICK now = MiWi_TickGet();
    APP_TEMP_SLOT *slot = &tempSlots[ageIndex];
    /* Inspect one slot per pass. Latch stale across tick rollover. */
    if (!TempSlotMatches(ageIndex))
        slot->valid = FALSE;
    else if ((DWORD)(now.Val - slot->record.receivedTick) >=
             APP_STALE_SECONDS * ONE_SECOND)
        slot->record.stale = TRUE;
    if (++ageIndex == CONNECTION_SIZE)
        ageIndex = 0;
#ifdef MIWI_PRO_ASYNC_TX
    /* The PAN remains a receiver. No synchronous PAN sends or scans. */
    if (role == ROLE_PAN_COORDINATOR || myShortAddress.Val == 0 ||
        MiWi_TickGetDiff(now, lastReport) < reportDelay)
        return;
    if (MRF24J40_SpiFaultActive())
    {
        if (!reportDeferred) ++reportDiag.spiDeferred;
        reportDeferred = TRUE;
        return;
    }
    reportDeferred = FALSE;
    if (ReportToParent())
    {
        ++reportStats.sent;
        if (reportStats.failedStreak >= APP_PARENT_LIMIT)
            ++reportStats.recovered;
        reportStats.failedStreak = 0;
    }
    else
    {
        ++reportStats.failed;
        if (reportStats.failedStreak < APP_PARENT_LIMIT)
            ++reportStats.failedStreak;
    }
    lastReport = MiWi_TickGet();
    reportDelay = APP_REPORT_SECONDS * ONE_SECOND;
    if (reportStats.failedStreak >= APP_PARENT_LIMIT)
        reportDelay *= 2UL;
#endif
}
/* END APP_REPORT */
#endif
//unsigned char msg[] = "MiWi Rocks!";
/*********************************************************************
* Function:         void TempDemo(void)
*
* PreCondition:     none
*
* Input:		    none
*
* Output:		    none
*
* Side Effects:	    none
*
* Overview:		    Following routine reads the on board Tempature Sensor and Broadcasts
*                   it to the Network and Dispays other Nodes connected to it's Temp Value. 
*
* Note:			    
**********************************************************************/
void TempDemo(void)
{
    uint32_t timestamp;
    BYTE val, exitPacket = EXIT_PKT;
    BOOL exitPending = FALSE;
    
    WORD VBGResult;
    float temp, batt;
    int tempToSend;
    MIWI_TICK tick1, tick2, tick3;
    BYTE switch_val, i;
    BOOL success;
    short tempRaw; 
    
    BYTE viewIndex = 0;
    int len1, len2;
    char strength[8];
//    char buf1[17], buf2[17];
    int16_t temp_, batt_;
    BYTE Pkt_Loss_Cnt = 0;
    APP_PACKET_EVENT event;
    APP_TEMP_RECORD displayRecord;

	/*******************************************************************/
    // Dispaly Temp Demo Splach Screen
    /*******************************************************************/	
  
    Nop();
    LCDBacklightON();
    LCDDisplay((char *)"   Microchip       Temp Demo  ", 0, 0);
    LCDBacklightOFF();
    Run_Demo = TRUE;
    CurrentNodeIndex = 0;
    /*******************************************************************/
    // Initialize Temp Data Packet
    // NodeTemp[0] = Self
    /*******************************************************************/
	NodeTemp[0].NodeAddress[0] = myShortAddress.v[0];
	NodeTemp[0].NodeAddress[1] = myShortAddress.v[1];
    for(i = 0; i < 2; i++){
        NodeTemp[i].TempValue = -100.0f; // -100 is 'no data'
        NodeTemp[i].BattValue = 100.0f; // -100 is 'no data'
        
    }

#if defined(__PIC32MX__)
    temp = ReadTempSensor_WirelessEvalBoard();
    batt = 0.0f;  // The evaluation board BSP has no battery-voltage input.
#else
    temp = ReadTemperature();
    batt = ReadBatt();
#endif
    
    NodeTemp[0].TempValue = temp;
    NodeTemp[0].BattValue = batt;
	/*******************************************************************/
    // Read Start tickcount
    /*******************************************************************/	
	tick1 = MiWi_TickGet();
    tick3 = tick1;
    
    while(Run_Demo)
    {
        event = APP_PacketDispatchTask(exitPending ? APP_PACKET_EXIT_WAIT : APP_PACKET_TEMP_DEMO, 0, NULL);
#if defined(__PIC32MX__) && defined(MRF24J40)
        if (!exitPending && event != APP_PACKET_EVENT_EXIT)
            APP_ReportTask();
#if defined(MIWI_PRO_ASYNC_TX) && defined(NVM_ASYNC_ENABLED)
        /* Return radio ownership to the outer foreground loop. */
        if (!exitPending && reportStats.consecutive >= APP_PARENT_LIMIT)
            return;
#endif
#endif
        if (exitPending)
        {
            if (event == APP_PACKET_EVENT_ACK || event == APP_PACKET_EVENT_EXIT ||
                MiWi_TickGetDiff(MiWi_TickGet(), tick1) > (ONE_SECOND * EXIT_DEMO_TIMEOUT))
                Run_Demo = FALSE;
            continue;
        }
        if (event == APP_PACKET_EVENT_EXIT)
        {
            Run_Demo = FALSE;
            LCDBacklightON();
            LCDDisplay((char *)"   Exiting....     Temp Demo  ", 0, 0);
            LCDBacklightOFF();
            break;
        }
        /*******************************************************************/
        // Read current tickcount
        /*******************************************************************/
		tick2 = MiWi_TickGet();		
            
		/*******************************************************************/
		// Rotate through Displaying All Node Temp's
		/*******************************************************************/
        if ((MiWi_TickGetDiff(tick2,tick3) > (ONE_SECOND * DISPLAY_CYCLE_INTERVAL)))
        {
            /* Slot zero is self; slots 1 through CONNECTION_SIZE are peers. */
            do
            {
                if (++CurrentNodeIndex > CONNECTION_SIZE)
                    CurrentNodeIndex = 0;
            } while (CurrentNodeIndex != 0 &&
                     !APP_TempGetRecord(CurrentNodeIndex - 1, &displayRecord));

            PrintTempLCD();

            tick3 = MiWi_TickGet();
        }     
		
		/*******************************************************************/
		// Read the Temp every TEMP_SECOND_INTERVAL
		/*******************************************************************/
//		if ((MiWi_TickGetDiff(tick2,tick1) > (ONE_SECOND * TEMP_SECOND_INTERVAL)))
        switch_val = ButtonPressed();
        if (switch_val == SW2)
		{
			
            /*******************************************************************/
            // Take specified number of Temp Readings
            /*******************************************************************/
            #if defined(__18CXX) && !defined(HI_TECH_C)	
//            temp = ReadTempSensor(VBGResult);
                temp = ReadTemperature();  // Read ADC temperature
                batt = ReadBatt();  // Read ADC battery
                
            #else //For PIC32MX Wireless Eval Board, read temperature AN10 
                temp = ReadTempSensor_WirelessEvalBoard();
            #endif
            Nop();

                // Update NodeTemp Structure
    //			NodeTemp[0].TempValue = (BYTE)tempAverage;
                NodeTemp[0].TempValue = temp;
                NodeTemp[0].BattValue = batt;
					
//            SendData(0, (int16_t)(temp * 10), (uint16_t)(batt * 100));

            temp_ = temp * 10;
            batt_ = batt * 100;
            timestamp = RTCC_GetTimestamp();  // Get timestamp for flight time
            
            success = FALSE;

#ifdef MIWI_PRO_ASYNC_TX
            if (APP_PanNonblocking())
            {
                BYTE tempPayload[11];
                tempPayload[0] = TEMP_PKT;
                tempPayload[1] = (BYTE)(timestamp >> 24);
                tempPayload[2] = (BYTE)(timestamp >> 16);
                tempPayload[3] = (BYTE)(timestamp >> 8);
                tempPayload[4] = (BYTE)timestamp;
                tempPayload[5] = (BYTE)(temp_ >> 8);
                tempPayload[6] = (BYTE)temp_;
                tempPayload[7] = (BYTE)(batt_ >> 8);
                tempPayload[8] = (BYTE)batt_;
                tempPayload[9] = myShortAddress.v[1];
                tempPayload[10] = myShortAddress.v[0];
                /* TRUE means queued; actual outcome is in TX diagnostics. */
                if (!APP_SendPacket(0, security, tempPayload, sizeof(tempPayload)))
                    ++Pkt_Loss_Cnt;
                else
                    Pkt_Loss_Cnt = 0;
            }
            else
#endif
            {
            for (i = 0; i <= MAX_TX_RETRY; i++) // Try up to 3 times (initial + 2 retries)
            {
                MiApp_FlushTx();
                MiApp_WriteData(TEMP_PKT);      
                MiApp_WriteData((BYTE)(timestamp >> 24) & 0xFF);
                MiApp_WriteData((BYTE)(timestamp >> 16) & 0xFF);
                MiApp_WriteData((BYTE)(timestamp >> 8) & 0xFF);
                MiApp_WriteData((BYTE)timestamp & 0xFF);
                MiApp_WriteData((BYTE)(temp_ >> 8) & 0xFF);
                MiApp_WriteData((BYTE)temp_ & 0xFF);
                MiApp_WriteData((BYTE)(batt_ >> 8) & 0xFF);
                MiApp_WriteData((BYTE)batt_ & 0xFF);
                MiApp_WriteData(myShortAddress.v[1]);
                MiApp_WriteData(myShortAddress.v[0]);

                if (MiApp_UnicastConnection(0, security) == TRUE)
                {
                    success = TRUE;
                    LED1 ^= 1;
                    Pkt_Loss_Cnt = 0;
                    break; // Success, exit the loop
                }
            }
            // If still not successful after retries
            if (!success)
            {
                Pkt_Loss_Cnt++;
            }
            } /* legacy synchronous path */
		}
        else if (switch_val == SW1)
        {
            /*******************************************************************/
            // Check if User wants to Exit Demo
            /*******************************************************************/
             /*******************************************************************/
        	// Send Exit Demo Request Packet and exit Temp Demo
        	/*******************************************************************/ 
            val = APP_SendPacket(0, FALSE, &exitPacket, 1);
            if (val && !APP_PanNonblocking())
                LED1 ^= 1;
            LCDBacklightON();
            LCDDisplay((char *)"   Exiting....     Temp Demo  ", 0, 0);
            LCDBacklightOFF();
            if (!val)
                Run_Demo = FALSE;
            else
            {
                tick1 = MiWi_TickGet();
                exitPending = TRUE;
            }

        }

    }
}
#if defined(__PIC32MX__)
//Read AN10
BYTE ReadTempSensor_WirelessEvalBoard(void)
{
    float analog_val, temperature, b_fraction;
    unsigned int a, val;
    analog_val = ADC1BUFA/(1023.0)*3.3 - 0.03;
    
    temperature = analog_val - 0.5;
    temperature = temperature / 0.01;
    a = (int)(temperature);
    b_fraction = temperature - a;
    val = b_fraction > 0.5 ? a + 1 : a;
    return (BYTE)val;
}
#endif

//typedef struct {
//    uint8_t deviceID;      // Unique Device ID (1 byte)
//    uint32_t timestamp;    // Flight timestamp (4 bytes)
//    int16_t temperature;   // Temperature (scaled by 10 for 0.1�C resolution)
//    int16_t battery;        // Battery (scaled by 10 for 0.01�C resolution)
//} MIWIPacket;

// ===========================
// ** Send Data to PAN Coordinator **
// ===========================
//BOOL SendData(BYTE target, int16_t tempCelsius, uint16_t battVoltage) {
//    MIWIPacket packet;
////    rtccTimeDate time;
//  
//    packet.deviceID = TEMP_PKT; //DEVICE_ID;  // Assign unique device ID
////    packet.timestamp = RTCC_GetTimestamp();  // Get timestamp for flight time
//
//    packet.temperature = tempCelsius;  // Already in 0.1�C resolution
//    packet.battery = battVoltage;  // Store battery voltage (0.01V resolution)
//
//    MiApp_FlushTx();  // Clear transmission buffer
//
//    // Write structured data into the TX buffer
//    MiApp_WriteData(packet.deviceID);
////    MiApp_WriteData((packet.timestamp >> 24) & 0xFF);
////    MiApp_WriteData((packet.timestamp >> 16) & 0xFF);
////    MiApp_WriteData((packet.timestamp >> 8) & 0xFF);
////    MiApp_WriteData(packet.timestamp & 0xFF);
//    
//    // Temperature (2 bytes, 0.1�C resolution)
//    MiApp_WriteData((packet.temperature >> 8) & 0xFF);
//    MiApp_WriteData(packet.temperature & 0xFF);
//
//    // Battery Voltage (2 bytes, 0.01V resolution)
//    MiApp_WriteData((packet.battery >> 8) & 0xFF);
//    MiApp_WriteData(packet.battery & 0xFF);
//
//    // Send data as **unicast packet**
////    if (MiApp_UnicastAddress(0, FALSE, TRUE)) {
//    if (MiApp_UnicastConnection(target, security)) {
////    if (MiApp_BroadcastPacket(TRUE)) {
//        Nop();
//        LED1 ^= 1;
//        return TRUE;
//    } else {
//        Nop();
//        return FALSE;
//    }
//}

#if defined(__18CXX) && !defined(HI_TECH_C)	
/*********************************************************************
* Function:         BYTE ReadTempSensor(WORD VBGResult)
*
* PreCondition:     Proper reference voltage value has been determined.
*
* Input:		    WORD VBGResult - Reference voltage for temp calculation.
*
* Output:		    BYTE temp
*
* Side Effects:	    none
*
* Overview:		    Following routine reads the on board Tempature Sensor and
*                   calculates the temp value. 
*
* Note:			    
**********************************************************************/
float ReadTempSensor(WORD VBGResult)
{
    WORD tempValue;
    float temp;
    float tempAverage = 0;
    BYTE i = 0;

    ADCON0 = 0x04;
    ADCON1 = 0xBD;
    PIR1bits.ADIF = 0;
    PIE1bits.ADIE = 0;

    for(i = 0; i < NUM_TEMP_SAMPLES; i++)
    {
        ADCON0bits.ADON = 1;
        Delay10us(10);
        ADCON0bits.GO = 1;	    	
        while(ADCON0bits.DONE);

        tempValue = ADRES;
        temp = (1200.0/VBGResult);
        temp = (temp * tempValue);				
        temp = (temp - 500.0)/10.0;

        tempAverage += temp;
        ADCON0bits.ADON = 0;
        Delay10us(1);
    }
    tempAverage = tempAverage / NUM_TEMP_SAMPLES;
    return tempAverage;
}
    				
/*********************************************************************
* Function:         WORD Read_VBGVoltage(void)
*
* PreCondition:     none
*
* Input:		    none
*
* Output:		    ADRES
*
* Side Effects:	    none
*
* Overview:		    Reads the band gap voltage and compares with reference voltage
*					to arrive at the current voltage level
*
* Note:			    
**********************************************************************/
WORD Read_VBGVoltage(void)
{
    ADCON0 = 0x3D;				// Configures the channel as VBG
    ADCON1 = 0xBD;				// Program the acquisition time
    ANCON1bits.VBGEN = 1;		// Enable Band gap reference voltage
    
    Delay10us(1000);			//Wait for the Band Gap Settling time
    
    PIR1bits.ADIF = 0;
    PIE1bits.ADIE = 0;			//Disable ADC interrupts
    							//This routine uses the polling based mechanism
    ADCON0bits.GO = 1;		    //Start A/D conversion    
    while(ADCON0bits.DONE);
    
    ADCON0bits.ADON = 0;	    // Turn ADC OFF
    ANCON1bits.VBGEN = 0;	    // Disable Bandgap
    
    return ADRES;
}
#endif

/*********************************************************************
* Function:         void PrintTempLCD(void)
*
* PreCondition:     none
*
* Input:		    none
*
* Output:		    none
*
* Side Effects:	    none
*
* Overview:		    Converts the Node Temp reading to Feirenhiet and
*					display's it on the LCD.
*
* Note:			    
**********************************************************************/
void PrintTempLCD(void)
{
    APP_TEMP_RECORD record;
    char line1[17], line2[17];
    signed long tenths, magnitude;
    WORD address, battery;
    BYTE rssi, i;
    BOOL remote;
    remote = CurrentNodeIndex != 0 &&
             APP_TempGetRecord(CurrentNodeIndex - 1, &record);
    if (remote)
    {
        address = record.shortAddress;
        tenths = record.temperatureTenths;
        battery = record.batteryHundredths;
        rssi = record.rssi;
    }
    else
    {
        CurrentNodeIndex = 0;
        address = myShortAddress.Val;
        tenths = (signed long)(NodeTemp[0].TempValue * 10.0f);
        battery = (WORD)(NodeTemp[0].BattValue * 100.0f);
        rssi = 0;
    }
    magnitude = tenths < 0 ? -tenths : tenths;
    sprintf(line1, "%04X %s%ld.%ldC", (unsigned int)address,
            tenths < 0 ? "-" : "", magnitude / 10L, magnitude % 10L);
    if (remote)
    {
        if (record.stale)
            sprintf(line2, "STALE");
        else if (battery == 0)
            sprintf(line2, "Batt:N/A R%u", (unsigned int)rssi);
        else
            sprintf(line2, "B%u.%02uV R%u", (unsigned int)(battery / 100u),
                    (unsigned int)(battery % 100u), (unsigned int)rssi);
    }
    else
    {
#if defined(__PIC32MX__)
        sprintf(line2, "Batt: N/A");
#else
        sprintf(line2, "Batt:%u.%02uV", (unsigned int)(battery / 100u),
                (unsigned int)(battery % 100u));
#endif
    }
    /* All 32 display positions are overwritten. */
    for (i = 0; i < 16; ++i)
    {
        LCDText[i] = i < strlen(line1) ? line1[i] : ' ';
        LCDText[i + 16] = i < strlen(line2) ? line2[i] : ' ';
    }
    LCDText[32] = 0;
    LCDUpdate();
}
int FindConnectionIndexByShortAddr(uint8_t* addr)
{
    int i;
    for(i = 0; i < CONNECTION_SIZE; i++)
    {
        if(ConnectionTable[i].status.bits.isValid &&
           ConnectionTable[i].status.bits.shortAddressValid &&
           ConnectionTable[i].PANID.Val == myPANID.Val)
        {
            /* Compare the two-byte short address. */
            if(ConnectionTable[i].AltAddress.v[0] == addr[0] &&
               ConnectionTable[i].AltAddress.v[1] == addr[1])
            {
                return i; /* Found */
            }
        }
    }
    return -1; /* Not found */
}
BOOL sendReplyConfigPKT(void)
{
    return sendReplyConfigTo(rxMessage.SourceAddress);
}

BOOL sendReplyConfigTo(BYTE *sourceAddress)
{
    BYTE payload[8];
    int connIndex;
    if (sourceAddress == NULL)
        return FALSE;
    connIndex = FindConnectionIndexByShortAddr(sourceAddress);
    if (connIndex < 0 || connIndex >= CONNECTION_SIZE)
        return FALSE;

    payload[0] = REPLYCONFIG_PKT;
    payload[1] = myPANID.v[0];
    payload[2] = myPANID.v[1];
    payload[3] = currentChannel;
    payload[4] = security;
    payload[5] = role;
    payload[6] = myShortAddress.v[1];
    payload[7] = myShortAddress.v[0];
    return APP_SendPacket((BYTE)connIndex, FALSE, payload, sizeof(payload));
}

BOOL sendPONGPKT(void)
{
    return sendPONGTo(rxMessage.SourceAddress);
}

BOOL sendPONGTo(BYTE *sourceAddress)
{
    BYTE payload[3];
    int connIndex;
    if (sourceAddress == NULL)
        return FALSE;
    connIndex = FindConnectionIndexByShortAddr(sourceAddress);
    if (connIndex < 0 || connIndex >= CONNECTION_SIZE)
        return FALSE;

    payload[0] = PONG_PKT;
    payload[1] = myShortAddress.v[1];
    payload[2] = myShortAddress.v[0];
    return APP_SendPacket((BYTE)connIndex, FALSE, payload, sizeof(payload));
}

void processConfigPKT(void)
{
    if (rxMessage.PayloadSize >= 8)
        processConfigPayload(rxMessage.Payload);
}

void processConfigPayload(const BYTE *payload)
{
    (void)ProcessConfigPayloadFrom(payload, 0);
}

static BOOL ProcessConfigPayloadFrom(const BYTE *payload, BYTE peerIndex)
{
    BOOL val;
//    BYTE security;
    
    // [1],[2] = address (can ignore or check if addressed to self)
    uint16_t addr = (WORD)payload[1] | ((WORD)payload[2] << 8);
    if (addr != myShortAddress.Val)
        return FALSE; // Not for me, ignore
    myPANID.Val         = ((WORD)payload[3]) | (((WORD)payload[4]) << 8);
    currentChannel      = payload[5];
    role                = payload[6];
    security            = payload[7] ? TRUE : FALSE;
    Nop();
    // Store to EEPROM/NVM
    
    nvmPutMyPANID(myPANID.v);
    nvmPutCurrentChannel(&currentChannel);
    nvmPutMyShortAddress(myShortAddress.v);
     nvmPutRole(&role);
     nvmPutSecurity(&security);
     Nop();
//     nvmGetMyPANID(myPANID.v);
     Nop();
         // --- Optionally send ACK back to the PAN Coordinator ---
    MiApp_FlushTx();
    MiApp_WriteData(CONFIG_ACK_PKT);          // 0: ACK command code
    MiApp_WriteData((BYTE)myShortAddress.v[0]);    // 1: LSB
    MiApp_WriteData((BYTE)myShortAddress.v[1]);    // 2: MSB
    MiApp_WriteData((BYTE)myPANID.v[0]);           // 3: PANID LSB
    MiApp_WriteData((BYTE)myPANID.v[1]);           // 4: PANID MSB
    MiApp_WriteData((BYTE)currentChannel);         // 5: channel
    MiApp_WriteData((BYTE)role);                   // 6: role
    MiApp_WriteData((BYTE)security ? 1 : 0);        // 7: security (0 or 1)

    val = MiApp_UnicastConnection(peerIndex, FALSE);
    Nop();
    return val;
}



