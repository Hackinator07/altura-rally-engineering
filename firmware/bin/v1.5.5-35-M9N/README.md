# 3.5" firmware v1.5.5 — ready-to-flash files

Firmware **v1.5.5-35-M9N-GPX** for the 3.5" co-driver unit, in two builds. Pick the one that matches your unit's flash size.

| Your unit | File | Updates |
|---|---|---|
| **8 MB** (module label `XX0H64`) | `altura-35-M9N-v1.5.5-8MB.bin` | Wi-Fi (FIRMWARE page) or USB |
| **4 MB** (module label `MFN4R8`) | `altura-35-M9N-v1.5.5-4MB.bin` | USB only |

**Which unit do I have?** Open the unit's hotspot page and go to FIRMWARE. A file picker and UPLOAD button means 8 MB. The line "This unit has one firmware slot…" means 4 MB. `esptool flash_id` also reports it as "Detected flash size".

**Do not flash the 8 MB file to a 4 MB unit.** It restarts in a loop. Nothing is damaged; flash the 4 MB file by USB to recover.

### Updating

- **8 MB over Wi-Fi:** upload `altura-35-M9N-v1.5.5-8MB.bin` on the FIRMWARE page.
- **By USB (either unit):** write the main `.bin` at offset `0x10000`. Settings and odometers are kept.
- **Blank or wrongly-flashed board:** also write the matching `-bootloader.bin` at `0x1000` and `-partitions.bin` at `0x8000`.

### In this version

- Stage summary on the RIDES page: time, distance, average and max for the run after a TRIP reset, exact when the stopwatch is used.
- 4 MB units are recognised: the FIRMWARE page says USB only and an upload is refused.
- Full history in `CHANGELOG.md` in the source folders.

These are the images flashed to the 8 MB and 4 MB bench units on 2026-12-19.

Source: `../../altura_rally_ubx_crowpanel_M9N_35_gpx_logger` (8 MB) and `../../altura_rally_ubx_crowpanel_M9N_35_gpx_logger_4mb` (4 MB). GPL-3.0. Checksums are in `SHA256SUMS.txt`.
