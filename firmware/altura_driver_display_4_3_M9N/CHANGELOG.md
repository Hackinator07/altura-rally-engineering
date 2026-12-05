# altura_driver_display_4_3_M9N — change history

Newest first. Each version block lists its CHANGE and BUG FIX entries with WAS, NOW, Scope and Revert. Up to v1.0.26-DD43-M9N these blocks were the comment header of `altura_driver_display_4_3_M9N.ino`; they were moved here unchanged in v1.0.27-DD43-M9N (2026-11-26). The change sites in the code still carry version-keyed comments.

## v1.0.30-DD43-M9N

```text
  Brings the RGB panel init up to the ESP32 core 4.0.0 (IDF 5.x) API. Display configuration is
  unchanged in substance — same pins, same timings, same pixel format. Without this the sketch
  does not compile at all on the installed core.
  Context — this sketch last built on 2026-11-24. The core was updated to 4.0.0 on 2026-12-04 and
    the sketch was not rebuilt until 2026-12-05, when it failed with 8 errors from 2 causes, both
    in lcdPanelInit(). Field names and types were read from the installed headers at
    Arduino15\packages\esp32\tools\esp32s3-libs\4.0.0\include, not assumed from the error text.
  CHANGE 1 — bits_per_pixel is replaced by in_color_format and out_color_format.
    WAS — pc.bits_per_pixel = 16;
      Error: 'struct esp_lcd_rgb_panel_config_t' has no member named 'bits_per_pixel'.
    NOW — pc.in_color_format = LCD_COLOR_FMT_RGB565; pc.out_color_format = LCD_COLOR_FMT_RGB565;
      The struct now describes the format on each side separately: what the frame buffer holds
      and what the panel is handed. Both are RGB565 here, which is precisely what the single
      bits_per_pixel = 16 expressed on the old API, so the panel sees no change.
      data_width stays 16 and is untouched. It counts data lines, not bits per pixel; the two
      happening to be 16 on this board is a coincidence worth not confusing.
  CHANGE 2 — the six GPIO fields are cast to gpio_num_t.
    WAS — plain int assignment to hsync/vsync/de/pclk/disp_gpio_num and data_gpio_nums[].
      Error, six times: invalid conversion from 'int' to 'gpio_num_t' [-fpermissive].
    NOW — each assignment casts to gpio_num_t, and disp_gpio_num uses GPIO_NUM_NC rather than a
      bare -1. GPIO_NUM_NC is the enum's own name for -1 (soc/gpio_num.h), so this is the same
      value said properly.
      No pin number changes. LCD_DATA_PINS stays an int[16] because other code reads it as ints;
      the cast happens at the point of assignment instead.
  Scope — lcdPanelInit() only, plus the header version string and FIRMWARE_VERSION_BASE. No pin,
    timing, clock, buffer or flag value altered. Nothing outside this function touched.
  Revert — restore bits_per_pixel = 16 and drop the casts. The sketch will then build only on
    core 3.3.13 or earlier.
  Test — on hardware, because a wrong colour format compiles cleanly and shows a corrupted or
    colour-swapped picture. Confirm at boot: the splash renders, colours are correct (not
    red/blue swapped, which is the classic RGB565 byte-order symptom), the speedometer sweep is
    smooth with no tearing or flicker, and the backlight behaves. Check both the SRAM and the
    PSRAM frame-buffer paths if the unit can be made to take either.
```

## v1.0.29-DD43-M9N

```text
  One change, matching v1.1.4-M9N-35 on the co-driver unit. Licence compliance, not behaviour.
  CHANGE 1 — the Carrois face is relabelled "Tech Mono"; its reserved name is "Share".
    WAS — the picker read "Share Tech Mono". v1.0.28-DD43-M9N left it alone because the source TTF
      had not been found. It has now been read: "Copyright (c) 2012, Carrois Type Design, Ralph du
      Carrois, with Reserved Font Name 'Share'", SIL Open Font License 1.1.
      The reserved word is "Share" alone, not the full family name, and condition 3 covers a name
      containing the reserved word as well as one equal to it — so "Share Tech Mono" was not
      available to a Modified Version either. These faces ship as rasterised, subset C arrays,
      which makes them Modified Versions, and the FONT screen is where the name reaches the user.
    NOW — "Tech Mono", the remainder of the family name once the reserved word is removed, which
      reserves nothing. The face, the order, the glyph data and cfg.font are untouched.
      The LCD face was checked at the same time and is clean: "Copyright (c) 2015 Fredrick Brennan",
      SIL Open Font License 1.1, no Reserved Font Name. Its label stays as it is.
    Scope — FONT_NAMES[] only, plus the header version string and FIRMWARE_VERSION_BASE.
  NOTICES — OFL.txt and FONTS.md added to this sketch.
    WAS — the sketch carried no licence notice of its own. The fonts ship in it as rasterised C
      arrays, which are Font Software under the OFL, so the notices have to travel with them; they
      existed only alongside the 3.5" sketch.
    NOW — both files are present and written for this sketch: OFL.txt carries the per-font notices,
      the record of the four relabellings against this sketch's own version numbers, and the
      licence text; FONTS.md lists all 55 font .c files here and states the GPL-3.0 carve-out.
      One addition over the 3.5" pair: the fa_*.c Font Awesome icon glyphs are now listed. Both
      sketches have always carried them and neither notice mentioned them. They were generated
      from FontAwesome5-Solid+Brands+Regular.woff — a web font file — and Font Awesome Free puts
      its font files under the OFL while CC BY 4.0 covers only its .svg and .js packages, so they
      belong in the same carve-out as the faces. Font Awesome reserves the name "Font Awesome",
      but it is never shown on the unit, so condition 3 is not engaged.
      The 3.5" OFL.txt and FONTS.md still omit the fa_* files and should get the same entry.
  BUILD CONFIG — sketch.yaml added to this sketch.
    WAS — the sketch pinned nothing, so the board came from whatever the IDE last remembered.
      Opened on 2026-12-05 it came up as "ESP32 Dev Module", FlashSize 8MB, PartitionScheme
      "8M with spiffs", PSRAM disabled, FlashMode DIO, UploadSpeed 115200 — the 3.5" sketch's
      settings, every one of them wrong for this board.
    NOW — sketch.yaml pins default_fqbn to the esp32s3 FQBN recorded in the build cache for this
      sketch's last real build (2026-11-24 14:33): 4M flash, huge_app, PSRAM enabled, qio, 921600.
      Not a reconstruction — read back from build.options.json. default_port is left out so this
      sketch does not contend for COM3 with the 3.5" bench unit.
    Scope — new file only; no code change. Same remedy the 3.5" master was given after the core
      4.0.0 update reset its Tools menu; this sketch was missed at the time.
    Revert — delete sketch.yaml and set the board by hand in Tools.
    Test — open the sketch and confirm Tools shows ESP32S3 Dev Module with PSRAM enabled before
      compiling. PSRAM must stay enabled here; on the 3.5" it must stay disabled.
    Revert — restore "Share Tech Mono". Not to be done without written permission from Carrois
      Type Design.
    Test — the FONT screen's eighth entry reads "Tech Mono"; the face is unchanged.
```

## v1.0.28-DD43-M9N

```text
  One change, matching v1.1.3-M9N-35 on the co-driver unit. Licence compliance, not behaviour.
  CHANGE 1 — the FONT screen no longer shows three names it is not entitled to show.
    WAS — the picker labelled the faces "B612", "DSEG14", "DSEG7" and "Segment7". The DSEG fonts
      carry "Copyright (c) 2018, keshikan, with Reserved Font Name \"DSEG\"" and Segment7 carries
      "Copyright (c) 2014, Cedric Knight, with Reserved Font Name \"Segment7\"". Condition 3 of the
      SIL Open Font License forbids a Modified Version from using a Reserved Font Name and applies
      it to the primary font name presented to users; these faces ship as rasterised, subset C
      arrays, which makes them Modified Versions. B612 reserves nothing but carries "PolarSys,
      PolarSys B612 and B612 are trademarks of The Eclipse Foundation".
    NOW — Cockpit, Seg 14, Seg 7 and Calc. Montserrat, DIN1451, LCD and Share Tech Mono unchanged.
    Scope — FONT_NAMES[] only. Faces, order, glyph data and cfg.font untouched.
    Revert — restore the four names. Not to be done without permission from keshikan and Cedric
      Knight.
```

## v1.0.27-DD43-M9N

```text
  Change history moved to CHANGELOG.md, requested 2026-11-26.
  CHANGE 1 — every version block of the change history is now in CHANGELOG.md
    in this sketch folder, newest first, text unchanged.
    WAS — the blocks were the comment header of the .ino (1123 lines,
      v1.0.26-DD43-M9N down to v1.0.0-DD43).
    NOW — the .ino header keeps the file name, the version and a pointer to
      CHANGELOG.md; each new change gets its block there. The version-keyed
      comments at the change sites stay in the code.
    Firmware: unchanged apart from the version string.
    Scope: .ino header, FIRMWARE_VERSION_BASE, CHANGELOG.md (new).
    Revert: restore v1.0.26-DD43-M9N (altura_backups/dd43m9n_v1026.ino.bak in the Arduino folder) and
      delete CHANGELOG.md.
```

## v1.0.26-DD43-M9N

```text
  CHANGE 1 — over-limit alarm: solid red digits and a flashing red
    bracket around them (requested 2026-11-19: "in limit mode when it hits
    alarm speed it flashes between red and blue").
    WAS — v1.0.7-DD43-M9N CHANGE 1: above the alarm speed the digits and unit
      alternated between alarm red and the theme text colour every 500 ms
      (1 Hz). On the default Altura theme that is red / navy, which reads
      as police lights; on Night Stage and Motorsport (red text) the blink
      was almost invisible.
    NOW — LIMIT mode, alarm band: the digits and "mph" stay solid alarm red
      (0xE00000, ISO 2575 red = danger), so the number never changes while
      it is being read. A U-shaped bracket (left side, right side and
      bottom, 6 px, alarm red, open at the top where "mph" sits) flashes
      at 2 Hz, 50 % duty: ALARM_BLINK_MS 250 ms on / 250 ms off (inside the
      1.4-2.8 Hz high-priority alarm range, under 3 flashes a second). It
      has its own 250 ms lv_timer so the flash is even whatever the UI
      tick, and it appears at once when the alarm starts.
      The bracket follows the digit box from centreSpeed() (digit count x
      widest digit of the font): sides 14 px outside it, from the top of
      the '8' glyph down to a bottom bar 10 px below the glyphs. With the
      eight speed fonts that is x 70-410 at most for three digits and
      y 75-208 at most, clear of the top row (to y 53), "mph" (above the
      glyphs) and the LIMIT row (from y 215).
      Recce: the small speed is solid red in the alarm band (no blink, no
      bracket). Speedo: no bands, as before. No link: bracket hidden.
    Scope: ALARM_BLINK_MS, speed-layout globals, applySpeedFont(),
      centreSpeed(), new alarm bracket objects / alarmBracketPlace() /
      alarmBracketShow() / alarm_bracket_cb() / alarmBracketTick(),
      buildSpeedUI(), ui_update() (blink line removed, tick added),
      header, FIRMWARE_VERSION_BASE.
    Revert: restore v1.0.25-DD43-M9N (altura_backups/dd43m9n_v1025.ino.bak in the Arduino folder).
```

