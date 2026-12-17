/****************************************************************************
* File:        DemoCustom.c
* Description: Modular, refactored MiWi demo app (Menu, Range, Temp, Node Info)
* Target:      PIC18F46J50 + MRF24J40 + LCD + MiWi Pro Stack
* Author:      Refactored by han
****************************************************************************/

#include "ConfigApp.h"
#include "HardwareProfile.h"
#include "WirelessProtocols/MCHP_API.h"
#include "LCD_ST7032.h"
#include "TimeDelay.h"
#include "RangeDemo.h"
#include "TempDemo.h"
#include "SelfTestMode.h"
#include "WirelessProtocols/SymbolTime.h"
#include "MAC_EEProm.h"
#include "definitions.h"
#include "NVM.h"
#include "WirelessProtocols/NVMFault.h"
#include "WirelessProtocols/NVMAsync.h"
#if defined(__PIC32MX__)
#include <peripheral/reset.h>
#endif


extern BYTE         currentChannel;
extern BYTE         role;
extern BOOL         security;
extern WORD_VAL     myPANID;
extern WORD_VAL     myShortAddress;

BOOL DelayMsAsyn(MIWI_TICK* tick1, unsigned long delayMs);

/*** Feature Definitions ***/
#define DEMO_VERSION        "v1.3"
#define APP_CHANNEL_MIN     11
#define APP_CHANNEL_MAX     26

#define MiWi_CHANNEL        0x04000000                          //Channel 26 bitmap

#define EXIT_DEMO           1
//#define RANGE_DEMO          2
#define TEMP_DEMO           3
#define IDENTIFY_MODE       4
#define EXIT_IDENTIFY_MODE  5

#define NODE_INFO_INTERVAL              5
#define HEARTBEAT_INTERVAL              5  // seconds
#define HEARTBEAT_UNICAST_TIMEOUT_SEC   12  // seconds

/*** State Definitions ***/
typedef enum {
	APP_STATE_INIT,
	APP_STATE_CHANNEL_SELECT,
	APP_STATE_NETWORK_SETUP,
	APP_STATE_WAIT_FOR_CONNECTION,
	APP_STATE_MENU,
//	APP_STATE_RANGE_DEMO,
	APP_STATE_TEMP_DEMO,
	APP_STATE_NODE_INFO,
	APP_STATE_EXIT
} APP_STATE;

/*** Menu Definitions ***/
typedef enum {
//	MENU_RANGE_DEMO,
	MENU_TEMP_DEMO,
	MENU_NODE_INFO,
	MENU_COUNT
} MENU_OPTION;

/*** Global Variables (reuse existing as much as possible) ***/
static BYTE myChannel = APP_CHANNEL_MIN;

static BOOL NetFreezerEnable = FALSE;
extern BYTE myLongAddress[];     // Provided by stack/board
extern BOOL SelfTestModeEnabled; // Used for startup test

// Demo menu item names - as fixed size char arrays to avoid const warnings
static char menuText[MENU_COUNT][34] = {
//		"SW1: Range Demo SW2: Other Apps  ",
		"SW1: Temp Demo  SW2: Other Apps  ",
		"SW1: Node Info  SW2: Other Apps  "
};

/*** Function Prototypes ***/
static void App_ShowSplash(unsigned int delay);
static void App_ChannelSelect(void);
static BOOL App_SetChannel(BYTE channel);
static BOOL App_NetworkSetup(void);
#ifdef MIWI_PRO_ASYNC_TX
static BOOL scanPending, waitForRescan, selectingParent, joiningParent;
static BYTE parentChoice;

static void ShowParentChoice(void)
{
    ACTIVE_SCAN_RESULT *r = &ActiveScanResults[parentChoice];
    LCDErase();
    sprintf((char *)LCDText, "PAN:%02x%02x ID:%02x%02x", r->PANID.v[1], r->PANID.v[0],
            r->Address[1], r->Address[0]);
    sprintf((char *)&LCDText[16], "SW1:Join SW2:Nxt");
    LCDUpdate();
}
#endif
/* Connection settle is a timed main-loop state. */
static void App_ShowNodeInfo(void);
static void ShowMenuText(MENU_OPTION menuIndex);
void FactoryResetEEPROM(void);

BYTE ConnectionEntry = 0;
BYTE Rejoin = 0;
static MIWI_TICK heartbeatFirstFailTick = {0};//{ .Val = 0 };
static BOOL heartbeatTimeoutActive = FALSE;

#if defined(__PIC32MX__) && defined(MRF24J40)
    static MIWI_TICK lastRxReport = {0};
    static DWORD appProcessed = 0;
    static MRF24J40_RX_STATS rxStatsSnapshot;
#ifdef MIWI_PRO_ASYNC_TX
    static MIWI_ASYNC_TX_STATS txStatsSnapshot;
#endif
#if defined(ENABLE_CONSOLE)
    static char rxReport[1536];
    static WORD rxReportPos = 0;
#endif
#endif
#if defined(__PIC32MX__) && defined(MRF24J40)
/* Only foreground code produces/consumes this queue; the ISR owns the MAC
 * FIFO, not these slots. Copy metadata and pointed-to bytes before releasing
 * the underlying MAC bank. A full app queue applies backpressure to the MAC.
 */
typedef struct
{
    RECEIVED_MESSAGE message;
    BYTE payload[RX_BUFFER_SIZE];
    BYTE source[MY_ADDRESS_LENGTH];
} APP_RX_SLOT;

static APP_RX_SLOT appRxQueue[APP_RX_QUEUE_DEPTH];
static BYTE appRxHead, appRxTail, appRxCount, appRxPeak;
static DWORD appRxEnqueued, appRxDequeued, appRxInvalid, appRxFullPasses;
RECEIVED_MESSAGE appRxMessage;

