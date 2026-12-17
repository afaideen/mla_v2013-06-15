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
static BOOL APP_SendPacket(BYTE peer, BOOL secure, const BYTE *p, BYTE length)
{
    BYTE expected[11]={3,0x12,0x34,0x56,0x78,1,14,0,0,0,2};
    assert(peer==2 && secure && length==11 && !memcmp(p,expected,11));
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
    fault=0;APP_ReportTask();assert(calls==1);
    ticks+=10000;APP_ReportTask();
    ticks+=10000;APP_ReportTask();APP_ReportGetStats(&stats);
    assert(stats.consecutive==3 && stats.failed==3 && calls==3);
    success=1;ticks+=19999;APP_ReportTask();assert(calls==3);
    ++ticks;APP_ReportTask();APP_ReportGetStats(&stats);
    assert(stats.sent==1 && stats.recovered==1 && !stats.consecutive);
    myParent=255;ticks+=10000;APP_ReportTask();assert(calls==4);
    myParent=2;ConnectionTable[2].PANID.Val=8;
    ticks+=10000;APP_ReportTask();assert(calls==4);
    ConnectionTable[2].PANID.Val=42;MiWiPROStateMachine.bits.memberOfNetwork=0;
    ticks+=10000;APP_ReportTask();assert(calls==4);
    APP_ReportReset();APP_ReportGetStats(&stats);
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
