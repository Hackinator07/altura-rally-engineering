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

> **This is the only place the module's flash size matters.** There is an
> 8 MB set and a 4 MB set, and they must not be mixed. The steps, the two
> commands and the check afterwards are in [`first-flash/README.md`](first-flash/README.md).

| | 8 MB module (`XX0H64`) | 4 MB module (`MFN4R8`) |
|---|---|---|
| Files | 4 | 5, the extra one is the updater |
| Firmware file | `altura-35-M9N-v1.6.0.bin` | the same file |
| Updates afterwards | FIRMWARE tab | FIRMWARE tab |

Updated 2026-12-21, still v1.6.0: every GPX point now also records the fix type,
VDOP and PDOP, which are standard GPX 1.1 fields. Nothing else in the firmware
changed. If you downloaded the file before that date, please download it again to
have them; the checksum in `SHA256SUMS.txt` tells the two apart.

Bench record, 2026-12-20, made with the build before that update: it was installed from the FIRMWARE
tab on an 8 MB unit (spare slot) and on a 4 MB unit (card and updater). On the
4 MB unit a wrong file was refused and an install interrupted by pulling the
power completed by itself when power returned. The first-flash commands have not yet been
run as written; see the note at the end of `first-flash/README.md`.

Source: `../../altura_rally_ubx_crowpanel_M9N_35_gpx_logger` and
`../../altura_35_updater`. GPL-3.0. Checksums are in `SHA256SUMS.txt`.
