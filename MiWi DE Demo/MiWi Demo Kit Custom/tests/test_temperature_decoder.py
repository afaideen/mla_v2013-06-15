#!/usr/bin/env python3
"""Host regression test for Phase 13 decoder; uses the actual firmware code."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
header = (ROOT / "TempDemo.h").read_text(encoding="utf-8")
source = (ROOT / "TempDemo.c").read_text(encoding="utf-8")
declarations = header[header.index("#define TEMP_PKT_LENGTH"):header.index("#if defined(__PIC32MX__) && defined(MRF24J40)")]
implementation = source[source.index("/* Foreground-owned samples"):source.index("BOOL Run_Demo;")]
stubs = r'''#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <assert.h>
typedef unsigned char BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#define TEMP_PKT 3
#define CONNECTION_SIZE 5
#define MY_ADDRESS_LENGTH 8
typedef union { WORD Val; BYTE v[2]; } WORD_VAL;
typedef struct { struct { unsigned isValid:1; unsigned shortAddressValid:1; unsigned longAddressValid:1; } bits; } STATUS;
typedef struct { WORD_VAL PANID, AltAddress; BYTE Address[8]; STATUS status; } CONNECTION_ENTRY;
static CONNECTION_ENTRY ConnectionTable[CONNECTION_SIZE];
static WORD_VAL myPANID, myShortAddress;
typedef struct { struct { unsigned srcPrsnt:1; unsigned altSrcAddr:1; } bits; } FLAGS;
typedef struct { BYTE *Payload; BYTE PayloadSize; BYTE *SourceAddress; WORD_VAL SourcePANID; FLAGS flags; BYTE PacketRSSI; } RECEIVED_MESSAGE;
typedef struct { DWORD Val; } MIWI_TICK;
static MIWI_TICK MiWi_TickGet(void) { MIWI_TICK t; t.Val=123; return t; }
'''
tests = r'''int main(void)
{
    BYTE i, src[2], p[11]={3,0x80,2,3,4,0xff,0x85,1,44,0,1};
    RECEIVED_MESSAGE m;
    APP_TEMP_RECORD rec;
    DWORD ok,bad;
    BYTE active;
    memset(&m,0,sizeof m);
    myPANID.Val=0x1234; myShortAddress.Val=0;
    m.Payload=p; m.PayloadSize=11; m.SourceAddress=src; m.SourcePANID.Val=myPANID.Val;
    m.flags.bits.srcPrsnt=1; m.flags.bits.altSrcAddr=1; m.PacketRSSI=123;
    APP_TempReset();
    for(i=0;i<5;i++)
    {
        ConnectionTable[i].status.bits.isValid=1;
        ConnectionTable[i].status.bits.shortAddressValid=1;
        ConnectionTable[i].status.bits.longAddressValid=1;
        ConnectionTable[i].PANID.Val=myPANID.Val;
        ConnectionTable[i].AltAddress.Val=i+1;
        ConnectionTable[i].Address[0]=i+10;
        src[0]=i+1; src[1]=0; p[10]=i+1;
        assert(APP_TempHandleMessage(&m));
        assert(APP_TempGetRecord(i,&rec));
        assert(rec.shortAddress==i+1 && rec.temperatureTenths==-123 && rec.batteryHundredths==300 && rec.timestamp==0x80020304u && rec.rssi==123 && rec.receivedTick==123 && rec.packetCount==1);
    }
    p[5]=0; p[6]=250;
    assert(APP_TempHandleMessage(&m));
    assert(APP_TempGetRecord(4,&rec) && rec.packetCount==2 && rec.temperatureTenths==250);
    assert(APP_TempGetRecord(0,&rec) && rec.temperatureTenths==-123);
    m.PayloadSize=10; assert(APP_TempHandleMessage(&m)); m.PayloadSize=11;
    p[10]=4; assert(APP_TempHandleMessage(&m)); p[10]=5;
    m.SourcePANID.Val=1; assert(APP_TempHandleMessage(&m)); m.SourcePANID.Val=myPANID.Val;
    m.SourceAddress=NULL; assert(APP_TempHandleMessage(&m)); m.SourceAddress=src;
    src[0]=6; p[10]=6; assert(APP_TempHandleMessage(&m)); src[0]=5; p[10]=5;
    p[0]=7; assert(!APP_TempHandleMessage(&m)); p[0]=3;
    APP_TempGetStats(&ok,&bad,&active); assert(ok==6 && bad==5 && active==5);
    ConnectionTable[4].Address[0]=99; assert(!APP_TempGetRecord(4,&rec));
    assert(APP_TempHandleMessage(&m)); assert(APP_TempGetRecord(4,&rec) && rec.packetCount==1);
    ConnectionTable[3].status.bits.isValid=0; assert(!APP_TempGetRecord(3,&rec));
    APP_TempReset(); APP_TempGetStats(&ok,&bad,&active); assert(ok==0 && bad==0 && active==0);
    puts("PASS: 5 independent children; signed data; malformed, spoofed, wrong PAN, missing and unknown source; slot reuse; reset.");
    return 0;
}'''
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "test.c"
    binary = Path(tmp) / ("test.exe" if os.name == "nt" else "test")
    path.write_text(stubs + declarations + implementation + tests, encoding="utf-8")
    subprocess.run([os.environ.get("CC", "cc"), "-std=c89", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", str(path), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
