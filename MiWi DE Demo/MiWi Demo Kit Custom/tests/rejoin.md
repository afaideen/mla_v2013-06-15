# PIC32MX parent recovery bench test

Use the same firmware on the PAN, candidate coordinators and recovering nodes. Initial commissioning still uses SW1 and SW2. Automatic recovery searches only the current channel and PAN ID. It requires a direct, open coordinator with matching security capability. Keep the PAN ID unique on this channel.

## Expected behavior

- Three likely direct parent MAC ACK misses trigger recovery. A relay miss, a busy channel, a local SPI timeout or a missing network ACK alone cannot start it.
- The first delay is 1 to 1.5 seconds. The base doubles each failed scan round to 16 seconds, with up to 50 percent jitter. During backoff, normal traffic resumes. Scan and association briefly suspend application traffic. A successful report cancels pending recovery.
- The FFD end device can change short address. A coordinator must retain its prefix, and the PAN must recognize its EUI and confirm a path without a loop. An unknown or cyclic path is skipped. Subtree recovery uses two new stack reports, 0xA5 and 0xA6, and extends the coordinator association command with a prefix and an attempt byte. These fields correlate replies with requests. They do not authenticate the sender.
- The journal protects each device separately. A lost approval or an interruption between devices can require another attempt. Leave the updated firmware installed through journal replay. Older firmware cannot replay a pending split transaction.

## Bench sequence

1. Build the existing PIC32MX Wireless Eval Board configuration with XC32. Commission two coordinators A and B under the PAN. Join C under A, then a sensor under C. Confirm that C can hear B. Record the PAN ID, channel, device EUIs, local addresses and parent slots.
2. Power down A. Watch the console parent miss count and capture beacon requests and association frames. Verify that C keeps its prefix, the PAN records B as its parent, and the sensor can still report through C. Verify that the new path works after restarting each device.
3. Repeat with a separate FFD end device under A. Verify that it adopts B's prefix, resumes reporting and retains the new association across reboot. Check the manual SW2 path while waiting between rounds.
4. Remove all eligible parents. Verify bounded retries, continued child service during backoff and no freezer reset. Reintroduce B. Repeat with an unrelated PAN, a closed coordinator and a descendant that advertises a higher LQI.
5. Power-cycle at different points during association and EEPROM writes. Verify a complete old or new local membership, preserved child slots and an unchanged factory EUI. Confirm that a sticky EEPROM fault blocks successful join publication.

Run the host checks with Python 3 and a C compiler from the project directory. The tests use a simulated MAC, ticks and EEPROM.

```sh
for test in tests/test_*.py; do python3 "$test" || exit 1; done
```
