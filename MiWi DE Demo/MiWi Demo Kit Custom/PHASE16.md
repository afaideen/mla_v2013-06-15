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
The legacy synchronous NVM API, SPIPut/SPIGet hardware polling, and WIP polling are still unbounded on faults. The cooperative engine covers only the four pre-existing deferred PAN table saves (family tree, routing, neighbor, connection). Immediate writes, startup, join, security frame-counter checkpoint, and non-PAN operations remain synchronous. Timeout/error propagation, BSP SPIEEPROM.c path protection (MAC_EEProm.c is now covered on the active target), and full shared-bus audit are deferred. The guard is not a lock usable across ISR or other SPI users. Radio IRQs and foreground protocol/application processing can progress during normal deferred WIP. A synchronous NVM operation drains older queued writes first to maintain order; it can still stall foreground processing on those exceptional paths. No changes to EEPROM allocation, factory EUI addresses or persistence policy. No target compile or on-board results are claimed.

## Phase 16.4 cooperative network persistence
- One owned snapshot of at most 256 bytes, covering the four existing deferred PAN network-table save flags. No pointer to mutable protocol RAM escapes scheduling. Reject busy, zero-length and out-of-range requests, including ranges that touch the factory EUI region (0xFA and higher).
- MiWiPROTasks calls NVMAsyncTask once at entry. Each active pass executes at most one RDSR, WREN or page WRITE command, with a bounded 10-us CS-high margin outside the radio interrupt mask. Busy EEPROM status returns immediately to foreground, rather than looping.
- Dirty flags are cleared only when a snapshot is accepted. If a flag is raised again during an outstanding write, the latest table can be scheduled when the slot becomes idle. Acceptance is not persistence; nvmAsyncCompleted increments only after final WIP clears (not after readback).
- Immediate NVMRead/NVMWrite drain any previously accepted snapshot first. NVMInit, protocol reinitialization and sleep also drain accepted work. This preserves ordering and the legacy synchronous security-counter contract; those paths can still block. Pending dirty flags not yet accepted retain the original network-freezer scheduling semantics; power-fail atomicity is unchanged.
- Diagnostic counters: nvmAsyncAccepted / nvmAsyncCompleted / nvmAsyncRejected / nvmAsyncBusyPolls / nvmAsyncPages / nvmAsyncFlushes. No false completion on a permanently busy EEPROM, but legacy SPI byte polling and synchronous flush still lack fault deadlines; Phase 16.7 must address them.
- No MPLAB configuration edits. Compile selection is limited to PIC32MX shared SPI1, MRF24J40, external EEPROM, MiWi PRO coordinator. Non-PAN uses old synchronous table saves.
- A target rebuild and RF load test are required. Compare accepted/completed counts, page counts, flush counts and per-child packet sequence gaps; verify EEPROM contents and network recovery after power cycle.

## Phase 16.5 factory MAC/EUI read protection
- On the active PIC32MX / MRF24J40 / shared SPI1 / external EEPROM / NVM-enabled configuration, `MAC_EEProm.c:EEPROMRead()` delegates to the localized synchronous `NVMRead()`. The legacy `__EEPROM_H` collision cannot hide the explicitly declared entry-point signature.
- MAC EEPROM reads now inherit the ordering barrier for accepted asynchronous writes, WIP readiness, page-sized SPI bursts, saved INT2 enable state and held-low radio IRQ re-pending. No nested SPI guard or change to the established EUI byte mapping.
- No new writes to the factory EUI range 0xFA–0xFF. Other board/configuration branches remain unchanged. The separate BSP SPIEEPROM.c path and fault timeout handling still need review.
- The host regression executes the actual MAC EEPROM read functions against the real NVM state machine; covers prior async write drain, readiness, RFIE and RFIF handling, EUI mapping and unchanged EUI bytes, zero-length read. Confirm actual six factory bytes and resulting EUI on the board.

