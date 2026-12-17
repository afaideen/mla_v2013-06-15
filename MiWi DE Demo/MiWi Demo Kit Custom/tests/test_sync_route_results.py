"""Exercise synchronous routing and unicast with simulated MAC and network ACKs."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
stack = root / 'WirelessProtocols/MiWiPRO'
s = (stack / 'MiWiPRO.c').read_text()
h = (stack / 'MiWiPRO.h').read_text()
radio = (root / 'Transceivers/MRF24J40/MRF24J40.h').read_text()
api = h[h.index('#define MIWI_PRO_ASYNC_TX'):h.index('#define MIWI_ASYNC_TX_DEPTH')]
start = s.rindex('#if defined(MIWI_PRO_ASYNC_TX)', 0, s.index('/* Copy the synchronous latch'))
end = s.index('\n    #endif', s.index('RouterFailures[parentNode] = 0;\n            return TRUE;', start))
route = s[start:end]
unicast = s[s.index('BOOL MiApp_UnicastConnection( INPUT'):s.index('BOOL MiApp_UnicastAddress(BYTE *DestAddress')]
driver = radio[radio.rindex('typedef struct', 0, radio.index('} MRF24J40_TX_SNAPSHOT;')):
               radio.index('} MRF_MAC_RESULT;') + len('} MRF_MAC_RESULT;')]
mock = r'''
#include <string.h>
#include <assert.h>
#define INPUT
#define TRUE 1
#define FALSE 0
#define IEEE_802_15_4
#define NWK_ROLE_COORDINATOR
#define ENABLE_INDIRECT_MESSAGE
#define NUM_COORDINATOR 8
#define CONNECTION_SIZE 4
#define MAX_ROUTING_FAILURE 3
#define PACKET_RECORD_SIZE 5
#define ROUTING_TABLE_BROADCAST 3
#define INDIRECT_MESSAGE_TIMEOUT_CYCLE 1
#define MIWI_PRO_HEADER_LEN 11
#define MIWI_PRO_ACK_TIMEOUT 2
#define Nop() ((void)0)
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef int BOOL,MIWI_TICK;
typedef union {WORD Val; BYTE v[2];} WORD_VAL;
WORD_VAL tempShortAddress,myShortAddress,myPANID,AcknowledgementAddr;
struct {struct {struct {int isValid;} bits;} status; WORD_VAL AltAddress,PANID;} ConnectionTable[4];
struct {struct {int COMM_ROUTING_TABLE,MiWiPROAckInProgress;} bits;} MiWiPROStatus,MiWiPROStateMachine;
struct {int RxCounter,MiWiPROSeq,StartTick;WORD_VAL AltSourceAddr;} PacketRecords[5];
struct {struct {int Val; struct {int ackReq,secEn;} bits;} flags; int altDestAddr,altSrcAddr; BYTE *DestAddress; WORD_VAL DestPANID;} MTP;
BYTE RouterFailures[8],FamilyTree[8],RoutingTable[1],NeighborRoutingTable[8][1],TxBuffer[64];
int backgroundTaskTick,MiWiPROAckRequired=1,MiWiPROSeqNum,AcknowledgementSeq,defaultHops,now,hop=2,mac,ack=1,calls;
#define MiWi_TickGet() (++now)
#define MiWi_TickGetDiff(x,y) ((x)-(y))
#define FindRoutingPath(x) hop
int room=1;
#define SaveIndirectMessage(a,b,c,d,e) room
#define MiMAC_SendPacket(a,b,c) (calls++,mac==1)
void MiWiPROTasks(void){mac=5;if(ack)MiWiPROStateMachine.bits.MiWiPROAckInProgress=0;}
'''
tests = r'''
int main(void)
{
    ConnectionTable[0].status.bits.isValid=1;
    ConnectionTable[0].AltAddress.Val=0x300;
    TxBuffer[11]=3;
    mac=1;
    assert(MiApp_UnicastConnection(0,0));
#ifndef LEGACY
    MIWI_SYNC_TX_INFO info;
    mac=1;
    assert(MiApp_UnicastConnectionEx(0,0,&info));
    assert(info.networkResult==MIWI_NET_ACKED && info.macResult==1 && mac==5);
    assert(info.destination==0x300 && info.nextHop==0x200);
    ack=0;mac=1;
    assert(!MiApp_UnicastConnectionEx(0,0,&info));
    assert(info.networkResult==MIWI_NET_ACK_TIMEOUT && info.macResult==1);
    assert(!RouterFailures[2]);
    MiWiPROAckRequired=0;
    for(int i=0;i<=6;i++){
        if(i==MRF_MAC_SUCCESS) continue;
        RouterFailures[2]=2;mac=i;
        assert(!MiApp_UnicastConnectionEx(0,0,&info));
        assert(info.networkResult==MIWI_NET_MAC_FAILED && info.macResult==i);
        assert(RouterFailures[2]==2+(i==MRF_MAC_NO_ACK_LIKELY));
        RouterFailures[2]=2;
        assert(!MiApp_UnicastConnection(0,0));
        assert(RouterFailures[2]==2+(i==MRF_MAC_NO_ACK_LIKELY));
    }
    calls=0;RouterFailures[2]=3;RoutingTable[0]=4;
    assert(!MiApp_UnicastConnectionEx(0,0,&info));
    assert(info.networkResult==MIWI_NET_ROUTE_INVALIDATED && !RoutingTable[0]);
    hop=255;
    assert(!MiApp_UnicastConnectionEx(0,0,&info));
    assert(info.networkResult==MIWI_NET_NO_ROUTE && !info.macAttempted);
    assert(!MiApp_UnicastConnectionEx(255,0,&info));
    assert(info.networkResult==MIWI_NET_INVALID_PEER);
    PacketRecords[0].RxCounter=1;
    PacketRecords[0].AltSourceAddr.Val=0x300;
    PacketRecords[0].MiWiPROSeq=MiWiPROSeqNum;
    assert(!MiApp_UnicastConnectionEx(0,0,&info));
    assert(info.networkResult==MIWI_NET_DUPLICATE);
    ConnectionTable[0].AltAddress.Val=0x81;
    assert(MiApp_UnicastConnectionEx(0,0,&info));
    assert(info.networkResult==MIWI_NET_INDIRECT_QUEUED && !info.macAttempted);
    room=0;
    assert(!MiApp_UnicastConnectionEx(0,0,&info));
    assert(info.networkResult==MIWI_NET_INDIRECT_REJECTED && !calls);
    ConnectionTable[0].AltAddress.Val=1;mac=1;
    assert(MiApp_UnicastConnectionEx(0,0,&info));
    assert(info.networkResult==MIWI_NET_HOP_OK && info.nextHop==1);
#endif
    return 0;
}
'''
source = mock + '\n#ifndef LEGACY\n' + driver + r'''
MRF_MAC_RESULT MRF24J40_GetTxDiagnostics(BOOL async, MRF24J40_TX_SNAPSHOT *out)
{
    assert(!async);
    out->txStatus=128;out->retryCount=2;
    return (MRF_MAC_RESULT)mac;
}
''' + api + '\n#endif\n' + route + '\n' + unicast + tests
with tempfile.TemporaryDirectory() as d:
    c = Path(d) / 'sync.c'
    exe = Path(d) / 'sync'
    c.write_text(source)
    for mode in ('-DLEGACY', '-DDIAGNOSTICS'):
        subprocess.run([os.environ.get('CC','cc'), '-std=c99', '-Wall', '-Werror',
                        mode, str(c), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
print('PASS: synchronous network outcomes and legacy routing')
