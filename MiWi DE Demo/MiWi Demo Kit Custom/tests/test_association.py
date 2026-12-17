"""Compile the actual parent selector, association tasks and radio request with host stubs."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
stack = root / "WirelessProtocols/MiWiPRO"
h = (stack / "MiWiPRO.h").read_text()
c = (stack / "MiWiPRO.c").read_text()
radio = (root / "Transceivers/MRF24J40/MRF24J40.c").read_text()
types = h[h.index("typedef enum", h.index("/* Foreground, unassociated")):h.index("/* Current channel only")]
driver = radio[radio.index("    BOOL MRF24J40_StartAssociation"):radio.index("    /* Same frame as SendMACPacket")]
join = c[c.index("static BOOL legacyJoining;"):c.index("\n#endif\n\n#if defined(MIWI_PRO_ASYNC_TX)", c.index("return AssociationFinish(MIWI_ASSOC_JOINED)"))]
stubs = r"""
#include <stdint.h>
#include <string.h>
#include <assert.h>
typedef uint8_t BYTE, BOOL;
typedef uint16_t WORD;
typedef uint32_t DWORD, MIWI_TICK;
typedef union { WORD Val; BYTE v[2]; } WORD_VAL;
#define TRUE 1
#define FALSE 0
#define ACTIVE_SCAN_RESULT_SIZE 4
#define NUM_COORDINATOR 8
#define FULL_CHANNEL_MAP 0x07fff800U
#define ROLE_COORDINATOR 1
#define ROLE_PAN_COORDINATOR 2
#define ROLE_FFD_END_DEVICE 0
#define CONNECTION_SIZE 2
#define MY_ADDRESS_LENGTH 8
#define MAC_COMMAND_ASSOCIATION_REQUEST 1
#define ASSOCIATION_SUCCESSFUL 0
#define ONE_SECOND 1000u
#define MRF_TX_PENDING 1
#define MRF_TX_OK 2
#define PACKET_TYPE_COMMAND 3
#define ROUTING_TABLE_BROADCAST 2
typedef struct {
    WORD_VAL PANID;
    BYTE Channel, Address[2], LQIValue, RSSIValue;
    struct {struct {BYTE Role, Direct, AllowJoin, altSrcAddr, SecurityEn;} bits;} Capability;
} ACTIVE_SCAN_RESULT;
static ACTIVE_SCAN_RESULT ActiveScanResults[4];
static struct {BYTE status, associating;} activeScan;
static struct {BYTE Val; struct {BYTE Role, Security;} bits;} MiWiPROCapacityInfo;
static struct {struct {BOOL memberOfNetwork, searchingForNetwork;} bits;} MiWiPROStateMachine;
static struct {struct {BYTE COMM_ROUTING_TABLE;} bits;} MiWiPROStatus;
static struct {WORD_VAL PANID, AltAddress; BYTE Address[8], PeerInfo[2]; struct {BYTE Val;} status;} ConnectionTable[2];
static struct {BYTE PayloadLen, altSourceAddress, *SourceAddress, Payload[6]; WORD_VAL SourcePANID;
               struct {struct {BYTE sourcePrsnt;} bits;} flags;} MACRxPacket;
