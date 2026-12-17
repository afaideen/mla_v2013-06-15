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

guard = extract("WirelessProtocols/MSPI.c", "/* PHASE16 EEPROM GUARD BEGIN */", "/* PHASE16 EEPROM GUARD END */")
nvm = extract("WirelessProtocols/NVM.c", "/* PHASE16 EEPROM NVM BEGIN */", "/* PHASE16 EEPROM NVM END */")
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
#define MCHP_EEPROM 2
#define MCHP_4KBIT 3
#define NVM_PAGE_SIZE 16
#define SPI_READ 3
#define SPI_WRITE 2
#define SPI_RD_STATUS 5
#define SPI_EN_WRT 6
static BYTE RFIE=1, RFIF=0, RF_INT_PIN=1, MAC_nCS=1;
static DWORD ticks;
#define _CP0_GET_COUNT() (ticks)
static volatile DWORD mspiEepromTransactions, mspiEepromMaskMaxTicks, mspiEepromPendingIrqs;
static unsigned expected_ie=1, busy=0, wel=0, op=0, pos=0, addr=0;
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
        if (op==SPI_EN_WRT) { assert(!busy); wel=1; }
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
        if (busy) { --busy; return 1; }
        return 0;
    }
    assert(op==SPI_READ && pos==2 && data_len<NVM_PAGE_SIZE);
    ++data_len;
    if(data_len>max_data) max_data=data_len;
    return memory[addr++];
}
#define EESPIPut(x) SPIPut(x)
#define EESPIGet() SPIGet()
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
    assert(reads==2 && !memcmp(source,dest,32));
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
        "typedef uint32_t DWORD;\n#endif\n", encoding="utf-8")
    path.write_text(stubs + guard + nvm + test, encoding="utf-8")
    subprocess.run([os.environ.get("CC", "cc"), "-std=c89", "-pedantic-errors",
                    "-Wall", "-Wextra", "-Werror", "-I", str(root / "WirelessProtocols"),
                    "-I", tmp, str(path), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
