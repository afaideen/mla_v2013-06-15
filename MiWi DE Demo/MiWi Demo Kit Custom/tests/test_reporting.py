"""Compile production sample tracking and the periodic task at multiple capacities."""
from pathlib import Path
import os
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "TempDemo.c").read_text(encoding="utf-8")
header = (root / "TempDemo.h").read_text(encoding="utf-8")
base = (root / "tests/test_temperature_decoder.py").read_text(encoding="utf-8")
stubs = re.search(r"stubs = r'''([\s\S]*?)'''", base).group(1)
stubs = stubs.replace("#define CONNECTION_SIZE 5", "static DWORD ticks;").replace("t.Val=123", "t.Val=ticks")
types = header[header.index("#define TEMP_PKT_LENGTH"):header.index("#if defined(__PIC32MX__) && defined(MRF24J40)")]
types += header[header.index("#define APP_REPORT_SECONDS"):header.index("/* Foreground application RX FIFO")]
decoder = source[source.index("/* Foreground-owned samples"):source.index("BOOL Run_Demo;")]
task = source[source.index("/* BEGIN APP_REPORT */"):source.index("/* END APP_REPORT */")]
stack = (root / "WirelessProtocols/MiWiPRO/MiWiPRO.h").read_text()
radio = (root / "Transceivers/MRF24J40/MRF24J40.h").read_text()
types += stack[stack.index("typedef enum", stack.index("#define MIWI_PRO_ASYNC_TX")):stack.index("} MIWI_SYNC_TX_INFO;")+len("} MIWI_SYNC_TX_INFO;")]
types += radio[radio.rindex("typedef enum", 0, radio.index("} MRF_MAC_RESULT;")):radio.index("} MRF_MAC_RESULT;")+len("} MRF_MAC_RESULT;")]
mock = r'''
#define MIWI_PRO_ASYNC_TX
#define ROLE_PAN_COORDINATOR 2
#define ONE_SECOND 1000UL
#define NUM_COORDINATOR 8
BYTE myParent;
static struct {struct {BYTE memberOfNetwork;} bits;} MiWiPROStateMachine;
static BYTE role, calls, fault, success, security=1;
static DWORD MiWi_TickGetDiff(MIWI_TICK a, MIWI_TICK b) {return a.Val-b.Val;}
static BOOL MRF24J40_SpiFaultActive(void) {return fault;}
static BYTE ReadTempSensor_WirelessEvalBoard(void) {return 27;}
static DWORD RTCC_GetTimestamp(void) {return 0x12345678UL;}
static BYTE payload[11], length;
static BYTE cause=MRF_MAC_NO_ACK_LIKELY;
static MIWI_NETWORK_RESULT outcome=MIWI_NET_MAC_FAILED;
static WORD relay;
static void MiApp_FlushTx(void) {length=0;}
static void MiApp_WriteData(BYTE value) {assert(length<11);payload[length++]=value;}
static BOOL MiApp_UnicastConnectionEx(BYTE peer, BOOL secure, MIWI_SYNC_TX_INFO *info)
{
    BYTE expected[11]={3,0x12,0x34,0x56,0x78,1,14,0,0,0,2};
    assert(peer==2 && secure && length==11 && !memcmp(payload,expected,11));
    memset(info,0,sizeof(*info));
    info->destination=ConnectionTable[peer].AltAddress.Val;
    info->nextHop=relay ? relay : info->destination;
    info->networkResult=success ? MIWI_NET_ACKED : outcome;
    info->macAttempted=success || outcome==MIWI_NET_MAC_FAILED || outcome==MIWI_NET_ACK_TIMEOUT;
    info->macResult=success || outcome==MIWI_NET_ACK_TIMEOUT ? MRF_MAC_SUCCESS : cause;
    info->retryCount=info->macResult==MRF_MAC_NO_ACK_LIKELY ? 3 : 0;
    ++calls;
    return success;
}
'''
test = r'''
int main(void)
{
    BYTE i, active, addr[2]={0,0}, p[11]={3};
    RECEIVED_MESSAGE m;
    APP_REPORT_STATS stats;
    APP_REPORT_DIAGNOSTICS diag;
    APP_TEMP_RECORD sample;
    DWORD ok,bad;
    memset(&m,0,sizeof m);
    myPANID.Val=m.SourcePANID.Val=42;
    m.Payload=p;m.PayloadSize=11;m.SourceAddress=addr;
    m.flags.bits.srcPrsnt=m.flags.bits.altSrcAddr=1;
    ticks=0xfffff000UL;role=ROLE_PAN_COORDINATOR;
    APP_TempReset();APP_ReportReset();
    for(i=0;i<CONNECTION_SIZE;++i)
    {
        ConnectionTable[i].status.bits.isValid=1;
        ConnectionTable[i].status.bits.shortAddressValid=1;
        ConnectionTable[i].status.bits.longAddressValid=1;
        ConnectionTable[i].PANID.Val=42;
        ConnectionTable[i].AltAddress.Val=addr[0]=p[10]=i+1;
        assert(APP_TempHandleMessage(&m));
    }
    ticks+=40000;
    for(i=0;i<CONNECTION_SIZE;++i) APP_ReportTask();
    APP_TempGetStats(&ok,&bad,&active);
    assert(ok==CONNECTION_SIZE && !bad && !active && !calls);
    assert(APP_TempHandleMessage(&m));
    assert(APP_TempGetRecord(CONNECTION_SIZE-1,&sample));
    assert(!sample.stale && sample.recoveries==1 && sample.packetCount==2);
    ConnectionTable[0].AltAddress.Val=2*CONNECTION_SIZE;
    addr[0]=p[10]=2*CONNECTION_SIZE;
    assert(APP_TempHandleMessage(&m) && APP_TempGetRecord(0,&sample));
    assert(sample.packetCount==1 && !sample.recoveries);
    ConnectionTable[0].Address[0]++;
    assert(!APP_TempGetRecord(0,&sample));

    MiWiPROStateMachine.bits.memberOfNetwork=1;
    role=0;myParent=2;myShortAddress.Val=2;
    ConnectionTable[2].AltAddress.Val=0;
    ticks=0xffffff00UL;APP_ReportReset();
    ticks+=1499;APP_ReportTask();assert(!calls);
    ++ticks;fault=1;APP_ReportTask();assert(!calls);
    APP_ReportTask();APP_ReportGetDiagnostics(&diag);assert(diag.spiDeferred==1);
    fault=0;APP_ReportTask();assert(calls==1);
    ticks+=10000;APP_ReportTask();
    ticks+=10000;APP_ReportTask();APP_ReportGetStats(&stats);
    assert(stats.consecutive==3 && stats.failed==3 && calls==3);
    APP_ReportGetDiagnostics(&diag);
    assert(diag.parentNoAck==3 && diag.hardwareRetries==9 && stats.failedStreak==3);
    success=1;ticks+=19999;APP_ReportTask();assert(calls==3);
    ++ticks;APP_ReportTask();APP_ReportGetStats(&stats);
    assert(stats.sent==1 && stats.recovered==1 && !stats.consecutive);
    myParent=255;ticks+=10000;APP_ReportTask();assert(calls==4);
    myParent=2;ConnectionTable[2].PANID.Val=8;
    ticks+=10000;APP_ReportTask();assert(calls==4);
    ConnectionTable[2].PANID.Val=42;MiWiPROStateMachine.bits.memberOfNetwork=0;
    ticks+=10000;APP_ReportTask();assert(calls==4);
    APP_ReportGetDiagnostics(&diag);
    assert(diag.invalidNetwork==1 && diag.invalidParent==2);
    MiWiPROStateMachine.bits.memberOfNetwork=1;success=0;
    APP_ReportReset();
    cause=MRF_MAC_CHANNEL_BUSY;ticks+=20000;APP_ReportTask();
    cause=MRF_MAC_SPI_FAULT;ticks+=20000;APP_ReportTask();
    cause=MRF_MAC_TIMEOUT;ticks+=20000;APP_ReportTask();
    APP_ReportGetStats(&stats);
    assert(stats.failedStreak==3 && !stats.consecutive);
    cause=MRF_MAC_NO_ACK_LIKELY;relay=0x100;ticks+=20000;APP_ReportTask();
    relay=0;ticks+=20000;APP_ReportTask();
    outcome=MIWI_NET_NO_ROUTE;ticks+=20000;APP_ReportTask();
    outcome=MIWI_NET_ROUTE_INVALIDATED;ticks+=20000;APP_ReportTask();
    outcome=MIWI_NET_DUPLICATE;ticks+=20000;APP_ReportTask();
    APP_ReportGetStats(&stats);
    assert(stats.consecutive==1 && stats.failed==8);
    outcome=MIWI_NET_ACK_TIMEOUT;ticks+=20000;APP_ReportTask();
    APP_ReportGetStats(&stats);APP_ReportGetDiagnostics(&diag);
    assert(!stats.consecutive && stats.failed==9 && diag.networkAckTimeout==1);
    assert(diag.channelBusy==1 && diag.spiFault==1 && diag.macTimeout==1);
    assert(diag.noRoute==1 && diag.routeInvalidated==1 && diag.duplicate==1);
    assert(diag.parentNoAck==1 && diag.otherHopNoAck==1 && diag.hardwareRetries==6);
    outcome=MIWI_NET_MAC_FAILED;ticks+=20000;APP_ReportTask();
    ConnectionTable[2].AltAddress.Val=0x200;ticks+=20000;APP_ReportTask();
    APP_ReportGetStats(&stats);assert(stats.consecutive==1);
    APP_ReportRejoined();APP_ReportGetStats(&stats);
    assert(!stats.consecutive && stats.failed && stats.failedStreak==APP_PARENT_LIMIT);
    APP_ReportGetDiagnostics(&diag);assert(diag.parentNoAck);
    success=1;ticks+=1000;APP_ReportTask();APP_ReportGetStats(&stats);
    assert(!stats.failedStreak && stats.recovered==1);
    APP_ReportReset();APP_ReportGetStats(&stats);
    APP_ReportGetDiagnostics(&diag);assert(!diag.parentNoAck && !diag.hardwareRetries);
    assert(!stats.consecutive && !stats.sent && !stats.failed);
    printf("PASS: %d slots, aging, reuse, rollover, parent failure and recovery\n",CONNECTION_SIZE);
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    c, exe = Path(tmp) / "report.c", Path(tmp) / "report"
    c.write_text(stubs + types + decoder + mock + task + test, encoding="utf-8")
    for size in (5, 16, 64):
        subprocess.run([os.environ.get("CC","cc"), "-std=c89", "-pedantic-errors",
                        "-Wall", "-Wextra", "-Werror", f"-DCONNECTION_SIZE={size}",
                        str(c), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)

# The console concatenates these lines into one fixed PIC32 buffer.
demo = (root / "DemoCustom.c").read_text(encoding="utf-8")
capacity = int(re.search(r"char rxReport\[(\d+)\]", demo).group(1))
start = demo.index("sprintf(rxReport")
block = demo[start:demo.index("rxReportPos = 0;", start)]
formats = re.findall(r'"(\[.*?\\n)"', block)
assert len(formats) == block.count("sprintf(") and "[PARENT]" in formats[-1]
# Ten digits bound both unsigned int and unsigned long on this target.
bound = sum(len(re.sub(r"%l?u", "9" * 10, line)) for line in formats) + 1
assert bound <= capacity, (bound, capacity)
print("PASS: console report fits at maximum counter widths")