## v1.0.25-DD43-M9N

```text
  CHANGE 1 — LVGL display refresh period 33 → 16 ms (requested
    2026-11-14, from the LVGL forum "How to improve the FPS" thread: a
    shorter refresh period gave more frames there).
    WAS — LVGL's default LV_DEF_REFR_PERIOD, 33 ms: LVGL looked for
      changes about 30 times a second, so the speed digits, gauge and
      screen changes could move at most every other panel scan (the panel
      scans about 57 times a second: 535 x 296 clocks at 9 MHz = 17.6 ms).
    NOW — lv_timer_set_period(lv_display_get_refr_timer(disp), 16) right
      after the flush callback is set: LVGL looks every 16 ms, so a change
      can reach the screen on the next panel scan. With tear-free on,
      lv_flush_cb() still waits for VSYNC, so there is never more than one
      redraw per scan; when nothing changes, nothing is drawn. Set in the
      sketch, not in lv_conf.h, because lv_conf.h is shared with the 3.5"
      builds.
    Scope: setup() LVGL block, header, FIRMWARE_VERSION.
    Revert: delete the lv_display_get_refr_timer() line and restore
      v1.0.24-DD43-M9N (altura_backups/dd43m9n_v1024.ino.bak in the Arduino folder).
```

## v1.0.24-DD43-M9N

```text
  CHANGE 1 — THEME and FONT in pages instead of scrolling lists, as on
    the 3.5" (requested 2026-11-14: the vertical scroll was slow to
    respond; keep the 3.5" and 4.3" menus the same).
    WAS — THEME: one row per theme (5 swatches + name) in a scrolling
      list. FONT: one row per font ("NAME 420 69") in a scrolling list.
    NOW — THEME: 3 x 3 tiles (142 x 46) a page, each in the theme's own
      background with its name in its own text colour and chips for its
      button, tile and GPS colours; the picked one has an outline and a
      check mark. Page bar at the bottom: < (110 x 40), "n / N", >
      (110 x 40); the arrow at an end is dimmed. 2 pages (3 on ARGONAUT);
      the screen opens on the page of the current theme.
      FONT: 2 x 4 tiles (222 x 44) on one page, "420" in the font and its
      name; the picked one is inverted (text colour background).
      Nothing scrolls.
    Scope: makePickerGrid() / makePickerTile() (were makePickerList() /
      makePickerRow()), new makePager() / pagerSet() / themeShowPage()
      and the page-bar callbacks, buildThemeScr(), buildFontScr(),
      picker_highlight_row(), applyTheme(), forgetChild(),
      open_theme_cb().
    Revert: restore v1.0.23-DD43-M9N (m9n_v1023.ino.bak in the outputs folder).
```

## v1.0.23-DD43-M9N

```text
  BUG FIX 1 — sketch did not compile in the Arduino IDE (reported
    2026-11-13: "'ScrBuild' does not name a type", line of childBuilder()).
    ROOT CAUSE — the IDE writes a prototype of every function above the
      first function in the file; the prototype of childBuilder() used
      ScrBuild before its typedef (added mid-file in v1.0.20-DD43-M9N).
    WAS — typedef void (*ScrBuild)(); just above childBuilder().
    NOW — the same typedef with the menu globals (after MENU_FLAG_DIV).
      No behaviour change.
    Scope: menu globals, on-demand menu helpers.
    Revert: restore v1.0.22-DD43-M9N (m9n_v1022.ino.bak in the outputs folder).
```

## v1.0.22-DD43-M9N

```text
  BUG FIX 1 — LINK screen showed GPS FIX YES with NO SIGNAL (reported
    2026-11-13 with a photo: "NO SIGNAL - 25 s", GPS FIX YES, SPEED 0.0).
    ROOT CAUSE — GPS FIX and SPEED showed the last values received; they
      were only blanked before the first line ever arrived.
    WAS — "--" only while !linkEverSeen.
    NOW — "--" (theme text colour) whenever the link is down; values
      return with the next line. DISTANCE, LINES, BUTTON unchanged.
    Scope: linkScreenRefresh().
  CHANGE 1 — speed screen GPS pill always shown (requested 2026-11-13).
    WAS — pill hidden while there is no link (only NO SIGNAL shown).
    NOW — pill stays: green GPS (fix), red NO GPS (link, no fix), grey
      GPS (COL_GPS_NOLINK 0x6E6E6E, white text) while there is no link,
      including at start-up. NO SIGNAL in the centre unchanged.
    Scope: COL_GPS_NOLINK, showReadouts(), buildSpeedUI().
    Revert: restore v1.0.21-DD43-M9N (m9n_v1021.ino.bak in the outputs folder).
```

## v1.0.21-DD43-M9N

```text
  CHANGE 1 — touch: one missed reading no longer ends a press.
    SYMPTOM (possible) — resistive touch can read "not pressed" for one poll
      in the middle of a hold; the press ended there (a hold restarted, + / - repeat stopped).
    WAS — released on the first poll without a touch.
    NOW — released only after TOUCH_RELEASE_READS (2) polls in a row without
      a touch; in between the last point is reported as still pressed. A
      release registers one poll (20 ms) later.
    Scope: TOUCH_RELEASE_READS, touch_read().
  CHANGE 2 — touch: first reading of each press dropped.
    SYMPTOM (possible) — the first sample of a resistive press is the least
      settled and can jump a few px (a tap read as the start of a drag).
    WAS — every reading used.  NOW — TOUCH_SETTLE_READS (1) readings at the
      start of a press are not passed on; a press registers one poll (20 ms)
      later. Not applied when a press resumes after a single missed reading.
    Scope: TOUCH_SETTLE_READS, touch_read().
    Revert: restore v1.0.20-DD43-M9N (m9n_v1020.ino.bak in the outputs folder).
```

## v1.0.20-DD43-M9N

```text
  CHANGE 1 — menu screens built when opened, freed when left (requested
    2026-11-12: "can't the 4.3 do the same thing as the 3.5 where the
    screens are only drawn when accessed to save memory").
    WAS — buildOptionsUI() built MENU, LIMITS, MODE, DISPLAY, THEME,
      FONT, LINK, RESET / REBOOT and GAUGE at start-up and kept them all
      for the whole run. applyTheme() recoloured them from fixed lists
      (menuScr[], menuDiv[], menuBtn[], menuTile[]).
    NOW — only the speed screen and MENU are built at start-up. Each
      other screen has its own builder, run by childReady() when the
      screen is opened; menuGo() loads the next screen, then forgets the
      old one (forgetChild() clears its widget pointers) and deletes it.
      Opening THEME or FONT frees DISPLAY; BACK / CONFIRM builds it again.
      The fixed lists are replaced by a flag on each button, tile and
      divider (MENU_FLAG_BTN / _TILE / _DIV); applyTheme() walks the
      screens that exist (themeTree()). refreshOptions(), applyTheme()
      and applySpeedFont() skip widgets of screens that are not built.
      nav_cb / menuScreen() take the address of the screen pointer.
      Screens look and behave as before.
    Scope: menu globals, applySpeedFont(), refreshOptions(), themeTree(),
      applyTheme(), childBuilder(), childReady(), forgetChild(), menuGo(),
      nav_cb(), open_*_cb(), confirm_*_cb(), link_tick_cb(),
      hideFresetPopup(), freset_done_cb(), menuRegBtn(), menuScreen(),
      makeTile(), buildOptionsUI() split into build*Scr().
    Revert: restore v1.0.19-DD43-M9N (m9n_v1019.ino.bak in the outputs folder).
```

## v1.0.19-DD43-M9N

```text
  CHANGE 1 — battery estimate: power switch LED ring added (requested
    2026-11-12; a latching power switch with a 3-6 V LED ring is being
    fitted in the battery line, lit whenever the unit is on).
    WAS — current model = base + backlight.
    NOW — + BAT_I_RING_MA 20 mA (the figure given for the ring), always
      on. The hours shown and the used-capacity count both include it.
      Units without the switch read about 20 mA pessimistic.
    Scope: BAT_I_RING_MA, batCurrentMa().
    Revert: restore v1.0.18-DD43-M9N (m9n_v1018.ino.bak in the outputs folder).
```

## v1.0.18-DD43-M9N

```text
  BUG FIX 1 — CONFIRM label unreadable while the button is green (found
    in the 2026-11-12 UI audit).
    SYMPTOM — with unsaved changes CONFIRM turns green (0x66CC33) but its
      label stayed light grey (0xD9D9D9): contrast about 1.5 : 1.
    WAS — updateConfirmBtnDirty() set the background only.
    NOW — it also sets the label: 0x101010 on the green (about 9 : 1),
      COL_TEXT_ON_BTN otherwise (as before).
    Scope: updateConfirmBtnDirty().
  BUG FIX 2 — selected row of the THEME / FONT lists hard to read on dark
    themes (same audit).
    SYMPTOM — the selected row was a fixed pale blue (0xB0B8D8) with the
      theme's text colour on it: under 3 : 1 in most dark themes.
    NOW — the selected row is inverted: background = the theme's text
      colour, row text = its background colour (3.2 : 1 at worst, Ice
      Rally). Other rows are unchanged. PICKER_ROW_SELECTED is removed.
      The colour swatches on the selected THEME row are outlined in the
      background colour so none of them disappears into the row.
    Scope: picker_highlight_row().
    Revert: restore v1.0.17-DD43-M9N (m9n_v1017.ino.bak in the outputs folder).
```

## v1.0.17-DD43-M9N

