#!/usr/bin/env python3
"""Compile the actual PIC32 button poller and exercise long hold/bounce/wrap."""
from pathlib import Path
import os
import subprocess
import tempfile
source = (Path(__file__).resolve().parents[1] / "bsp_wireless_eval_board/BSP_PC32MX_WirelessEvalBoard.c").read_text(encoding="utf-8")
code = source[source.index("static BOOL ButtonReleaseEvent"):source.index("void UserInterruptHandler")]
stubs = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef int BOOL;
typedef unsigned char BYTE;
typedef struct { uint32_t Val; } MIWI_TICK;
#define FALSE 0
#define TRUE 1
#define DEBOUNCE_TIME 10
#define SWITCH_NOT_PRESSED 0
#define SWITCH0_PRESSED 1
#define SWITCH1_PRESSED 2
static BYTE SW1_PORT=1, SW2_PORT=1;
static uint32_t ticks;
static MIWI_TICK MiWi_TickGet(void) { MIWI_TICK t; t.Val=ticks; return t; }
static uint32_t MiWi_TickGetDiff(MIWI_TICK a, MIWI_TICK b) { return a.Val-b.Val; }
'''
test = r'''
int main(void)
{
    unsigned i;
    assert(ButtonPressed()==0);
    SW1_PORT=0; ticks=1; assert(ButtonPressed()==0);
    for(i=2;i<5000;++i) { ticks=i; assert(ButtonPressed()==0); }
    SW1_PORT=1; ticks=5000; assert(ButtonPressed()==0);
    SW1_PORT=0; ticks=5001; assert(ButtonPressed()==0);
    SW1_PORT=1; ticks=5002; assert(ButtonPressed()==0);
    ticks=5013; assert(ButtonPressed()==1);
    ticks=5014; assert(ButtonPressed()==0);
    SW2_PORT=0; ticks=0xfffffff0u; assert(ButtonPressed()==0);
    ticks=0xfffffffbu; assert(ButtonPressed()==0);
    SW2_PORT=1; ticks=0xfffffffcu; assert(ButtonPressed()==0);
    ticks=8; assert(ButtonPressed()==2);
    ticks=9; assert(ButtonPressed()==0);
    puts("PASS: long hold, bouncing release, one-shot event and tick wrap");
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "button.c"
    binary = Path(tmp) / ("test.exe" if os.name == "nt" else "test")
    path.write_text(stubs + code + test, encoding="utf-8")
    subprocess.run([os.environ.get("CC", "cc"), "-std=c89", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", str(path), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
