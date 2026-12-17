#!/usr/bin/env python3
"""Phase 18: compile the actual async TX engine and route resolver in a C89 harness."""
from pathlib import Path
import os
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
s = (root / "WirelessProtocols/MiWiPRO/MiWiPRO.c").read_text()
h = (root / "WirelessProtocols/MiWiPRO/MiWiPRO.h").read_text()
stats = h[h.index("typedef struct", h.index("#define MIWI_ASYNC_TX_DEPTH")):h.index("BOOL MiWiPRO_CanQueueDirect")]
state = s[s.index("    #define DIRECT_TX_IDLE"):s.index("    #if defined(ENABLE_MIWI_PRO_ACKNOWLEDGEMENT)", s.index("    #define DIRECT_TX_IDLE"))]
route = s[s.index("        BYTE FindDepth"):s.index("        /*********************************************************************\n         * Function:        BOOL RouteMessage")]
engine = s[s.index("/* Existing direct-only API"):s.index("BOOL MiApp_UnicastConnection( INPUT BYTE ConnectionIndex")]
# actual indirect struct
ind = h[h.index("typedef struct",h.index("The structure to store indirect messages")):h.index("} INDIRECT_MESSAGE;")+len("} INDIRECT_MESSAGE;")]
mock = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
typedef union { WORD Val; BYTE v[2]; } WORD_VAL;
typedef struct { DWORD Val; } MIWI_TICK;
#define MIWI_PRO_ASYNC_TX
#define ENABLE_INDIRECT_MESSAGE
#define IEEE_802_15_4
#define MY_ADDRESS_LENGTH 8
#define MIWI_ASYNC_TX_DEPTH 8
#define MIWI_ASYNC_TX_MAC_RETRIES 1
#define TX_BUFFER_SIZE 40
#define MIWI_PRO_HEADER_LEN 11
#define CONNECTION_SIZE 5
#define NUM_COORDINATOR 8
#define INDIRECT_MESSAGE_SIZE 2
#define INDIRECT_MESSAGE_TIMEOUT 160
#define RFD_DATA_WAIT 10
#define MIWI_PRO_ACK_TIMEOUT 20
#define MAX_ROUTING_FAILURE 3
#define ROUTING_TABLE_BROADCAST 1
#define ROLE_PAN_COORDINATOR 2
#define MRF_TX_PENDING 1
#define MRF_TX_OK 2
#define MRF_TX_FAILED 3
#define MRF_TX_TIMEOUT 4
#define MRF_MAC_NO_ACK_LIKELY 3
static struct { struct { unsigned isValid:1, shortAddressValid:1, isFamily:1; } bits; } valid;
static struct { struct { struct { unsigned isValid:1, shortAddressValid:1, isFamily:1; } bits; } status; WORD_VAL AltAddress,PANID; BYTE Address[8]; } ConnectionTable[5];
static struct { struct { unsigned memberOfNetwork:1; } bits; } MiWiPROStateMachine;
static struct { struct { unsigned saveRoutingTable:1, saveNeighborTable:1; } bits; } MiWiPRONVMStatus;
static struct { struct { unsigned COMM_ROUTING_TABLE:1; } bits; } MiWiPROStatus;
static WORD_VAL myPANID,myShortAddress;
static BYTE role=2, MiWiPROSeqNum, defaultHops=9, MiWiPROAckRequired=1;
static BYTE FamilyTree[8],RoutingTable[1],NeighborRoutingTable[8][1],RouterFailures[8];
static MIWI_TICK backgroundTaskTick;
static DWORD tick;
static MIWI_TICK MiWi_TickGet(void) { MIWI_TICK t; t.Val=tick;return t; }
static DWORD MiWi_TickGetDiff(MIWI_TICK a,MIWI_TICK b) {return a.Val-b.Val;}
static BYTE TxData,TxBuffer[51], radioResult, blocked, wire[56], wireLength, wireType;
static WORD_VAL wireDest;
static BYTE starts, releases, diagnosticReads;
typedef struct { BYTE txStatus, retryCount; } MRF24J40_TX_SNAPSHOT;
static BYTE mockFailure=3;
static BYTE MRF24J40_GetTxDiagnostics(BOOL async, MRF24J40_TX_SNAPSHOT *out)
{
    assert(async && radioResult && radioResult!=MRF_TX_PENDING);
    ++diagnosticReads;
    out->txStatus=0; out->retryCount=0;
    if(radioResult==MRF_TX_TIMEOUT) return 6;
    if(radioResult==MRF_TX_OK) {out->txStatus=0x80;out->retryCount=2;return 1;}
    if(mockFailure==3) {out->txStatus=0xC1;out->retryCount=3;}
    if(mockFailure==2) out->txStatus=0x21;
    return mockFailure;
}
static BOOL MRF24J40_StartAsyncTx(BYTE *dest,WORD_VAL pan,BOOL sec,BYTE type,BYTE *p,BYTE len)
{
    (void)sec; assert(pan.Val==myPANID.Val);
    if (blocked) return FALSE;
    assert(!radioResult); assert(len<=sizeof wire);
    memcpy(wireDest.v,dest,2); memcpy(wire,p,len); wireLength=len;wireType=type;
    ++starts;radioResult=MRF_TX_PENDING;return TRUE;
}
static BOOL MRF24J40_StartDirectTx(BYTE *dest,WORD_VAL pan,BOOL sec,BYTE *p,BYTE len)
{return MRF24J40_StartAsyncTx(dest,pan,sec,0,p,len);}
static BYTE MRF24J40_PollTx(void) {return radioResult;}
static void MRF24J40_ReleaseTx(void) {assert(radioResult!=MRF_TX_PENDING);radioResult=0;++releases;}
'''
tests = r'''
int main(void)
{
    BYTE p[40],i;
    MIWI_ASYNC_TX_STATS stats;
    MIWI_ASYNC_MAC_INFO info;
    BYTE seq;
    assert(!MiWiPRO_PopAsyncMacInfo(&info));
    (void)valid;
    memset(p,0x55,sizeof p);
    memset(FamilyTree,0xFF,sizeof FamilyTree);
    FamilyTree[0]=0;FamilyTree[1]=0;FamilyTree[2]=1;
    RoutingTable[0]=2;NeighborRoutingTable[1][0]=4;
    myPANID.Val=0x1234;MiWiPROStateMachine.bits.memberOfNetwork=1;
    for(i=0;i<5;i++)
    {
        ConnectionTable[i].status.bits.isValid=1;
        ConnectionTable[i].status.bits.shortAddressValid=1;
        ConnectionTable[i].PANID.Val=myPANID.Val;
        ConnectionTable[i].Address[0]=i+1;
    }
    ConnectionTable[0].AltAddress.Val=1;ConnectionTable[0].status.bits.isFamily=1;
    ConnectionTable[1].AltAddress.Val=0x0201;
    ConnectionTable[2].AltAddress.Val=0x0081;ConnectionTable[2].status.bits.isFamily=1;
    ConnectionTable[3].AltAddress.Val=0x0281;
    ConnectionTable[4].AltAddress.Val=0x0082;ConnectionTable[4].status.bits.isFamily=1;
    assert(!MiWiPRO_QueueDirect(1,0,p,1));
    assert(MiWiPRO_QueueDirect(0,0,p,1));
    MiWiPRO_DirectTxTask(); assert(wireDest.Val==1 && wire[4]==1 && wire[5]==0);
    radioResult=MRF_TX_OK;MiWiPRO_DirectTxTask();assert(directState==DIRECT_TX_ACK);
    directAckSeen=1;MiWiPRO_DirectTxTask();assert(!directCount && directStats.delivered==1);
    assert(MiWiPRO_QueueUnicast(1,1,p,1)); p[0]=0x33;
    MiWiPRO_DirectTxTask();
    assert(wireDest.Val==0x0100 && wire[4]==1 && wire[5]==2 && wire[11]==0x55);
    radioResult=MRF_TX_OK;MiWiPRO_DirectTxTask();assert(directState==DIRECT_TX_ACK);
    directAckSeen=1;MiWiPRO_DirectTxTask();assert(directStats.delivered==2);
    assert(MiWiPRO_QueueUnicast(3,0,p,1));MiWiPRO_DirectTxTask();
    assert(wireDest.Val==0x0100 && wire[4]==0x81 && wire[5]==2);
    radioResult=MRF_TX_OK;MiWiPRO_DirectTxTask();assert(directStats.routedSleepHopOK==1 && !directCount);
    assert(MiWiPRO_QueueUnicast(2,1,p,40));assert(MiWiPRO_QueueUnicast(4,0,p,1));
    assert(!MiWiPRO_QueueUnicast(2,0,p,1));
    MiWiPRO_DirectTxTask();MiWiPRO_DirectTxTask();
    assert(directStats.indirectStored==2 && !directCount && !radioResult);
    assert(indirectMessages[0].PayLoadSize==51 && indirectMessages[0].PayLoad[1]==6);
    assert(!MiWiPRO_PopAsyncMacInfo(NULL));
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.path==MIWI_MAC_DIRECT);
    assert(info.destination==1 && info.nextHop==1 && info.sequence==0);
    assert(info.macResult==1 && info.txStatus==0x80 && info.retryCount==2);
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.path==MIWI_MAC_ROUTED);
    assert(info.destination==0x201 && info.nextHop==0x100 && info.connectionIndex==1);
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.destination==0x281);
    assert(!MiWiPRO_PopAsyncMacInfo(&info));
    TxData=5;memset(TxBuffer,0xA5,5);
    assert(AsyncIndirectPoll(2,1));
    MiWiPRO_DirectTxTask();
    assert(wireType==1 && wireDest.Val==0x81 && wireLength==56 && wire[0]==0xA5 && wire[5]==9);
    radioResult=MRF_TX_FAILED;MiWiPRO_DirectTxTask();assert(indirectMessages[0].flags.bits.isValid);
    assert(AsyncIndirectPoll(2,1));MiWiPRO_DirectTxTask();
    radioResult=MRF_TX_OK;MiWiPRO_DirectTxTask();assert(!indirectMessages[0].flags.bits.isValid && directStats.indirectMacOK==1);
    assert(AsyncIndirectPoll(4,1));tick+=11;MiWiPRO_DirectTxTask();
    assert(!radioResult && indirectMessages[1].flags.bits.isValid && directStats.indirectDeferred==1);
    assert(MiWiPRO_QueueUnicast(0,0,p,1));MiWiPRO_DirectTxTask();
    assert(AsyncIndirectPoll(4,1));MiWiPRO_DirectTxTask();assert(wireDest.Val==1);
    radioResult=MRF_TX_OK;MiWiPRO_DirectTxTask();assert(directState==DIRECT_TX_ACK);
    MiWiPRO_DirectTxTask();assert(wireDest.Val==0x82);
    radioResult=MRF_TX_OK;MiWiPRO_DirectTxTask();directAckSeen=1;MiWiPRO_DirectTxTask();
    assert(!directCount && directStats.indirectMacOK==2);
    assert(MiWiPRO_QueueUnicast(0,0,p,1));ConnectionTable[0].Address[0]++;
    MiWiPRO_DirectTxTask();assert(directStats.stale==1 && !directCount);
    assert(MiWiPRO_QueueUnicast(1,0,p,1));FamilyTree[2]=0xFF;
    MiWiPRO_DirectTxTask();assert(directStats.noRoute==1 && !directCount);
    assert(FindRoutingPath(8)==0xFF);
    assert(MiWiPRO_QueueUnicast(0,0,p,1));blocked=1;
    MiWiPRO_DirectTxTask();tick+=21;MiWiPRO_DirectTxTask();
    assert(!directCount && directStats.macTimeout==1);blocked=0;
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.path==MIWI_MAC_INDIRECT);
    assert(info.destination==0x81 && info.nextHop==0x81 && info.macResult==3);
    assert(info.retryCount==3 && info.txStatus==0xC1 && info.radioResult==MRF_TX_FAILED);
    seq=info.sequence;
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.sequence==seq && info.macResult==1);
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.path==MIWI_MAC_DIRECT);
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.path==MIWI_MAC_INDIRECT);
    assert(info.destination==0x82 && info.connectionIndex==4);
    assert(!MiWiPRO_PopAsyncMacInfo(&info));
    FamilyTree[2]=1;
    RouterFailures[1]=2;assert(MiWiPRO_QueueUnicast(1,0,p,1));MiWiPRO_DirectTxTask();
    radioResult=MRF_TX_FAILED;MiWiPRO_DirectTxTask();
    assert(MiWiPRONVMStatus.bits.saveRoutingTable && MiWiPRONVMStatus.bits.saveNeighborTable);
    MiWiPRO_DirectTxTask();assert(!directCount && directStats.noRoute==2);
    MiWiPRO_GetDirectTxStats(&stats);assert(stats.queued==0 && stats.routedStarted==3);
    /* A stale neighbor row must not mask a reachable alternate. */
    NeighborRoutingTable[1][0]=4;NeighborRoutingTable[3][0]=4;
    RoutingTable[0]=8;FamilyTree[3]=0;
    assert(FindRoutingPath(2)==3);
    RoutingTable[0]=10;RouterFailures[1]=2;
    assert(MiWiPRO_QueueUnicast(1,0,p,1));MiWiPRO_DirectTxTask();
    assert(wireDest.Val==0x0100);
    radioResult=MRF_TX_FAILED;MiWiPRO_DirectTxTask();
    MiWiPRO_DirectTxTask();
    assert(wireDest.Val==0x0300 && wire[4]==1 && wire[5]==2);
    radioResult=MRF_TX_OK;MiWiPRO_DirectTxTask();directAckSeen=1;
    MiWiPRO_DirectTxTask();assert(!directCount && directStats.delivered==4);
    RoutingTable[0]=0;assert(FindRoutingPath(2)==0xFF);
    RoutingTable[0]=2;assert(FindRoutingPath(2)==1);
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.nextHop==0x100);
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.nextHop==0x100 && info.macResult==3);
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.nextHop==0x300 && info.destination==0x201);
    assert(!MiWiPRO_PopAsyncMacInfo(&info) && !MiWiPRO_AsyncMacDrops());
    /* Network ACK wins delivery, while the MAC result remains observable. */
    mockFailure=2;
    assert(MiWiPRO_QueueDirect(0,0,p,1));MiWiPRO_DirectTxTask();
    directAckSeen=1;radioResult=MRF_TX_FAILED;MiWiPRO_DirectTxTask();
    assert(!directCount && directStats.delivered==5);
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.macResult==2 && info.txStatus==0x21);
    mockFailure=5;
    assert(MiWiPRO_QueueDirect(0,0,p,1));MiWiPRO_DirectTxTask();
    radioResult=MRF_TX_FAILED;MiWiPRO_DirectTxTask();
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.macResult==5 && !info.txStatus);
    MiWiPRO_DirectTxTask();radioResult=MRF_TX_TIMEOUT;MiWiPRO_DirectTxTask();
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.macResult==6 && !info.retryCount);
    assert(directStats.startTimeout==1 && directStats.routeInvalidated==2);
    /* Keep the last valid hop one failure away from eviction. */
    NeighborRoutingTable[1][0]=4;RouterFailures[1]=2;
    for(i=0;i<=5;++i){
        if(i==1 || i==MRF_MAC_NO_ACK_LIKELY) continue;
        mockFailure=i;
        assert(MiWiPRO_QueueUnicast(1,0,p,1));MiWiPRO_DirectTxTask();
        radioResult=MRF_TX_FAILED;MiWiPRO_DirectTxTask();
        assert(RouterFailures[1]==2 && RoutingTable[0]==2);
        MiWiPRO_DirectTxTask();radioResult=MRF_TX_TIMEOUT;MiWiPRO_DirectTxTask();
        assert(!directCount && RouterFailures[1]==2 && RoutingTable[0]==2);
        assert(MiWiPRO_PopAsyncMacInfo(&info) && info.macResult==i);
        assert(MiWiPRO_PopAsyncMacInfo(&info) && info.macResult==6);
    }
    assert(directStats.routeFailuresIgnored==8 && directStats.routeInvalidated==2);
    /* A good hop resets link failures even if the end-to-end ACK expires. */
    assert(MiWiPRO_QueueUnicast(1,0,p,1));MiWiPRO_DirectTxTask();
    radioResult=MRF_TX_OK;MiWiPRO_DirectTxTask();tick+=21;MiWiPRO_DirectTxTask();
    assert(!directCount && !RouterFailures[1] && directStats.ackTimeout==1);
    assert(MiWiPRO_PopAsyncMacInfo(&info) && info.macResult==1);
    puts("PASS: routed local faults and network ACK timeout preserve route");
    MiWiPROAckRequired=0;MiWiPROSeqNum=252;
    for(i=0;i<MIWI_ASYNC_TX_DEPTH+2;i++){
        assert(MiWiPRO_QueueDirect(0,0,p,1));MiWiPRO_DirectTxTask();
        radioResult=MRF_TX_OK;MiWiPRO_DirectTxTask();
    }
    assert(MiWiPRO_AsyncMacDrops()==2 && diagnosticReads==releases);
    for(i=0;i<MIWI_ASYNC_TX_DEPTH;i++){
        assert(MiWiPRO_PopAsyncMacInfo(&info) && info.sequence==(BYTE)(254+i));
    }
    assert(!MiWiPRO_PopAsyncMacInfo(&info));
    puts("PASS: asynchronous MAC diagnostics, ACK precedence, retries and FIFO overflow");
    puts("PASS: alternate retry, final address, no route and restored tree");
    puts("PASS: direct and routed ACK, next-hop header, sleeping hop, indirect reserve/poll/time sync, MAC ownership, retry, stale peer, route failure and start deadline");
    return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    c = Path(d) / "test.c"
    exe = Path(d) / "test"
    ind = re.sub(r"//[^\n]*", "", ind).replace("BYTE    is", "unsigned int is")
    code = mock+stats+ind+"\nstatic INDIRECT_MESSAGE indirectMessages[INDIRECT_MESSAGE_SIZE];\n#ifdef MIWI_PRO_ASYNC_TX\n"+state+route+"\n#ifdef MIWI_PRO_ASYNC_TX\n"+engine+tests
    code = re.sub(r"//[^\n]*", "", code)
    c.write_text(code)
    subprocess.run([os.environ.get("CC","cc"),"-std=c89","-pedantic-errors","-Wall","-Wextra","-Werror",str(c),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