```text
  CHANGE 1 — Argonaut Motor Club build (switch ALTURA_ARGONAUT, off here).
    The standard and RICHO builds are not changed by this version.
    The generated _ARGONAUT folder (gen_argonaut.sh: this file with the
    switch on) differs in four things:
      Boot screen — the club logo (argonaut_argb8888.h, 384 x 111, artwork
        supplied by the club, used with its permission) on 0x1A2636 in
        place of the loon and ".altura"; divider 20 % white, RALLY
        COMPUTER 0xC9CFDA, version 0x7F8A9C; same rows as the Altura
        splash.
      Theme 18 "Argonaut" — bg 0x121212, fg 0xFAFAFA, btn 0x00264D, tile
        0x001A33, gps 0xDDA73C (colours of argonautmotorclub.com: near
        black, off white, navy, gold). NUM_THEMES 19.
      Default theme — THEME_DEFAULT 18: a unit with no saved theme, and
        F RESET, start in Argonaut (other builds: 0, Altura). A saved
        theme is kept.
      MENU version text — "Argonaut <version>" (other builds "Altura
        <version>"); the version string ends "-ARGONAUT".
    Scope: ALTURA_ARGONAUT, FIRMWARE_VERSION, MENU_VERSION_TEXT, THEMES[],
      THEME_NAMES[], NUM_THEMES, THEME_DEFAULT and its uses,
      buildSplashUI().
    Revert: restore v1.0.16-DD43-M9N (m9n_v1016.ino.bak in the outputs folder).
```

## v1.0.16-DD43-M9N

```text
  CHANGE 1 — sixth Speedo gauge, VINTAGE (sixth tile on the GAUGE screen).
    An original period-style instrument: round dial r 106 at (240, 164)
      with a near-black face and grey rim on every theme (it does not
      follow the theme colours), off-white ticks and numbers, a slim
      amber needle. 0 at 9 o'clock, 270 degrees clockwise to 6 o'clock.
    The speed is shown inside the dial in a three-cell counter window
      (lower left quarter, leading zeros, Montserrat 32 — it does not
      follow the FONT setting), the unit above the centre cap. The
      large speed digits and unit label are hidden for this style.
    Scale and numbering as on the other gauges (0-140 every 20 in mph,
      0-220 every 40 in km/h).
    Scope: GAUGE_VINTAGE, NUM_GAUGES 6, GAUGE_DIGIT_CX / CY, GAUGE_NAMES,
      gaugeDraw(), gaugeInvalidateValue(), gauge_preview_cb(),
      showReadouts().
    Revert: restore v1.0.15-DD43-M9N (m9n_v1015.ino.bak in the outputs folder).
```

## v1.0.15-DD43-M9N

```text
  CHANGE 1 — LINK screen: nothing moves when a number changes.
    SYMPTOM — the LINES row jittered: "n GOOD - n BAD" is one string in a
      proportional font, so every new good count moved the text after it.
    NOW — a second column at x 345. Each changing number is the last
      thing in its label:
      SIGNAL  "OK - LAST 0.0 s" (was "OK - 0.0 s AGO")
      SPEED   number at x 180, unit in the second column (was "72.4 mph")
      LINES   "GOOD n" at x 180, "BAD n" in the second column
      BUTTON  "BT n" at x 180 (Bluetooth button relayed by the 3.5",
              was "n PRESSES"), "WIRED n" in the second column.
  CHANGE 2 — wiredPressCount: presses of the wired Recce button (IO37)
    since power-on, counted in recceButtonPoll() and shown as WIRED n.
    Scope: linkScreenRefresh(), buildOptionsUI() (LINK), recceButtonPoll().
    Revert: restore v1.0.14-DD43-M9N (m9n_v1014.ino.bak in the outputs folder).
```

## v1.0.14-DD43-M9N

```text
  CHANGE 1 — SWEEP gauge: digits centred under the arc.
    SYMPTOM — the SWEEP digits sat left of centre (seen on the unit).
    WAS — digit centre x 218, unit 8 px right of the three-digit width.
    NOW — digit centre x 240; the unit 3 px right of the three-digit
      width (SWEEP only), which keeps it clear of the last scale number.
    Scope: GAUGE_DIGIT_CX[GAUGE_SWEEP], gaugePlaceUnit().
    Revert: restore v1.0.13-DD43-M9N (m9n_v1013.ino.bak in the outputs folder).

v1.0.13-DD43-M9N — UI rework, stage 4 of 4 (plan approved 2026-11-12): Speedo gauges.
  CHANGE 1 — GAUGE tile (30, 170) and scr_gauge: five tiles DIGITS,
    CLASSIC, SWEEP, TAPE, RING with a small drawing; the chosen one is
    outlined; CONFIRM saves (NVS "gauge", default DIGITS), BACK discards.
    The gauge shows in Speedo mode only. Limit and Recce are unchanged,
    and DIGITS is the Speedo display as before.
    Each gauge: scale, needle or bar, digits and unit. No limit, warning
      or alarm marks. Theme text colour; unfilled track at 40 %; needle
      and pointer red (COL_NEEDLE), tapered.
      CLASSIC  dial r 104 at (120, 163), 270 degrees, digits right.
      SWEEP    filling arc r 258 centred (240, 322), 120 degrees, digits below.
      TAPE     filling bar (30..450, 66..90) with scale, digits below.
      RING     filling ring r 122 at (240, 180), pointer on the rim,
               digits inside.
    Scale 0-140 with numbers every 20 while the 3.5" sends mph; 0-220
      with numbers every 40 while it sends km/h (RICHO build: always
      km/h). Ticks every 10; the
      needle / bar stops at the top of the scale.
    Digits: centred on the style's digit position and re-centred when
      the digit count changes, as on DIGITS (decided 2026-11-12; a
      right-aligned three-digit box was tried and dropped). Space is
      kept for three digits and the unit is placed from that
      three-digit width, so the unit does not move.
      New digit fonts in the selected family: gau_*.c (widest digit
      <= 70 px, '8' <= 96 px) for CLASSIC / SWEEP / TAPE and gaus_*.c
      (<= 40 px, <= 56 px) for RING — one size at all speeds.
    Drawn by gauge_draw_cb() with lv_draw_arc / line / triangle / rect /
      label on one object behind the labels. lv_conf.h is NOT changed
      (the plan listed LV_USE_SCALE / LV_USE_LINE; they are not needed).
      A new speed redraws only the dial / bar area.
    New files: fa_tachometer_48.c (Font Awesome Free 5.15.4, U+F3FD),
      gau_*.c and gaus_*.c (8 families each).
    Scope: Settings (gauge), CFG_DEFAULTS, loadSettings(),
      saveSettings(), centreSpeed(), applySpeedFont(), showReadouts(),
      ui_update() (two calls), refreshOptions(), buildSpeedUI(),
      buildOptionsUI(), new gauge code and callbacks.
  CHANGE 2 — RICHO build only: Recce layout below the top row.
    SYMPTOM — since v1.0.10-DD43-M9N (pills moved to the top row) the
      Recce metres of the RICHO build, centred on y 103 (digits from
      y 40), ran through the power and GPS pills; four digits already
      ran under MENU before that.
    NOW — metres centred on y 125 (digits y 62-188), angle / radius
      row at y 186 (was 162). Found in the screen renders of this
      version; the standard build is not affected.
    Scope: REC_CENTER_Y (RICHO), lblRicAng / lblRicRad y in buildSpeedUI().
    Revert: restore v1.0.12-DD43-M9N (m9n_v1012.ino.bak in the outputs folder).

v1.0.12-DD43-M9N — UI rework, stage 3 of 4 (plan approved 2026-11-12): LINK and RESET / REBOOT.
  CHANGE 1 — two more menu tiles, second row: LINK (174, 170) and
    F RST/RBT (318, 170, red).
    LINK (scr_link, BACK only, read only, refreshed 4 times a second):
      SIGNAL  OK / NO SIGNAL and the time since the last $ASPD line
      GPS FIX YES / NO          SPEED  number and unit as received
      DISTANCE  metres from $ADST as received
      LINES   good and bad line counts since power-on
      BUTTON  press count relayed by the 3.5" ($ABTN)
    RESET / REBOOT (scr_freset) — copied from the 3.5" (v1.0.13-M9N-35):
      same texts, REBOOT and F RESET buttons, CONFIRM / CANCEL pop-up,
      REBOOT counts "REBOOTING IN 5" down and restarts; F RESET erases
      everything saved (NVS "dd43"), puts the settings back to their
      defaults, shows RESET COMPLETE and opens the speed screen after
      1 s (no restart). Positions moved up for the 272 px screen:
      text y 72, status y 152, buttons y 204, pop-up at y 31.
      As on the 3.5", the battery estimate held in RAM is not cleared
      and is saved again by the next periodic save.
    New file: fa_link_48.c (Font Awesome Free 5.15.4, U+F0C1).
    Scope: CFG_DEFAULTS, applyTheme() (pop-up colours), new callbacks,
      buildOptionsUI().
    Revert: restore v1.0.11-DD43-M9N (m9n_v1011.ino.bak in the outputs folder).

v1.0.11-DD43-M9N — UI rework, stage 2 of 4 (plan approved 2026-11-12): menu.
  CHANGE 1 — tile menu and setting screens in the 3.5" layout.
    WAS — MENU opened "Options" (warning % rows with up / down arrows,
      Show warn/alarm Yes / No, Mode Limit / Speedo / Recce, Display >,
      < Back) and "Options - Display" (Theme, Speed font, Brightness
      rows with arrows). Every tap was applied and saved at once.
      Choosing Recce opened "Recce distance" (Yards / Meters).
    NOW — MENU opens scr_menu: title "MENU", firmware version, BACK,
      divider at y 61 and 132 x 92 tiles (radius 14, theme tile colour):
      LIMITS (roundel with the current limit), MODE, DISPLAY.
      Header on every screen as on the 3.5": title (15, 16) Montserrat
      22, CONFIRM (135, 5, 180 x 48), BACK (321, 5, 150 x 48). All
      captions in capitals.
      LIMITS: WARN BELOW and WARN ABOVE with - / + (step 5, hold
        repeats), SHOW LIMITS YES / NO. CONFIRM applies and saves, BACK
        discards; CONFIRM is green while something is changed.
      MODE: LIMIT / SPEEDO / RECCE, RECCE UNIT YARDS / METERS, ROUND TO
        10 YES / NO (the two Recce rows are dimmed and inactive unless
        RECCE is selected). CONFIRM / BACK as on LIMITS.
      DISPLAY: BRIGHT tile (tap +10 %, wraps 100 -> 10, hold repeats;
        applied and saved at once as on the 3.5"), THEME tile and FONT
        tile, each opening a scrolling list (theme rows with 5 colour
        swatches, font rows in the font) with CONFIRM / BACK.
      New setting recRound (NVS "recround"): Recce distance to the
        nearest 10 (YES) or as received (NO). Default YES, NO on the
        RICHO build (was fixed: 10 standard, raw RICHO).
      Removed: scr_opt, scr_disp, scr_recunit and their widgets,
        makeTitle(), makeStepRow(), recunit_cb(), STEP_TH / FN / BR.
      Saved settings carry over (same NVS keys).
      New files in the sketch folder: fa_desktop_48.c,
        fa_circle_half_48.c, fa_font_48.c and the seven *_32.c list
        fonts, all copied unchanged from the 3.5" sketch.
    Scope: Settings, loadSettings(), saveSettings(), StepId, step_cb(),
      toggle_cb(), refreshOptions(), applyTheme(), applySpeedFont()
      (last line), ui_update() (Recce distance), buildOptionsUI().
    Revert: restore v1.0.10-DD43-M9N (m9n_v1010.ino.bak in the outputs folder).

v1.0.10-DD43-M9N — UI rework, stage 1 of 4 (plan approved 2026-11-12): speed-screen layout.
  CHANGE 1 — pills in the top row, secondary readouts bottom right.
    WAS — power pill 90 x 40 at (270, 221) and GPS pill 104 x 40 at
      (366, 221) in the bottom right corner; warning speeds "Below n" /
      "Above n" top left at (12, 6) / (12, 31); Recce small speed top left
      at (12, 2); Speedo digits centred on y 137.
    NOW — top row: power pill 94 x 40 at (6, 9), GPS pill 94 x 40 at
      (104, 9), MENU unchanged at (321, 5). Limit mode: "WARN n" /
      "ALARM n" (was Below / Above; "LIMIT OFF" was "Limit off") right
      aligned in the bottom right corner, same Montserrat 22; the limit
      row keeps its place, label "LIMIT" (was "Limit"). Recce mode: the
      small speed right aligned in the bottom right corner, same
      Montserrat 48; the distance stays centred on y 137 (RICHO: 103,
      angle / radius row and no small speed, unchanged). Speedo mode:
      digits centred on y 160, the middle of the 53..272 band now free
      below the top row (same fonts and sizes).
    Scope: SPEEDO_CENTER_Y, REC_CENTER_Y, refreshSpeedSettings() texts,
      batBuildUI() pill size / position, buildSpeedUI() (warning labels,
      Recce speed, "LIMIT", GPS pill).
    Revert: restore v1.0.9-DD43-M9N (m9n_v109.ino.bak in the outputs folder).
```

