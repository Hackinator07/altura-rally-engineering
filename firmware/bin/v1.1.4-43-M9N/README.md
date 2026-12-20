# 4.3" driver display firmware v1.1.4 — ready-to-flash files

Firmware **v1.1.4-43-M9N** for the 4.3" driver display (CrowPanel ESP32-S3, 4 MB flash).

| File | Flash offset |
|---|---|
| `altura-43-M9N-v1.1.4.bin` | `0x10000` |
| `altura-43-M9N-v1.1.4-bootloader.bin` | `0x0` |
| `altura-43-M9N-v1.1.4-partitions.bin` | `0x8000` |

The 4.3" has one firmware slot and no Wi-Fi, so it is updated by USB only.

- **Updating a working unit:** write the main `.bin` at `0x10000`.
- **Blank board:** also write the bootloader at `0x0` and the partition table at `0x8000`. Note the bootloader offset is `0x0` on this ESP32-S3 board, not `0x1000` as on the 3.5" unit.

This is the image built on 2026-12-18 from the source in `../../altura_driver_display_4_3_M9N`. Full history is in that folder's `CHANGELOG.md`. GPL-3.0. Checksums are in `SHA256SUMS.txt`.
