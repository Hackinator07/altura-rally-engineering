# Altura Rally Computer — 3.5" co-driver unit (GPX logger build)

Firmware **v1.6.1-35-M9N-GPX**. One firmware for every 3.5" unit. It works out
how it can be updated when it starts:

- a module with **two firmware slots** (8 MB of flash) writes an uploaded file to
  the spare slot, as before;
- a module with **one firmware slot** (4 MB of flash) saves the uploaded file to
  the microSD card and hands over to a small updater program
  (`../altura_35_updater`), which installs it and restarts.

Either way the owner does the same thing: FIRMWARE tab on the unit's hotspot
page, choose the `.bin`, UPLOAD. The ready-to-flash file is in
`../bin/v1.6.1-35-M9N`.

Only a first flash of a blank board by USB depends on the flash size (the
bootloader and partition table, and the updater on one-slot boards). Those
files and the offsets are in `../bin/v1.6.1-35-M9N/first-flash`.

- Board: CrowPanel ESP32 3.5" (QD354801 / ILI9488, 320 x 480), XPT2046 touch
- GNSS: u-blox NEO-M9N over UART2, UBX binary (NAV-PVT / NAV-DOP / NAV-EOE)
- Logging: GPX 1.1 tracks and timer runs to microSD, served over a Wi-Fi hotspot
- UI: LVGL 9

Built from the master sketch `altura_rally_ubx_crowpanel_M9N_35` with
`-DALTURA_GPX_LOGGER` in `build_opt.h`; the two differ by nothing else.

## Licence

This firmware is free software, licensed under the **GNU General Public
License, version 3.0**. The full text is in `LICENSE` at the root of this
repository.

This program is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE. See the GNU General Public License for more detail.

GPL-3.0 applies to the combination because NeoGPS (SlashDevin, GPL-3.0) is
linked into it.

Font copyright notices and their licences are in `OFL.txt`; `FONTS.md` lists
every font file and where it came from. The fonts are under their own terms
and are not covered by the GPL.

## Building

`sketch.yaml` carries the board configuration, including the exact FQBN. PSRAM
must stay disabled — with it enabled the link fails on the IRAM limit.
The Arduino IDE ignores `sketch.yaml`: set Flash Size 8MB and the partition
scheme "8M with spiffs (3MB APP/1.5MB SPIFFS)" by hand; `partitions.csv` in
this folder then supplies the table. The compiled firmware runs on one-slot
boards as well (bench-checked 2026-12-20); the one-slot partition table is
`../altura_35_updater/partitions.csv`.
`CHANGELOG.md` has the full change history, newest first.