void APP_RX_Pump(void)
{
    BYTE budget, i, sourceLength;
    APP_RX_SLOT *slot;

    /* Bounded work per pass, even if RF traffic never stops. */
    for (budget = 0; budget < APP_RX_QUEUE_DEPTH; ++budget)
    {
        if (appRxCount == APP_RX_QUEUE_DEPTH)
        {
            ++appRxFullPasses;
            break;
        }
        if (!MiApp_MessageAvailable())
            break;

        if (rxMessage.Payload == NULL || rxMessage.PayloadSize == 0 ||
            rxMessage.PayloadSize > RX_BUFFER_SIZE ||
            (rxMessage.flags.bits.srcPrsnt && rxMessage.SourceAddress == NULL))
        {
            ++appRxInvalid;
            MiApp_DiscardMessage();
            continue;
        }

        slot = &appRxQueue[appRxTail];
        slot->message = rxMessage;
        for (i = 0; i < rxMessage.PayloadSize; ++i)
            slot->payload[i] = rxMessage.Payload[i];
        slot->message.Payload = slot->payload;
        slot->message.SourceAddress = NULL;
        if (rxMessage.flags.bits.srcPrsnt)
        {
            sourceLength = rxMessage.flags.bits.altSrcAddr ? 2 : MY_ADDRESS_LENGTH;
            for (i = 0; i < sourceLength; ++i)
                slot->source[i] = rxMessage.SourceAddress[i];
            slot->message.SourceAddress = slot->source;
        }

        MiApp_DiscardMessage();
        if (++appRxTail == APP_RX_QUEUE_DEPTH)
            appRxTail = 0;
        ++appRxCount;
        ++appRxEnqueued;
        if (appRxCount > appRxPeak)
            appRxPeak = appRxCount;
    }
}

BOOL APP_RX_MessageAvailable(void)
{
    APP_RX_Pump();
    if (appRxCount == 0)
        return FALSE;
    appRxMessage = appRxQueue[appRxHead].message;
    return TRUE;
}

void APP_RX_DiscardMessage(void)
{
    if (appRxCount == 0)
        return;
    if (++appRxHead == APP_RX_QUEUE_DEPTH)
        appRxHead = 0;
    --appRxCount;
    ++appRxDequeued;
    /* Do not touch the MAC queue here: this message is an owned copy. */
    appRxMessage.Payload = NULL;
    appRxMessage.SourceAddress = NULL;
    appRxMessage.PayloadSize = 0;
}

void APP_RX_RecordPacket(void)
{
    ++appProcessed;
}