## v1.0.9-DD43-M9N

```text
  CHANGE 1 — Recce distance in yards or meters (driver choice).
    WAS — the Recce distance was always metres.
    NOW — every tap on "Recce" in Options > Mode opens a "Recce distance"
      screen with two buttons, Yards and Meters (the saved choice is
      highlighted). A tap stores the choice (NVS key "recunit", default
      Meters) and opens the speed screen. Yards = $ADST metres x 1.0936133;
      nearest 10 yd (RICHO build: nearest 1 yd). The RICHO corner radius
      stays in metres.
      The 3.5" and the link are unchanged ($ADST stays metres).
    Scope: Settings.recUnit, loadSettings(), saveSettings(), scr_recunit,
      recunit_cb(), toggle_cb(), refreshOptions(), applyTheme(),
      buildOptionsUI(), ui_update() Recce distance.
    Revert: restore v1.0.8-DD43-M9N (m9n_v108.ino.bak in the outputs folder).
```

## v1.0.8-DD43-M9N

```text
  CHANGE 1 — $ASPD unit letter (3.5" v1.0.11-M9N-35 / v1.3.21-NeoGPS-35).
    SYMPTOM — with a 3.5" on the new firmware this display showed NO
      SIGNAL: the 3.5" now sends $ASPD,<spd>,<fix>,<M|K>*HH (speed in the
      unit chosen on its GENERAL screen) and the parser here required
      the '*' straight after the fix digit, so every line counted as bad.
    NOW — the parser accepts "$ASPD,ddd.d,f*HH" (older 3.5": mph) and
      "$ASPD,ddd.d,f,M*HH" / "...,K*HH". The number is shown as sent; the
      unit label reads "mph" or "km/h" from the letter. The limit and the
      warning bands keep the numbers set on this unit and apply to the
      shown number (50 means 50 km/h when the 3.5" sends km/h) — no
      conversion. The Recce small speed is the same number.
      RICHO build: always km/h — an M (or no letter) speed is converted
      x 1.609344 as before; a K speed is shown as sent.
      The low-battery "moving" test converts a km/h reading back to mph.
    Scope: linkUnitK, linkParseLine(), ui_update() (speed, unit label),
      battery backstop moving test.
  CHANGE 2 — $ABTN hand-button relay (Bluetooth button paired to the 3.5").
    The 3.5" sends $ABTN,<count>*HH every fix. The first line only stores
      the count; after that every increase is one press of the Recce
      button (recceButtonPress(), the same action as the wired IO37
      button, which keeps working). A count that goes down (3.5" restart)
      is stored without a press.
    Scope: abtnParseLine(), linkParseLine() dispatch.
    Revert (both): restore v1.0.7-DD43-M9N (m9n_v107.ino.bak in the outputs folder).
```

## v1.0.7-DD43-M9N

```text
  CHANGE 1 — over-limit blink (request 2026-11-11).
    WAS — in Limit mode (and the small Recce speed) the digits and unit
      label turned alarm red 0xE00000 above the upper warning speed and
      stayed solid red until the speed fell back.
    NOW — while the alarm band is active the colour alternates between
      alarm red and the theme text colour every ALARM_BLINK_MS (500 ms,
      1 Hz), phased from millis() so the blink is even regardless of the
      40 ms UI tick. The number is never hidden; only its colour blinks.
      Warning band, Speedo mode and limit 0 are unchanged (solid). The
      existing colour cache (cacheSpeedCol) absorbs the extra redraws:
      two colour writes a second.
    Scope: ALARM_BLINK_MS define; ui_update() after bandColour(). bandColour()
      and the hysteresis are untouched.
    Revert: restore v1.0.6-DD43-M9N (v106.ino.bak in the outputs folder).
```

## v1.0.6-DD43-M9N

```text
  CHANGE 1 — $AHDG heading from the 3.5" (v1.0.9-M9N-35 CHANGE 1) is parsed:
    "$AHDG,<ddd.dd>,<v>*HH" -> hdgDeg / hdgValid / lastHdgMs (hdgParseLine(),
    hdgApply()). Counted in linkGood / linkBad like the other lines. Older
    3.5" builds never send it; nothing here depends on it outside the
    RICHO build.
  CHANGE 2 — ALTURA_RICHO build switch: Richo recce driver display
    (request 2026-11-05, from his Discord notes). Off (commented out) in
    this folder; the generated altura_driver_display_4_3_M9N_RICHO folder
    is this file with the line switched on. With it on:
      - FIRMWARE_VERSION gets "-RICHO".
      - km/h everywhere: the link speed x 1.609344 before the dead band,
        unit label "km/h". The Limit value and warnings are read as km/h.
      - Recce screen: raw metres (no rounding, wraps at 100 km) centred on
        y REC_CENTER_Y 103 (was SPEEDO_CENTER_Y 137; digits 54-152, clear of MENU); below them two
        Montserrat 48 readouts at y 162 (caps 174-208, clear of the pills at 221), each centred in a half of the
        screen: ANGLE "L 142°" / "R 92°" ("0°" under 1°), the heading change
        since the button press, summed from the 25 Hz $AHDG deltas (each
        wrapped to +-180, so a hairpin reads 170 and not a sign flip; L =
        anticlockwise = heading falling); RADIUS "R 18 m", metres / angle
        in radians, shown from 10° on (below that it is GPS noise), "R
        999+" above 999 m. Both "---" (idle green) until a valid heading
        has arrived since the press. Invalid headings (stopped, no fix)
        are skipped, the angle holds. The small Recce speed is hidden.
      - Button (RECCE_BTN_PIN): every press starts a new count from this
        spot: metres, angle and radius zero together. No stop state (was
        COUNTING -> STOPPED -> COUNTING). Touch cannot zero it (unchanged).
    Scope: ALTURA_RICHO define, FIRMWARE_VERSION, REC_CENTER_Y, Richo state
      (ricAngSum, ricHdgPrev, ricHdgPrevValid, ricHdgSeen), hdgApply(),
      recceButtonPress(), lblRicAng / lblRicRad (buildSpeedUI(),
      showReadouts(), ui_update()), speed scaling and "km/h".
    Revert: restore v1.0.5-DD43-M9N (v105.ino.bak in the outputs folder).
```

## v1.0.5-DD43-M9N

```text
  CHANGE 1 — "Sun" theme for direct sunlight without a hood (request 2026-11-05).
    SYMPTOM — In direct sun the screens wash out. Dark backgrounds act as
      a mirror for the sky, windscreen and clothing; the brightest existing
      light theme (Day Stage) uses a light grey 0xD9D9D9 background.
    FIX — New theme 17 "Sun": bg 0xFFFFFF (pure white, the brightest the
      backlit panel can show), fg 0x000000 (pure black), btn 0x202020 and
      tile 0x202020 (near-black blocks; labels pick the light text through
      the existing isLight() rules), gps 0x000000. Appended at the end so
      saved theme numbers 0-16 are unchanged; NUM_THEMES 17 -> 18.
      Shown in the theme stepper on the options screen (after Parchment, wraps to Altura).
      No theme-specific code: every screen, pop-up and pill takes its
      colours from THEMES[] like the other light themes (Day Stage, Mono).
    Scope: THEMES[] (entry 17), THEME_NAMES[] ("Sun"), NUM_THEMES.
    Revert: restore v1.0.4-DD43-M9N (v104.ino.bak in the outputs folder).
```

## v1.0.4-DD43-M9N

