#!/usr/bin/env python3
"""Host regression for the actual Phase 16 SPI guard and synchronous NVM code."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
def extract(path, first, last):
    source = (root / path).read_text(encoding="utf-8")
    return source[source.index(first):source.index(last)]

irq = extract("Transceivers/MRF24J40/MRF24J40.c", "/* PHASE16.6 IRQ COORDINATION BEGIN */", "/* PHASE16.6 IRQ COORDINATION END */")
guard = extract("WirelessProtocols/MSPI.c", "/* PHASE16 EEPROM GUARD BEGIN */", "/* PHASE16 EEPROM GUARD END */")
nvm = extract("WirelessProtocols/NVM.c", "/* PHASE16 EEPROM NVM BEGIN */", "/* PHASE16 EEPROM NVM END */")
mac_source = (root / "MAC_EEProm.c").read_text(encoding="utf-8")
mac = mac_source[mac_source.index("void EEPROMRead(BYTE *dest, BYTE addr, BYTE count)\n{"):]
stubs = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
/* Model an earlier C32 peripheral/legacy SPI header owning _SPI_H_. */
#define _SPI_H_
#include "MSPI.h"
#include "MSPI_EEPROM.h"
#include "MSPI_EEPROM.h"
#include "NVMAsync.h"
#include "NVMFault.h"
#define CLOCK_FREQ 64000000UL
#include "Transceivers/MRF24J40/MRF24J40_IRQ.h"
#if defined(NVM_ASYNC_ENABLED)
#define MY_ADDRESS_LENGTH 8
static BYTE myLongAddress[MY_ADDRESS_LENGTH];
#endif
#define MCHP_EEPROM 2
#define MCHP_4KBIT 3
#define NVM_PAGE_SIZE 16
#define TOTAL_NVM_BYTES 256
#define EEPROM_MAC_ADDR 250
#define SPI_READ 3
#define SPI_WRITE 2
#define SPI_RD_STATUS 5
#define SPI_EN_WRT 6
static BYTE RFIE=1, RFIF=0, RF_INT_PIN=1, MAC_nCS=1;
static DWORD ticks;
static BOOL radioSpiFault=FALSE;
#define _CP0_GET_COUNT() (ticks)
static volatile DWORD mspiEepromTransactions, mspiEepromMaskMaxTicks, mspiEepromPendingIrqs;
static unsigned expected_ie=1, busy=0, wel=0, op=0, pos=0, addr=0;
static unsigned forced_busy=0, reject_wel=0, corrupt_read=0, fail_after=0;
static unsigned writes=0, reads=0, data_len=0, max_data=0, delay_calls=0;
static DWORD previous_transaction=0;
static BYTE memory[256];

static void start_command(void)
{
    if (previous_transaction != mspiEepromTransactions)
    {
        previous_transaction = mspiEepromTransactions;
        pos=0;
        data_len=0;
    }
    assert(MAC_nCS==0);
    assert(RFIE==0);
    ++ticks;
}
static void SPIPut(BYTE value)
{
    start_command();
    if (pos++==0)
    {
        op=value;
        if (op==SPI_EN_WRT) { assert(!busy); wel=!reject_wel; }
        if (op==SPI_WRITE) { assert(wel && !busy); ++writes; }
        if (op==SPI_READ) { assert(!busy); ++reads; }
        return;
    }
    if (pos==2) { addr=value; return; }
    assert(op==SPI_WRITE && wel);
    assert(data_len < NVM_PAGE_SIZE);
    if (data_len) assert((addr & 15)!=0);
    memory[addr++]=value;
    ++data_len;
    if(data_len>max_data) max_data=data_len;
}
static BYTE SPIGet(void)
{
    start_command();
    if (op==SPI_RD_STATUS)
    {
        if (forced_busy) return 1;
        if (busy) { --busy; return 1; }
        return wel ? 2 : 0;
    }
    assert(op==SPI_READ && pos==2 && data_len<NVM_PAGE_SIZE);
    ++data_len;
    if(data_len>max_data) max_data=data_len;
    return memory[addr++] ^ (corrupt_read ? 1 : 0);
}
BOOL MSPI_EepromTransfer(MSPI_EEPROM_TRANSACTION *t, BYTE tx, BYTE *rx)
{
    if (t->failed) return FALSE;
    if (fail_after && --fail_after==0) { t->failed=TRUE; return FALSE; }
    if (rx) *rx=SPIGet(); else SPIPut(tx);
    return TRUE;
}
BOOL MRF24J40_SpiFaultActive(void) { return radioSpiFault; }
void MRF24J40_NotifySharedSpiFault(void) { radioSpiFault=TRUE; RFIE=0; }
static void Delay10us(unsigned n)
{
    assert(n==1);
    assert(MAC_nCS==1);
    assert(RFIE==expected_ie);
    ++delay_calls;
    ticks+=320;
    if (op==SPI_WRITE && data_len)
    {
        assert(wel);
        wel=0;
        busy=2;
        data_len=0;
    }
}
'''
# Guard counters have external linkage in production; match that here.
stubs = stubs.replace("static volatile DWORD mspiEepromTransactions", "volatile DWORD mspiEepromTransactions")
test = r'''
int main(void)
{
    BYTE source[40], dest[40];
    unsigned i, before;
    MSPI_EEPROM_TRANSACTION transaction;
    for (i=0;i<sizeof(source);++i) source[i]=(BYTE)(i+17);
    memset(memory, 0xFF, sizeof(memory));

    /* Incoming RF edge during an EEPROM transaction remains pending. */
    ticks=0xFFFFFFFEu;
    MSPI_EepromBegin(&transaction);
    assert(!RFIE && !MAC_nCS);
    RF_INT_PIN=0;
    ticks=3;
    MSPI_EepromEnd(&transaction);
    assert(RFIE && MAC_nCS && RFIF);
    assert(mspiEepromPendingIrqs==1 && mspiEepromMaskMaxTicks==5);
    RF_INT_PIN=1;

    /* Exact boundary must not emit a phantom extra write. */
    NVMWrite(source, 0, 16);
    assert(writes==1 && !busy && MAC_nCS && RFIE);
    assert(memcmp(memory, source, 16)==0);
    /* Unaligned three-page write and readback. */
    NVMWrite(source, 15, 32);
    assert(writes==4 && !busy);
    NVMRead(dest, 15, 32);
    assert(reads==6 && !memcmp(source,dest,32));
    assert(max_data==16 && delay_calls>0);
    /* No bus activity for zero length. */
    before=mspiEepromTransactions;
    NVMWrite(source, 0, 0);
    NVMRead(dest, 0, 0);
    assert(before==mspiEepromTransactions);
    /* Preserve a caller's intentionally disabled interrupt and pending flag. */
    RFIE=0; RFIF=1; RF_INT_PIN=0; expected_ie=0;
    NVMRead(dest, 15, 1);
    assert(!RFIE && RFIF && MAC_nCS);
    assert(dest[0]==source[0]);
    assert(mspiEepromMaskMaxTicks<=18);
    #if defined(NVM_ASYNC_ENABLED)
    /* Snapshot owns bytes and QUEUE ACCEPTED != durable. */
    {
        BYTE snapshot[40], replacement[40];
        DWORD last, steps=0, packets_serviced=0, accepted, completed;
        unsigned j, writes_before;
        RFIE=1; RF_INT_PIN=1; expected_ie=1;
        for (j=0;j<sizeof(snapshot);++j)
        {
            snapshot[j]=(BYTE)(110+j);
            replacement[j]=snapshot[j];
        }
        last=mspiEepromTransactions;
        accepted=nvmAsyncAccepted;
        completed=nvmAsyncCompleted;
        writes_before=writes;
        assert(NVMAsyncSchedule(snapshot, 63, 32));
        assert(NVMAsyncBusy() && nvmAsyncAccepted==accepted+1);
        assert(nvmAsyncCompleted==completed && mspiEepromTransactions==last);
        assert(!NVMAsyncSchedule(snapshot, 100, 5));
        memset(snapshot, 0, sizeof(snapshot));
        /* Stuck WIP must return to the foreground on every task call. */
        forced_busy=1;
        for (j=0;j<20;++j)
        {
            last=mspiEepromTransactions;
            NVMAsyncTask();
            assert(mspiEepromTransactions==last+1);
            assert(NVMAsyncBusy() && RFIE && MAC_nCS);
            ++packets_serviced;
        }
        forced_busy=0;
        while (NVMAsyncBusy())
        {
            last=mspiEepromTransactions;
            NVMAsyncTask();
            assert(mspiEepromTransactions==last+1);
            assert(RFIE && MAC_nCS);
            ++packets_serviced;
            assert(++steps<100);
        }
        assert(packets_serviced>20);
        assert(writes==writes_before+3 && nvmAsyncPages==3);
        assert(nvmAsyncCompleted==completed+1 && !busy);
        assert(!memcmp(memory+63,replacement,32));
        /* Idle task performs no SPI activity. Invalid range preserves EUI. */
        last=mspiEepromTransactions;
        NVMAsyncTask();
        assert(!NVMAsyncSchedule(replacement, 249, 2));
        assert(!NVMAsyncSchedule(replacement, 250, 1));
        assert(!NVMAsyncSchedule(replacement, 0, 0));
        assert(mspiEepromTransactions==last);
        /* Immediate read and write preserve the queue's ordering. */
        assert(NVMAsyncSchedule(replacement, 96, 8));
        NVMRead(dest, 96, 8);
        assert(!NVMAsyncBusy() && !memcmp(dest,replacement,8));
        assert(NVMAsyncSchedule(replacement, 96, 8));
        NVMWrite(source, 100, 4);
        assert(!NVMAsyncBusy() && !memcmp(memory+96,replacement,4));
        assert(!memcmp(memory+100,source,4));
        assert(nvmAsyncFlushes==2);
        assert(nvmAsyncAccepted==3 && nvmAsyncCompleted==3);
        puts("PASS: cooperative snapshot, one command per call, WIP stall yields, page split, rejection, synchronous ordering");
    }
    #endif
    #if defined(NVM_ASYNC_ENABLED)
    /* Factory EUI uses the real guarded NVMRead path, including ordering. */
    {
        static const BYTE factory[6]={0x10,0x21,0x32,0x43,0x54,0x65};
        static const BYTE expected[8]={0x65,0x54,0x43,0xFE,0xFF,0x32,0x21,0x10};
        BYTE result[6];
        DWORD txBefore, flushBefore, pendingBefore;
        unsigned writesBefore;
        RFIE=1; RF_INT_PIN=1; expected_ie=1;
        memcpy(memory+EEPROM_MAC_ADDR,factory,sizeof(factory));
        assert(NVMAsyncSchedule(source, 120, 4));
        flushBefore=nvmAsyncFlushes;
        EEPROMRead(result, EEPROM_MAC_ADDR, sizeof(result));
        assert(!NVMAsyncBusy() && nvmAsyncFlushes==flushBefore+1);
        assert(!memcmp(result,factory,sizeof(factory)));
        writesBefore=writes;
        busy=2;
        RF_INT_PIN=0; RFIF=0;
        pendingBefore=mspiEepromPendingIrqs;
        Read_MAC_Address();
        assert(!memcmp(myLongAddress,expected,sizeof(expected)));
        assert(!memcmp(memory+EEPROM_MAC_ADDR,factory,sizeof(factory)));
        assert(!busy && writes==writesBefore && MAC_nCS && RFIE && RFIF);
        assert(mspiEepromPendingIrqs>pendingBefore);
        RFIE=0; RFIF=1; expected_ie=0;
        EEPROMRead(result, EEPROM_MAC_ADDR, sizeof(result));
        assert(!RFIE && RFIF && MAC_nCS);
        assert(!memcmp(result,factory,sizeof(factory)));
        txBefore=mspiEepromTransactions;
        EEPROMRead(result, EEPROM_MAC_ADDR, 0);
        assert(mspiEepromTransactions==txBefore);
        puts("PASS: protected MAC read, pending IRQ, EUI mapping, busy readiness, prior write flush and zero length");
    }
    #endif
    /* Actual shared restore policy: tail re-pend is bounded. */
    {
        unsigned j;
        DWORD tails=radioIrqTailKicks, deferred=radioIrqDeferred;
        RFIE=1; RFIF=0; RF_INT_PIN=0;
        RadioIrqPoll();
        assert(RFIF && RFIE);
        for (j=0;j<RADIO_IRQ_TAIL_BUDGET;++j)
        {
            RFIF=0;
            radioIrqInHandler=TRUE;
            MRF24J40_RestoreInterrupt(1);
            assert(!RFIF);
            RadioIrqFinish(TRUE);
            assert(RFIF && !radioIrqInHandler);
        }
        RFIF=0;
        radioIrqInHandler=TRUE;
        RadioIrqFinish(TRUE);
        assert(!RFIF && radioIrqTailKicks==tails+RADIO_IRQ_TAIL_BUDGET);
        assert(radioIrqDeferred==deferred+1);
        RadioIrqPoll();
        assert(RFIF && !radioIrqTailChain);
        RFIF=0;
        radioIrqInHandler=TRUE;
        RadioIrqFinish(FALSE);
        assert(!RFIF && radioIrqEmptySnapshots==1);
        /* Already latched edge is preserved even if pin is now high. */
        RFIF=1; RF_INT_PIN=1; RFIE=0;
        MRF24J40_RestoreInterrupt(1);
        assert(RFIE && RFIF);
        MRF24J40_RestoreInterrupt(0);
        assert(!RFIE && RFIF);
        RFIF=0; RF_INT_PIN=0;
        RadioIrqPoll();
        assert(!RFIE && !RFIF);
        RFIF=1;
        radioSpiFault=TRUE;
        MRF24J40_RestoreInterrupt(1);
        assert(!RFIE && RFIF);
        radioSpiFault=FALSE;
        puts("PASS: shared IRQ restore, held-low retry, bounded tail, empty snapshot, preserved edge and fault latch");
    }
    /* Fault injection: synchronous timeout, rejected WREN, corrupt readback,
     * transport abort and sticky rejection. Reset only in this test. */
    RFIE=1; RF_INT_PIN=1; expected_ie=1;
    forced_busy=1; ticks=0xFFFF0000u;
    assert(!NVMReadChecked(dest, 0, 1));
    assert(nvmFaultCode==NVM_FAULT_WIP && RFIE && MAC_nCS);
    before=mspiEepromTransactions;
    assert(!NVMWriteChecked(source, 0, 1));
    assert(before==mspiEepromTransactions);
    nvmFaultCode=0; forced_busy=0;
    reject_wel=1;
    assert(!NVMWriteChecked(source, 0, 1) && nvmFaultCode==NVM_FAULT_WEL);
    nvmFaultCode=0; reject_wel=0;
    corrupt_read=1;
    assert(!NVMWriteChecked(source, 0, 1) && nvmFaultCode==NVM_FAULT_VERIFY);
    nvmFaultCode=0; corrupt_read=0;
    #if defined(NVM_ASYNC_ENABLED)
    {
        DWORD completed=nvmAsyncCompleted;
        forced_busy=1;
        assert(NVMAsyncSchedule(source, 0, 1));
        NVMAsyncFlush();
        assert(!NVMAsyncBusy() && nvmAsyncFailed==1 && nvmAsyncCompleted==completed);
        assert(nvmFaultCode==NVM_FAULT_WIP && !NVMAsyncSchedule(source, 0, 1));
        nvmFaultCode=0; forced_busy=0;
    }
    #endif
    dest[0]=0xAB;
    fail_after=5;
    assert(!NVMReadChecked(dest, 0, 1));
    assert(nvmFaultCode==NVM_FAULT_SPI && dest[0]==0xAB && MAC_nCS && !RFIE && radioSpiFault);
    puts("PASS: WIP deadline/wrap, WEL, readback mismatch, sticky fault and shared SPI recovery request");
    puts("PASS: legacy SPI header collision, INT2 restoration, pending IRQ, tick wrap, page limits, busy polling outside mask, readback and zero length");
    return 0;
}
'''
# Simulate each transaction boundary by synchronizing the command model
# before the first byte of the next transaction.
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "phase16.c"
    binary = Path(tmp) / ("test.exe" if os.name == "nt" else "test")
    # Stub only the platform type dependency, not the production API header.
    (Path(tmp) / "GenericTypeDefs.h").write_text(
        "#ifndef MOCK_GENERIC_TYPES_H\n#define MOCK_GENERIC_TYPES_H\n"
        "#include <stdint.h>\ntypedef uint8_t BYTE;\ntypedef uint16_t WORD;\n"
        "typedef uint32_t DWORD;\ntypedef int BOOL;\n#define TRUE 1\n#define FALSE 0\n#endif\n", encoding="utf-8")
    path.write_text(stubs + irq + guard + nvm + "\n#if defined(NVM_ASYNC_ENABLED)\n"
                    + mac + "\n#endif\n" + test, encoding="utf-8")
    # Check both the legacy and actual target header feature selection.
    target_flags = ["__PIC32MX__", "WIRELESS_EVAL_BOARD", "HARDWARE_SPI",
                    "MRF24J40", "EEPROM_SHARE_SPI", "ENABLE_NVM",
                    "USE_EXTERNAL_EEPROM", "PROTOCOL_MIWI_PRO", "NWK_ROLE_COORDINATOR"]
    for flags in ([], ["-D" + flag for flag in target_flags]):
        subprocess.run([os.environ.get("CC", "cc"), "-std=c89", "-pedantic-errors",
                        "-Wall", "-Wextra", "-Werror", "-I", str(root / "WirelessProtocols"),
                        "-I", str(root), "-I", tmp] + flags + [str(path), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