void APP_RX_DiagnosticsTask(void)
{
#if defined(ENABLE_CONSOLE)
        DWORD tempOk, tempBad;
        DWORD pktHandled, pktRejected, pktIgnored, pktReplyFailed;
        BYTE tempActive;
        APP_REPORT_STATS reports;
        APP_REPORT_DIAGNOSTICS diag;
#endif
#ifdef MIWI_PRO_ASYNC_TX
        if (!MRF24J40_SpiFaultActive())
            MiWiPRO_DirectTxTask();
#endif
        if (DelayMsAsyn(&lastRxReport, 5000))
        {
            MRF24J40_GetRxStats(&rxStatsSnapshot);
#if defined(ENABLE_CONSOLE)
            /* Only prepare a new line if the previous line has drained. */
            if (rxReport[rxReportPos] == '\0')
            {
                sprintf(rxReport, "[RX] irq=%lu ok=%lu full=%lu len=%lu sec=%lu free=%lu app=%lu q=%u peak=%u rxTicks=%lu aq=%u ap=%u ain=%lu aout=%lu abad=%lu afull=%lu\r\n",
                    (unsigned long)rxStatsSnapshot.rxInterrupts,
                    (unsigned long)rxStatsSnapshot.accepted,
                    (unsigned long)rxStatsSnapshot.fullDrops,
                    (unsigned long)rxStatsSnapshot.lengthDrops,
                    (unsigned long)rxStatsSnapshot.securityDrops,
                    (unsigned long)rxStatsSnapshot.released,
                    (unsigned long)appProcessed,
                    (unsigned int)rxStatsSnapshot.queued,
                    (unsigned int)rxStatsSnapshot.highWater,
                    (unsigned long)rxStatsSnapshot.maxRxTicks,
                    (unsigned int)appRxCount,
                    (unsigned int)appRxPeak,
                    (unsigned long)appRxEnqueued,
                    (unsigned long)appRxDequeued,
                    (unsigned long)appRxInvalid,
                    (unsigned long)appRxFullPasses);
                /* Core counter runs at SYSCLK/2 (32 MHz at 64 MHz SYSCLK). */
                sprintf(rxReport + strlen(rxReport),
                    "[SPI] fast=%u isrMax=%lu rxMax=%lu rxAvg=%lu fifoMax=%lu pauseMax=%lu samples=%lu (core ticks)\r\n",
#if defined(WIRELESS_EVAL_BOARD) && defined(HARDWARE_SPI) && MRF24J40_FAST_RX_SPI
                    1u,
#else
                    0u,
#endif
                    (unsigned long)rxStatsSnapshot.coreIsrMax,
                    (unsigned long)rxStatsSnapshot.coreRxMax,
                    (unsigned long)(rxStatsSnapshot.coreRxSamples ?
                        rxStatsSnapshot.coreRxTotal / rxStatsSnapshot.coreRxSamples : 0),
                    (unsigned long)rxStatsSnapshot.coreFifoMax,
                    (unsigned long)rxStatsSnapshot.corePauseMax,
                    (unsigned long)rxStatsSnapshot.coreRxSamples);
                sprintf(rxReport + strlen(rxReport),
                    "[FAULT] tx=%lu rx=%lu ov=%lu bus=%lu abort=%lu ok=%lu fail=%lu resets=%lu state=%u\r\n",
                    (unsigned long)rxStatsSnapshot.spiTxTimeouts,
                    (unsigned long)rxStatsSnapshot.spiRxTimeouts,
                    (unsigned long)rxStatsSnapshot.spiOverflows,
                    (unsigned long)rxStatsSnapshot.spiBusBusy,
                    (unsigned long)rxStatsSnapshot.spiFrameAborts,
                    (unsigned long)rxStatsSnapshot.spiRecoveries,
                    (unsigned long)rxStatsSnapshot.spiRecoveryFailures,
                    (unsigned long)rxStatsSnapshot.spiRadioResets,
                    (unsigned int)rxStatsSnapshot.spiFault);
#ifdef MIWI_PRO_ASYNC_TX
                MiWiPRO_GetDirectTxStats(&txStatsSnapshot);
                sprintf(rxReport + strlen(rxReport),
                    "[TX] tq=%u tp=%u ts=%u tin=%lu tok=%lu mf=%lu mt=%lu at=%lu rej=%lu retry=%lu stale=%lu\r\n",
                    (unsigned int)txStatsSnapshot.queued,
                    (unsigned int)txStatsSnapshot.peak,
                    (unsigned int)txStatsSnapshot.state,
                    (unsigned long)txStatsSnapshot.queuedTotal,
                    (unsigned long)txStatsSnapshot.delivered,
                    (unsigned long)txStatsSnapshot.macFailed,
                    (unsigned long)txStatsSnapshot.macTimeout,
                    (unsigned long)txStatsSnapshot.ackTimeout,
                    (unsigned long)txStatsSnapshot.rejected,
                    (unsigned long)txStatsSnapshot.retries,
                    (unsigned long)txStatsSnapshot.stale);
                sprintf(rxReport + strlen(rxReport),
                    "[TXR] start=%lu noRoute=%lu hop=%lu sleepHop=%lu stored=%lu full=%lu expired=%lu defer=%lu pollOK=%lu pollFail=%lu\r\n",
                    (unsigned long)txStatsSnapshot.routedStarted,
                    (unsigned long)txStatsSnapshot.noRoute,
                    (unsigned long)txStatsSnapshot.routedHopOK,
                    (unsigned long)txStatsSnapshot.routedSleepHopOK,
                    (unsigned long)txStatsSnapshot.indirectStored,
                    (unsigned long)txStatsSnapshot.indirectFull,
                    (unsigned long)txStatsSnapshot.indirectExpired,
                    (unsigned long)txStatsSnapshot.indirectDeferred,
                    (unsigned long)txStatsSnapshot.indirectMacOK,
                    (unsigned long)txStatsSnapshot.indirectMacFailed);
#endif
                APP_TempGetStats(&tempOk, &tempBad, &tempActive);
                sprintf(rxReport + strlen(rxReport),
                    "[TEMP] ok=%lu bad=%lu nodes=%u\r\n",
                    (unsigned long)tempOk, (unsigned long)tempBad,
                    (unsigned int)tempActive);
                APP_PacketGetStats(&pktHandled, &pktRejected, &pktIgnored, &pktReplyFailed);
                sprintf(rxReport + strlen(rxReport),
                    "[PKT] handled=%lu reject=%lu ignored=%lu replyFail=%lu\r\n",
                    (unsigned long)pktHandled, (unsigned long)pktRejected,
                    (unsigned long)pktIgnored, (unsigned long)pktReplyFailed);
                APP_ReportGetStats(&reports);
                sprintf(rxReport + strlen(rxReport),
                    "[REPORT] sent=%lu fail=%lu consecutive=%u recovered=%lu\r\n",
                    (unsigned long)reports.sent, (unsigned long)reports.failed,
                    (unsigned int)reports.failedStreak, (unsigned long)reports.recovered);
                APP_ReportGetDiagnostics(&diag);
                sprintf(rxReport + strlen(rxReport),
                    "[PARENT] streak=%u netInvalid=%lu peerInvalid=%lu noRoute=%lu invalidated=%lu dup=%lu parentMiss=%lu relayMiss=%lu busy=%lu spi=%lu macTO=%lu ackTO=%lu unknown=%lu hwRetry=%lu deferred=%lu\r\n",
                    (unsigned int)reports.consecutive,
                    (unsigned long)diag.invalidNetwork, (unsigned long)diag.invalidParent,
                    (unsigned long)diag.noRoute, (unsigned long)diag.routeInvalidated,
                    (unsigned long)diag.duplicate, (unsigned long)diag.parentNoAck,
                    (unsigned long)diag.otherHopNoAck, (unsigned long)diag.channelBusy,
                    (unsigned long)diag.spiFault, (unsigned long)diag.macTimeout,
                    (unsigned long)diag.networkAckTimeout, (unsigned long)diag.unknown,
                    (unsigned long)diag.hardwareRetries, (unsigned long)diag.spiDeferred);
                rxReportPos = 0;
            }
#endif
        }
#if defined(ENABLE_CONSOLE)
        /* Never wait for UART: drain at most one character per main pass. */
        if (rxReport[rxReportPos] != '\0' && (U2MODE & 0x8000u) && !U2STAbits.UTXBF)
            U2TXREG = rxReport[rxReportPos++];
#endif
}
#endif