## Phase 16.6 RF interrupt coordination
- Shared EEPROM release, radio SPI critical-section restore and MiWi PRO final initialization use the MRF24J40 INT2 restore policy on the PIC32MX hardware-SPI eval board. Preserve any latched INT2 edge, honor the saved enable bit and keep INT2 disabled on a radio SPI fault. If returning to foreground with IRQ still low and no flag pending, re-pend it.
- The ISR processes one status snapshot (TX/RX/SEC), preserves edges arriving during processing, and suppresses synthetic re-pending inside its own register transactions. On exit, if IRQ remains low after a handled snapshot, synthesize another interrupt if no flag is already pending. Cap consecutive synthetic tail kicks at 3; an empty/unhandled snapshot or exhausted budget defers to the foreground polling and transaction-restore paths, avoiding an unlimited software-only ISR chain.
- Existing foreground TX/RX polling uses the same fault-aware restore policy. Recovery and guarded TX timeout no longer clear a potentially newer pending RFIF late after resetting the radio. Initialization preserves pending edges and will not enable a faulted radio.
- Debugger counters: radioIrqRestoreKicks, radioIrqTailKicks, radioIrqDeferred, radioIrqEmptySnapshots (held-low, no handled status, no pending flag). These count software events, not received frames. Genuine hardware edges remain serviced normally.
- Legacy non-target configurations keep their existing RFIF/RFIE behavior. No RX FIFO, MAC buffer capacity, protocol security processing or EEPROM persistence format changes. A continuously toggling IRQ can still create genuine interrupt load; stuck-low detection/fault escalation and bounded EEPROM transport timeouts remain Phase 16.7 work.
- Existing mspiEepromMaskMaxTicks measurement excludes the final restore helper overhead. Use GPIO/logic-analyzer measurements to validate actual mask duration.
- Target acceptance: measure active-low IRQ and both CS pins, inject simultaneous TX/RX/SEC traffic and bursts during EEPROM writes; inspect pending IRQ counters, sequence gaps, absence of software-only IRQ storm and correct delivery/recovery. Confirm no radio fault re-enables INT2 prematurely.

## Phase 16.7 bounded fault handling and recovery
- Shared SPI1 EEPROM transfers now have a 100 us CP0 deadline per byte (including TX-ready and RX-ready), detect overflow/stale RX, terminate the failed command with EEPROM CS high, and request the existing radio SPI recovery. An already latched radio fault prevents starting an EEPROM command.
- Synchronous and cooperative WIP polling use an elapsed 20 ms CP0 deadline, with short polling delays outside the RF mask. A delayed cooperative task only times out if WIP is still asserted. No transport retries on potentially partial writes.
- Every page write checks WEL before WRITE, waits for WIP clear, then verifies the actual bytes by readback. Cooperative processing adds separate WEL and VERIFY states, retaining at most one SPI command per call. The completed counter advances only after verification of all pages; nvmAsyncFailed counts aborted accepted jobs.
- The target exposes NVMReadChecked/NVMWriteChecked and a sticky NVMFaultActive status. Legacy void wrappers retain ABI; on fault a read leaves the incomplete page unchanged (earlier pages may already have been copied). Future NVM operations and async schedules are rejected until reset/service. Debug counters: nvmFaultCode (1 SPI, 2 WIP, 3 WEL, 4 verify), nvmFaults, nvmAsyncFailed, mspiEepromSpiTimeouts, mspiEepromSpiOverflows.
- Startup/restore and factory reset stop on failure rather than claiming success; secure radio TX is refused after a persistence fault, including a failed frame-counter checkpoint. Established non-secure radio operation can continue after successful SPI recovery. A radio IRQ that remains low for eight consecutive empty/unhandled snapshots without a genuine pending edge or handled status escalates to existing radio recovery (radioIrqStuckFaults). Handled status or a sampled high pin resets that run.
- Timing defaults are conservative implementation choices; confirm the 25AA02E48 device, core clock and margins on target. Readback verifies bytes, not power-failure atomicity; no persistent fault journal or atomic multi-page update was introduced. An ambiguous write requires service; reset alone cannot prove stored state valid.
- Test on reserved EEPROM locations, not factory EUI or live network records. Inject WIP stuck, failed WEL, readback mismatch, SPI TX/RX stall and repeated empty held-low IRQ; verify CS release, INT2 recovery, no false completion, then inspect per-child gaps.

## Host verification
- python3 tests/test_eeprom_transport.py (actual byte transport with simulated SPI1 status, timeout/overflow and wrap)

Run from this directory:
- python3 tests/test_eeprom_transactions.py (legacy and actual target feature-selection variants)
- python3 tests/test_rf_irq_coordination.py (actual ISR body with mock status/IRQ, simultaneous TX/RX/SEC, edge preservation and bounded tail retry)
- python3 tests/test_pan_nvm_dispatch.py (actual four deferred-save branches, legacy and PAN async variants)
- python3 tests/test_temperature_decoder.py
- python3 tests/test_packet_dispatch.py
- python3 tests/test_nonblocking_button.py

The EEPROM test compiles the actual modified routines against simulated SPI/EEPROM/INT2, covers pending IRQ, preserved disabled state, CP0 wrap, page boundaries, WIP delay outside CS/interrupt mask, zero length and readback. It does not validate electrical timing or model all hardware faults.

## Target acceptance
Clean build existing PIC32MX MiWi PRO configuration in MPLAB X. Verify RFIE/IRQ/CS/SCK on a logic analyzer, check mspiEepromMaskMaxTicks and queue/drop counters, compare per-child sequence gaps at equal burst rates against Phase 15, verify connection-table writes and recovery after power cycle. Confirm no unexpected SPI fault or EUI changes. Test page boundaries on a reserved scratch range only; do not overwrite live network state or factory EUI.
