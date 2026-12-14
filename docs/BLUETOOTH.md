# Medisana BS 444 protocol

The BS 444 driver scans passively and matches the `78b2` service or Medisana advertisement fingerprints. The configured MAC selects the device. NimBLE retains the advertised address type for connecting. The service and required characteristics are verified in GATT before communicating.

| Characteristic | Operation | Accepted format |
| --- | --- | --- |
| `8a21` | Indications | Tag `0x1d`, little-endian 16-bit weight from byte 1 in 10 g units, little-endian 32-bit stamp from byte 5, scale user at byte 13. |
| `8a22` | Indications | Tag `0x6f`, stamp from byte 1, scale user at byte 5. BMR, fat, water, muscle and bone begin at bytes 6, 8, 10, 12, 14. Most values are tenths with the high nibble masked. BMR uses kcal and bone mass uses kg. |
| `8a81` | Write | Command `0x02` with four little-endian seconds from 2010-01-01 if the bridge has a sane clock. |
| `8a82` | Optional profile indications | Exists in references. The bridge does not import profile metadata. |

Both measurement characteristic values can be 19 bytes. The session buffer matches frame halves by raw timestamp and user. A sane scale time is required for automatic export. Older entries may have a Unix-based stamp from another client. The bridge accepts either interpretation when it lands in its supported era and no more than 60 seconds ahead. Historical mode stores dated records from the batch. Live-only mode selects the newest dated record within about a minute of the bridge clock. After a cold boot without synchronized time the live-only path may miss a weighing. If the scale sends data before the bridge clock is set, historical mode can retain undated records and live-only mode retains the last weight indication. Review those records after NTP becomes available before sending them.

The BLE worker waits for indications or disconnect for up to ten seconds after setup and places a 12-second cooldown on subsequent connection attempts. There is no profile upload, vendor pairing sequence or delete/ack command. ATT acknowledgments are handled by the BLE stack. Review the [upstream trace-derived protocol changes](https://github.com/KristianP26/ble-scale-sync/commit/2bde007) and [BS 444 protocol notes](https://github.com/oliexdev/openScale/wiki/Medisana-BS444). Whether batteries, particular revisions, guest mode or bonding affect real capture remains for physical testing.