/*** Main Application Entry ***/
void main(void)
{
    BOOL lastView = 0xFF;
    BOOL showTimeView = FALSE;
    MIWI_TICK t_cycle = {0};
    BYTE sec;
    BYTE lastSec = 0xFF;
    rtccTimeDate time;
    
    static BOOL menuActive = FALSE;
    static MENU_OPTION menuIndex = MENU_TEMP_DEMO;  // persists across main loop
    static MENU_OPTION selectedMenu = MENU_TEMP_DEMO;
    static BOOL networkJoined = FALSE;
	APP_STATE state = APP_STATE_INIT;
    BYTE sw, i;
    MIWI_TICK now, t1_rtcc;
    MIWI_TICK t_rtcc = {0}, connectionWait = {0};
    BOOL nodeInfoShown = FALSE;
#if defined(__PIC32MX__) && defined(MRF24J40)
    APP_REPORT_STATS reports;
    BYTE reportWarning = 0;
#endif
    BOOL res;
	BOOL useStoredNetwork = FALSE;
    
    

	// Board and LCD initialization
	BoardInit();
	LCDInit();
	InitSymbolTimer();
    #if defined(NVM_FAULT_ENABLED)
    if (!NVMInit()) { LCDDisplay((char *)"NVM layout fail", 0, 0); return; }
    #else
    NVMInit();
    #endif
#if defined(__PIC32MX__)
    RTCC_Init();
#endif
    
	LED0 = 0;
	LED1 = 0;
	LED2 = 0;
    
    Read_MAC_Address();
#if defined(NVM_FAULT_ENABLED)
    if (NVMFaultActive()) { LCDDisplay((char *)"EEPROM EUI fail", 0, 0); return; }
#endif

    useStoredNetwork = FALSE;
//    MiApp_ProtocolInit(useStoredNetwork);
    Nop();
//    rxMessage.Payload[4] = 0xAB;
//    rxMessage.Payload[3] = 0XCD;
//    myPANID.Val         = ((WORD)rxMessage.Payload[3]) | (((WORD)rxMessage.Payload[4]) << 8);
//    myPANID.v[1]        = 0xAB;
//    myPANID.v[0]        = 0xCD;
////    myShortAddress.v[1] = 0x01;
////    myShortAddress.v[0] = 0x00;
////    currentChannel      = 11;
//    role                = 1;
//    security            = 1;
//////
//////    // Store to EEPROM/NVM
//    nvmPutMyPANID(myPANID.v);
////    nvmPutCurrentChannel(&currentChannel);
////    nvmPutMyShortAddress(myShortAddress.v);
//     nvmPutRole(&role);
//     nvmPutSecurity(&security);
//     role = 2;
//     security = 0;
//             
//     Nop();
//////        // Read back from NVM
//    nvmGetMyPANID(myPANID.v);
//    nvmGetCurrentChannel(&currentChannel);
//    nvmGetMyShortAddress(myShortAddress.v); // if different, make new variable
//    nvmGetRole(&role);
//    nvmGetSecurity(&security);
    Nop();
    
    // FACTORY RESET DETECTION
    if (SW1_PORT == 0u) { // SW1 is pressed (held) at power up
        LCDErase();
        LCDDisplay((char *)"Resetting EEPROM...", 0, 250);
        FactoryResetEEPROM();
#if defined(NVM_FAULT_ENABLED)
        if (NVMFaultActive()) { LCDDisplay((char *)"EEPROM reset fail", 0, 0); return; }
#endif

        // Wait for SW1 to be released (debounce)
        while (SW1_PORT == 0u);

        LCDDisplay((char *)"Restarting...", 0, 250);
        DelayMs(500);
#if defined(__18CXX)
        Reset(); // PIC18 family
#elif defined(__PIC32MX__)
        SoftReset();
#else
        __asm__ volatile ("reset");
#endif
        while (1); // Should not reach here, just in case
    }
    
	while (state != APP_STATE_EXIT)
	{
#if defined(__PIC32MX__) && defined(MRF24J40)
        if (!MRF24J40_SpiRecoveryTask())
        {
            APP_RX_DiagnosticsTask();
            continue;
        }
#endif

#if defined(MIWI_PRO_ASYNC_TX) && defined(NVM_ASYNC_ENABLED)
        if (networkJoined)
        {
            MIWI_REJOIN_STATUS rejoin;
            APP_ReportGetStats(&reports);
            rejoin = MiWiPRO_RejoinTask(reports.consecutive >= APP_PARENT_LIMIT);
            if (rejoin == MIWI_REJOIN_FAULT)
            {
                LCDDisplay((char *)"Rejoin NVM fault", 0, 0);
                state = APP_STATE_EXIT;
                continue;
            }
            if (rejoin == MIWI_REJOIN_BUSY)
            {
                APP_RX_DiagnosticsTask();
                continue;
            }
            if (rejoin == MIWI_REJOIN_DONE)
            {
                /* Drop copied packets addressed to the previous membership.
                 * Samples are independently keyed by peer and survive a
                 * coordinator reparent when their identities still match. */
                appRxHead = appRxTail = appRxCount = 0;
                APP_ReportRejoined();
                reportWarning = 0;
                nodeInfoShown = FALSE;
                lastView = 0xFF;
                myChannel = currentChannel;
                LCDDisplay((char *)"Network rejoined", 0, 0);
                connectionWait = MiWi_TickGet();
                state = APP_STATE_WAIT_FOR_CONNECTION;
                continue;
            }
        }
#endif
        if (networkJoined && state != APP_STATE_TEMP_DEMO)
            (void)APP_PacketDispatchTask(
                (state == APP_STATE_NODE_INFO || state == APP_STATE_WAIT_FOR_CONNECTION) ?
                    APP_PACKET_QUIET : APP_PACKET_NORMAL, 0, NULL);
#if defined(__PIC32MX__) && defined(MRF24J40)
        if (networkJoined && state != APP_STATE_TEMP_DEMO)
        {
            BYTE warning;
            APP_ReportTask();
            APP_ReportGetStats(&reports);
            warning = reports.consecutive >= APP_PARENT_LIMIT ? 2u :
                      (reports.failedStreak >= APP_PARENT_LIMIT ? 1u : 0u);
            if (reportWarning != warning)
            {
                reportWarning = warning;
                nodeInfoShown = FALSE;
            }
        }
#endif
        switch (state)
		{
			case APP_STATE_INIT:
				App_ShowSplash(500);
                networkJoined = FALSE;    
				// Attempt to restore from EEPROM (network freezer)
                nvmGetConnectionTable(ConnectionTable);
				// Check for valid stored network
				useStoredNetwork = 0;
                for (i = 0; i < CONNECTION_SIZE; i++) {
                    if (
                            ConnectionTable[i].PANID.Val != 0 && 
                            ConnectionTable[i].PANID.Val != 0xFFFF &&
                            ConnectionTable[i].PANID.Val != 0xFF00 &&
                            ConnectionTable[i].AltAddress.Val != 0xFFFF &&
                            ConnectionTable[i].status.Val != 0x0
                            )
                    {
                        useStoredNetwork = 1;
                        break;
                    }
                }
                APP_TempReset();
                APP_PacketResetStats();
                #if defined(NVM_FAULT_ENABLED)
                if (!MiApp_ProtocolInit(useStoredNetwork))
                {
                    LCDDisplay((char *)"NVM/init failed", 0, 0);
                    state = APP_STATE_EXIT;
                    break;
                }
                #else
                MiApp_ProtocolInit(useStoredNetwork);
                #endif
				if(useStoredNetwork) {
#if defined(__PIC32MX__) && defined(MRF24J40)
                    APP_ReportReset();
                    myChannel = currentChannel;
                    reportWarning = 0;
#endif
					LCDDisplay((char *)"Network Restored!", 0, 0);
//                    if(security == 1) {
//                        state = APP_STATE_CHANNEL_SELECT;
//                    } else {
                    networkJoined = TRUE;
                    state = APP_STATE_MENU;
//                    }   
				} else {
                    
					LCDDisplay((char *)"No Saved Network", 0, 400);
					// Start fresh, cold start
					state = APP_STATE_CHANNEL_SELECT;
				}
				break;

			case APP_STATE_CHANNEL_SELECT:
				App_ChannelSelect();
				state = APP_STATE_NETWORK_SETUP;
				break;

			case APP_STATE_NETWORK_SETUP:
				networkJoined = FALSE;
				if (App_NetworkSetup())
				{
#if defined(__PIC32MX__) && defined(MRF24J40)
                    APP_ReportReset();
                    myChannel = currentChannel;
                    reportWarning = 0;
#endif
					networkJoined = TRUE;
					connectionWait = MiWi_TickGet();
					state = APP_STATE_WAIT_FOR_CONNECTION;
				}
#ifdef MIWI_PRO_ASYNC_TX
                else if (scanPending || waitForRescan || selectingParent || joiningParent)
                    break;
#endif
				else
                {
                    #if defined(NVM_FAULT_ENABLED)
                    if (NVMFaultActive())
                    {
                        LCDDisplay((char *)"NVM fault", 0, 0);
                        state = APP_STATE_EXIT;
                    }
                    else
                    #endif
                        state = APP_STATE_CHANNEL_SELECT;
                }
				break;

			case APP_STATE_WAIT_FOR_CONNECTION:
                if (DelayMsAsyn(&connectionWait, 2000))
                    state = APP_STATE_MENU;
				break;

			case APP_STATE_MENU:
                networkJoined = TRUE;
                if(DelayMsAsyn(&t_cycle, 3000))   // Every 3 seconds, swap view
                {
                    showTimeView = !showTimeView;
                    t_cycle = MiWi_TickGet();
                    lastView = 0xFF;  // force redraw on next swap
                }
                   
                if(showTimeView)
                {
                    // Update RTCC/time LCD only once per second
                    if(DelayMsAsyn(&t_rtcc, 1000) || lastView != 1) {
                        lastView = 1;
//                        lastSec = sec;
                        RTCC_ReadTimeDate(&time);
                        sec = BCDtoDEC(time.f.sec);

                        memset(LCDText, ' ', 32);
                        sprintf((char*)LCDText, (const far rom char *)"Time: %02u:%02u:%02u",
                            BCDtoDEC(time.f.hour),
                            BCDtoDEC(time.f.min),
                            BCDtoDEC(time.f.sec)
                        );
                        sprintf((char*)&LCDText[16], (const far rom char *)"%02u-%02u-%04u",
                            BCDtoDEC(time.f.mday),
                            BCDtoDEC(time.f.mon),
                            BCDtoDEC(time.f.year) + 2000
                        );
                        LCDUpdate();
                    }
                }
                else
                {
                    if(lastView != 0) {
                        lastView = 0;
                        ShowMenuText(menuIndex);
                    }
                }
                sw = ButtonPressed();
                if (sw == SW1)
                {
                    selectedMenu = menuIndex;
                    menuActive = FALSE;
                    switch (selectedMenu)
                    {
//                        case MENU_RANGE_DEMO: state = APP_STATE_RANGE_DEMO; break;
                        case MENU_TEMP_DEMO:  state = APP_STATE_TEMP_DEMO; break;
                        case MENU_NODE_INFO:  nodeInfoShown = FALSE; state = APP_STATE_NODE_INFO; break;
                        default:              state = APP_STATE_EXIT; break;
                    }
                } 
                else if (sw == SW2)
                {
                    menuIndex = (menuIndex + 1) % MENU_COUNT;
                    ShowMenuText(menuIndex);
                }
                break;


//			case APP_STATE_RANGE_DEMO:
//			{
//				BYTE i, validCount = 0;
//				for (i = 0; i < CONNECTION_SIZE; i++) {
//					if (ConnectionTable[i].status.bits.isValid) {
//						validCount++;
//					}
//				}
//				if (validCount > 1) {
//					LCDDisplay((char *)"Select Peer Node for Range Test", 0, FALSE);
//					DelayMs(1000);
//				}
//				RangeDemo();
////				state = APP_STATE_MENU;
//                if(Rejoin == 0)
//                    state = APP_STATE_MENU;
//                else
//                    state = APP_STATE_CHANNEL_SELECT;
//				break;
//			}

			case APP_STATE_TEMP_DEMO:
				TempDemo();
                lastView = 0xFF;
                state = APP_STATE_MENU;
				break;

			case APP_STATE_NODE_INFO:
				if (!nodeInfoShown)
                {
#if defined(__PIC32MX__) && defined(MRF24J40)
                    if (reportWarning == 2u)
                        LCDDisplay((char *)"Parent ACK lost SW2: Rejoin     ", 0, 0);
                    else if (reportWarning)
                        LCDDisplay((char *)"Reports failing SW2: Rejoin     ", 0, 0);
                    else
#endif
                        App_ShowNodeInfo();
                    nodeInfoShown = TRUE;
                }
                sw = ButtonPressed();
#if defined(__PIC32MX__) && defined(MRF24J40)
                if (reportWarning && sw == SW2)
                {
                    /* Explicit user choice. Discard old-network application frames. */
                    networkJoined = FALSE;
                    appRxHead = appRxTail = appRxCount = 0;
                    APP_TempReset();
                    lastView = 0xFF;
                    state = APP_STATE_CHANNEL_SELECT;
                    break;
                }
#endif
                if (sw != 0)
                {
                    lastView = 0xFF;
                    state = APP_STATE_MENU;
                }
				break;

			default:
                networkJoined = FALSE; // if exiting or removing connection
				state = APP_STATE_EXIT;
                MiApp_RemoveConnection(0);
                LCDDisplay((char *)"Remove Connection...", 0, 250);
				break;
		}
	}
}

