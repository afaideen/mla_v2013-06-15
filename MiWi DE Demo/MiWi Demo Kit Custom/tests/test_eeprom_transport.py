#!/usr/bin/env python3
"""Compile the actual Phase 16.7 byte transfer with a simulated SPI1."""
from pathlib import Path
import os
import subprocess
import tempfile
root = Path(__file__).resolve().parents[1]
s = (root / "WirelessProtocols/MSPI.c").read_text(encoding="utf-8")
transfer = s[s.index("/* PHASE16.7 EEPROM TRANSFER BEGIN */"):
             s.index("/* PHASE16.7 EEPROM TRANSFER END */")]
stubs = r'''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t BYTE;
typedef uint32_t DWORD;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#define CLOCK_FREQ 64000000UL
typedef struct { BYTE savedRFIE, failed; DWORD startTick; } MSPI_EEPROM_TRANSACTION;
static struct { BYTE SPIROV, SPIRBF, SPITBE; } SPI1STATbits;
static BYTE SPI1BUF;
static DWORD ticks;
static unsigned calls, mode;
static volatile DWORD mspiEepromSpiTimeouts, mspiEepromSpiOverflows;
static DWORD clock_tick(void)
{
    ticks += 100;
    if (++calls == 2 && mode == 1)
    {
        SPI1STATbits.SPIRBF = 1;
        SPI1BUF = 0xA5;
    }
    if (calls == 2 && mode == 2) SPI1STATbits.SPIROV = 1;
    return ticks;
}
#define _CP0_GET_COUNT() clock_tick()
'''
test = r'''
int main(void)
{
    MSPI_EEPROM_TRANSACTION t = {1,0,0};
    BYTE rx=0xCC;
    SPI1STATbits.SPITBE=1; mode=1;
    assert(MSPI_EepromTransfer(&t,0x12,&rx) && rx==0xA5 && !t.failed);
    SPI1STATbits.SPIRBF=0; SPI1STATbits.SPITBE=0; mode=0; calls=0;
    ticks=0xFFFFFF00u; rx=0xCC;
    assert(!MSPI_EepromTransfer(&t,0x12,&rx));
    assert(t.failed && rx==0xCC && mspiEepromSpiTimeouts==1);
    calls=0;
    assert(!MSPI_EepromTransfer(&t,0x12,&rx) && calls==1);
    t.failed=0; SPI1STATbits.SPITBE=1; calls=0;
    assert(!MSPI_EepromTransfer(&t,0x12,&rx) && mspiEepromSpiTimeouts==2);
    t.failed=0; mode=2; calls=0;
    assert(!MSPI_EepromTransfer(&t,0x12,&rx) && mspiEepromSpiOverflows==1);
    t.failed=0; SPI1STATbits.SPIROV=0; SPI1STATbits.SPIRBF=1;
    assert(!MSPI_EepromTransfer(&t,0x12,&rx) && mspiEepromSpiOverflows==2);
    puts("PASS: actual bounded SPI transfer, TX/RX timeout, CP0 wrap, overflow, stale RX and no further bytes after failure");
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    c = Path(tmp) / "test.c"
    binary = Path(tmp) / ("test.exe" if os.name == "nt" else "test")
    c.write_text(stubs + transfer + test, encoding="utf-8")
    subprocess.run([os.environ.get("CC","cc"), "-std=c89", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", str(c), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
