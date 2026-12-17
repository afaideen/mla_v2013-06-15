# Phase 22 — Power-failure-safe EEPROM persistence (25AA02E48)

Baseline: Phase 18 main `2b3b7c213deb2aa3ed8ec573f9960188f807139a`.
Target only: PIC32MX wireless eval board, MRF24J40 shared hardware SPI, MiWi PRO coordinator, external EEPROM, factory EUI enabled. No MPLAB configuration changes.

## Physical layout
The 25AA02E48 has 16-byte pages and 256 bytes. Its factory BP bits protect 0xC0–0xFF (Microchip DS22123B section 3.2). Firmware never changes the BP bits and refuses all target writes >=0xC0.

| Address inclusive | Bytes | Purpose |
| --- | ---: | --- |
| 0x00–0x45 | 70 | Connection table (5 x 14-byte entries) |
| 0x46–0x4F | 10 | Versioned format marker, regenerated on full-page table replay |
| 0x50–0x6F | 32 | Scalar/routing records (30 used, 2 reserved) |
| 0x70–0xAF | 64 | Redo payload prefix |
| 0xB0–0xBF | 16 | Last 6 redo bytes + 10-byte commit metadata |
| 0xC0–0xFF | 64 | Factory-protected, including EUI at 0xFA–0xFF |

The duplicate own long address is not stored because ENABLE_NVM_MAC obtains it from the factory EUI. NVMInit rejects incompatible table size or oversized scalar allocation. The existing nvmPut/nvmGet APIs and asynchronous task dispatch remain; direct addresses used by the network freezer are allocated to the new map.

## Transaction and recovery
1. Snapshot requested bytes, read affected physical home pages, overlay snapshot.
2. Write/verify journal prefix. Last page holds up to six additional payload bytes and commit metadata: magic, aligned home address, redo length, payload CRC32, and low 16 bits of CRC32 over the final page's first 14 bytes.
3. Write/verify final journal page. Only now is home writing authorized.
4. Write/verify all affected home pages, generating the fixed format marker in table padding if necessary.
5. Clear/verify commit page. Async completion increments only after clearing. Each task step still performs at most one SPI command; synchronous reads/writes drain queued work.
6. Boot recovery checks the commit-page checksum/magic, range and payload CRC32 before replaying; replay is idempotent. A valid header with incorrect payload checksum fails closed (NVM_FAULT_JOURNAL). No transport retries after sticky faults.

Factory reset is itself a journaled operation with an implicit all-FF home image plus marker, so no bulk payload is necessary.

## Upgrade and limitations
First boot with no valid Phase 22 marker automatically formats the old network state via the reset transaction. This is a destructive one-time format; back up any needed records, re-establish the network and renew security associations/keys as appropriate. Do not interpret old layout bytes with new firmware or downgrade without resetting/reprovisioning the network. Factory EUI survives; no BP or hardware-profile change. An absent/corrupt format marker without a valid redo record is treated as unformatted and triggers reset.

Atomicity is per accepted logical NVM write, including the complete 70-byte table; separate protocol calls are not grouped into an atomic multi-record transaction. A power interruption before commit may discard the pending write, after valid commit recovery reapplies it. CRCs detect likely corruption, not all conceivable faults; assumptions include power-loss effects limited to the addressed physical EEPROM page and retained prior verified pages. The commit page is a wear hotspot (two write cycles per logical update); monitor update rate/endurance. Synchronous barriers and boot recovery may block the foreground, with bounded SPI/WIP handling as before. Validate on actual hardware; host simulation is not an electrical brownout qualification.

## Verification
Run all eight existing host suites in tests/. The EEPROM suite compiles production transport, allocator, async scheduler and recovery routines with a modeled 14-byte connection entry and factory BP bits, tests 1428 interrupted full-table task/prefix states and 255 boot-replay/reset page/prefix interruptions, verifies all protected bytes unchanged and validates one-time layout formatting and exact offsets.

MPLAB X clean build and on-board power-cut/RF load tests remain mandatory before merging to main. Inspect nvmJournalFormats, nvmJournalRecovered, nvmAsyncCompleted/Failed, nvmFaultCode. Check factory EUI, five peers, security checkpoint behavior, and absence of radio IRQ starvation.