/***************************************************************************
*                       MODULAR APP FUNCTIONS
***************************************************************************/

// 1. Splash screen and self test (optional)
static void App_ShowSplash(unsigned int delay)
{
    LCDBacklightON();
    LCDErase();
    sprintf(LCDText, (const far rom char *)"    Microchip   ");
    sprintf(&(LCDText[16]), (const far rom char *)" MiWi Demo Board");
    LCDUpdate();
    DelayMs(delay);

    LCDBacklightOFF();
    // Optional: Self-test at startup (hold button)
#if defined(WIRELESS_EVAL_BOARD)
    if (BUTTON0_IO == 0u) {
        while (BUTTON0_IO == 0);
        SelfTestMode();
    }
#endif
}

// 2. User selects channel (SW1 to select, SW2 to cycle)
static void App_ChannelSelect(void)
{
	BYTE sw;
	BYTE select_channel = myChannel;

	// Initial LCD display
	LCDErase();
	sprintf((char *)LCDText, (const far rom char *)"SW1:<Sel Ch:%02d>", select_channel);
	sprintf((char *)&(LCDText[16]), (const far rom char *)"SW2: Chnge Chnl");
	LCDUpdate();

	while (1)
	{
		sw = ButtonPressed();

		if (sw == SW1) {
			myChannel = select_channel;
			break;
		}
		else if (sw == SW2) {
			select_channel++;
			if (select_channel > APP_CHANNEL_MAX)
				select_channel = APP_CHANNEL_MIN;
			// Update LCD ONLY when changed!
			LCDErase();
			sprintf((char *)LCDText, (const far rom char *)"SW1:<Sel Ch:%02d>", select_channel);
			sprintf((char *)&(LCDText[16]), (const far rom char *)"SW2: Chnge Chnl");
			LCDUpdate();
		}
#if !defined(__PIC32MX__)
		DelayMs(80); // legacy debounce
#endif
	}

	App_SetChannel(myChannel);
}


