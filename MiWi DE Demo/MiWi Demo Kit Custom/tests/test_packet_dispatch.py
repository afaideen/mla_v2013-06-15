#!/usr/bin/env python3
"""Phase 14 host regression: actual dispatcher plus Phase 13 decoder."""
from pathlib import Path
import os
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
header = (ROOT / "TempDemo.h").read_text(encoding="utf-8")
source = (ROOT / "TempDemo.c").read_text(encoding="utf-8")
phase13 = (ROOT / "tests/test_temperature_decoder.py").read_text(encoding="utf-8")
stubs = re.search(r"stubs = r'''([\s\S]*?)'''", phase13).group(1)
declarations = header[header.index("/* One foreground receive owner"):header.index("#if defined(__PIC32MX__) && defined(MRF24J40)")]
temperature = source[source.index("/* Foreground-owned samples"):source.index("BOOL Run_Demo;")]
dispatcher = source[source.index("/* BEGIN APP_PACKET_DISPATCH */"):source.index("/* END APP_PACKET_DISPATCH */")]
replies = (source[source.index("int FindConnectionIndexByShortAddr"):source.index("BOOL sendReplyConfigPKT")] +
           source[source.index("BOOL sendReplyConfigTo(BYTE *sourceAddress)"):source.index("BOOL sendPONGPKT")] +
           source[source.index("BOOL sendPONGTo(BYTE *sourceAddress)"):source.index("void processConfigPKT")])
