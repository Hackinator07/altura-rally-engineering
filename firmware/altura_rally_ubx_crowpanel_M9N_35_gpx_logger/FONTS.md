FONT FILES AND THE PROJECT LICENCE
===================================

The firmware in this repository is licensed under GPL-3.0. The font files
listed below are NOT. They are Font Software under the SIL Open Font License
1.1, and condition 5 of that licence requires them to be distributed entirely
under it and not under any other licence. They are therefore carved out of the
project's GPL-3.0 grant and redistributed under the OFL. See OFL.txt for the
copyright notices and the licence text.

This carve-out needs to be stated in the repository's LICENSE or README too,
not only here. Suggested wording:

    The font files listed in FONTS.md are licensed under the SIL Open Font
    License 1.1 (see OFL.txt), not under GPL-3.0. All other files in this
    repository are GPL-3.0.

Nothing about this restricts selling the units: the OFL permits the fonts to
be embedded, redistributed and sold as part of a larger product, provided the
notices travel with them and the fonts are not sold on their own.

The fa_*.c files are Font Awesome 5 Free icon glyphs. They were generated
from a web font file, so the OFL applies to them as well — Font Awesome's
CC BY 4.0 terms cover its .svg and .js packages, not its font files.

FONT FILES (sketch root)
------------------------
  b612_32.c
  b612_56.c
  din1451_32.c
  din1451_56.c
  dseg14_32.c
  dseg14_56.c
  dseg7_32.c
  dseg7_56.c
  fa_circle_half_48.c
  fa_clock_48.c
  fa_desktop_48.c
  fa_font_48.c
  fa_route_48.c
  fa_sliders_48.c
  fa_stopwatch_48.c
  fa_undo_32.c
  fa_undo_48.c
  hdr28_montserrat.c
  lcd14_32.c
  lcd14_56.c
  montserrat_56.c
  montserrat_64.c
  odo50_b612.c
  odo50_din1451.c
  odo50_dseg14.c
  odo50_dseg7.c
  odo50_lcd14.c
  odo50_montserrat.c
  odo50_segment7.c
  odo50_sharetechmono.c
  odo60_b612.c
  odo60_din1451.c
  odo60_dseg14.c
  odo60_dseg7.c
  odo60_lcd14.c
  odo60_montserrat.c
  odo60_segment7.c
  odo60_sharetechmono.c
  odo76_b612.c
  odo76_din1451.c
  odo76_dseg14.c
  odo76_dseg7.c
  odo76_lcd14.c
  odo76_montserrat.c
  odo76_segment7.c
  odo76_sharetechmono.c
  segment7_32.c
  segment7_56.c
  sharetechmono_32.c
  sharetechmono_56.c
  spd35_b612.c
  spd35_din1451.c
  spd35_dseg14.c
  spd35_dseg7.c
  spd35_lcd14.c
  spd35_montserrat.c
  spd35_segment7.c
  spd35_sharetechmono.c

FONT FILES (unused_64px, not compiled but still redistributed)
--------------------------------------------------------------
  b612_64.c
  din1451_64.c
  dseg14_64.c
  dseg7_64.c
  lcd14_64.c
  segment7_64.c
  sharetechmono_64.c

OUTSTANDING
-----------
  * Settle the DIN 1451 question recorded in OFL.txt: which digitisation, on
    what terms, and whether it carries a Reserved Font Name. It is now the
    only unresolved licence here.
  * Add a short header to the top of each file above naming the font, its
    copyright holder and the licence. The OFL accepts a stand-alone text
    file, a human-readable header, or metadata; a header in each file is the
    most robust of the three.