static BOOL App_SetChannel(BYTE channel)
{
    if (!MiApp_SetChannel(channel)) {
        // Use LCDText directly instead of LCDDisplay to avoid const/pointer mismatch
        LCDErase();
        sprintf((char *)LCDText, (const far rom char *)"ERROR: Unable to");
        sprintf((char *)&(LCDText[16]), (const far rom char *)"Set Channel..");
        LCDUpdate();
        DelayMs(2000);
        return FALSE;
    }
    return TRUE;
}

// 3. Network setup: create or join
static BOOL App_NetworkSetup(void)
{              
    BYTE sw, scanresult = 0;
    BOOL networkJoined = FALSE;
#ifndef MIWI_PRO_ASYNC_TX
    BYTE j, k;
    BOOL joined = FALSE;
#endif
    DWORD scanChannelBitmap;
#ifdef MIWI_PRO_ASYNC_TX
    if (joiningParent)
    {
        MIWI_ASSOC_STATUS result;
        if (MiApp_MessageAvailable()) MiApp_DiscardMessage();
        result = MiWiPRO_AssociationTask();
        APP_RX_DiagnosticsTask();
        if (result == MIWI_ASSOC_BUSY) return FALSE;
        joiningParent = FALSE;
#if defined(NVM_ASYNC_ENABLED)
        if (NVMFaultActive()) return FALSE;
#endif
        if (result != MIWI_ASSOC_JOINED) goto join_failed;
        LCDDisplay((char *)"Joined Network", 0, 0);
        MiApp_FlushTx();
        MiApp_WriteData(EXIT_IDENTIFY_MODE);
        MiApp_WriteData(myPANID.v[1]);
        MiApp_WriteData(myPANID.v[0]);
        MiApp_BroadcastPacket(FALSE);
        return TRUE;
    }
    if (selectingParent)
    {
        if (MiApp_MessageAvailable()) MiApp_DiscardMessage();
        APP_RX_DiagnosticsTask();
        sw = ButtonPressed();
        if (sw == SW2)
        {
            parentChoice = MiWiPRO_SelectParent(0xFFFF, parentChoice);
            if (parentChoice == 0xFF) parentChoice = MiWiPRO_SelectParent(0xFFFF, 0xFF);
            if (parentChoice == 0xFF) goto join_failed;
            ShowParentChoice();
        }
        else if (sw == SW1)
        {
            selectingParent = FALSE;
            joiningParent = MiWiPRO_AssociationStart(parentChoice);
            if (!joiningParent) goto join_failed;
            LCDDisplay((char *)"Joining...", 0, 0);
        }
        return FALSE;
    }
    if (waitForRescan)
    {
        if (ButtonPressed() != SW2) return FALSE;
        waitForRescan = FALSE;
        goto start_scan;
    }
    if (scanPending)
    {
        MIWI_SCAN_STATUS status;
        /* No network owns these frames yet. Service one stack pass,
         * including beacon parsing and EEPROM progress, per main loop. */
        if (MiApp_MessageAvailable()) MiApp_DiscardMessage();
        status = MiWiPRO_ScanTask(&scanresult);
        APP_RX_DiagnosticsTask();
        if (status == MIWI_SCAN_BUSY) return FALSE;
        scanPending = FALSE;
        if (status != MIWI_SCAN_DONE)
        {
            LCDDisplay((char *)"Scan failed", 0, 250);
            return FALSE;
        }
        parentChoice = MiWiPRO_SelectParent(0xFFFF, 0xFF);
        if (parentChoice != 0xFF)
        {
            selectingParent = TRUE;
            ShowParentChoice();
            return FALSE;
        }
join_failed:
        selectingParent = FALSE;
        waitForRescan = TRUE;
        LCDDisplay((char *)"No join         SW2: Re-Scan", 0, 0);
        return FALSE;
    }
#endif

create_or_join: 
    LCDErase();
    sprintf((char *)LCDText, (const far rom char *)"SW1: Create Ntwk");
    sprintf((char *)&(LCDText[16]), (const far rom char *)"SW2: Join Ntwk  ");
    LCDUpdate();
    DelayMs(50);
    while (!networkJoined)
    {


        sw = ButtonPressed();
        if (sw == SW1)
        {
            LCDErase();
            sprintf((char *)LCDText, (const far rom char *)"Creating Network");
            LCDUpdate();
//            MiApp_ProtocolInit(FALSE);
            if (!MiApp_StartConnection(START_CONN_DIRECT, 0, 0))
            {
                LCDDisplay((char *)"Create Failed!", 0, 250);
                goto create_or_join;
            }
            memset(LCDText, ' ', 32);
            sprintf((char *)LCDText, (const far rom char *)"PANID:%02x%02x Ch:%02d", myPANID.v[1], myPANID.v[0], myChannel);
            sprintf((char *)&(LCDText[16]), (const far rom char *)"Address: %02x%02x", myShortAddress.v[1], myShortAddress.v[0]);
            LCDUpdate();
            
            /* A PAN is operational even with zero children. The main
             * dispatcher owns all subsequent connection/application traffic. */
            networkJoined = TRUE;
        }
        else if (sw == SW2)
        {
#ifdef MIWI_PRO_ASYNC_TX
start_scan:
#endif
            LCDDisplay((char *)"  Scanning for    Networks....", 0, 0);
	        #if defined(NVM_FAULT_ENABLED)
                if (!MiApp_ProtocolInit(FALSE)) return FALSE;
            #else
                MiApp_ProtocolInit(FALSE);
            #endif

            if (myChannel >= 32) return FALSE;
            scanChannelBitmap = (DWORD)1 << myChannel;
#ifdef MIWI_PRO_ASYNC_TX
            scanPending = MiWiPRO_ScanStart(11, scanChannelBitmap);
            return FALSE; /* Main loop distinguishes pending from failure. */
#else
            scanresult = MiApp_SearchConnection(11, scanChannelBitmap);
	        if(scanresult > 0)
	        {
		        for(j = 0; j < scanresult; j++)
		        {
			        // Skip duplicate PANIDs (Demo.c logic)
			        BOOL skip_print = FALSE;
			        if(j > 0)
			        {
				        skip_print = FALSE;
				        for(k = 0; k < j; k++)
				        {
					        if((ActiveScanResults[j].PANID.v[1] == ActiveScanResults[k].PANID.v[1]) &&
					           (ActiveScanResults[j].PANID.v[0] == ActiveScanResults[k].PANID.v[0]))
					        {
						        skip_print = TRUE;
						        break;
					        }
				        }
				        if(skip_print == TRUE)
				        {
					        if(j == (scanresult-1))
						        j = -1;
					        continue;
				        }
			        }

			        // Show PANID and give user options (SW1: Join, SW2: Next)
			        LCDErase();
			        sprintf((char *)LCDText, (const far rom char *)"SW1:<PANID:%02x%02x>",
			                ActiveScanResults[j].PANID.v[1],
			                ActiveScanResults[j].PANID.v[0]);
			        sprintf((char *)&(LCDText[16]), (const far rom char *)"SW2: Additional");
			        LCDUpdate();
			        while(1)
			        {
                        sw = ButtonPressed();
                        if (sw == SW1)
				        {
					        // Check if PANID has multiple coordinators
					        BYTE CoordCount = 0, nodeIndex = 0, count = 0, Status;
					        for(k = 0; k < scanresult; k++)
					        {
						        if((ActiveScanResults[j].PANID.v[1] == ActiveScanResults[k].PANID.v[1]) &&
						           (ActiveScanResults[j].PANID.v[0] == ActiveScanResults[k].PANID.v[0]))
						        {
							        CoordCount++;
						        }
					        }

					        if(CoordCount > 1)
					        {
						        // Submenu for address selection
						        for(k = 0; k < scanresult; k++)
						        {
							        if((ActiveScanResults[j].PANID.v[1] == ActiveScanResults[k].PANID.v[1]) &&
							           (ActiveScanResults[j].PANID.v[0] == ActiveScanResults[k].PANID.v[0]))
							        {
								        count++;
								        LCDErase();
								        sprintf((char *)LCDText, (const far rom char *)"SW1:<Addr:%02x%02x>",
								                ActiveScanResults[k].Address[1], ActiveScanResults[k].Address[0]);
								        sprintf((char *)&(LCDText[16]), (const far rom char *)"SW2: Additional");
								        LCDUpdate();
								        nodeIndex = k;
								        while(1)
								        {
                                            sw = ButtonPressed();
                                            if (sw == SW1)
									        {
										        //Establish connection with nodeIndex
										        j = nodeIndex;
										        k = scanresult-1;
										        break;
									        }
									        else if (sw == SW2)
									        {
										        if((k == (scanresult - 1)) || (count == CoordCount))
										        {
											        k = -1;
											        count = 0;
										        }
										        break;
									        }
								        }
							        }
						        }
					        }

					        // Attempt to join
					        Status = MiApp_EstablishConnection(j, CONN_MODE_DIRECT);
					        if(Status == 0xFF)
					        {
						        LCDDisplay((char *)"Join Failed!!!", 0, 250);
						        goto create_or_join; // Return to main menu
					        }
					        else
					        {
						        LCDDisplay((char *)"Joined  Network Successfully..", 0, 0);
						        joined = TRUE;
					        }
					        // After join, broadcast EXIT_IDENTIFY_MODE
					        MiApp_FlushTx();
					        MiApp_WriteData(EXIT_IDENTIFY_MODE);
					        MiApp_WriteData(myPANID.v[1]);
					        MiApp_WriteData(myPANID.v[0]);
					        MiApp_BroadcastPacket(FALSE);
					        break;
				        }
                        else if (sw == SW2)
				        {
					        if((scanresult-j-1) == 0)
						        j = -1;
					        break;
				        }
			        }
			        if(joined == TRUE)
				        break;
		        }
		        if(joined)
			        return TRUE;
	        }
	        else
	        {
		        LCDDisplay((char *)"No Network FoundSW2: Re-Scan", 0, 100);
                while (ButtonPressed() != SW2);
                goto create_or_join;
	        }
#endif
        }


    }

    return networkJoined;
}

