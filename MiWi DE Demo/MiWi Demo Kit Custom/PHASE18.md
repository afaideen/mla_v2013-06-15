# Phase 18 — extend asynchronous PAN application TX

Baseline: main 36e1db7a295fc971592da96d6b5aad7ff5428b32 (Phase 16.7).
Phase 17 hardware qualification intentionally deferred.

## Implementation

- Existing 8-entry foreground FIFO, payload copy, MRF24J40 MAC owner, separate network ACK correlation, one explicit MAC-failure retry, and no blocking application fallback remain.
- APP_SendPacket uses MiWiPRO_QueueUnicast on the PAN. MiWiPRO_QueueDirect and MiWiPRO_CanQueueDirect keep their direct-only contract for existing callers. Non-PAN legacy synchronous APIs remain.
- Same-PAN known remote peers resolve the radio next hop using FindRoutingPath; the original 11-byte MiWi PRO header retains the final short address and PAN. Revalidate connection identity, including EUI, before send. Fail promptly for no known reachable route. Guard invalid coordinator indices in the legacy resolver. Explicit next-hop MAC failures count toward the existing three-failure routing policy; removal marks existing deferred NVM dirty flags rather than writing directly.
- Awake routed destinations wait for the existing end-to-end stack ACK when requested. Remote sleeping destinations retire after first-hop MAC ACK and count as hop acceptance only. Final delivery remains the remote parent's responsibility and later RFD ACK uses the existing callback.
- Local sleeping destinations transfer to the existing two-slot indirect store; reserve capacity when accepting a queue request, and record full/stale/expiry. A legacy producer may consume a slot after acceptance, so a later full outcome is possible. Sleeping children never hold the ordinary FIFO while waiting for a poll.
- Data request path snapshots the existing time-sync prefix and stored network frame, preserving the existing command/data framing and security flag. The poll mailbox uses the same asynchronous MAC owner. One outstanding pending poll, prioritized when MAC is free; a busy/expired poll window defers to the child's next poll, not a blocking send. Explicit MAC failure retains the slot for the next poll; uncertain timeout retires it. A local poll MAC ACK is not an end-to-end network ACK; existing RFD ACK callback is retained. No changes to on-air protocol, queue depth, indirect slot count, or MPLAB project files.
- If the radio repeatedly refuses an awake start, the existing network ACK timeout interval bounds the head entry's start attempts. Fault recovery still belongs to Phase 16.
- Five-second paced UART report adds [TXR]: start = routed MAC attempts, noRoute, hop = routed awake first-hop success without requested network ACK, sleepHop = routed sleeping first-hop success, stored, full, expired, defer, pollOK, pollFail. Existing [TX] tok retains direct MAC/no-network-ACK or awake end-to-end ACK semantics.

## Scope and limitations

Application-originated unicast on PIC32MX/MRF24J40 PAN only. Existing stack control, forwarding of received routed frames, legacy indirect producers, no-data poll responses, and non-PAN roles retain their synchronous behavior. A legacy protocol send may still wait for the active radio. Secure TX frame-counter checkpoints can still perform synchronous NVM writes. A poll can miss the child's receive window under contention; no exact-once or guaranteed delivery assertion. Remote sleeping acceptance is only the first hop. No hardware timing or latest C32 target build claimed. Historical build configuration is unchanged; clean build and RF qualification remain required.

## Verification

Run all host tests in tests/, including test_async_routed_tx.py. New C89 harness compiles actual queue and routing functions with mocked radio, connection table and time; covers direct and routed ACK state, distinct MAC next hop and final network header, payload copy, remote sleeping hop, indirect capacity, five-byte time-sync prefix, shared radio ownership, explicit failure retry, expired poll, stale identity, invalid route, route retirement and bounded start. Mocked ACK flag is not an over-air test. Existing dispatcher test exercises legacy and PAN configurations.

Target acceptance after Phase 17 deferral:
- Clean build existing PIC32MX configuration. Test direct awake, routed coordinator and descendant, remote sleeping, local RFD poll, and secure/unsecure payloads.
- Compare next-hop versus final destination with packet capture; verify network ACK only from final peer, RFD wake/time-sync, poll contention, and route removal/recovery. Stress FIFO and indirect slots concurrently with RF RX.
- Monitor [TX], [TXR], [RX], [FAULT], NVM counters. Ensure no blocking application fallback or unexpected reset.

## EEPROM power-failure atomicity study

Phase 16 verifies each 16-byte page after WEL/WRITE/WIP; the async snapshot is RAM only. A reset or power interruption after page 1 is verified but before pages 2 and 3 complete leaves an old/new mixture. A page interrupted during its internal write cannot be assumed valid. A RAM sticky fault and counters disappear after reset; readback is not a persistent transaction commit. The network freezer reads separate tables and scalars without a complete-generation CRC/commit check. A multi-table topology update may therefore mix independently valid versions. Security counter integrity must be treated separately; accepting a stale outgoing counter with the same key is unsafe.

The configured 25AA02E48 is 256 bytes total, 16-byte pages, up to 5 ms self-timed page write. Datasheet DS20002123G section 3.1 states that the factory-protected range is C0–FF (192 writable bytes by default), with EUI at FA–FF. The code uses FA as async boundary and TOTAL_NVM_BYTES for allocation; confirm physical status BP bits and used allocation before assuming room. Factory-reset processing also needs review against actual writable range. Do not clear the protection bits just to fit a journal. Source: https://ww1.microchip.com/downloads/aemDocuments/documents/OTH/ProductDocuments/DataSheets/25AA02E48-25AA02E64-2K-SPI-Bus-Serial-EEPROM-DataSheet_DS20002123G.pdf

Recommended follow-up: measure sizeof(CONNECTION_ENTRY) on C32, calculate total persisted footprint (38 + 5 * sizeof(CONNECTION_ENTRY) for current layout), and determine actual writable capacity. Prefer two independent generation slots on suitable larger storage, with schema/version/length/sequence, CRC and separate final commit record. Invalidate reused slot first while old committed slot remains untouched, program payload and metadata, verify all, then write commit last and validate again. On boot choose newest valid committed generation, otherwise fail closed/rejoin; never silently use invalid network/security state. A journal is only viable if two complete records plus metadata and separate security high-water reservation fit. On this small EEPROM, a compact format, external larger NVM, or safe rejoin policy may be required. Model power cuts before/after every page and commit, torn page, CRC corruption, sequence wrap, and security counter interruption. EEPROM changes are deliberately not part of Phase 18.