```text
  CHANGE 1 — Low-battery backstop (request 2026-11-04; same as the 3.5"
    v1.3.18-NeoGPS-35 / v1.0.7-M9N-35). Stop-gap until a battery power
    switch is fitted; stays in after that.
    SYMPTOM — Left on, the unit runs its 706090 cell flat. The CrowPanel has
      no power path (board runs off the cell, linear charger), so a dead
      cell plus the board load never recovers on USB: the case has to be
      opened to unplug the cell.
    ROOT CAUSE — Nothing stops the board load before the cell is empty.
    FIX — On battery (never in USB mode), with the estimate known and at
      or below BAT_SHUTDOWN_PCT (5 %), and idle: with the link, below
      BAT_MOVING_MPH (0.5 mph) and untouched for BAT_IDLE_MS (60 s);
      with no link (3.5" off, or being set up), untouched for
      BAT_IDLE_NOLINK_MS (10 min). Then a "LOW BATTERY" pop-up on the top
      layer (any screen) counts down BAT_WARN_SEC (30 s). CANCEL: no
      shutdown for BAT_POSTPONE_MS (15 min). USB: USB mode (as the POWER
      pop-up). Link speed at or above 0.5 mph cancels the countdown.
      At 0: battery state saved, NVS bat_bs set, backlight off and its
      pin held low, then deep sleep with no wake source.
      Wake: reset only (Serial Monitor / upload opening the port, or
      unplugging and replugging the cell).
      After that boot: bat_bs cleared, the POWER pop-up opens on the speed
      screen, and no shutdown for BAT_BOOT_GUARD_MS (10 min).
      Deep-sleep draw is an estimate (5-10 mA board), so the 5 % left
      (250 mAh) lasts roughly 1-2 days.
      Includes the unflashed v1.0.3-DD43-M9N power pill.
    Scope: esp_sleep.h + driver/gpio.h includes, BAT_SHUTDOWN_PCT /
      BAT_MOVING_MPH / BAT_IDLE_MS / BAT_IDLE_NOLINK_MS / BAT_WARN_SEC /
      BAT_POSTPONE_MS / BAT_BOOT_GUARD_MS, batLastTouchMs (touch_read()),
      backstop state, batRestore() (bat_bs), batTick_cb() (batBackstop()),
      new batWarnShow / batWarnHide / batWarnText / batBackstop /
      batShutdown, batBuildUI() (pop-up on lv_layer_top()), setup()
      (backlight pin hold released first). No change to the estimate, the
      POWER pop-up, the link, Recce or the speed readouts.
    Revert: restore v1.0.3-DD43-M9N (v103.ino.bak in the outputs folder).
```

## v1.0.3-DD43-M9N

```text
  CHANGE 1 — Power pill: battery estimate / USB mode, left of the GPS pill
    (request 2026-11-04; same feature as the 3.5" v1.3.17-NeoGPS-35 /
    v1.0.6-M9N-35, mockup "4.3 proposed — power pill").
    SYMPTOM — No way to see how much of the 4.3"'s own battery (706090,
      5000 mAh) is left. The CrowPanel has no battery sense line, and USB /
      charging cannot be detected (3.5" v1.3.14 test).
    FIX — Software power model, as the 3.5": every second used mAh +=
      (BAT_I_BASE_MA 100 + BAT_I_BL_MA 180 x brightness % / 100) x dt
      (datasheet-level estimates for the ESP32-S3 + RGB panel and its
      backlight boost: about 18 h at 100 %, 26 h at 50 %, until a measured
      run-down replaces them).
      Pill: 90 x 40 at (270, 221), radius 20, between the limit up button
        and the GPS pill, shown in every mode and with or without the link.
        Text then symbol, white, Montserrat 18: "18h" (whole hours from 2 h
        up) / "1h45" / "45m" + LV_SYMBOL_BATTERY_FULL/3/2/1/EMPTY on dark
        blue 0x2A3A7C; red COL_GPS_NO at or below 15 %; "USB" +
        LV_SYMBOL_USB on blue 0x1A4FB8 in USB mode; "--" + empty battery on
        grey 0x555577 until the first reset. Touch area 6 px larger all
        round.
      Hold the pill BAT_LONGPRESS_MS (2 s) -> "POWER" pop-up (440 x 200 at
        (20, 36); three 136 x 55 buttons, Montserrat 22):
        on battery: CANCEL / USB / CHARGED; in USB mode: CANCEL / BATTERY /
        CHARGED. USB: stop counting, show USB (saved, so a hardwired unit
        stays in USB mode). BATTERY: resume where it stopped. CHARGED:
        full, on-time zeroed, battery mode. The pop-up says what each button
        does and "On since last reset" (battery on-time, for calibration).
      NVS ("dd43"): bat_used, bat_sec, bat_known, bat_usb; saved every
        5 min, every 1 min at or below 15 %, and on every pop-up action.
    Scope: BAT_* defines, battery state and functions (batCurrentMa,
      batSave, batRestore, batRefresh, batTick_cb, batPill_cb,
      batShowPopup, batHidePopup, batBuildUI), buildSpeedUI() (calls
      batBuildUI()), setup() (batRestore() after loadSettings(), 1 s
      battery timer). No change to the link, Recce, the tear-free drawing
      or the speed readouts.
    Revert: restore v1.0.2-DD43-M9N (v102.ino.bak in the outputs folder).
```

## v1.0.2-DD43-M9N

```text
  CHANGE 1 — Update on arrival (request 2026-11-02).
    SYMPTOM — A little latency in the 4.3" speed readout on a walk test.
    CAUSE (display part) — a new $ASPD reading waited for the next 40 ms
      ui_update() tick (0-40 ms, ~20 ms average) and then for LVGL's own
      refresh timer (LV_DEF_REFR_PERIOD, 33 ms default) before it was drawn.
    FIX — linkParseLine() sets linkNew when a valid $ASPD line is accepted;
      loop() then calls ui_update() at once and lv_refr_now() so the change
      is rendered and flushed in the same pass. The tear-free VSYNC copy
      (v1.0.1) and the 0.3 mph dead band (v1.0.0) are unchanged, and the
      40 ms timer stays as the fallback for NO SIGNAL and the Recce
      distance. Nothing is drawn when nothing changed (lv_refr_now only
      flushes invalidated areas).
    Scope: linkNew, linkParseLine(), loop().
    Revert: restore v1.0.1-DD43-M9N (v101.ino.bak in the outputs folder).
```

## v1.0.1-DD43-M9N

```text
  CHANGE 1 — Tear-free screen updates (option "B2", request 2026-11-02).
    SYMPTOM — Occasional horizontal bars through the speed digits while the
      number changes; more noticeable at the 25 Hz UI tick (walk test).
    ROOT CAUSE — Screen tearing. The panel scans the single frame buffer
      (internal SRAM) ~57 times a second; LVGL copied each change into it in
      10-line strips at any moment, with no sync to the scan, so the panel
      could show half old / half new digits. ESP-IDF RGB LCD guide / example
      README: one frame buffer needs "extra synchronization" between writing
      and the DMA reading it.
    FIX — Keep the single internal-SRAM frame buffer and 9 MHz pclk (the
      v1.0.3 fix for the picture shift is untouched), and:
      - LVGL renders in DIRECT mode into one full-screen "shadow" buffer in
        PSRAM (480 x 272 x 2 = 261,120 bytes; LVGL draws changed areas at
        their screen position, the rest of the shadow stays current).
      - lv_flush_cb() only records each changed area; on the last area of
        the refresh (lv_display_flush_is_last) it waits for the panel's
        VSYNC (on_vsync callback -> binary semaphore, 40 ms timeout), then
        copies the areas top-to-bottom from the shadow into the frame
        buffer with memcpy. The scan restarts at the top after VSYNC
        (12 back-porch lines first) and moves one line per ~59 us
        (535 pclk at 9 MHz); the copy is expected to run faster than that,
        so the scan never reaches a half-copied line.
      - Fallbacks: if the PSRAM shadow cannot be allocated or the frame
        buffer is not in SRAM, the v1.0.0 path (10-line partial buffers,
        esp_lcd_panel_draw_bitmap) is used and "[DD43] tear-free OFF" is
        printed.
    DIAG — the DD43_LINK_DIAG line adds "| tf <n> refreshes, wait max
      <us>, copy max <us> <px> px, lines/ms <n>, timeouts <n>": copy time
      per refresh and the copy speed, to confirm on the bench that the copy
      outruns the scan (needs > ~17 lines per ms for a full-width area;
      narrower areas need proportionally less). Counters reset every 5 s.
    Scope: lcdInit() (on_vsync registration), lv_flush_cb(), setup() LVGL
      buffers, DD43_LINK_DIAG line; new tfVsyncSem, tfShadow, tfFb,
      tfAreas[], tf* counters, tfVsyncCb().
    Revert: restore v1.0.0-DD43-M9N (v100.ino.bak in the outputs folder).
```

## v1.0.0-DD43-M9N

```text
  25 Hz build of the 4.3" driver display for the 3.5" NEO-M9N unit
  (altura_rally_ubx_crowpanel_M9N_35, 25 Hz $ASPD / $ADST) (request
  2026-11-02). Separate sketch folder; starts as a 1:1 copy of
  altura_driver_display_4_3 v1.0.11-DD43, which stays the build for M8
  pairs. Everything not listed below is byte-for-byte v1.0.11-DD43.

  CHANGE 1 — Speed readout dead band (same rule as 3.5" v1.0.1-M9N-35).
    The shown whole-mph value changes only when the received speed is
    more than 0.5 + SPEED_DEADBAND_MPH (0.3) from it: from 42 the
    display goes to 43 at 42.8 mph and back to 42 at 42.2 mph. A move of
    more than one step goes straight to the rounded value. Zero override:
    from 0 or to 0 (no fix / speed gate) is shown at once.
    Background: display hysteresis (PICList "digital readout flicker",
    1999); zero override after US 5,003,257 (expired).
    Applies to the Limit / Speedo digits and the Recce small speed, and
    the colour bands follow the shown number (their 1 mph drop-back,
    BAND_HYST_MPH, is unchanged).
    Scope: SPEED_DEADBAND_MPH, speedDeadband(), ui_update() spd.

  CHANGE 2 — UI tick 40 ms (was 100 ms): ui_update() runs 25 times a
    second to match the 25 Hz link. Walk back to 100 if the display
    cannot keep up.
    Scope: setup() lv_timer_create(ui_update, ...).

  Revert: use altura_driver_display_4_3 v1.0.11-DD43.

---- history inherited from altura_driver_display_4_3 ----
```

## v1.0.11-DD43

