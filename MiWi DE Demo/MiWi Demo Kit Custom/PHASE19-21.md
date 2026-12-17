# Phases 19–21 | MiWi PRO demo board

## 19 — Multi-node tracking

The application keeps one record per connection. A short-address hash caches a
candidate index. Each hit checks validity, short address and PAN, and collisions
fall back to the table scan. Record ownership also checks EUI when available.
Each foreground pass ages one slot. After 40 seconds without a valid sample the
LCD marks it STALE and the active count excludes it. The last reading remains
available. A subsequent valid sample increments the peer's recovery count.
Silence alone never deletes a connection or writes EEPROM.

Phase 22 reserves 70 bytes for five 14-byte entries. Keep CONNECTION_SIZE at
five on this board. The 16/64-slot tests exercise RAM algorithms only. Larger
deployments need separately provisioned persistence, RAM and RF qualification.

## 20 — Parent and route recovery

The resolver skips unreachable advertisers and self, follows a reachable
child branch and rejects missing child routes. The existing three-failure
hop eviction and single explicit MAC retry can select a different advertised
hop while preserving the final address. A missing route still fails the
queued send. Later reports can use newly learned routes. No uncertain ACK
timeout is retried by this change.

Three consecutive unsuccessful scheduled reports mark the parent path as
suspect. This can also reflect congestion or missing membership. Reports retry
every 20 seconds. Success clears the warning and resumes normal timing.
For a persistent outage open Node Info and press SW2 while Parent missing is
shown. Select the channel, choose Join and select a network and coordinator.
This uses the interactive setup path. It does not autonomously associate to
another PAN or guarantee a replacement parent. Old queued application
messages and readings are cleared when the user requests rejoin.

## 21 — Periodic reporting

On the PIC32MX/MRF24J40 MiWi PRO coordinator build, joined non-PAN boards send
the existing 11-byte TEMP_PKT to their current parent, which may itself be a
coordinator. No automatic aggregation to the root. The first delay is 1 to
8.75 seconds using the address, then 10 seconds from completion. The existing
board sensor provides integer degrees, battery is unavailable and encoded as
zero. The security setting is inherited. No catch-up bursts. The PAN continues
using asynchronous TX. Non-PAN sends retain the legacy synchronous ACK wait.
The optional UART report includes successful API returns, failures, consecutive
failures and recoveries. UART remains disabled in the board configuration.

## Verification

Run test_temperature_decoder.py, test_packet_dispatch.py, test_reporting.py,
test_async_routed_tx.py and test_eeprom_transactions.py from tests with Python
and a host C compiler. These use extracted firmware functions and mocks.

Before deployment clean-build MiWiDemoBoard in MPLAB X, check RAM usage, join
multiple boards, compare timestamps and readings, isolate a hop with an alternate
route, then remove all paths. Check STALE, Node Info, link restoration and
interactive rejoin. Power-cycle to verify Phase 22 restore. Measure loop latency,
RX queue peaks and loss under RF load. Hardware results are pending.
