# Phase 15 — cooperative steady-state PAN processing

Baseline: Phase 14 (aee3e9ca38de16d89f2072b26b7c1b3a05e0ff83).

## Changes
- PIC32 Eval Board buttons: debounced release events; no wait while held.
- Application reply and demo TX: PAN direct transmissions use the existing asynchronous queue only. Queue acceptance is not delivery; rejected/unsupported destinations do not fall back to synchronous ACK waits.
- Temperature and range exit: poll dispatcher and elapsed deadline in the same loop; no nested ACK wait or timed LCD hold.
- Main application: connection settle and node-info now advance as foreground states; a newly formed PAN no longer waits specifically for connection-table entry zero or discards first-child messages. Menu and temperature redraws avoid needless hardware clear.
- PAN does not repaint the LCD for every incoming control or range packet; normal periodic menu/temperature views remain.
- PAN CONFIG_PKT writes are rejected and counted in [PKT] reject to prevent live identity changes and blocking EEPROM persistence. REQCONFIG and PING remain enabled. Non-PAN behavior retains legacy CONFIG handling.

## Scope and known limitations
- Target: PIC32MX/MRF24J40/MiWi PRO PAN. Routing/indirect TX is not covered by the current direct TX queue, and sends to noneligible peers now fail promptly on the PAN. Legacy roles retain synchronous send/retry behavior.
- Startup, join/scan, factory reset, protocol-level control traffic, RTCC operations, and hardware SPI transactions are not converted to asynchronous state machines here. LCD hardware transfers remain synchronous but short; no claim of hard real-time WCET.
- Application exit timeout includes time spent queued; this is a UI deadline, not a delivery guarantee.
- Build with the existing MPLAB X configuration; no project-generation changes.

## Verification
Host tests:
- tests/test_temperature_decoder.py
- tests/test_packet_dispatch.py (legacy and async PAN variants)
- tests/test_nonblocking_button.py

On target:
1. Clean and build PIC32MX configuration.
2. Connect multiple children. Hold SW1/SW2 for several seconds, then release; RX must continue, one button event per release.
3. Burst temperature and PING packets during menu, temp demo, and node-info screens.
4. Fill TX queue or use noneligible destination; confirm [TX] rej / [PKT] replyFail increment and reception continues.
5. Verify exit ACK source matching, timeout, and return to menu, including on TX queue rejection.
6. Inspect [RX] full, aq, ap, [PKT] counters, and [TX] delivered/timeout/rej. Compare to Phase 14. No target build or RF measurement is claimed by the host tests.
