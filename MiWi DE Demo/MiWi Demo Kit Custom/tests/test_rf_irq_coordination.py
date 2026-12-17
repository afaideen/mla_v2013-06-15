#!/usr/bin/env python3
"""Exercise real MRF24J40 INT2 status handling and IRQ coordination logic."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "Transceivers/MRF24J40/MRF24J40.c").read_text(encoding="utf-8")
policy = source[source.index("/* PHASE16.6 IRQ COORDINATION BEGIN */"):
                source.index("/* PHASE16.6 IRQ COORDINATION END */")]
start = source.index("    void InterruptHandling(void)\n    {")
end = source.index("\n    }", start) + len("\n    }")
handler = source[start:end]
stubs = r'''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t BYTE;
typedef uint32_t DWORD;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#define RADIO_SPI_GUARD 1
#define __PIC32MX__ 1
#define READ_ISRSTS 0x62
static BYTE RFIE=1, RFIF=0, RF_INT_PIN=1, LED2=0;
static BOOL radioSpiFault=FALSE;
#define RADIO_SPI_FAILED() radioSpiFault
static union {
    BYTE Val;
    struct { BYTE RF_TXIF:1; BYTE :2; BYTE RF_RXIF:1; BYTE SECIF:1; BYTE :3; } bits;
} flags;
typedef struct { DWORD Val; } MIWI_TICK;
static DWORD ticks;
#define _CP0_GET_COUNT() (++ticks)
static MIWI_TICK MiWi_TickGet(void) { MIWI_TICK t; t.Val=++ticks; return t; }
#define MiWi_TickGetDiff(a,b) ((a).Val-(b).Val)
static struct { DWORD coreRxMax, coreRxTotal, coreRxSamples, maxRxTicks; } rxStats;
static BYTE status, faultOnRead, extraEdge;
static unsigned reads, rx, tx, sec;
'''
drivers = r'''
static BYTE PHYGetShortRAMAddr(BYTE addr)
{
    assert(addr==READ_ISRSTS && radioIrqInHandler);
    ++reads;
    RFIE=0;
    if (faultOnRead) { radioSpiFault=TRUE; return 0; }
    MRF24J40_RestoreInterrupt(1);
    assert(!RFIF); /* No synthetic re-pend in nested register access. */
    if (extraEdge) RFIF=1;
    return status;
}
static void HandleMRF24J40RXInterrupt(void) { ++rx; }
static void HandleMRF24J40TXInterrupt(void) { ++tx; }
static void HandleMRF24J40SecurityInterrupt(void) { ++sec; }
'''
test = r'''
int main(void)
{
    unsigned j;
    /* All status bits handled once; held-low pin schedules next ISR. */
    RF_INT_PIN=0; RFIF=1; status=0x19;
    InterruptHandling();
    assert(tx==1 && rx==1 && sec==1 && reads==1 && RFIF);
    assert(!radioIrqInHandler && radioIrqTailKicks==1);
    status=8;
    for (j=1;j<RADIO_IRQ_TAIL_BUDGET;++j)
    {
        InterruptHandling();
        assert(RFIF);
    }
    InterruptHandling();
    assert(!RFIF && radioIrqDeferred==1);
    /* Foreground can recover a held-low IRQ after the budget is spent. */
    RadioIrqPoll();
    assert(RFIF && !radioIrqTailChain);
    status=0;
    InterruptHandling();
    assert(!RFIF && radioIrqEmptySnapshots==1);
    /* A genuine edge during the status read is preserved. */
    RF_INT_PIN=1; RFIF=1; status=8; extraEdge=1;
    InterruptHandling();
    assert(RFIF && !radioIrqInHandler);
    extraEdge=0;
    status=0;
    InterruptHandling();
    assert(!RFIF);
    /* A status transfer fault must exit without enabling INT2 or retrying. */
    RF_INT_PIN=0; RFIF=1; status=8; faultOnRead=1;
    InterruptHandling();
    assert(!RFIE && !RFIF && !radioIrqInHandler && radioSpiFault);
    RadioIrqPoll();
    assert(!RFIE && !RFIF);
    MRF24J40_RestoreInterrupt(1);
    assert(!RFIE);
    /* Stuck low with no status progress escalates after the bounded run. */
    faultOnRead=0; radioSpiFault=FALSE; RFIE=1; RF_INT_PIN=0; status=0;
    radioIrqEmptyRun=0;
    for (j=0;j<RADIO_IRQ_EMPTY_LIMIT;++j)
    {
        RadioIrqPoll();
        assert(RFIF);
        InterruptHandling();
        assert(!RFIF);
    }
    assert(radioSpiFault && !RFIE && radioIrqStuckFaults==1);
    puts("PASS: stuck-low empty IRQ escalation");
    puts("PASS: actual INT2 handler, simultaneous TX/RX/SEC, tail budget, empty status, new edge and fault exit");
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "test.c"
    binary = Path(tmp) / ("test.exe" if os.name == "nt" else "test")
    path.write_text(stubs + policy + drivers + handler + test, encoding="utf-8")
    subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-Wall", "-Wextra",
                    "-Werror", "-Wno-unused-variable", "-Wno-unused-label",
                    str(path), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
