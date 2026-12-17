#!/usr/bin/env python3
"""Exercise the actual four deferred table-save branches in MiWiPROTasks."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "WirelessProtocols/MiWiPRO/MiWiPRO.c").read_text(encoding="utf-8")
start = source.index("                else if( MiWiPRONVMStatus.bits.saveFamilyTree )")
end = source.index("\n            #endif", start)
block = source[start:end]
assert "#if defined(NVM_ASYNC_ENABLED)" in block
assert "NVMAsyncTask();" in source[source.index("void MiWiPROTasks(void)"):source.index("/* Never claim another MAC bank")]
stubs = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef unsigned char BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef struct { WORD Val; BYTE v[2]; } VAL;
typedef struct { VAL AltAddress; struct { struct { BYTE isValid; } bits; } status; } CONNECTION_ENTRY;
#define ROLE_PAN_COORDINATOR 0
#define ROLE_COORDINATOR 1
#define NUM_COORDINATOR 8
#define CONNECTION_SIZE 5
#define COMM_INTERVAL 100
#define FAMILY_TREE_BROADCAST 2
static struct { struct { BYTE saveFamilyTree, saveRoutingTable, saveNeighborTable, saveConnectionTable; } bits; } MiWiPRONVMStatus;
static BYTE role, FamilyTree[8], RoutingTable[1], NeighborRoutingTable[8];
static CONNECTION_ENTRY ConnectionTable[5];
static VAL myShortAddress, tempShortAddress, tempNodeStatus, tempPANID, myPANID;
static BYTE myParent;
enum { nvmFamilyTree=1, nvmRoutingTable=20, nvmNeighborRoutingTable=30, nvmConnectionTable=40 };
static unsigned syncWrites, lastAddress;
static BYTE SearchForShortAddress(void) { return 0; }
static BYTE AddNodeToNetworkTable(void) { return 0; }
#define nvmPutFamilyTree(x) do { (void)(x); ++syncWrites; lastAddress=nvmFamilyTree; } while(0)
#define nvmPutRoutingTable(x) do { (void)(x); ++syncWrites; lastAddress=nvmRoutingTable; } while(0)
#define nvmPutNeighborRoutingTable(x) do { (void)(x); ++syncWrites; lastAddress=nvmNeighborRoutingTable; } while(0)
#define nvmPutConnectionTable(x) do { (void)(x); ++syncWrites; lastAddress=nvmConnectionTable; } while(0)
#if defined(NVM_ASYNC_ENABLED)
static unsigned asyncBusy, reject, accepted;
static int NVMAsyncBusy(void) { return asyncBusy; }
static int NVMAsyncSchedule(const BYTE *p, WORD addr, WORD count)
{
    assert(p && count);
    if (reject) return 0;
    assert(!asyncBusy);
    asyncBusy=1;
    ++accepted;
    lastAddress=addr;
    return 1;
}
#endif
static void save_pass(DWORD elapsed)
{
    BYTE i;
    struct { DWORD Val; } t2;
    t2.Val=elapsed;
    if (0) {}
'''
test = r'''
}
int main(void)
{
    MiWiPRONVMStatus.bits.saveFamilyTree=1;
    MiWiPRONVMStatus.bits.saveRoutingTable=1;
    MiWiPRONVMStatus.bits.saveNeighborTable=1;
    MiWiPRONVMStatus.bits.saveConnectionTable=1;
    role=ROLE_PAN_COORDINATOR;
    save_pass(200);
    assert(MiWiPRONVMStatus.bits.saveFamilyTree==1);
#if defined(NVM_ASYNC_ENABLED)
    reject=1;
    save_pass(400);
    assert(MiWiPRONVMStatus.bits.saveFamilyTree && !accepted && !syncWrites);
    reject=0;
    save_pass(400);
    assert(accepted==1 && lastAddress==nvmFamilyTree);
    assert(!MiWiPRONVMStatus.bits.saveFamilyTree);
    save_pass(400);
    assert(MiWiPRONVMStatus.bits.saveRoutingTable && accepted==1);
    asyncBusy=0;
    save_pass(400);
    assert(accepted==2 && lastAddress==nvmRoutingTable);
    assert(!MiWiPRONVMStatus.bits.saveRoutingTable);
    asyncBusy=0;
    save_pass(400);
    assert(accepted==3 && lastAddress==nvmNeighborRoutingTable);
    assert(!MiWiPRONVMStatus.bits.saveNeighborTable);
    asyncBusy=0;
    save_pass(400);
    assert(accepted==4 && lastAddress==nvmConnectionTable);
    assert(!MiWiPRONVMStatus.bits.saveConnectionTable);
    assert(!syncWrites);
    /* A subsequent change may raise the dirty bit while the prior snapshot runs. */
    MiWiPRONVMStatus.bits.saveConnectionTable=1;
    save_pass(400);
    assert(MiWiPRONVMStatus.bits.saveConnectionTable && accepted==4);
    asyncBusy=0;
    save_pass(400);
    assert(!MiWiPRONVMStatus.bits.saveConnectionTable && accepted==5);
#else
    save_pass(400);
    save_pass(400);
    save_pass(400);
    save_pass(400);
    assert(syncWrites==4);
#endif
    role=ROLE_COORDINATOR;
    MiWiPRONVMStatus.bits.saveFamilyTree=1;
    save_pass(400);
    assert(!MiWiPRONVMStatus.bits.saveFamilyTree && lastAddress==nvmFamilyTree);
#if defined(NVM_ASYNC_ENABLED)
    assert(syncWrites==1);
#endif
    puts("PASS: deferred table scheduling, dirty retry, busy backpressure, legacy non-PAN saves");
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "test.c"
    binary = Path(tmp) / ("test.exe" if os.name == "nt" else "test")
    # The extracted legacy source contains // comments, so use C99 here.
    path.write_text(stubs + block + test, encoding="utf-8")
    for flags in ([], ["-DNVM_ASYNC_ENABLED"]):
        subprocess.run([os.environ.get("CC", "cc"), "-std=c99", "-Wall",
                        "-Wextra", "-Werror"] + flags + [str(path), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)
