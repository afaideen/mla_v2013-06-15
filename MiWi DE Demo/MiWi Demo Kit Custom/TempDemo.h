/********************************************************************
/********************************************************************
* FileName:		TempDemo.h
* Dependencies:    
* Processor:	PIC18	
* Complier:     Microchip C18 v3.04 or higher
* Company:		Microchip Technology, Inc.
*
* Copyright and Disclaimer Notice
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
* SOFTWARE AND DOCUMENTATION ARE PROVIDED “AS IS” WITHOUT WARRANTY OF ANY 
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
*  Header file for TempDemo.c
*
* Change History:
*  Rev   Date         Author    Description
*  1.0   2/02/2011    ccs       Initial revision
********************************************************************/

#ifndef _TEMP_DEMO_H
    #define _TEMP_DEMO_H
    
#include "WirelessProtocols/Console.h"
#include "HardwareProfile.h"
#include "WirelessProtocols/MCHP_API.h"
#include "LCD_ST7032.h"
#include "TCPIP Stack/Delay.h" //#include "TimeDelay.h"


void TempDemo(void);
WORD Read_VBGVoltage(void);
#if defined(__18CXX) && !defined(HI_TECH_C)	
float ReadTempSensor(WORD VBGResult);
#else
BYTE ReadTempSensor_WirelessEvalBoard(void);
#endif
void PrintTempLCD(void);
BOOL SendData(BYTE target, int16_t tempCelsius, uint16_t battVoltage);
float ReadTemperature(void);
float ReadBatt(void);
void processConfigPKT(void);
void processConfigPayload(const BYTE *payload);
BOOL sendPONGTo(BYTE *sourceAddress);
BOOL sendReplyConfigTo(BYTE *sourceAddress);
BOOL sendPONGPKT(void);
BOOL sendReplyConfigPKT(void);
/* One foreground receive owner for the active application and demo paths. */
typedef enum
{
    APP_PACKET_NORMAL,
    APP_PACKET_TEMP_DEMO,
    APP_PACKET_RANGE_DEMO,
    APP_PACKET_EXIT_WAIT,
    APP_PACKET_RANGE_EXIT_WAIT,
    APP_PACKET_QUIET
} APP_PACKET_MODE;
typedef enum
{
    APP_PACKET_EVENT_NONE,
    APP_PACKET_EVENT_EXIT,
    APP_PACKET_EVENT_ACK,
    APP_PACKET_EVENT_RANGE
} APP_PACKET_EVENT;
APP_PACKET_EVENT APP_PacketDispatchTask(APP_PACKET_MODE mode, BYTE peerIndex, BYTE *rangeRssi);
BOOL APP_PanNonblocking(void);
BOOL APP_SendPacket(BYTE peer, BOOL secure, const BYTE *payload, BYTE length);
void APP_PacketResetStats(void);
void APP_PacketGetStats(DWORD *handled, DWORD *rejected, DWORD *ignored, DWORD *replyFailed);

#define TEMP_PKT_LENGTH 11u
typedef struct
{
    WORD panId;
    WORD shortAddress;
    int16_t temperatureTenths;
    WORD batteryHundredths;
    BYTE rssi;
    DWORD timestamp;
    DWORD receivedTick;
    DWORD packetCount;
    BOOL stale;
    DWORD recoveries;
} APP_TEMP_RECORD;
void APP_TempReset(void);
BOOL APP_TempHandleMessage(const RECEIVED_MESSAGE *message);
BOOL APP_TempGetRecord(BYTE index, APP_TEMP_RECORD *record);
void APP_TempGetStats(DWORD *accepted, DWORD *rejected, BYTE *active);
#if defined(__PIC32MX__) && defined(MRF24J40)
/* Reporting to the current parent on the PIC32 MiWi PRO demo. */
#define APP_REPORT_SECONDS 10UL
#define APP_STALE_SECONDS (4UL * APP_REPORT_SECONDS)
#define APP_PARENT_LIMIT 3u
typedef struct
{
    DWORD sent, failed, recovered;
    BYTE consecutive; /* Saturated streak of likely missing direct parent ACKs. */
    BYTE failedStreak; /* All report failures, for backoff and manual SW2. */
} APP_REPORT_STATS;

/* Foreground totals since APP_ReportReset. SPI deferrals are not attempts. */
typedef struct
{
    DWORD invalidNetwork, invalidParent, noRoute, routeInvalidated, duplicate;
    DWORD parentNoAck, otherHopNoAck, channelBusy, spiFault, macTimeout;
    DWORD networkAckTimeout, unknown, hardwareRetries, spiDeferred;
} APP_REPORT_DIAGNOSTICS;
void APP_ReportGetDiagnostics(APP_REPORT_DIAGNOSTICS *out);
void APP_ReportReset(void);
void APP_ReportRejoined(void);
void APP_ReportTask(void);
void APP_ReportGetStats(APP_REPORT_STATS *out);
/* Foreground application RX FIFO. The exposed message is valid until discard. */
#define APP_RX_QUEUE_DEPTH 8
extern RECEIVED_MESSAGE appRxMessage;
BOOL APP_RX_MessageAvailable(void);
void APP_RX_DiscardMessage(void);
void APP_RX_Pump(void);
void APP_RX_RecordPacket(void);
void APP_RX_DiagnosticsTask(void);
#else
#define appRxMessage rxMessage
#define APP_RX_MessageAvailable() MiApp_MessageAvailable()
#define APP_RX_DiscardMessage() MiApp_DiscardMessage()
#define APP_RX_Pump() ((void)0)
#define APP_RX_RecordPacket() ((void)0)
#define APP_RX_DiagnosticsTask() ((void)0)
#endif
#endif