```text
  CHANGE 1 — Recce screen: no "m", speed number only with the Limit colours,
    larger metres (request 2026-10-31).
    "m" — the label above the metres (lblRecUnit) is removed.
    SPEED — lblRecSpd shows the number only (was "<n> mph"); Montserrat 48
      at (12, 2) as before. Its colour now follows the Limit-mode bands with
      the limit and Below / Above percentages set in Limit mode: theme
      colour, warning colour (yellow; amber on light themes) from
      lowerWarn(), red from upperWarn(), BAND_HYST_MPH drop-back, theme
      colour with the limit off. bandColour() returns the plain theme colour
      only in Speedo (was Speedo and Recce); ui_update() gives lblRecSpd the
      same colour as lblSpeed. The limit controls and Below / Above values
      stay hidden in Recce (unchanged). The speed keeps updating whatever
      the Recce state (unchanged).
    METRES — two sizes, chosen by digit count in centreRecce():
      - 0-9,990 m (1-4 digits) and "---": Speedo-size fonts RECXL_FONTS —
        spdxl_* ('8' 139-140 px) for B612, DIN 1451, DSEG14, DSEG7,
        Segment7 and Share Tech Mono; new recxl_montserrat.c (size 176,
        '8' 126 px) and recxl_lcd14.c (size 164, '8' 131 px), because the
        Speedo-size Montserrat / LCD14 make 4 digits 519 / 502 px wide.
        4 digits <= 473 px. lv_font_conv --bpp 4 --no-compress, space, '-',
        0-9, __has_include guard as the other font files.
      - 10,000-99,990 m (5 digits): rec_* ('8' 98-100 px) as in v1.0.10.
      Both centred on the '8' at y 137 (SPEEDO_CENTER_Y, as Speedo mode;
      was top of the '8' at y 95): large about y 67-207, small about
      y 87-187. Horizontal rule unchanged (digit-count box, centred, digits
      right-aligned), so the number moves only when the digit count changes
      and changes size between 9,990 and 10,000 m.
    Scope: lblRecUnit removed (declaration, buildSpeedUI(), showReadouts(),
      applyRecceFont(), ui_update()); RECCE_DIGIT_TOP removed; RECXL_FONTS,
      recceMetrics(), centreRecce(), applyRecceFont(), bandColour(),
      ui_update(), buildSpeedUI(); new files recxl_montserrat.c,
      recxl_lcd14.c.
    Revert: restore v1.0.10 (v1010.ino.bak); the recxl_*.c files can stay.

  CHANGE 2 — first Options page title "Options" (was "Options - Speed").
    "Options - Display" unchanged.
    Scope: buildOptionsUI() title text.
    Revert: title back to "Options - Speed".
```

## v1.0.10-DD43

```text
  CHANGE 1 — Recce mode: RECCE10 distance from the 3.5", started / stopped by
    a button on GPIO_D IO37 (request 2026-10-31). Needs 3.5" v1.3.11-NeoGPS-35
    or later.
    LINK — the 3.5" now also sends "$ADST,<metres>*HH" after each $ASPD line:
      a running distance that grows exactly like its TRIP and is never
      cleared (starts at 0 when the 3.5" powers up). distParseLine() checks
      the XOR checksum and digits. $ASPD handling and NO SIGNAL (1 s without
      $ASPD) are unchanged; a 3.5" without $ADST still drives Limit / Speedo.
    DISTANCE — start / stop, for intermediate distances at the driver's
      discretion. Three states (recState):
      - WAITING (power-up): shows 0 in green, not counting.
      - COUNTING: live metres in the theme colour. recRef = the $ADST metres
        at the start, recBase = metres carried over a 3.5" restart;
        shown = recBase + (latest metres - recRef).
      - STOPPED: the distance at the stop press (recFrozen), frozen, in
        green, until the next press.
      Button presses: WAITING / STOPPED -> COUNTING from 0 at that spot;
        COUNTING -> STOPPED.
      - Start pressed before any $ADST has arrived: counting starts from
        the first $ADST received (recStartPending).
      - 3.5" restart while counting (metres goes down): recBase takes what
        was shown so far and counting continues from there.
      - Link drop: the 3.5" keeps counting, so the figure is right again
        when $ADST returns.
      - Leaving Recce mode (Limit / Speedo selected) stops it and resets
        it to WAITING (0, green, not counting) from any state; the next
        press after returning starts from 0 (recceToWaiting(), from
        toggle_cb()).
      Green = not counting: COL_REC_IDLE_DARK 0x2EE05A on dark themes,
        COL_REC_IDLE_LIGHT 0x116B24 on light ones (isLight(bg), as the amber
        warning colour) — contrast 8.0-11.9:1 and 3.9-5.9:1. Applies to the
        metres and the "m"; recceColour(), cache cacheRecCol.
      Shown RECCE10 style like the 3.5": metres rounded to the nearest 10,
      plain digits, wrapping at 100 km (0-99990). While counting, "---" if
      no $ADST has arrived for 1 s (e.g. a 3.5" without v1.3.11); WAITING
      and STOPPED show their figure regardless.
    BUTTON — momentary switch between IO37 and GND on the GPIO_D connector
      (RECCE_BTN_PIN; internal pull-up, no other parts). Polled every loop()
      pass (~5 ms); a press counts after 6 consecutive low reads (~30 ms),
      one action per press, re-armed only after a high read. Works only in
      Recce mode (recceButtonPress() ignores presses in Limit / Speedo).
    MODE — third option "Recce" (MODE_RECCE 2, NUM_MODES 3; NVS "mode" as
      before). Options - Speed "Mode" row: Limit / Speedo / Recce toggles,
      112 px wide at x 120 / 238 / 356 (were Limit / Speedo 104 px at
      246 / 364).
    RECCE SCREEN — limit controls and Below / Above hidden, no colour bands:
      - metres: lblRecDist in the selected font family, new digit-only
        fonts rec_<family>.c (lv_font_conv --bpp 4 --no-compress, space,
        '-', 0-9; '8' 98-100 px tall, 5 digits <= 460 px: Montserrat 138,
        B612 131, DIN 1451 137, DSEG14 100, DSEG7 99, LCD14 125,
        Segment7 128, Share Tech Mono 139); top of the '8' at y 95 (bottom
        about y 195); centred on the screen with the digit-count box rule
        (moves only when the digit count changes);
      - "m" (Montserrat 24) centred above it, SPEED_UNIT_GAP (5 px) above
        the digits (label box y 63-90);
      - speed: lblRecSpd "<n> mph", Montserrat 48, top left (12, 2);
      - MENU, GPS pill and NO SIGNAL as in the other modes.
      Visibility of the speed / Recce readouts follows the mode and the
      link in showReadouts().
    DIAG — the DD43_LINK_DIAG line adds "| dist <metres> m good <n> |
      recce <metres> m <WAIT|RUN|STOP>".
    Scope: MODE_RECCE / NUM_MODES, RECCE_BTN_PIN, COL_REC_IDLE_DARK /
      COL_REC_IDLE_LIGHT, REC_FONTS, Recce state, distParseLine(),
      distApply(), recceMetres(), recceButtonPress(), recceToWaiting(),
      recceColour(),
      linkParseLine() dispatch, linkOkNow(), showReadouts(), centreRecce(),
      applyRecceFont() (called from applySpeedFont()), bandColour() and
      refreshSpeedSettings() (Recce like Speedo), ui_update(),
      buildSpeedUI(), buildOptionsUI(), refreshOptions(), toggle_cb(),
      setup() pin mode, loop() button poll, diag line.
    Revert: restore v1.0.9 (v109.ino.bak); the rec_*.c files can stay.
```

## v1.0.9-DD43

```text
  CHANGE 1 — "mph" moved above the speed digits (request 2026-10-31).
    SYMPTOM — "mph" sat right of the digits and the number + "mph" group was
      centred, so "mph" jumped sideways whenever the digit count changed
      (9 -> 10, 99 -> 100).
    FIX — "mph" (Montserrat 24, unchanged) is centred across the screen
      (LV_ALIGN_TOP_MID) in a fixed place above the digits: its label box
      ends SPEED_UNIT_GAP (5 px) above the top of the '8' glyph, and the
      box bottom is the bottom of the 'p' descender. Limit mode: "mph" ink
      about y 47-74 depending on the font (digit tops y 75-79); Speedo mode:
      about y 39-62 (digit tops y 67-68). Clear of the Below / Above values
      (top left, x <= ~110) and MENU (x >= 321).
      The digits are centred on their own: box = digit count x widest
      digit, centred on the screen, digits right-aligned in it, so the
      number moves only when the digit count changes (rule kept from
      v1.0.6). Digit height and vertical position unchanged.
      Colour bands and the NO SIGNAL hiding still apply to "mph".
    Scope: SPEED_UNIT_GAP (8 px horizontal -> 5 px vertical), centreSpeed(),
      applySpeedFont() unit placement.
    Revert: restore v1.0.8 centreSpeed() / applySpeedFont() and
      SPEED_UNIT_GAP 8.

  CHANGE 2 — MENU button label Montserrat 18 -> 24 (icon and text), to
    match the 3.5" v1.3.8. "<settings icon> MENU" is 108 px wide in the
    150 x 48 button (was 81 px).
    Scope: buildSpeedUI() btnMenu label.
    Revert: &lv_font_montserrat_18.
```

## v1.0.8-DD43

```text
  CHANGE 1 — 1 mph hysteresis on the colour bands (Limit mode).
    SYMPTOM — Speed hovering at a band edge (e.g. 26 / 27 mph with the
      lower warning value at 27) flipped the digits between the normal and
      warning colour several times a second at 10 Hz.
    FIX — The band (normal / warning / alarm) now has memory (bandState).
      Moving up a band is immediate, as before: warning at >= lower, alarm
      at >= upper. Moving down needs the shown speed to drop more than
      BAND_HYST_MPH (1 mph) below that band's threshold: warning holds down
      to lower - 1, alarm holds down to upper - 1. Example, lower 27 /
      upper 33: 27 -> warning, 26 stays warning, 25 -> normal; 33 -> alarm,
      32 stays alarm, 31 -> warning. Decided on the shown (rounded) speed.
      bandState resets to normal in Speedo mode, with Limit off, and on any
      settings change (refreshSpeedSettings), then follows the speed again.
      The Below / Above values shown are unchanged.
    Scope: bandColour(), refreshSpeedSettings(); new BAND_HYST_MPH, bandState.
    Revert: restore the v1.0.7 bandColour() (no state) and remove the
      bandState reset in refreshSpeedSettings().

  CHANGE 2 — Restart reason on USB serial (115200), and a stored count of
    unexpected restarts.
    PURPOSE — Show whether the v1.0.7 loop watchdog (or a crash / power dip)
      ever restarted the 4.3" during a drive, even if no laptop was attached.
    - Boot line: "[DD43] reset reason: <reason> | unexpected restarts stored:
      N (last: <reason>)".
    - The DD43_LINK_DIAG line every 5 s ends with "| boot: <reason> |
      unexpected N", so it is visible without catching the boot text.
    - Unexpected = crash (panic), task watchdog (loop stalled 5 s), interrupt
      watchdog, other watchdog, brownout, power glitch, CPU lockup, software
      restart (this firmware only calls esp_restart() when the LVGL draw
      buffers cannot be allocated). Power-on, reset pin / upload, deep sleep,
      USB and JTAG resets are not counted.
    - Stored in NVS namespace "dd43": "rstcnt" (U32 count) and "rstlast"
      (U8 esp_reset_reason_t code). Written only after an unexpected restart.
      Kept across firmware uploads (NVS is not erased by an upload).
    Scope: new resetReasonName(), recordResetReason(); setup() call after
      loadSettings(); DD43_LINK_DIAG print; #include "esp_system.h".
    Revert: remove recordResetReason() and its call, resetReasonName(), the
      rst* variables and the extra DD43_LINK_DIAG fields.
```

