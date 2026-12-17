"""Host integration of the PIC32 foreground scanner, association, rejoin and PAN/relay control."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
stack = root / "WirelessProtocols/MiWiPRO"
c = (stack / "MiWiPRO.c").read_text()
h = (stack / "MiWiPRO.h").read_text()
nvm = (root / "WirelessProtocols/NVMAsync.h").read_text()
types = h[h.index("typedef enum", h.index("/* Foreground, unassociated")):h.index("#endif", h.index("MIWI_SCAN_STATUS MiWiPRO_ScanTask"))]
types += nvm[nvm.index("typedef struct"):nvm.index("BOOL NVMAsyncScheduleJoin")]
state = c[c.index("    static struct", c.index("#ifdef MIWI_PRO_ASYNC_TX")):c.index("    #define DIRECT_TX_IDLE")]
join = c[c.index("#ifdef MIWI_PRO_ASYNC_TX", c.index("void BroadcastJitter(BYTE range)\n")):c.index("\n    /****", c.index("static void SubtreeTask"))]
scan = c[c.rindex("#ifdef MIWI_PRO_ASYNC_TX", 0, c.index("BOOL MiWiPRO_ScanStart")):c.index("\n#endif\n#endif", c.index("MIWI_REJOIN_STATUS MiWiPRO_RejoinTask"))+len("\n#endif\n#endif")]
mock = r"""
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
typedef uint8_t BYTE, BOOL;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef union { WORD Val; BYTE v[2]; } WORD_VAL;
typedef struct { DWORD Val; } MIWI_TICK;
#define TRUE 1
#define FALSE 0
#define MIWI_PRO_ASYNC_TX
#define NVM_ASYNC_ENABLED
#define ENABLE_SECURITY
#define ENABLE_NETWORK_FREEZER
#define ENABLE_INDIRECT_MESSAGE
#define ENABLE_ROUTING_UPDATE
#define ENABLE_TIME_SYNC
#define ROUTING_UPDATE_EXPIRATION 3
#define ADDITIONAL_NODE_ID_SIZE 1
#define ACTIVE_SCAN_RESULT_SIZE 4
#define CONNECTION_SIZE 5
#define NUM_COORDINATOR 8
#define FULL_CHANNEL_MAP 0x07fff800U
#define MY_ADDRESS_LENGTH 8
#define MIWI_PRO_HEADER_LEN 11
#define MIWI_PRO_STACK_REPORT_TYPE 0
#define ROLE_COORDINATOR 1
#define ROLE_PAN_COORDINATOR 2
#define ROLE_FFD_END_DEVICE 0
#define ONE_SECOND 1000u
#define MRF_TX_PENDING 1
#define MRF_TX_OK 2
#define MAC_COMMAND_ASSOCIATION_REQUEST 1
#define MAC_COMMAND_ASSOCIATION_RESPONSE 2
#define MAC_COMMAND_BEACON_REQUEST 7
#define ASSOCIATION_SUCCESSFUL 0
#define ROUTING_TABLE_BROADCAST 2
#define FAMILY_TREE_BROADCAST 2
#define ENABLE_ALL_CONN 0
#define PACKET_TYPE_COMMAND 3
#define nvmFamilyTree 101
#define nvmConnectionTable 0
#define MiApp_CB_AllowConnection(i) TRUE
"""
stubs = r"""
typedef struct {
    WORD_VAL PANID, AltAddress; BYTE Address[8];
    union {BYTE Val; struct {unsigned char unused:2,longAddressValid:1,shortAddressValid:1,pad:3,isValid:1;} bits;} status;
    BYTE PeerInfo[1];
} CONNECTION_ENTRY;
typedef struct {
    WORD_VAL PANID; BYTE Channel, Address[2], LQIValue, RSSIValue;
    struct {struct {BYTE Role, Direct, AllowJoin, altSrcAddr, SecurityEn;} bits;} Capability;
} ACTIVE_SCAN_RESULT;
static CONNECTION_ENTRY ConnectionTable[5], staged;
static NVM_JOIN_STATE snapshot;
static ACTIVE_SCAN_RESULT ActiveScanResults[4];
static BYTE role, myParent=4, security=1, ConnMode, currentChannel=11, directCount, ActiveScanResultIndex;
static BYTE asyncIndirectActive=255, asyncIndirectPending=255, myLongAddress[8]={6}, AdditionalNodeID[1]={5};
static BYTE tempLongAddress[8], FamilyTree[8], RoutingTable[1], NeighborRoutingTable[8][1], RouterFailures[8], RoutingUpdateCounter[8];
static struct {BYTE Val; struct {BYTE Role, Security;} bits;} MiWiPROCapacityInfo;
static struct {struct {BYTE memberOfNetwork, searchingForNetwork, RxHasUserData, MiWiPROAckInProgress;} bits;} MiWiPROStateMachine;
static struct {BYTE Val; struct {BYTE COMM_ROUTING_TABLE, COMM_FAMILY_TREE;} bits;} MiWiPROStatus;
static struct {BYTE PayloadLen, altSourceAddress, *SourceAddress, Payload[60]; WORD_VAL SourcePANID;
               struct {struct {BYTE sourcePrsnt, secEn;} bits;} flags;} MACRxPacket;
