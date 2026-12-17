# Phase 16.1–16.3 — shared SPI1 transaction windows

Baseline: phase-15-nonblocking-pan, d8a191bb7a39e8ff018e7503062aedeee68e510c.

## Scope
PIC32MX / Wireless Eval Board / hardware SPI / MRF24J40 / EEPROM_SHARE_SPI only. Other configurations retain legacy NVM access. No changes to project generation, MAC RX performance path, or MiWi PRO persistence interfaces.

- MSPI_EepromBegin/End centralizes foreground EEPROM CS and INT2 masking. Restore saved RFIE; preserve pending RFIF and re-pend a held-low radio IRQ when INT2 was enabled on entry. Never call from ISR or nest; both devices must be deselected on entry.
- NVMRead checks WIP then reads in page-sized (16-byte on this board) bursts; CS-high margins are outside the masked window.
- NVMWrite uses page-boundary-aware nonempty writes; WREN, WRITE and each RDSR are separate transactions. Wait until WIP clears after each page, including the last; the API remains synchronous and does not report an early queued completion. Zero-length operations do nothing.
- No fixed millisecond delays in normal NVM transactions. RFIE stays enabled between EEPROM commands when enabled on entry; intentionally disabled RFIE stays disabled.
- Debugger counters in MSPI.c: mspiEepromTransactions, mspiEepromMaskMaxTicks (CP0 ticks; divide by 32 at SYSCLK 64 MHz for nominal us), mspiEepromPendingIrqs (held-low observations, not unique frames). Mask measurement excludes a few instructions at entry/exit and is not a WCET guarantee.

## C32 build compatibility
The shared EEPROM transaction declarations live in `WirelessProtocols/MSPI_EEPROM.h`, with a unique independent include guard. Both NVM.c and MSPI.c include it directly. The host test includes the actual production header with `_SPI_H_` already defined and includes the header twice; this models the observed missing-type build issue without changing the legacy SPI header or the EEPROM transaction logic. The C32 target build must still be checked.

## Limits and next stages
The legacy synchronous NVM API, SPIPut/SPIGet hardware polling, and WIP polling are still unbounded on faults. Full cooperative EEPROM task, timeout/error propagation (including frame-counter persistence), MAC_EEProm.c and BSP SPIEEPROM.c paths, and full shared-bus audit are deferred. The guard is not a lock usable across ISR or other SPI users. Radio IRQs can run during WIP but foreground protocol/application queue draining waits until NVM returns; this can still cause queue pressure. No changes to EEPROM allocation, factory EUI addresses or persistence policy. No target compile or on-board results are claimed.

## Host verification
Run from this directory:
- python3 tests/test_eeprom_transactions.py
- python3 tests/test_temperature_decoder.py
- python3 tests/test_packet_dispatch.py
- python3 tests/test_nonblocking_button.py

The EEPROM test compiles the actual modified routines against simulated SPI/EEPROM/INT2, covers pending IRQ, preserved disabled state, CP0 wrap, page boundaries, WIP delay outside CS/interrupt mask, zero length and readback. It does not validate electrical timing or model all hardware faults.

## Target acceptance
Clean build existing PIC32MX MiWi PRO configuration in MPLAB X. Verify RFIE/IRQ/CS/SCK on a logic analyzer, check mspiEepromMaskMaxTicks and queue/drop counters, compare per-child sequence gaps at equal burst rates against Phase 15, verify connection-table writes and recovery after power cycle. Confirm no unexpected SPI fault or EUI changes. Test page boundaries on a reserved scratch range only; do not overwrite live network state or factory EUI.