## v1.0.7-DD43

```text
  From the 2026-10-29 pre-road-test review (checked against LVGL 9.6 source).

  BUG FIX 1 — A single tap on an arrow button was not saved.
    SYMPTOM — Tap Limit 30 -> 35 (or one Theme / Speed font / Brightness /
      Warning % step), power off: it boots with the old value. Press-and-
      hold changes were saved.
    ROOT CAUSE — LVGL 9.6 sends RELEASED before SHORT_CLICKED / CLICKED
      (lv_indev.c indev_proc_release). step_release_cb() saved on RELEASED,
      before step_cb() changed the value on the click. (The v1.0.4 BUG FIX 1
      PRESS_LOST save was not the cause of the old symptom: buttons are
      press-locked, so PRESS_LOST does not fire when the finger slides off.)
    FIX — makeStepBtn() also registers step_release_cb on LV_EVENT_CLICKED,
      after step_cb, so the save runs after the change. CLICKED follows a
      tap and a press-and-hold. RELEASED / PRESS_LOST saves are kept
      (saveSettings() writes only changed keys).
    Revert: remove the LV_EVENT_CLICKED step_release_cb registration.

  BUG FIX 2 — A touch could slide onto the Limit arrows and change the limit.
    ROOT CAUSE — Screens are created without a parent, so LVGL does not
      press-lock them (lv_obj.c: press_lock only when a parent exists). A
      press that started on the screen background (or the digits / text,
      which are not clickable) was handed to whatever button the finger
      moved onto; after 400 ms that button fired LONG_PRESSED and repeated
      every 150 ms (limit wraps 5 -> 0 = "Limit off").
    FIX — makeScreen() sets LV_OBJ_FLAG_PRESS_LOCK on every screen: a press
      stays with the object it started on.
    Revert: remove the lv_obj_add_flag(s, LV_OBJ_FLAG_PRESS_LOCK) line.

  CHANGE 1 — Loop watchdog. enableLoopWDT() at the end of setup(): if the
    loop (link parser + LVGL) ever stops for 5 s — e.g. an LVGL assert,
    whose handler is while(1) in the shared lv_conf.h — the task watchdog
    restarts the board instead of leaving the last speed and a green GPS
    pill frozen on screen. The core feeds it every loop() pass; panic on
    timeout is on in the core's ESP32-S3 config (CONFIG_ESP_TASK_WDT_PANIC=y,
    5 s).
    Revert: remove the enableLoopWDT() call.

  CHANGE 2 — Warning colour readable on light themes.
    SYMPTOM — Yellow 0xFFD000 has ~1.1:1 contrast on the light backgrounds
      (Altura 1.09, Day Stage / Motorsport / Ice Rally 1.04, Safari 1.15,
      Mono 1.29, Arctic 1.31, Parchment 1.26): yellow digits nearly vanish.
    FIX — On light themes (isLight(bg): Altura, Day Stage, Arctic,
      Motorsport, Safari, Mono, Ice Rally, Parchment) the warning colour is
      dark amber 0xA86400 — contrast 2.75-4.17:1, close to the alarm red on
      the same backgrounds (2.96-4.49:1). Dark themes keep yellow 0xFFD000.
      Applies to the speed digits / "mph" in the warning band, the
      "Below N" value and the "Warning % below limit" options text.
      New helper warnColour().
    NOT CHANGED — themes whose normal text colour is itself red (Night
      Stage, Motorsport) or yellow / amber (Racetrack, Ember) still make the
      bands hard to tell apart from normal digits.
    Revert: COL_WARN_YELLOW everywhere warnColour() is used; delete
      warnColour() and COL_WARN_AMBER.
```

## v1.0.6-DD43

```text
  CHANGE 1 — Speed number centred (Limit and Speedo modes).
    SYMPTOM — The digits were right-aligned to a fixed edge (x 395 Limit,
      x 403 Speedo), so 1- and 2-digit speeds sat far to the right.
    FIX — The number and "mph" are centred together as one group across
      the screen width. The group width comes from the digit count x the
      font's widest digit, with the number right-aligned inside it, so the
      number and "mph" move only when the digit count changes (9 -> 10,
      99 -> 100), not on every speed change. Fonts with a narrow "1"
      (Montserrat, DIN1451) put a number containing 1s slightly right of
      true centre.
      3 digits + "mph" still fit (Montserrat, the widest): Speedo x 12..467,
      Limit x 57..422. Vertical positions unchanged.
    Scope: new centreSpeed(); applySpeedFont() stores the vertical
      positions and calls it; ui_update() calls it when the speed text
      changes; buildSpeedUI() lblUnit start position.
      SPEED_RIGHT_X / SPEEDO_RIGHT_X removed.
    Revert: restore v1.0.5 (v105.ino.bak).
```

## v1.0.5-DD43

```text
  CHANGE 1 — Speed screen modes: Limit and Speedo (replaces "Hide mode name").
    Options - Speed row 4 "Hide mode name  No / Yes" is now
    "Mode  Limit / Speedo". The two buttons are 104 px wide (the 76 px
    toggle is too narrow for "Speedo"); right edge 468 as the Yes / No row.
    Limit  — the v1.0.4 speed screen: warning values top left,
             Limit ⬇ value ⬆ in the bottom bar, yellow / red colour bands.
             Default.
    Speedo — plain speedometer: the "Limit" text, ⬇ ⬆ arrows, limit value and
             the Below / Above warning values are hidden, and the digits
             always use the theme text colour (no yellow / red bands).
             Digits ~30 % larger: second font set spdxl_*.c (same 8
             families, 139-141 px tall vs 108-119 px, 3 digits <= 389 px
             wide), right edge x 403, centred at y 137 between the MENU
             button (bottom 53) and the GPS pill (top 221).
    MENU and the GPS pill stay in both modes. The mode is changed only from
    the menu. The Warning % rows and "Show warn/alarm speeds" stay on the
    Options page; they act in Limit mode.
    Settings: bool hideMode -> uint8_t mode (0 = Limit, 1 = Speedo), NVS
    key "mode", default 0 = Limit. The old "hidemode" key is erased at
    boot if present.
    Flash: the 8 spdxl_*.c fonts add ~0.45 MB (Huge APP partition, 3 MB).
    Scope: Settings / cfg, loadSettings(), saveSettings(), font tables,
      applySpeedFont(), bandColour(), refreshSpeedSettings(),
      refreshOptions(), toggle_cb(), buildOptionsUI(); new files spdxl_*.c.
    Revert: restore v1.0.4 (v104.ino.bak) and delete the 8 spdxl_*.c files.

  CHANGE 2 — "Speed" mode-name label (lblMode) removed from the bottom bar.
    Revert: restore lblMode at (278,229) and its show / hide in
      refreshSpeedSettings() (v1.0.4).
```

## v1.0.4-DD43

```text
  Tuning from the 2026-10-29 code scan and the Elecrow / other-project
  research (Elecrow-RD/CrowPanel-4.3-HMI-ESP32-Display-480x272 V2.1 examples,
  esp-idf issue #19070, Espressif LCD FAQ).

  CHANGE 1 — pclk 8 → 9 MHz (internal-SRAM frame buffer). Elecrow's current
    V2.1 Arduino / PlatformIO examples and wiki use 9 MHz. Refresh ~50.5 →
    ~56.8 Hz (535 x 296 clocks per frame).
    NOTE — watch on hardware: if any new noise, sparkle or flicker appears,
    set LCD_PCLK_HZ_SRAM back to 8000000 (the v1.0.3 value, also used by
    Elecrow's LovyanGFX course config).
    Revert: LCD_PCLK_HZ_SRAM 8000000.

  CHANGE 2 — Backlight PWM 5 kHz → 1 kHz. LovyanGFX Light_PWM (1.2 kHz) and
    ESPHome ledc (1 kHz) dim this board at ~1 kHz; Elecrow's Arduino examples
    just drive IO2 high. The RY3420 boost converter's EN-PWM range is not
    documented, so this is a best guess. Only matters below 100 % brightness
    (100 % is a steady high).
    NOTE — watch on hardware: if a whine is audible or dimming is uneven at
    low brightness, set BL_PWM_FREQ back to 5000 (the v1.0.3 value).
    Revert: BL_PWM_FREQ 5000.

  BUG FIX 1 — A step-button change was not saved if the finger slid off the
    button before lifting (LVGL sends PRESS_LOST, not RELEASED). Settings now
    also save on LV_EVENT_PRESS_LOST.
    Revert: remove the PRESS_LOST registration in makeStepBtn().

  CHANGE 3 — Touch polled every 20 ms instead of 33 ms (LVGL indev read
    timer), matching the 3.5" (v1.2.2-NeoGPS-35 CHANGE 2).
    Revert: remove the lv_timer_set_period(...indev read timer..., 20) line.

  CHANGE 4 — Theme and Speed font arrows step once per tap (LV_EVENT_CLICKED,
    no long-press repeat). Each theme change redraws the whole screen, and
    auto-repeat made it easy to overshoot. Limit, warning % and Brightness
    arrows keep press-and-hold repeat.
    makeStepBtn() / makeStepRow() take an explicit repeat flag (no default
    arguments, which Arduino's prototype generation can trip over).
    Revert: pass repeat = true for the Theme and Speed font rows.

  CHANGE 5 — Fallback (only if the 261 kB internal frame buffer cannot be
    allocated): Elecrow's V2.1 ESP-IDF recipe — PSRAM frame buffer, 6 MHz,
    8-line bounce buffers (3840 px; 272 = 2 x 8 x 17). Was 7 MHz / 34 lines.
    Note: bounce-buffer mode on Arduino core 3.3.12 (ESP-IDF 5.5.5) still has
    esp-idf issue #19070 — one missed refill interrupt leaves the picture
    shifted by one bounce buffer until the panel is recreated. This path does
    not run on the current board (internal frame buffer allocates).
    Revert: LCD_PCLK_HZ_PSRAM 7000000, bounce LCD_H_RES * 34.
```

## v1.0.3-DD43

