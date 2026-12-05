# Altura Driver Display — 4.3" speedometer

Firmware **v1.0.30-DD43-M9N**. This is the build that ships on the 4.3" unit.

- Board: CrowPanel ESP32-S3 4.3" RGB panel, 480 x 272
- Input: speed and distance over serial from the 3.5" co-driver unit at 115200
- UI: LVGL 9

## Licence

This firmware is free software, licensed under the **GNU General Public
License, version 3.0**. The full text is in `LICENSE` at the root of this
repository.

This program is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE. See the GNU General Public License for more detail.

Font copyright notices and their licences are in `OFL.txt`; `FONTS.md` lists
every font file and where it came from. The fonts are under their own terms
and are not covered by the GPL.

## Building

`sketch.yaml` carries the board configuration. `CHANGELOG.md` has the full
change history, newest first.