static WORD_VAL myPANID={42}, myShortAddress;
static MIWI_TICK ticks, backgroundTaskTick, TimeSyncTick;
static DWORD ScanTime[15]={[9]=500};
static struct {DWORD Val;} IncomingFrameCounter[5];
static BYTE tx, fault, busy, nvFault, saves, request[8], length, target, src[8]={9};
static BYTE TxBuffer[60], TxData, approved[12], forwarded[12], sent;
static WORD programmed;
static MIWI_TICK MiWi_TickGet(void){return ticks;}
#define MiWi_TickGetDiff(a,b) ((DWORD)((a).Val-(b).Val))
static BOOL MiApp_MessageAvailable(void){return FALSE;}
static void MiApp_DiscardMessage(void){assert(0);}
static BYTE findNextNetworkEntry(void){
    for(BYTE i=0;i<5;i++) if(!ConnectionTable[i].status.bits.isValid)return i;
    return 255;
}
static BYTE SearchForLongAddress(void){
    for(BYTE i=0;i<5;i++) if(ConnectionTable[i].status.bits.isValid &&
        !memcmp(tempLongAddress,ConnectionTable[i].Address,8))return i;
    return 255;
}
static BOOL MRF24J40_SpiFaultActive(void){return fault;}
static BOOL MRF24J40_StartBeaconRequest(BYTE cmd,BYTE channel){
    assert(cmd==7 && channel==11 && !tx);tx=1;return TRUE;
}
static BYTE MRF24J40_PollTx(void){return tx;}
static void MRF24J40_ReleaseTx(void){assert(tx!=1);tx=0;}
static BOOL MiMAC_SetChannel(BYTE channel,BYTE offset){return channel==11 && !offset;}
static BOOL MiMAC_SetAltAddress(BYTE *addr,BYTE *pan){assert(pan[0]==42);memcpy(&programmed,addr,2);return !fault;}
static BOOL MRF24J40_StartAssociation(BYTE *dest, WORD_VAL pan,BYTE *req,BYTE len){
    assert(pan.Val==42 && !dest[0] && !tx && programmed==65535);
    target=dest[1];length=len;memcpy(request,req,len);tx=1;return TRUE;
}
static BOOL NVMAsyncBusy(void){return busy;}
static BOOL NVMFaultActive(void){return nvFault;}
static BOOL NVMAsyncScheduleJoin(BYTE slot, const BYTE *entry,const NVM_JOIN_STATE *s){
    assert(slot<5 && !busy && !nvFault);busy=1;saves++;snapshot=*s;memcpy(&staged,entry,sizeof(staged));return TRUE;
}
static void MiApp_FlushTx(void){TxData=0;}
static void MiApp_WriteData(BYTE b){TxBuffer[TxData++]=b;}
static BOOL MiApp_UnicastAddress(BYTE *a,BOOL permanent,BOOL secure){
    assert(!a[0] && !a[1] && !permanent && secure && TxData==12);
    memcpy(forwarded,TxBuffer,12);return TRUE;
}
static BOOL MiWiPRO_QueueUnicast(BYTE i,BOOL secure,const BYTE *p,BYTE n){
    assert(i==1 && secure && n==12);memcpy(approved,p,12);return TRUE;
}
static BOOL SendMACPacket(BYTE *p,BYTE *e,BYTE type,BYTE mode){
    assert(*p==42 && *e==9 && type==3 && !mode && TxData==7);
    ++sent;return TRUE;
}
"""
test = r"""
static void peer(BYTE slot,WORD address,BYTE eui){
    ConnectionTable[slot].PANID=myPANID;ConnectionTable[slot].AltAddress.Val=address;
    ConnectionTable[slot].Address[0]=eui;ConnectionTable[slot].status.Val=0xBF;
}
static void setup(BYTE r){
    memset(&recovery,0,sizeof recovery);memset(&serving,0,sizeof serving);
    memset(ConnectionTable,0,sizeof ConnectionTable);
    memset(FamilyTree,0,sizeof FamilyTree);
    role=r;myShortAddress.Val=r==1 ? 0x300 : 0x101;myParent=4;
    MiWiPROStateMachine.bits.memberOfNetwork=1;
    MiWiPROCapacityInfo.Val=0x41;MiWiPROCapacityInfo.bits.Security=1;
    FamilyTree[3]=1;FamilyTree[4]=3;RoutingTable[0]=18;
    peer(4,0x100,1);for(BYTE i=0;i<4;i++)peer(i,0x301+i,20+i);
    MACRxPacket.SourceAddress=src;MACRxPacket.flags.bits.sourcePrsnt=1;MACRxPacket.SourcePANID=myPANID;
}
static void beacon(BYTE index,BYTE id,WORD pan,BYTE quality){
    ACTIVE_SCAN_RESULT *r=&ActiveScanResults[index];
    r->Channel=11;r->PANID.Val=pan;r->Address[1]=id;r->LQIValue=quality;
    r->Capability.bits.Direct=r->Capability.bits.AllowJoin=r->Capability.bits.altSrcAddr=1;
    r->Capability.bits.Role=id?1:2;r->Capability.bits.SecurityEn=1;
    ActiveScanResultIndex=index+1;
}
static void start(void){
    ticks.Val+=recovery.delay-1;assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_WAIT);
    ++ticks.Val;directCount=1;assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_WAIT);directCount=0;
    assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_BUSY && !MiWiPROStateMachine.bits.memberOfNetwork);
    assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_BUSY && tx==1);
    tx=2;MiWiPRO_RejoinTask(1);ticks.Val+=500;
}
static void response(BYTE lo,BYTE hi){
    BYTE *p=MACRxPacket.Payload;
    MACRxPacket.PayloadLen=7;p[1]=lo;p[2]=hi;p[3]=0;p[5]=target;p[6]=recovery.token;
    AssociationResponse();
}
int main(void){
    setup(2);assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_IDLE);
    setup(0);ticks.Val=UINT32_MAX-300;
    assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_WAIT);
    DWORD delay=recovery.delay;
    assert(MiWiPRO_RejoinTask(0)==MIWI_REJOIN_IDLE && !recovery.exponent);
    myLongAddress[7]++;assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_WAIT && delay!=recovery.delay);
    for(unsigned i=0;i<7;i++){
        DWORD window=1000u<<(i>4?4:i);
        assert(recovery.delay>=window && recovery.delay<=window+window/2);
        start();assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_WAIT);
        assert(myShortAddress.Val==0x101 && MiWiPROStateMachine.bits.memberOfNetwork && !saves);
    }
    start();beacon(0,5,43,250);beacon(1,2,42,90);beacon(2,1,42,100);
    assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_BUSY && target==1 && length==3 && !(request[1]&64));
    tx=3;assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_BUSY && target==2);
    response(0,3);assert(!association.received);response(2,2);
    tx=2;assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_BUSY && busy && saves==1);
    assert(snapshot.parent==4 && snapshot.role==0 && staged.AltAddress.Val==0x200);
    assert(myShortAddress.Val==0x101 && !MiWiPROStateMachine.bits.memberOfNetwork);
    busy=0;assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_DONE && myShortAddress.Val==0x202);
    assert(myParent==4 && role==0 && RoutingTable[0]==4 && !recovery.exponent);
    setup(1);CONNECTION_ENTRY children[4];memcpy(children,ConnectionTable,sizeof children);
    assert(!SafeAncestor(3,4) && !SafeAncestor(3,3) && SafeAncestor(3,0));
    FamilyTree[5]=6;FamilyTree[6]=5;assert(!SafeAncestor(3,5));FamilyTree[5]=255;assert(!SafeAncestor(3,5));
    MiWiPRO_RejoinTask(1);start();beacon(0,4,42,210);beacon(1,3,42,220);beacon(2,2,42,10);
    MiWiPRO_RejoinTask(1);assert(target==2 && length==5 && request[3]==3);
    response(1,2);assert(!association.received);response(0,5);assert(!association.received);
    MACRxPacket.Payload[2]=3;MACRxPacket.Payload[6]++;AssociationResponse();assert(!association.received);
    response(0,3);tx=2;MiWiPRO_RejoinTask(1);assert(busy && FamilyTree[3]==1);
    busy=0;assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_DONE);
    assert(role==1 && myShortAddress.Val==0x300 && FamilyTree[3]==2 && FamilyTree[4]==3);
    assert(RoutingTable[0]==20 && !memcmp(children,ConnectionTable,sizeof children));

    /* Replay the actual relay -> PAN -> relay exchange. */
    setup(1);myShortAddress.Val=0x200;ConnectionTable[0].status.Val=0;
    MACRxPacket.Payload[3]=3;MACRxPacket.Payload[4]=17;RequestSubtree();
    assert(serving.phase==RP_WAIT_PAN && forwarded[1]==REPARENT_REQUEST);
    unsigned char relay[sizeof serving];memcpy(relay,&serving,sizeof serving);
    serving.phase=RP_IDLE;role=2;myShortAddress.Val=0;peer(0,0x300,9);peer(1,0x200,2);
    WORD_VAL from={0x200},pan={0};
    MACRxPacket.PayloadLen=23;memcpy(MACRxPacket.Payload+11,forwarded,12);
    SubtreeReport(from,myPANID);assert(!serving.phase);
    MACRxPacket.flags.bits.secEn=1;
    FamilyTree[2]=3;SubtreeReport(from,myPANID);assert(!serving.phase);
    FamilyTree[2]=0;MACRxPacket.Payload[15]++;SubtreeReport(from,myPANID);assert(!serving.phase);
    MACRxPacket.Payload[15]--;SubtreeReport(from,myPANID);assert(serving.phase==RP_SAVE_TREE && busy);
    assert(snapshot.family[3]==2 && !(snapshot.routes&8) && staged.status.Val==0x9D);
    SubtreeTask();assert(!approved[1]);busy=0;SubtreeTask();assert(approved[1]==REPARENT_APPROVED);
    setup(1);myShortAddress.Val=0x200;ConnectionTable[0].status.Val=0;
    memcpy(&serving,relay,sizeof serving);memcpy(MACRxPacket.Payload+11,approved,12);
    SubtreeReport(from,myPANID);assert(!busy);SubtreeReport(pan,myPANID);assert(busy);
    assert(snapshot.parent==4 && snapshot.family[3]==2 && (snapshot.routes&8));
    SubtreeTask();assert(!sent);busy=0;SubtreeTask();assert(sent==1 && TxBuffer[5]==2 && TxBuffer[6]==17);
    assert(ConnectionTable[0].AltAddress.Val==0x300 && FamilyTree[3]==2);
    /* Direct PAN recovery also preserves the child prefix and EUI. */
    setup(2);myShortAddress.Val=0;peer(0,0x300,9);
    MACRxPacket.Payload[3]=3;MACRxPacket.Payload[4]=42;
    RequestSubtree();assert(busy && snapshot.parent==255 && snapshot.family[3]==0);
    assert(snapshot.routes&8);busy=0;SubtreeTask();
    assert(sent==2 && TxBuffer[2]==3 && !TxBuffer[5] && TxBuffer[6]==42);
    setup(1);myShortAddress.Val=0x200;ConnectionTable[0].status.Val=0;
    RequestSubtree();assert(serving.phase==RP_WAIT_PAN);
    ticks.Val+=ONE_SECOND;SubtreeTask();assert(!serving.phase && !busy && sent==2);
    setup(0);MiWiPRO_RejoinTask(1);start();beacon(0,2,42,20);MiWiPRO_RejoinTask(1);
    response(2,2);tx=2;MiWiPRO_RejoinTask(1);nvFault=1;busy=0;
    assert(MiWiPRO_RejoinTask(1)==MIWI_REJOIN_FAULT && !MiWiPROStateMachine.bits.memberOfNetwork);
    assert(myShortAddress.Val==0x101);
    puts("PASS: foreground rejoin, stagger, rollover, retries, durable publication, subtree authorization and child retention");
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "rejoin.c"
    path.write_text("\n".join([mock, types, stubs, state, join, scan, test]))
    exe = path.with_suffix(".exe")
    subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-Wall", "-Wextra", "-Werror",
                    str(path), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True, timeout=5)
