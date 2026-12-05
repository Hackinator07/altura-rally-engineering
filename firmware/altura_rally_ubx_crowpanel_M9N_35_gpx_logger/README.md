# Altura Rally Computer — 3.5" co-driver unit (GPX logger build)

Firmware **v1.1.5-M9N-35-GPX**. This is the build that ships on the 3.5" unit.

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
`CHANGELOG.md` has the full change history, newest first.