```text
  BUG FIX 1 — Picture shifted up ~35 lines (one bounce-buffer chunk) after
    the touch calibration, staying shifted.
    ROOT CAUSE (most likely) — bounce-buffer mode refills the 34-line DMA
      buffers from PSRAM in an interrupt that is not IRAM-safe in the
      Arduino core. Anything that blocks interrupts for longer than one
      chunk (~2.6 ms) — a flash write such as saving a setting — makes the
      refill fall a chunk behind, and the driver does not always recover,
      leaving the picture offset by whole chunks (one chunk = 34 lines,
      which matches the photo).
    FIX — Frame buffer in the S3's internal SRAM (480x272x2 = 261 kB), no
      bounce buffers. DMA then reads fast internal RAM: no PSRAM bandwidth
      limit, no refill interrupt, and DMA keeps running during flash writes
      (it does not go through the cache). The VSYNC restart re-aligns every
      frame, so a delayed interrupt can cost at most one frame. pclk back to
      8 MHz (~50 Hz, Elecrow's LovyanGFX value). LVGL draw buffers 30 → 10
      lines to leave internal RAM for LVGL. If the 261 kB internal block
      cannot be allocated, setup() falls back to the v1.0.2 configuration
      (PSRAM frame buffer, 34-line bounce buffers, 7 MHz) and says so on
      USB serial ("[DD43] fb ...").
    Revert: restore v1.0.2 lcdInit() (single PSRAM + bounce configuration).

  CHANGE 1 — Touch calibration from the 2026-10-29 hardware run applied:
      cross 1 (30,30)   raw 734,428     cross 2 (450,30)  raw 709,3654
      cross 3 (450,242) raw 3435,3680   cross 4 (30,242)  raw 3465,423
    → axes swapped (screen X follows raw Y), X raw 194..3891, Y raw 335..3823.
    TP_RAW_* and TP_SWAP set to these; DD43_TOUCH_DIAG off (no calibration
    screen at boot, no raw readout). Re-enable the define to re-calibrate.
    Revert: TP_RAW_* 100/4000, TP_SWAP false, #define DD43_TOUCH_DIAG.

  CHANGE 2 — DD43_LINK_DIAG line also shows the frame-buffer mode and free
    internal heap / largest internal block.
```

## v1.0.2-DD43

```text
  BUG FIX 1 — Occasional frame glitch / flicker remained with v1.0.1.
    SYMPTOM — Wrap-around shift gone, but now and then a frame jumps
      (one video frame showed the picture rolled vertically).
    ROOT CAUSE (most likely) — bounce-buffer refills from quad PSRAM still
      occasionally miss their deadline at 8 MHz pclk. The refill interrupt
      is not IRAM-safe in the Arduino core (CONFIG_LCD_RGB_ISR_IRAM_SAFE is
      not set) and it ran on Core 1, sharing the core with LVGL rendering.
    FIX — (a) pclk 8 → 7 MHz (Elecrow's Arduino_GFX value for this board;
      ~44 Hz refresh), (b) bounce buffer 17 → 34 lines (272 = 2 x 34 x 4)
      for more refill slack, (c) the RGB panel is created from a short task
      pinned to Core 0, so its interrupt is serviced on Core 0, away from
      LVGL on Core 1. LVGL draw buffers 40 → 30 lines to offset the larger
      bounce buffers in internal RAM. Boot log now prints free internal
      heap / largest block and PSRAM, to size the next step if needed.
    Revert: LCD_PCLK_HZ 8000000, bounce 17 lines, call lcdInit() directly in
      setup(), DRAW_BUF_LINES 40, remove the heap print.

  CHANGE 1 — On-screen touch calibration (DD43_TOUCH_DIAG builds only).
    After the boot screen a calibration screen shows one cross at a time at
    (30,30), (450,30), (450,242), (30,242). Tap and hold the centre of each
    briefly; the raw readings are averaged per cross. After the fourth, the
    axis mapping (swap / direction / range, extrapolated to the screen
    edges) is computed, applied for this session and printed on USB serial
    as "[DD43 CAL] ..." so it can be fixed into the next build. Touches on
    the calibration screen are not passed to the UI.
    Revert: remove scr_cal, the cal* state and the calibration branch in
    touch_read(); splash_timer_cb loads scr_speed.
```

## v1.0.1-DD43

```text
  BUG FIX 1 — Image shifted and flickering on hardware.
    SYMPTOM — Whole picture offset left/up with the left edge wrapping to the
      right ("L" of "Limit" at the right edge, "Below" cut at the top), and
      the screen flickering; present on a static screen (NO SIGNAL).
    ROOT CAUSE (most likely) — the RGB DMA read the 480x272 frame buffer
      straight from the board's quad-SPI PSRAM at 8 MHz pclk (16 MB/s).
      Quad PSRAM cannot sustain that reliably, the DMA under-runs, the line
      position slips, and the driver restarts the frame at VSYNC
      (CONFIG_LCD_RGB_RESTART_IN_VSYNC) — the slip-and-restart is the flicker.
      Timing values and sync polarity already match Elecrow's Arduino_GFX
      settings for this board (checked against Arduino_ESP32RGBPanel.cpp).
    FIX — esp_lcd bounce buffers: bounce_buffer_size_px 0 → 480 x 17.
      (17 lines: the frame buffer must be an even multiple of the bounce
      buffer — 480 x 10 aborted at boot with ESP_ERR_INVALID_ARG.)
      The DMA now reads two 16.3 kB internal-SRAM buffers; the CPU refills
      them from the PSRAM frame buffer (Espressif's recommended mode for
      PSRAM frame buffers).
    Revert: bounce_buffer_size_px = 0.

  BUG FIX 2 — Backlight at 100 % was still PWM (255 of 256).
    FIX — duty = bright% x 2^res / 100, so 100 % is a steady 256/256 (fully on).
    Rules the backlight out as a flicker source at full brightness.
    Revert: restore ((1u << BL_PWM_RES) - 1u).

  CHANGE 1 — Touch reads raw axes (XPT2046 rotation 0 → 1, no axis swap or
    inversion) for calibration from the four-corner raw readings.
    Revert: ts.setRotation(0).
```

## v1.0.0-DD43

```text
  Initial release. Driver-facing speedometer for the Altura Rally Computer.

  HARDWARE — Elecrow CrowPanel 4.3" ESP32 HMI (DIS06043H, board V2.1):
    ESP32-S3-WROOM-1-N4R2 (4 MB flash, 2 MB quad PSRAM), 480x272 RGB565
    parallel TFT (NV3047), XPT2046 resistive touch, backlight boost EN on IO2.
    Pins and panel timing from Elecrow's wiki (LovyanGFX / Arduino_GFX
    settings for this board):
      RGB data d0..d15 = B0-B4 8,3,46,9,1  G0-G5 5,6,7,15,16,4  R0-R4 45,48,47,21,14
      DE 40, VSYNC 41, HSYNC 39, PCLK 42, pclk 8 MHz, pclk on falling edge
      H: pulse 4, back porch 43, front porch 8 — V: pulse 4, back 12, front 8
      Touch XPT2046: SCLK 12, MOSI 11, MISO 13, CS 0 (IRQ 36 not used —
      polled like the 3.5"). The TF-card slot shares this SPI bus; its CS
      (IO10) is held high.
    Display driver: ESP-IDF esp_lcd RGB panel (part of the ESP32 Arduino
    core) — no extra display library. LVGL 9.6 renders into two 480x40
    internal-RAM buffers; the flush copies them into the PSRAM frame buffer.

  ARDUINO IDE SETTINGS — Board "ESP32S3 Dev Module", PSRAM "QSPI PSRAM",
    Flash Size "4MB (32Mb)", Partition Scheme "Huge APP (3MB No OTA/1MB SPIFFS)".
    Shared Arduino/libraries/lv_conf.h: LV_USE_TFT_ESPI is switched off for
    ESP32-S3 builds only (v1.0.0-DD43 guard); other boards are unchanged.

  LINK — from the 3.5" co-driver unit (v1.3.0-NeoGPS-35 or later), one way:
    3.5" UART0 TXD0 (IO1) → GX12 DATA → 4.3" UART1 J10 pin 1 IO18_RXD1,
    GND ↔ GND. The 4.3" TX (IO17) and both 3V3 pins are not connected.
    The 4.3" runs on its own USB-C or battery.
    115200 8N1, NMEA-style lines: $ASPD,<mph 000.0-999.9>,<fix 0|1>*<XOR hex>\r\n
    Only lines starting "$ASPD," with a valid checksum are used; the 3.5"
    boot text, diagnostics and log lines on the same wire are ignored.
    NO SIGNAL — no valid $ASPD line for LINK_TIMEOUT_MS (1 s).
    fix = 0 — speed reads 0 and the GPS pill shows NO GPS.

  SCREENS
    Boot     — same as the 3.5" splash (loon, ".altura", divider,
               "RALLY COMPUTER", version), always in Altura colours,
               shifted up 24 px for the 272-px-tall panel. 3.5 s.
    Speed    — modelled on the RaliTripp-S "Speed" mode:
               MENU button top right (same place/size as the 3.5" MENU);
               warning values top left ("Below N" / "Above N");
               large speed digits (mph, whole numbers) with "mph";
               bottom bar: Limit ⬇ value ⬆ (steps of 5, 0–200, wraps,
               press-and-hold repeats), mode name "Speed", GPS pill.
               Speed colour: theme text colour below the lower warning
               value, yellow from the lower value up to the upper value,
               red at or above the upper value.
               lower = round(limit × (100 − below%) / 100)
               upper = round(limit × (100 + above%) / 100)
               Limit 0 = warnings off (theme colour, "Limit off").
    Options – Speed (MENU) — modelled on RaliTripp-S "Options – Speed":
               Warning % below limit ⬇ ⬆, Warning % above limit ⬇ ⬆
               (steps of 5, 0–100, wrap), Show warn/alarm speeds Yes/No,
               Hide mode name No/Yes, Display ▸, Back.
    Options – Display — Theme ⬇ name ⬆ (the 17 themes of the 3.5"),
               Speed font ⬇ name ⬆ (the 8 families of the 3.5", built as
               large digit-only fonts spd_*.c), Brightness ⬇ % ⬆
               (10–100 %, steps of 10, no wrap), Back.
    All settings are saved in NVS namespace "dd43" and restored at boot.
    Defaults: limit 30, below 10 %, above 10 %, show warnings Yes,
    hide mode name No, theme Altura, font Montserrat, brightness 100 %.

  DIAGNOSTICS (on for the first hardware run; comment out when done)
    DD43_TOUCH_DIAG — raw touch X/Y shown on the speed screen and printed
      on USB serial (115200), for touch calibration on hardware.
    DD43_LINK_DIAG  — good/bad $ASPD line counts printed every 5 s.
```
