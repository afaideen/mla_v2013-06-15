"""Host test of the PIC32 scanner and beacon request with simulated RF and ticks."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
stack = root / "WirelessProtocols/MiWiPRO"
h = (stack / "MiWiPRO.h").read_text()
c = (stack / "MiWiPRO.c").read_text()
radio = (root / "Transceivers/MRF24J40/MRF24J40.c").read_text()
demo = (root / "DemoCustom.c").read_text()
assert "else if (scanPending || waitForRescan || selectingParent || joiningParent)" in demo
assert "scanPending = MiWiPRO_ScanStart(11, scanChannelBitmap)" in demo

stubs = r"""
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
typedef uint8_t BYTE, BOOL;
typedef uint32_t DWORD, MIWI_TICK;
#define TRUE 1
#define FALSE 0
#define ACTIVE_SCAN_RESULT_SIZE 3
#define FULL_CHANNEL_MAP 0x07fff800U
#define MAC_COMMAND_BEACON_REQUEST 7
#define PACKET_TYPE_COMMAND 3
#define MRF_TX_PENDING 1
#define MRF_TX_OK 2
#define MRF_TX_TIMEOUT 4
static struct {BYTE Channel;} ActiveScanResults[ACTIVE_SCAN_RESULT_SIZE];
static struct {struct {BOOL memberOfNetwork, searchingForNetwork;} bits;} MiWiPROStateMachine;
static BYTE currentChannel=11, directCount, ActiveScanResultIndex;
#ifdef ENABLE_INDIRECT_MESSAGE
static BYTE asyncIndirectActive=255, asyncIndirectPending=255;
#endif
static DWORD ticks, ScanTime[15]={[11]=10};
static BYTE tx, releases, starts, fault, reject, badChannel;
static DWORD MiWi_TickGet(void){return ticks;}
static DWORD MiWi_TickGetDiff(DWORD a,DWORD b){return a-b;}
static BOOL MRF24J40_SpiFaultActive(void){return fault;}
static BOOL MiMAC_SetChannel(BYTE ch,BYTE offset){return !fault && ch!=badChannel && !offset;}
static BYTE MRF24J40_PollTx(void){return tx;}
static void MRF24J40_ReleaseTx(void){assert(tx!=MRF_TX_PENDING); releases++;tx=0;}
typedef struct {
    union {DWORD Val; struct {BYTE packetType,broadcast,sourcePrsnt,ackReq;} bits;} flags;
    BOOL altDestAddr,altSrcAddr;
    BYTE *DestAddress;
    struct {unsigned Val;} DestPANID;
} MAC_TRANS_PARAM;
static BOOL SendPacketInternal(MAC_TRANS_PARAM p,BYTE *data,BYTE len,BOOL async){
    assert(async && p.flags.bits.broadcast && !p.flags.bits.ackReq);
    assert(p.flags.bits.packetType==3 && p.flags.bits.sourcePrsnt);
    assert(!p.DestAddress && p.DestPANID.Val==65535 && p.altDestAddr && !p.altSrcAddr);
    assert(len==2 && data[0]==7 && data[1]==currentChannel && !tx);
    if(reject)return FALSE;
    starts++;tx=MRF_TX_PENDING;return TRUE;
}
"""
types = h[h.index("typedef enum",h.index("/* Foreground, unassociated")):h.index("} MIWI_SCAN_STATUS;")+len("} MIWI_SCAN_STATUS;")]
state = c[c.index("    static struct",c.index("#ifdef MIWI_PRO_ASYNC_TX")):c.index("    #define DIRECT_TX_IDLE")]
driver = radio[radio.index("    BOOL MRF24J40_StartBeaconRequest"):radio.index("    BOOL MRF24J40_StartAsyncTx")]
scanner = c[c.index("BOOL MiWiPRO_ScanStart"):c.index("#endif",c.index("activeScan.transmitting = TRUE;"))]
main = r"""
int main(void){
    BYTE n=99;
    DWORD map=(1U<<12)|(1U<<26)|1;
    assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_IDLE && !n);
    assert(!MiWiPRO_ScanStart(0,map) && !MiWiPRO_ScanStart(15,map));
    assert(!MiWiPRO_ScanStart(11,1));
    directCount=1; assert(!MiWiPRO_ScanStart(11,map)); directCount=0;
    MiWiPROStateMachine.bits.memberOfNetwork=1;assert(!MiWiPRO_ScanStart(11,map));
    MiWiPROStateMachine.bits.memberOfNetwork=0;