mocks = r'''
#define __PIC32MX__ 1
#define MRF24J40 1
#define RX_BUFFER_SIZE 40
#define EXIT_PKT 1
#define RANGE_PKT 2
#define ACK_PKT 4
#define RTCCTIME_PKT 6
#define PING_PKT 7
#define PONG_PKT 8
#define CONFIG_PKT 9
#define REQCONFIG_PKT 11
#define REPLYCONFIG_PKT 12
static RECEIVED_MESSAGE appRxMessage;
static BYTE wire[40], addr[8], pending, released, processed, diag, lastPeer;
static BYTE lastCmd, security=1, LED1, LCDText[64], replyOK=1, recoveryOK=1;
static DWORD clockValue;
static BYTE role, currentChannel=26;
#ifdef MIWI_PRO_ASYNC_TX
#define ROLE_PAN_COORDINATOR 0x02
static BYTE asyncCalls, syncCalls;
static BOOL MiWiPRO_QueueDirect(BYTE peer, BOOL secure, const BYTE *payload, BYTE len)
{
    (void)secure; assert(!pending && len > 0);
    ++asyncCalls; lastCmd=payload[0]; lastPeer=peer;
    return replyOK;
}
#endif
static struct { BYTE Rssi; } NodeTemp[1];
static BOOL MRF24J40_SpiRecoveryTask(void) { return recoveryOK; }
static BOOL APP_RX_MessageAvailable(void) { return pending; }
static void APP_RX_DiscardMessage(void)
{
    assert(pending);
    pending=0; ++released;
    memset(wire,0,sizeof wire); memset(addr,0,sizeof addr);
}
static void APP_RX_RecordPacket(void) { assert(!pending); ++processed; }
static void APP_RX_DiagnosticsTask(void) { ++diag; }
static void LCDDisplay(char *s, int a, int b) { (void)s;(void)a;(void)b; }
static void LCDErase(void) { memset(LCDText,0,sizeof LCDText); }
static void LCDUpdate(void) {}
static BOOL ProcessConfigPayloadFrom(const BYTE *p, BYTE peer)
{ assert(!pending && p[0]==CONFIG_PKT && p[1]==0); lastPeer=peer;return replyOK; }
BOOL sendPONGTo(BYTE *a);
BOOL sendReplyConfigTo(BYTE *a);
static void RTCC_SetFromMiWiTimestamp(DWORD t) { assert(!pending);clockValue=t; }
static void MiApp_FlushTx(void) { assert(!pending); }
static void MiApp_WriteData(BYTE cmd) { lastCmd=cmd; }
static BOOL MiApp_UnicastConnection(BYTE peer, BOOL secure)
{ (void)secure; assert(!pending);lastPeer=peer;
#ifdef MIWI_PRO_ASYNC_TX
    ++syncCalls;
#endif
    return replyOK; }
static void queue(BYTE cmd, BYTE len, BYTE child)
{
    memset(wire,0,sizeof wire); memset(addr,0,sizeof addr);
    wire[0]=cmd; addr[0]=child;
    appRxMessage.Payload=wire; appRxMessage.PayloadSize=len;
    appRxMessage.SourcePANID.Val=myPANID.Val;
    appRxMessage.SourceAddress=addr;
    appRxMessage.flags.bits.srcPrsnt=1; appRxMessage.flags.bits.altSrcAddr=1;
    appRxMessage.PacketRSSI=125; pending=1;
}
'''
tests = r'''
int main(void)
{
    BYTE i, range=0;
    DWORD handled,rejected,ignored,failed;
    APP_TEMP_RECORD record;
    myPANID.Val=0x1234; myShortAddress.Val=0;
    for(i=0;i<5;i++)
    {
        ConnectionTable[i].status.bits.isValid=1;
        ConnectionTable[i].status.bits.shortAddressValid=1;
        ConnectionTable[i].PANID.Val=myPANID.Val;
        ConnectionTable[i].AltAddress.Val=i+1;
    }
    APP_TempReset(); APP_PacketResetStats();
    queue(PING_PKT,1,3);
    recoveryOK=0;
    assert(APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL)==APP_PACKET_EVENT_NONE && pending && released==0);
    recoveryOK=1;
    APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    assert(lastPeer==2 && released==1);
    queue(REQCONFIG_PKT,1,4);
    APP_PacketDispatchTask(APP_PACKET_TEMP_DEMO,0,NULL); assert(lastPeer==3);
    queue(CONFIG_PKT,8,2);
    APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL); assert(lastPeer==1);
    queue(RTCCTIME_PKT,5,1); wire[1]=0x80;wire[4]=0x12;
    APP_PacketDispatchTask(APP_PACKET_QUIET,0,NULL); assert(clockValue==0x80000012u);
    queue(TEMP_PKT,11,2); wire[6]=25;wire[10]=2;
    APP_PacketDispatchTask(APP_PACKET_EXIT_WAIT,0,NULL);
    assert(APP_TempGetRecord(1,&record) && record.temperatureTenths==25);
    queue(EXIT_PKT,1,3);
    assert(APP_PacketDispatchTask(APP_PACKET_TEMP_DEMO,0,NULL)==APP_PACKET_EVENT_EXIT);
    assert(lastPeer==2 && lastCmd==ACK_PKT);
    queue(ACK_PKT,1,2);
    assert(APP_PacketDispatchTask(APP_PACKET_EXIT_WAIT,0,NULL)==APP_PACKET_EVENT_NONE);
    queue(ACK_PKT,1,1);
    assert(APP_PacketDispatchTask(APP_PACKET_EXIT_WAIT,0,NULL)==APP_PACKET_EVENT_ACK);
    queue(RANGE_PKT,1,2);
    assert(APP_PacketDispatchTask(APP_PACKET_RANGE_DEMO,1,&range)==APP_PACKET_EVENT_RANGE && range==125);
    queue(PONG_PKT,3,1); APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    queue(RTCCTIME_PKT,4,1); APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    queue(PING_PKT,1,5); appRxMessage.SourcePANID.Val=99;
    APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    queue(PING_PKT,1,9); APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    queue(PING_PKT,1,1); appRxMessage.SourceAddress=NULL;
    APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    queue(PING_PKT,1,1); replyOK=0;
    APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    APP_PacketGetStats(&handled,&rejected,&ignored,&failed);
    assert(handled==9 && rejected==4 && ignored==2 && failed==1);
    assert(released==15 && processed==14 && diag==16);
#ifdef MIWI_PRO_ASYNC_TX
    role=ROLE_PAN_COORDINATOR;
    APP_PacketResetStats(); syncCalls=0; asyncCalls=0; replyOK=1;
    queue(PING_PKT,1,2);
    APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    assert(asyncCalls==1 && syncCalls==0 && lastPeer==1 && lastCmd==PONG_PKT);
    queue(EXIT_PKT,1,3);
    assert(APP_PacketDispatchTask(APP_PACKET_TEMP_DEMO,0,NULL)==APP_PACKET_EVENT_EXIT);
    assert(asyncCalls==2 && syncCalls==0 && lastPeer==2 && lastCmd==ACK_PKT);
    queue(REQCONFIG_PKT,1,4);
    APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    assert(asyncCalls==3 && syncCalls==0 && lastPeer==3 && lastCmd==REPLYCONFIG_PKT);
    replyOK=0;
    queue(PING_PKT,1,1);
    APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    assert(asyncCalls==4 && syncCalls==0);
    queue(CONFIG_PKT,8,2);
    APP_PacketDispatchTask(APP_PACKET_NORMAL,0,NULL);
    APP_PacketGetStats(&handled,&rejected,&ignored,&failed);
    assert(rejected==1 && failed==1 && syncCalls==0 && asyncCalls==4);
    puts("PASS: PAN direct TX success/rejection, no synchronous fallback, config rejected.");
#endif
    puts("PASS: common dispatch, source-bound replies and ACK, queue release before replies, all demo modes, malformed and unknown source, ignored commands, recovery and counters.");
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "test.c"
    binary = Path(tmp) / ("test.exe" if os.name == "nt" else "test")
    path.write_text(stubs + declarations + temperature + mocks + dispatcher + replies + tests, encoding="utf-8")
    for flags in ([], ["-DMIWI_PRO_ASYNC_TX"]):
        subprocess.run([os.environ.get("CC", "cc"), "-std=c89", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", *flags, str(path), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