static BYTE currentChannel=11, ActiveScanResultIndex=4, directCount, role, myParent=255;
static WORD_VAL myPANID={123}, myShortAddress={65535};
static MIWI_TICK ticks, backgroundTaskTick;
static BYTE tx, slot, fault, reject, writes, source[8]={9};
static WORD programmed;
#ifdef ENABLE_INDIRECT_MESSAGE
static BYTE asyncIndirectActive=255, asyncIndirectPending=255;
static MIWI_TICK TimeSyncTick;
#endif
#if ADDITIONAL_NODE_ID_SIZE
static BYTE AdditionalNodeID[2]={12,13};
#endif
#ifdef ENABLE_SECURITY
static struct {DWORD Val;} IncomingFrameCounter[2];
#endif
#define nvmPutRole(a) (++writes)
#define nvmPutMyPANID(a) (++writes)
#define nvmPutMyShortAddress(a) (++writes)
#define nvmPutMyParent(a) (++writes)
#define nvmPutConnectionTableIndex(a,b) (++writes)
static BYTE findNextNetworkEntry(void){return slot;}
static DWORD MiWi_TickGet(void){return ticks;}
static DWORD MiWi_TickGetDiff(DWORD a,DWORD b){return a-b;}
static BOOL MRF24J40_SpiFaultActive(void){return fault;}
static BYTE MRF24J40_PollTx(void){return tx;}
static void MRF24J40_ReleaseTx(void){assert(tx!=MRF_TX_PENDING);tx=0;}
static BOOL MiMAC_SetAltAddress(BYTE *a,BYTE *p){assert(a);memcpy(&programmed,p,2);return !fault;}
typedef struct {
    union {DWORD Val; struct {BYTE packetType,sourcePrsnt,ackReq,broadcast;} bits;} flags;
    BYTE altDestAddr,altSrcAddr,*DestAddress;
    WORD_VAL DestPANID;
} MAC_TRANS_PARAM;
static BOOL SendPacketInternal(MAC_TRANS_PARAM p,BYTE *d,BYTE len,BOOL async){
    assert(async && p.flags.bits.ackReq && p.flags.bits.sourcePrsnt && !p.flags.bits.broadcast);
    assert(p.flags.bits.packetType==3 && p.altDestAddr && !p.altSrcAddr);
    assert(p.DestAddress[1]==1 && p.DestPANID.Val==42 && programmed==42);
    assert(len==2+ADDITIONAL_NODE_ID_SIZE && d[0]==1 && d[1]==MiWiPROCapacityInfo.Val);
#if ADDITIONAL_NODE_ID_SIZE
    assert(d[2]==12 && d[3]==13);
#endif
    if(reject)return FALSE;
    assert(!tx);tx=MRF_TX_PENDING;return TRUE;
}
"""
main = r"""
int main(void){
    ACTIVE_SCAN_RESULT *r=ActiveScanResults;
    r->PANID.Val=42;r->Channel=11;r->Address[1]=1;
    r->Capability.bits.Direct=r->Capability.bits.AllowJoin=r->Capability.bits.altSrcAddr=1;
    r->Capability.bits.Role=1;r->LQIValue=100;r->RSSIValue=40;
    r[1]=r[2]=r[3]=*r;
    r[1].PANID.Val=43;r[1].LQIValue=101;
    r[2].Address[1]=2;r[2].RSSIValue=45;
    r[3].Address[1]=3;r[3].LQIValue=250;r[3].Capability.bits.AllowJoin=0;
    assert(MiWiPRO_SelectParent(65535,255)==255);
    activeScan.status=MIWI_SCAN_DONE;
    assert(MiWiPRO_SelectParent(65535,255)==1 && MiWiPRO_SelectParent(42,255)==2);
    assert(MiWiPRO_SelectParent(42,2)==0 && MiWiPRO_SelectParent(42,0)==255);
    r[2].Address[1]=8;assert(!ParentEligible(2));
    r[1].Channel=12;assert(!ParentEligible(1));
    r[1].Channel=11;r[1].Capability.bits.SecurityEn=1;assert(!ParentEligible(1));
    r[1].Capability.bits.SecurityEn=0;r[1].Address[1]=0;assert(!ParentEligible(1));
    r[1].Capability.bits.Role=2;assert(ParentEligible(1));
    assert(!MiWiPRO_AssociationStart(255));
    slot=255;assert(!MiWiPRO_AssociationStart(0));slot=0;
    reject=1;assert(!MiWiPRO_AssociationStart(0) && programmed==123);reject=0;
    ticks=UINT32_MAX-10;assert(MiWiPRO_AssociationStart(0));
    assert(!MiWiPRO_AssociationStart(0) && MiWiPRO_AssociationTask()==MIWI_ASSOC_BUSY);
    tx=2;ticks+=999;assert(MiWiPRO_AssociationTask()==MIWI_ASSOC_BUSY);
    ticks++;assert(MiWiPRO_AssociationTask()==MIWI_ASSOC_TIMEOUT && programmed==123);
    MACRxPacket.SourceAddress=source;MACRxPacket.flags.bits.sourcePrsnt=1;
    MACRxPacket.PayloadLen=6;MACRxPacket.Payload[3]=1;MACRxPacket.SourcePANID.Val=42;
    AssociationResponse();assert(!association.received);
    assert(MiWiPRO_AssociationStart(0));tx=2;AssociationResponse();
    assert(MiWiPRO_AssociationTask()==MIWI_ASSOC_DENIED && programmed==123);
    assert(MiWiPRO_AssociationStart(0));tx=3;
    assert(MiWiPRO_AssociationTask()==MIWI_ASSOC_FAILED && !tx);
    assert(MiWiPRO_AssociationStart(0));
    MACRxPacket.PayloadLen=3;AssociationResponse();assert(!association.received);
    MACRxPacket.PayloadLen=6;MACRxPacket.SourcePANID.Val=43;AssociationResponse();assert(!association.received);
    MACRxPacket.SourcePANID.Val=42;MACRxPacket.Payload[3]=0;
    AssociationResponse();assert(!association.received);
    MACRxPacket.Payload[1]=1;MACRxPacket.Payload[2]=1;MACRxPacket.Payload[4]=17;
    AssociationResponse();source[0]=0;assert(MiWiPRO_AssociationTask()==MIWI_ASSOC_BUSY);
    assert(!writes && myParent==255 && !MiWiPROStateMachine.bits.memberOfNetwork);
    tx=2;assert(MiWiPRO_AssociationTask()==MIWI_ASSOC_JOINED && !tx);
    assert(myParent==0 && myPANID.Val==42 && myShortAddress.Val==257 && MiWiPROStateMachine.bits.memberOfNetwork);
    assert(ConnectionTable[0].Address[0]==9 && ConnectionTable[0].AltAddress.Val==256);
    assert(MiWiPRO_AssociationTask()==MIWI_ASSOC_JOINED && !MiWiPRO_AssociationStart(0));
#ifdef ENABLE_NETWORK_FREEZER
    assert(writes==5 && ConnectionTable[0].PeerInfo[0]==17);
#endif
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / "join.c"
    src.write_text(stubs + types + driver + join + main)
    for flags in (["-DADDITIONAL_NODE_ID_SIZE=0"], ["-DADDITIONAL_NODE_ID_SIZE=2",
                  "-DENABLE_INDIRECT_MESSAGE", "-DENABLE_SECURITY", "-DENABLE_NETWORK_FREEZER", "-DENABLE_TIME_SYNC"]):
        subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror", *flags, str(src),
                        "-o", str(src.with_suffix(""))], check=True)
        subprocess.run([str(src.with_suffix(""))], check=True, timeout=5)
print("PASS: eligible parent ranking and cooperative association")
