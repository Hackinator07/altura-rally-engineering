# Altura Rally Computer — 3.5" co-driver unit (GPX logger build)

Firmware **v1.5.5-35-M9N-GPX**. This is the build that ships on 3.5" units whose
module has **8 MB** of flash (two firmware slots; updates over Wi-Fi or USB).

Units whose module has 4 MB of flash take the sibling folder
`altura_rally_ubx_crowpanel_M9N_35_gpx_logger_4mb` instead. Flashing this 8 MB
build to a 4 MB unit makes it restart in a loop ("Detected size(4096k) smaller
than the size in the binary image header(8192k)"); reflash the 4 MB build by
USB to recover. The module label tells them apart: `XX0H64` is 8 MB, `MFN4R8`
is 4 MB. esptool reports it as "Detected flash size".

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
