# 4.3" driver display firmware v1.2.1 — ready-to-flash files

Firmware **v1.2.1-43-M9N** for the 4.3" driver display (CrowPanel ESP32-S3, 4 MB flash).

| File | Flash offset |
|---|---|
| `altura-43-M9N-v1.2.1.bin` | `0x10000` |
| `altura-43-M9N-v1.2.1-bootloader.bin` | `0x0` |
| `altura-43-M9N-v1.2.1-partitions.bin` | `0x8000` |

The 4.3" has one firmware slot and no Wi-Fi, so it is updated by USB only.

- **Updating a working unit:** write the main `.bin` at `0x10000`.
- **Blank board:** also write the bootloader at `0x0` and the partition table at `0x8000`. Note the bootloader offset is `0x0` on this ESP32-S3 board, not `0x1000` as on the 3.5" unit.

New in this version: the backlight fades up over 200 ms at startup, to match the 3.5" unit. Nothing else changes, and the bootloader and partition table are byte for byte those of v1.2.0.

This is the image built on 2026-12-30 from the source in `../../altura_driver_display_4_3_M9N`. It has **not yet been run on a unit**; the checks to do are in that folder's `CHANGELOG.md`, with the full history. GPL-3.0. Checksums are in `SHA256SUMS.txt`.
