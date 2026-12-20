# Altura Rally Computer — 3.5" co-driver unit (GPX logger build, 4 MB flash)

Firmware **v1.5.5-35-M9N-GPX**, built for 3.5" units whose module has **4 MB**
of flash (module label `MFN4R8`; esptool "Detected flash size: 4MB").

The source is the same as `altura_rally_ubx_crowpanel_M9N_35_gpx_logger` (the
8 MB build). Three files differ: the sketch name, `partitions.csv` (one 3 MB
firmware slot instead of two) and `sketch.yaml` (FlashSize=4M,
PartitionScheme=huge_app).

With one firmware slot the unit **cannot be updated over Wi-Fi**: its FIRMWARE
page says so and an upload is refused. It is updated by USB only.

In the Arduino IDE set Tools > Flash Size to 4MB (32Mb) and Tools > Partition
Scheme to Huge APP (3MB No OTA/1MB SPIFFS) before building. The IDE keeps one
set of these options for every ESP32 Dev Module sketch and does not take them
from `sketch.yaml`, so check them each time.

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
