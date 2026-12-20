# 3.5" firmware v1.6.0 — ready-to-flash file

Firmware **v1.6.0-35-M9N-GPX** for the 3.5" co-driver unit.

**`altura-35-M9N-v1.6.0.bin` is the one file for every 3.5" unit.** There is no
longer a separate build per flash size.

### Updating a unit

1. Park. Check the microSD card is in the unit.
2. On the unit: MENU, GPX LOG, HOTSPOT on. Join the hotspot and open the page.
3. FIRMWARE tab: choose `altura-35-M9N-v1.6.0.bin`, press UPLOAD, confirm.
4. Leave the unit switched on until it is back on its main screen.

What you see next depends on the unit, and both are normal:

- The unit restarts straight into the new firmware.
- Or the screen shows **ALTURA FIRMWARE UPDATE** for about half a minute
  (checking, saving the current firmware, installing, restarting). The whole
  update takes about a minute from pressing OK.

Afterwards the version is shown under MENU and on the FIRMWARE tab. Settings
and odometers are kept.

If the FIRMWARE tab says "This unit has one firmware slot, so it cannot be
updated over Wi-Fi. Update it by USB." the unit predates the updater and needs
one USB flash with the `first-flash` files below; after that it updates from
the FIRMWARE tab like the others.

### In this version

- One firmware for all 3.5" units; units with one firmware slot update through
  the SD card.
- A new firmware that fails to start is replaced by the previous one
  automatically. An update interrupted by a power cut carries on when power
  returns.
- Full history in `CHANGELOG.md` in the source folder.

### `first-flash` — blank boards, by USB only

These are the only files that depend on the module's flash size. The module
label tells the two apart: `XX0H64` has 8 MB, `MFN4R8` has 4 MB. `esptool
flash_id` reports it as "Detected flash size".

| Offset | 8 MB module | 4 MB module |
|---|---|---|
| `0x1000` | `bootloader-8MB.bin` | `bootloader-4MB.bin` |
| `0x8000` | `partitions-8MB.bin` | `partitions-4MB.bin` |
| `0xe000` | `boot_app0.bin` | `boot_app0.bin` |
| `0x10000` | `../altura-35-M9N-v1.6.0.bin` | `../altura-35-M9N-v1.6.0.bin` |
| `0x310000` | — | `altura-35-updater-U1.bin` |

Do not write the 8 MB bootloader and partition table to a 4 MB module: it
restarts in a loop. Nothing is damaged; write the 4 MB set to recover.

Bench record, 2026-12-20: this firmware file was installed from the FIRMWARE
tab on an 8 MB unit (spare slot) and on a 4 MB unit (card and updater). On the
4 MB unit a wrong file was refused and an install interrupted by pulling the
power completed by itself when power returned. The 4 MB first-flash set as
listed in the table has not been written to a blank board in one pass; the
bench unit received the same pieces in separate steps.

Source: `../../altura_rally_ubx_crowpanel_M9N_35_gpx_logger` and
`../../altura_35_updater`. GPL-3.0. Checksums are in `SHA256SUMS.txt`.