#ifdef ENABLE_INDIRECT_MESSAGE
    asyncIndirectPending=1;assert(!MiWiPRO_ScanStart(11,map));asyncIndirectPending=255;
#endif
    assert(MiWiPRO_ScanStart(11,map) && !MiWiPRO_ScanStart(11,map));
    assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_BUSY && currentChannel==12);
    assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_BUSY && starts==1 && !releases);
    ticks=UINT32_MAX-5;tx=MRF_TX_OK;
    assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_BUSY && releases==1);
    ActiveScanResultIndex=1;ticks+=9;
    assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_BUSY && !n && starts==1);
    ticks++;assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_BUSY && currentChannel==26 && starts==2);
    tx=MRF_TX_OK;MiWiPRO_ScanTask(NULL);ticks+=10;
    assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_DONE && n==1 && currentChannel==11);
    assert(!MiWiPROStateMachine.bits.searchingForNetwork && releases==2);
    assert(MiWiPRO_ScanStart(11,map));MiWiPRO_ScanTask(NULL);MiWiPRO_ScanCancel();
    assert(MiWiPRO_ScanTask(NULL)==MIWI_SCAN_BUSY && releases==2);
    tx=MRF_TX_OK;assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_CANCELLED && !n && releases==3);
    assert(MiWiPRO_ScanStart(11,map));MiWiPRO_ScanTask(NULL);tx=MRF_TX_TIMEOUT;
    assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_FAILED && currentChannel==11 && releases==4);
    reject=1;assert(MiWiPRO_ScanStart(11,map));assert(MiWiPRO_ScanTask(NULL)==MIWI_SCAN_FAILED);
    reject=0;badChannel=12;assert(MiWiPRO_ScanStart(11,map));
    assert(MiWiPRO_ScanTask(NULL)==MIWI_SCAN_FAILED && currentChannel==11);
    badChannel=0;assert(MiWiPRO_ScanStart(11,map));MiWiPRO_ScanTask(NULL);
    tx=MRF_TX_OK;ActiveScanResultIndex=3;
    assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_DONE && n==3 && currentChannel==11);
    assert(MiWiPRO_ScanStart(11,map));MiWiPRO_ScanTask(NULL);
    tx=MRF_TX_OK;MiWiPRO_ScanTask(NULL);fault=1;
    assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_BUSY && !n);
    fault=0;assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_FAILED && currentChannel==11);
    assert(MiWiPRO_ScanStart(11,1U<<12));MiWiPRO_ScanTask(NULL);
    tx=MRF_TX_OK;MiWiPRO_ScanTask(NULL);ticks+=10;
    assert(MiWiPRO_ScanTask(&n)==MIWI_SCAN_DONE && !n);
    fault=1;assert(!MiWiPRO_ScanStart(11,map));
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / "scan.c"
    src.write_text(stubs + types + "\n" + state + driver + scanner + main)
    for flags in ([], ["-DENABLE_INDIRECT_MESSAGE"]):
        subprocess.run(["cc","-std=c99","-Wall","-Wextra","-Werror",*flags,str(src),"-o",str(src.with_suffix(""))],check=True)
        subprocess.run([str(src.with_suffix(""))],check=True,timeout=5)
print("PASS: active scan with and without indirect TX")