BOOL DelayMsAsyn(MIWI_TICK* tick1, unsigned long delayMs)
{
    MIWI_TICK now = MiWi_TickGet();
    MIWI_TICK start = *tick1;
    if(MiWi_TickGetDiff(now, start) > (ONE_SECOND * delayMs/1000))
    {
        *tick1 = MiWi_TickGet();
        return TRUE;
    }

    return FALSE;
}
// 4. Menu display
static void ShowMenuText(MENU_OPTION menuIndex)
{
	char line1[17] = {0};
	char line2[17] = {0};
	// Copy first 16 chars for line 1, next 16 for line 2
	sprintf(line1, (const far rom char *)"%.16s", menuText[menuIndex]);
	sprintf(line2, (const far rom char *)"%.16s", menuText[menuIndex] + 16);

	memset(LCDText, ' ', 32);
	sprintf((char *)LCDText, (const far rom char *)"%s", line1);
	sprintf((char *)&LCDText[16], (const far rom char *)"%s", line2);
	LCDUpdate();
}


// 6. Node Info / Identify Mode handler
static void App_ShowNodeInfo(void)
{
    memset(LCDText, ' ', 32);
    sprintf((char *)LCDText, (const far rom char *)"PANID:%02x%02x Ch:%02d", myPANID.v[1], myPANID.v[0], myChannel);
    sprintf((char *)&(LCDText[16]), (const far rom char *)"Address: %02x%02x", myShortAddress.v[1], myShortAddress.v[0]);
    LCDUpdate();
}

#include "NVM.h"
#define FACTORY_RESET_PATTERN       0xFF // Usually 0xFF for blank EEPROM; check your chip datasheet!
#define FACTORY_RESET_BLOCK         NVM_PAGE_SIZE   // Write in 64-byte blocks for speed

void FactoryResetEEPROM(void)
{
    #if defined(NVM_ASYNC_ENABLED)
    /* One transaction: reset all logical bytes, never the journal or EUI. */
    if (!NVMJournalFactoryReset()) return;
    #else
    BYTE blank[FACTORY_RESET_BLOCK];
    WORD addr = 0;
    WORD bytesLeft = 0xFA; // Only erase up to 0xF9 (skip MAC area)
    memset(blank, 0xFF, sizeof(blank));
    while (bytesLeft > 0) {
        WORD chunk = (bytesLeft > FACTORY_RESET_BLOCK) ? FACTORY_RESET_BLOCK : bytesLeft;
        #if defined(NVM_FAULT_ENABLED)
        if (!NVMWriteChecked(blank, addr, chunk)) return;
        #else
        NVMWrite(blank, addr, chunk);
        #endif
        addr += chunk;
        bytesLeft -= chunk;
    }
    #endif
    // Optionally, print "MAC preserved" to LCD for reassurance.
}
