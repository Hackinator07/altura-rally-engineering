# altura_driver_display_4_3_M9N — change history

Newest first. Each version block lists its CHANGE and BUG FIX entries with WAS, NOW, Scope and Revert. Up to v1.0.26-DD43-M9N these blocks were the comment header of `altura_driver_display_4_3_M9N.ino`; they were moved here unchanged in v1.0.27-DD43-M9N (2026-11-26). The change sites in the code still carry version-keyed comments.

## v1.2.1-43-M9N

```text
  CHANGE 1 — the backlight fades up over 200 ms at startup, to match the 3.5" v1.7.2-35-M9N CHANGE 1.
    WHY — so both units start the same way. Appearance only: by the code, this unit never had the
      cause of the 3.5" white screen, because its backlight was already off until the splash was drawn.
    WAS — applyBrightness() right after the first lv_refr_now() in setup(): straight to full level.
    NOW — blFadeUp() in its place: 0 to the saved brightness in 20 steps of 10 ms, ending in
      applyBrightness(), so the final level is the saved one. setup() is about 200 ms longer.
    Scope — the .ino: blFadeUp() (new, after applyBrightness()) and one line in setup(). The
      brightness setting, F RESET and the restart screen are unchanged.
    Revert — put applyBrightness() back in setup() and remove blFadeUp().

  FIRMWARE_VERSION_BASE. Bootloader and partition table are byte for byte those of v1.2.0.
  TEST — build   arduino-cli 1.3.1 on Linux, core esp32 4.0.0, the options in sketch.yaml: 2,497,120 B,
              sha256 7253005f...4b5b2206. This is altura-43-M9N-v1.2.1.bin in the first-flash tool.
      unit    To check: the splash fades up on a cold start and after F RESET; the saved brightness
              comes back; brightness still changes after startup.
```

## v1.2.0-43-M9N

```text
  CHANGE 1 — BATTERY SERVICE and a six-digit service code in place of the open REPLACE BATTERY, as
    the 3.5" v1.7.0-35-M9N CHANGE 1; the reasons and the limit are in that block.
    WAS — USAGE had a dark red REPLACE BATTERY button that raised the confirm for anybody.
    NOW — USAGE > BATTERY SERVICE > SERVICE CODE > the same confirm and the same usageReplace().
      Same wording, same rules (three tries, five minutes, NVS namespace "svc"), its own code. Keys
      are 68 x 47 px, 55 tall on the 3.5", because this panel is 48 px shorter.
      The unit's name is ALTURA-xxxx from its own MAC address (it has no hotspot to take one from).
      USB serial now reads one command, "K" (service_code.h); before this nothing was read. The
      speed link is on Serial1 and is not involved.
    Scope — service_code.h (new, the same file as in the 3.5" sketch); buildUsageScr(), the new block
      before buildOptionsUI(), applyTheme(), childBuilder(), forgetChild(), pop_cancel_cb(),
      confirm_freset_cb(), setup(), loop().
    Revert — restore usage_replace_ask_cb() on the USAGE button and take the block out.

  FIRMWARE_VERSION_BASE. Bootloader and partition table are byte for byte those of v1.1.4.
  TEST — PC: tests/test_service_code.cpp 69 / 0, test_kinkon.py 34 / 0, test_link_date.py 0 failed.
      screens host renders through the real callbacks, as on the 3.5"; every other screen is pixel for
              pixel as in v1.1.4 apart from the version text.
      build   arduino-cli 1.3.1 on Linux, core esp32 4.0.0, the options in sketch.yaml: 2,497,616 B,
              sha256 484e8a18...97742648. This is altura-43-M9N-v1.2.0.bin in the first-flash tool.
      unit    2026-12-27, one unit, written by the first-flash tool: four regions verified, started
              as v1.2.0-43-M9N, code set and recorded. On the unit: the code is accepted; three
              wrong codes start the wait, and it is still there after power off and on.
      Still to check: F RESET; the keypad with gloves.
```

## v1.1.4-43-M9N

```text
  CHANGE 1 — the two speed figures are now the same size.
    WAS — v1.1.3 CHANGE 2 set "100 km/h" in montserrat_24 and "62 mph" in montserrat_18 on a
      shared baseline, to fit both on one line. On the unit that reads as a value with a
      footnote beside it rather than as one speed given in two units, which is what it is.
    NOW — both in montserrat_22 at y 98. Same font, so one baseline falls out for free and the
      5 px drop that the mixed sizes needed is gone. "100 km/h" is 103.00 px and ends at
      x 361.00; "62 mph" is 85.38 px from x 375 and ends at x 460.38, inside the right edge of
      the OFF toggle at x 468. Line height 24, so the row occupies y 98..122 and still clears
      the toggles at y 136.
      WHY 22 — the column from x 258 to x 468 is 210 px. At montserrat_24 the pair needs
      217.44 px with a 12 px gap, so one line at the old size was never available, and stacking
      at that size would have pushed the toggles and both spec lines down. montserrat_22 needs
      200.38 px and fits. It also costs nothing: LV_FONT_MONTSERRAT_22 is already 1, used for
      the menu titles. montserrat_20 would have fitted at 183.06 px but is 0 in lv_conf.h and
      would have pulled a whole extra font into the build for one label.
    Scope — two makeLabel() calls. No geometry moved, no font enabled, no logic touched.
      62 mph remains the rounded equivalent of the trip point, not a second trip point:
      kinkonRinging() still compares against 100.0 / 99.0 km/h and is unchanged.
    Revert — restore the 24 / 18 pair at (258, 98) and (380, 103).

  CHANGE 2 — tapping the drawing on KINKON plays one strike. Added under v1.1.4 rather than as
    v1.1.5 at Jason's instruction. NOTE — the unit flashed 2026-12-17 17:36 and the build after
    this change both report v1.1.4-43-M9N while differing; the version string no longer identifies
    the binary.
    WAS — the artwork was an lv_image with no LV_OBJ_FLAG_CLICKABLE and no callback. There was no
      way to hear the chime without reaching 100 km/h.
    NOW — the drawing is a tap target. One tap sounds SEQ_KINKON once: 2515 Hz then 2270 Hz, about
      680 ms, no repeat.
      WHERE IT IS RESOLVED — in audibleTick(), not in the touch callback, which only sets a
        deadline. This is forced, not stylistic: audibleTick() owns the buzzer exclusively and runs
        every pass of loop(). A buzzerSetLevel() from the callback that also sets buzAsked is
        stopped on the very next tick by the v1.0.32 guarded stop, giving a click rather than a
        chime; one that does not set it is never stopped at all, because buzzerUpdate() advances
        with buzStep = (buzStep + 1) % SEQ_LENS[level] and has no end condition — it would loop
        until the screen was left. Both failure modes were reasoned through before writing it.
      PRIORITY — the branch sits after the tiers and tests want, so a real alarm outranks the
        preview and cuts it off mid-note, exactly as it outranks the chime itself.
      KK_PREVIEW_MS 700 — covers both notes (340 + 340) and lands 20 ms into the 660 ms rest, so
        the second note finishes cleanly and the rest of the loop is never heard.
      THE THREE GATES, as specified:
        cfg.audible — respected. AUDIBLE ALARM off refuses the tap outright and silences a strike
          already sounding. One master mute with no exceptions, unchanged.
        a tap while sounding — ignored. Not a restart, which would clip "kin" mid-note.
        NOT gated on cfg.kinkon, and NOT on spd >= 0. Deliberate on both counts: you audition the
          sound to decide whether to switch it on, and a unit on the bench has no link.
      kkPreviewUntil is cleared in confirm_chime_cb too — without that, CONFIRM with KINKON OFF
        calls buzzerStop() and the next tick restarts the strike it just stopped.
      No volatile, no critical section: the touch callback runs inside lv_timer_handler() and
        audibleTick() is called from loop(), so both are the same task.
    Scope — buildChimeScr(), audibleTick(), confirm_chime_cb(), one new callback and one state
      variable. buzzer.cpp is untouched; no new sequence, no change to SEQ_KINKON.
    Revert — drop the CLICKABLE flag and the callback; the branch in audibleTick() is then dead.

  TEST — tests/test_kinkon.py: + 12 checks, 34 total, 0 failures. It now lifts kkPreview_cb() as
    well, so the gates are exercised as written rather than re-implemented in the harness, and it
    reads KK_PREVIEW_MS out of the sketch instead of hardcoding it. New checks cover: preview with
    KINKON off, the strike stopping itself at the deadline, preview with no link at all, AUDIBLE
    off refusing the tap, a second tap not extending the deadline, a speed tier taking the buzzer
    mid-preview and the request being dropped rather than resumed, and AUDIBLE pulled mid-strike.

  CHANGE 3 — the kin-kon chime is transposed up a perfect fourth, for audibility.
    WAS — SEQ_KINKON at 2515 / 2270 Hz, the measured pitches of the real Toyota 86640-12070.
      Both notes sit far below the U132's 4 kHz resonance, which made this the quietest thing the
      buzzer plays — about 17 dB under BUZ_ALARM, deliberately. Bench testing with the units in
      their housings found it getting lost.
    NOW — 3353 / 3027 Hz. Both notes multiplied by the SAME 4/3, so everything that identifies the
      chime survives: the descent, the interval and the cadence. Measured interval 177.1 cents,
      shipped interval 177.1 cents — integer rounding drifts it 0.02 cents, where the ear needs 5
      to 10 to notice anything. Timing is untouched: 340 / 340 / 660 ms, the real unit's ~1340 ms
      period. It is the same motif, a fourth higher.
    WHY A FOURTH AND NOT AN OCTAVE — the octave (5030 / 4540) models about 2.5 dB louder again, but
      two things eat it. Human hearing peaks around 3-4 kHz and falls away above, so most of that
      SPL is cancelled by the ear's own response; and the driver is in a helmet, whose lining
      attenuates high frequencies harder than mid. What the octave does deliver is character loss:
      5 kHz stops sounding like struck metal and starts sounding like a smoke detector, which is
      the one thing this sound has been protected from since it was built.
    REJECTED — retuning the two notes independently to sit either side of resonance. It would be
      louder still and it would break the 177-cent interval, which is the part a listener actually
      recognises. If these move again, both move by the same ratio.
    ALSO REJECTED — an asymmetric duty cycle to raise a second harmonic near resonance while
      keeping the fundamental pitch. ledcWriteTone() drives a 50 % duty, which is already the
      maximum for a square wave's fundamental (amplitude goes as sin(pi x D), peaking at D = 0.5).
      Moving off 50 % costs about 3 dB of fundamental to buy a harmonic that is itself well off the
      peak; it comes out roughly level and buzzy. There is no free volume in the duty cycle.
    NOTE ON THE NUMBERS — the dB figures here are MODELLED, treating the U132 as a simple resonator
      at 4 kHz with Q about 9, in free air. The actual problem is the housing, whose ported cavity
      has a response of its own that this model cannot predict. The mechanical fix — sealing the
      buzzer's port to the case hole, worth 6 to 10 dB and costing no tone at all — is still worth
      more than this change and helps all four sounds, including the two already at resonance.
    Scope — two integers in SEQ_KINKON[] and the comment above it. No timing change, no new
      sequence, no change to any other level, nothing in the sketch's logic. BUZ_OVER_LIMIT is
      deliberately left alone at 2800 / 3400 pending the housing work.
    Revert — restore { 2515, 340 }, { 2270, 340 } and accept that the chime is 7 dB quieter.
    CAUTION — buzzer.cpp now carries a DO NOT "CORRECT" THESE BACK banner. The measured values and
      the shipped values are different on purpose, and the file says so, because the obvious read
      of "2514.5 Hz measured" next to "3353" is that someone fat-fingered it.

  TEST (CHANGE 3) — tests/test_kinkon.py unchanged, 34 checks, 0 failures. It asserts on buzzer LEVELS and
    never on frequencies (the harness stubs buzzerSetLevel), so a transposition is correctly
    invisible to it. Noted rather than left implicit: this change is NOT covered by a test, and
    the only verification that matters for it is listening to the unit.
```

## v1.1.3-43-M9N

```text
  CHANGE 1 — chime screen title is now KINKON.
    WAS — menuScreen("SPEED CHIME", ...). menuScreen() draws the title in montserrat_22 at x 15
      and puts the CONFIRM button at x 135, so a title has 120 px of clear width. "SPEED CHIME"
      measures 159.50 px, so it was drawn under the button and read "SPEED CH" on the unit —
      the first 116.94 px of it. Found on the bench, not in review.
    NOW — "KINKON", 92.69 px, clear by 27 px. It also matches the キンコン already set into the
      artwork, so the screen names the thing the same way twice.
    Scope — the title string in buildChimeScr(). No geometry changed.
      Checked every other menuScreen() title. The 120 px budget applies only to screens that
      pass a confirmCb, because the CONFIRM button at x 135 is only built when one is given;
      with confirmCb NULL the title runs to the BACK button at x 321, so 306 px. Screens with
      CONFIRM: LIMITS 74.31, GAUGE 82.25, THEME 81.31, MODE 72.44, FONT 63.31 — all clear.
      Screens without: RESET / REBOOT 189.06, DISPLAY 98.00, POWER 89.88, USAGE 78.94,
      MENU 71.00, LINK 53.56 — all clear of 306. RESET / REBOOT is the one to watch: it is
      over the 120 px budget and is only safe because it has no CONFIRM button, so adding one
      to that screen would clip it.
    Revert — restore "SPEED CHIME" and accept the clipping.

  CHANGE 2 — the trip speed is now given in both units.
    WAS — "100 km/h" alone, montserrat_24 at (258, 98).
    NOW — "100 km/h" unchanged, with "62 mph" in montserrat_18 at (380, 103) beside it.
      The column runs from x 258 to the right edge of the OFF toggle at x 468, so 210 px.
      "100 km/h / 62 mph" is 226.75 px in montserrat_24 and does not fit, and a second line at
      that size would run into the toggles at y 136. montserrat_18 fits and keeps the km/h
      figure the largest thing in the block: km/h ends at x 370.31, mph runs x 380 to 449.75.
      y 103 puts the two on one baseline — montserrat_24 ascends 22 px (line_height 27,
      base_line 5) against montserrat_18's 17 px (21 - 4), so the smaller label drops 5 px.
      62 mph is 99.78 km/h. The mph figure is the rounded equivalent of the trip point, NOT a
      second trip point: kinkonRinging() still compares against 100.0 / 99.0 km/h and is
      untouched, so an mph unit still starts chiming as its readout turns 62.
    Scope — one added label. No logic, nothing moved.
    Revert — delete the "62 mph" label.

  CHANGE 3 — the spec line under the toggles now labels the part number.
    WAS — "2515 / 2270 Hz" at (258, 196), above "86640-12070" at (258, 220).
    NOW — "PART NUMBER" at (258, 196); the number below it is unchanged. The two tone
      frequencies stay in SEQ_KINKON[] in buzzer.cpp, which is where they are authoritative;
      the screen had been repeating them while leaving the number under them unlabelled.
    Scope — one string. Nothing reads these labels.
    Revert — restore the frequency string.

  CHANGE 4 — the lead connector in kinkon_art.h redrawn.
    WAS — a horizontal rounded housing, 24 x 17 px, with two gold blades, and the foam sleeve
      drawn as a separate ribbed block beside it. That is not the part.
    NOW — THE HOUSING ITSELF IS CRUCIFORM. That is the outline of the black moulding, not a
      cross cut into a rectangular face. Stem x 22..36 running the full height y 151..180,
      crossbar y 158..170 spanning the full width x 15..43. Two brass terminals of EQUAL
      thickness (3 px) sit on it: a horizontal bar on the crossbar, a vertical bar in the
      stem below. The foam is an oval surrounding the cross on every side, and the pale band
      above the housing is that foam, not a third contact.
      THIS TOOK FOUR GOES and the misses are worth recording, because each one came from
      reading the photograph too quickly rather than from a drawing problem:
        1. horizontal housing with two gold blades — not the part at all.
        2. rectangular housing with a cross-shaped cavity cut into its face. Wrong model of
           the object: the cross is the SILHOUETTE, so every later fix was decorating the
           inside of a shape that should not have been there.
        3. the whole cruciform filled with brass. It fits the words "the cross should be
           brass" but makes the read worse: a solid gold cross on a dark housing is a
           crucifix. The part reads correctly because the brass is two separate contacts.
        4. a brass strip along the top edge, taken from the first low-resolution photograph.
           The later photographs showed it is the foam sleeve.
      The lesson for the next drawing from a photograph: establish the SILHOUETTE before any
      interior detail, and say out loud which part of the image is the object and which is
      its surroundings. Three of the four misses survived because that was never stated.
    Scope — kinkon_art.h only. Same 240 x 196, same RGB565 little-endian, same 94080 bytes, so
      flash use is unchanged and buildChimeScr() needed no edit. The conversion path is
      unchanged too: the first data line is still 0x00,0x00 ... 0xDF,0xF7,0x1E,0xDF, so only
      the connector region of the image differs.
    Revert — regenerate the header from the previous drawing.
    NOTE — the source SVG is NOT kept in the sketch folder, so the header is the artefact of
      record and the next edit to this drawing starts from scratch unless the SVG is stored.
```

## v1.1.2-43-M9N

```text
  BUILD FIX — the artwork include moved out of the ALTURA_ARGONAUT block (same version, found at
    first compile). It had been placed next to #include "argonaut_argb8888.h", which looks like a
    plain top-of-file include but sits inside #ifdef ALTURA_ARGONAUT — so in every standard build
    the header was preprocessed away and buildChimeScr() failed with 'KINKON_ART_W' was not
    declared in this scope, three errors pointing at the screen rather than at the include.
    It now sits beside #include "loon_argb8888.h", which is unconditional.
    CAUTION — this file has two image includes that look alike and are not: loon is unconditional,
    argonaut is Argonaut-only. Anything new that every build needs goes beside loon.

  CHANGE 1 — kin-kon speed chime, hidden behind an 8.6 s hold on the AUDIBLE ALARM label.
    WAS — nothing. The buzzer had three levels, all tied to the speed limit.
    NOW — a fourth pattern, BUZ_KINKON, and a hidden SPEED CHIME screen that enables it.
      THE SOUND — SEQ_KINKON = { 2515 Hz 340 ms, 2270 Hz 340 ms, 0 660 ms }, looping. Those numbers
        are measured, not chosen: harmonic-product-spectrum pitch tracking over two recordings of
        the real Toyota 86640-12070 assembly agreed to within 0.3 Hz across six note events, giving
        2514.5 Hz then 2270.0 Hz with no gap, repeating every ~1340 ms. The brief had asked for
        2450 Hz rising to 3100 Hz; the real chime FALLS, by 177 cents, and built ascending it would
        have sounded like a game show rather than a JDM speed warning. The 660 ms rest is what makes
        the loop 1340 ms, so this runs at the cadence of the original.
        It is the quietest thing the buzzer plays — both notes sit well below the U132's 4 kHz
        resonance, about 17 dB under BUZ_ALARM and 6 dB under BUZ_OVER_LIMIT. That is correct for a
        novelty and was not treated as a defect to fix.
      THE TRIGGER — kinkonRinging(): rings from 100.0 km/h, stops below 99.0, re-arms by itself.
        The threshold is PHYSICAL, so it converts from linkMph / linkUnitK and deliberately does NOT
        use buzSpdNow, which is the speed as displayed and follows the unit letter the 3.5" sends —
        on a standard mph pair that would have put the chime at 100 mph. On an mph unit it starts as
        the readout turns 62, since 100 km/h is 62.14 mph. The 1 km/h gap is load-bearing: without
        it, GPS speed hovering either side of exactly 100 would set and clear the flag several times
        a second, and because buzzerSetLevel() restarts a pattern on every change the result would
        be a stutter of clipped "kin" rather than a chime.
      PRIORITY — audibleTick() restructured so the speed tiers decide first and the chime may only
        take the buzzer when they want nothing. A real alarm therefore always outranks it and
        interrupts it mid-note. Gated on cfg.audible with everything else: one master mute, no
        exceptions. A stale link or no fix silences it, inherited free from spd < 0.
      THE LATCH — the chime is NOT carried in buzLevelState. That variable is the tiers' up/down
        hysteresis latch and writing a chime level into it would corrupt the latch and could leave a
        real alarm a tier low. The "level last asked for" role moved to a new buzAsked, so the
        v1.0.32 guarded-stop optimisation still works and buzLevelState now means one thing only.
      THE DOOR — 8.6 s (= 86) hold on the AUDIBLE ALARM label on LIMITS, which until now had no
        handler and was not clickable, so nothing competes for the gesture. LV_EVENT_LONG_PRESSED
        is unusable here: its time is a global indev setting shared with every widget. Timed off
        LV_EVENT_PRESSED / PRESSING / RELEASED instead. Nothing is shown during the hold — no
        highlight, no progress — because nine seconds of apparently doing nothing is what makes it
        an easter egg rather than a menu item.
      THE SCREEN — SPEED CHIME, not in the menu tree and reachable by no tile; BACK and CONFIRM both
        return to LIMITS. Uncommitted LIMITS edits survive the trip, because they live in pend
        rather than in the widgets and saveSettings() writes only fields that differ from savedCfg.
      PERSISTENCE — cfg.kinkon, NVS key "kinkon", default false. Survives power off like any other
        setting; F RESET restores CFG_DEFAULTS and shuts the door again.
      ARTWORK — kinkon_art.h, 240 x 196 RGB565 (94,080 bytes), an original line drawing of the
        86640-12070 assembly made from photographs of the part. It carries its own light panel and
        border rather than a transparent background, because the navy line work would be invisible
        against the dark themes. The manufacturer marks stamped on the real bracket are not
        reproduced; the part number is a number and is drawn as it reads.
    Scope — with cfg.kinkon false, audibleTick() takes the same branches it always did and the
      buzzer behaves exactly as in v1.1.1. Nothing outside the buzzer path is touched.
    Checked off the device — tests/test_kinkon.py, 22 checks, 0 failures: the 100.0 / 99.0
      hysteresis, the mph-vs-km/h conversion, the master mute, a stale link, no fix, and the full
      priority ladder from OVER_LIMIT up to ESCALATED and back down to the chime.
    Revert — drop BUZ_KINKON and SEQ_KINKON, restore the v1.1.1 audibleTick() with buzLevelState as
      the last-asked record, remove cfg.kinkon, the SPEED CHIME screen, egg_hold_cb and the three
      lines wiring it to the label, and kinkon_art.h.
```

## v1.1.1-43-M9N

```text
  CHANGE 1 — "Modelled use" shows whole mAh below 1 Ah.
    WAS — one decimal of an amp-hour is a 100 mAh step, which this unit takes about 20 minutes to
      draw, so the row read "0.0 Ah" after two minutes on battery and looked like a missing value.
      Seen on the bench 2026-12-17.
    NOW — under 1000 mAh it reads "10 mAh"; at or above, "3.1 Ah" as before. Same change as the
      3.5" v1.5.4 CHANGE 1.

  BUILD FIX — linkDateFresh() moved below the enum block (same version, found at first compile).
    The Arduino IDE generates a prototype for every function in the .ino and inserts them all just
    before the FIRST function definition in the file. CHANGE 2 defined linkDateFresh() at line 365,
    beside the link-date variables it reads, which made it that first definition — so every
    generated prototype moved above typedef ScrBuild (461), enum StepId (493) and enum TogId (500),
    and the build failed with "'StepId' has not been declared" at makeStepBtn, childBuilder,
    makePmBtn, makePmRow and makeToggle. None of those functions had been touched.
    v1.1.0 compiled only because darken() was the first definition and sits below the enums.
    The function is now defined with the HELPERS, after the enum block; its variables stay where
    they were. Rule recorded in both places: no function definition above the enum block in this
    file. CAUTION — this is a property of where a definition sits, not of what it does, so any
    future helper added near the top of this sketch will reintroduce it.

  CHANGE 2 — USAGE gains "Tracking since" and "Battery age", from a date sent over the link.
    WAS — four rows. v1.1.0 left the two date rows out because this unit has no receiver and the
      link carried no date.
    NOW — the 3.5" sends "$ADAT,YYYYMMDD*HH" once a second (its v1.5.4 CHANGE 2) and datParseLine()
      reads it. USAGE_ROWS is 6 and the screen is re-laid: 272 px cannot take the 3.5"'s 30 px rows
      from y 72, so rows are 26 px apart from y 70 (montserrat_18 is 21 px tall, ending at y 221)
      and the button is 42 px at y 226, clear of the bottom edge.
    STALENESS, not drift — this unit never advances the date itself; it caches what it was last
      told. The hazard is therefore a stale date, not a drifting one: a unit disconnected from the
      co-driver for three days would otherwise still believe it was day one. So linkDateFresh()
      requires a sentence within LINK_DATE_FRESH_MS (10 s, ten missed sentences), and "Battery age"
      reads "--" when it is not met rather than counting from a stale date. On reconnection the next
      sentence lands within a second and the age is right again.
      That is a separate test from linkOkNow(): that one follows $ASPD, which keeps flowing when the
      3.5" has lost its fix and has stopped sending a date.
    Not persisted — linkDateYmd is RAM only. A date read back from NVS after a power cycle would be
      a guess. useSince (the ledger's start date) IS stored, and is captured once, the first time a
      fresh date arrives; a unit never linked shows "needs link date" and no age.
    Inert otherwise — datParseLine() does not touch linkMph, linkFix, lastLinkMs, linkGood or
      linkNew, so it cannot make a dead link look alive, cannot disturb the speed or distance
      readouts, and cannot force a redraw. It runs on the loop task, the same task as the LVGL
      timers that read it, so no lock is needed.
    Revert — remove datParseLine() and its dispatch, the linkDate* globals, useSince, usageDayNo,
      the two rows, and restore USAGE_ROWS 4 with the old geometry.

  Checked off the device: tests/test_link_date.py, new here, passes 21 of 21 — the civil-date
  arithmetic, a valid sentence, every malformed shape, the staleness window, reconnection, and the
  49-day millis() wrap. The battery, pop-up, POWER and USAGE blocks compile clean against stubs.
```

## v1.1.0-43-M9N

```text
  Battery, POWER and USAGE brought to parity with the 3.5" (v1.3.0 to v1.5.1-35-M9N). Parity is on
  behaviour; geometry and the motion source are this unit's own (480 x 272, no receiver).

  CHANGE 1 — no automatic shutdown; the power source defaults to WIRED.
    WAS — at <= BAT_SHUTDOWN_PCT the backstop showed a 30 s countdown and batShutdown() deep-slept
      the unit with every wake source disabled and the backlight pin held low. bat_usb defaulted to
      false (BATTERY). This is the path that left the 3.5" dark on 2026-12-14.
    NOW — batShutdown(), BAT_WARN_SEC, batWarnEndMs, BAT_IDLE_MS and BAT_IDLE_NOLINK_MS are removed.
      The panel is static: "Estimated charge is low / empty. Connect power to this unit. WIRED:
      already on mains." with DISMISS (15 min, BAT_POSTPONE_MS) and WIRED. bat_usb defaults to true
      when no key is stored; a stored choice is kept. The boot-time read of bat_bs and the
      gpio_hold_dis() in setup() stay, for a unit that went down under the old build.
    Revert — restore batShutdown(), the countdown text, the three defines and the false default.

  CHANGE 2 — POWER screen; WIRED naming; pop-ups on the top layer.
    WAS — MENU's red tile "F RST/RBT" opened RESET / REBOOT. The mains state was called "USB" on
      the pill, the pop-up and the panel. CHARGED also set batUsb = false. The battery pop-up was a
      child of scr_speed and the confirm pop-up a child of scr_freset.
    NOW — the tile reads "PWR/RST" with the bolt glyph and opens POWER: source (WIRED / BATTERY),
      CHARGED and USAGE across the top at 132 x 92 (x 30 / 174 / 318, y 68), F RESET and REBOOT
      centred beneath (x 102 / 246, y 170). That is MENU's own grid: a second row of the 3.5"'s
      107 px tiles would end at y 294 on a 272 px panel. F RESET and REBOOT raise their confirm
      directly. "WIRED" replaces "USB" on the pop-up, the panel and the POWER tile. The PILL is
      unchanged: blue, "USB" beside the USB glyph. It is this unit's own design and "WIRED" (66 px
      in montserrat_18) does not fit a 94 px pill beside the glyph.
      CHARGED sets the estimate full and leaves the source alone. The battery pop-up is on
      lv_layer_top() so POWER's CHARGED tile can raise it; the confirm pop-up is buildConfirmPop(),
      built once on lv_layer_top() at first use, because menuGo() frees the screen it leaves and
      both POWER and USAGE need it. applyTheme() restyles its CANCEL and text by name.
    Also — the pill's text cache now starts equal to the label ("--"), so the first refresh always
      writes whatever the state calls for.
    Left in place — scr_freset, buildFresetScr() and open_freset_cb() are no longer reachable from
      MENU. They are kept, and buildFresetScr() uses the shared pop-up.
    Revert — restore the tile, the "USB" strings, batUsb = false in CHARGED, the two parents and the
      pop-up block in buildFresetScr(); remove buildPowerScr() and buildConfirmPop().

  CHANGE 3 — "still" must be reported by the link.
    WAS — moving = link && speed >= BAT_MOVING_MPH; with no link, 10 minutes untouched counted as
      idle. A dead link, or a 3.5" with no fix sending 0.0, read as parked.
    NOW — loc = linkOkNow() && linkFix. moving = loc && speed >= 0.5 mph; still = loc && !moving;
      confirmedStill = still for BAT_STILL_MS (5 min) unbroken. Moving or unknown restarts the
      clock. The panel arms only on confirmedStill and an open panel hides when still is false.
      This is the 3.5" v1.4.0 CHANGE 2 rule with link staleness and the $ASPD fix flag standing in
      for rally.locValid.
    Consequence — with the 3.5" off, unplugged or without a fix, the panel never opens. The badge
      still shows.
    Revert — restore the link / moving / idle lines.

  CHANGE 4 — badge on the pill; the panel opens on a touch.
    WAS — the pill went red at <= BAT_LOW_PCT and looked the same at <= BAT_SHUTDOWN_PCT. The panel
      opened after 60 s stationary and untouched.
    NOW — at <= 5 % the pill's content becomes two lines of montserrat_14, "LOW / PLUG IN", and at
      zero "EMPTY / PLUG IN" (60 px wide, 32 px tall, in the 94 x 40 pill); the glyph is hidden.
      Steady, independent of motion, touch and DISMISS. batBackstop() arms the panel and
      batTouchPoll(), called from loop() after lv_timer_handler(), opens it once a press made after
      arming is released. batTouchPoll() re-reads the condition and waits while another pop-up is
      showing (3.5" v1.5.1 BUG FIX 1, built in).
    Revert — remove the badge branch, batBadgeCache, batPanelArmed, batArmTouchMs, batTouchPoll().

  CHANGE 5 — the estimate is saved every 15 s at <= 5 % (BAT_SAVE_CRIT_MS). Was 60 s.

  CHANGE 6 — USAGE (POWER > USAGE) and REPLACE BATTERY.
    NOW — four rows: Powered on, On battery, Charges, Modelled use. Ledger in its own NVS namespace
      "usage" (keys on, bat, chg, mah), which F RESET (prefs.clear() on "dd43") does not reach. Saved
      every 60 s; whole mAh held as an integer. REPLACE BATTERY opens the shared confirm in a third
      mode, POP_REPLACE, and clears only the ledger.
    NOT here — "Tracking since" and "Battery age". The 3.5" takes them from the GPS date; this unit
      has no receiver and the link carries no date. Adding them needs a date sentence on the link,
      which is a change to the 3.5" as well.
    Revert — remove the use* counters, usage*(), buildUsageScr(), POP_REPLACE and frPopMode.

  Constants are this unit's own and unchanged: BAT_I_BASE_MA 100, BAT_I_BL_MA 180, BAT_I_RING_MA 20.
```

## v1.0.39-43-M9N

```text
  CHANGE 1 — the cell is modelled as 4000 mAh, was 5000. Matches the 3.5" from v1.5.1-35-M9N.
    WAS — BAT_CELL_NAMEPLATE_MAH 5000, so BAT_CAPACITY_MAH (nameplate x BAT_USABLE_FRAC 0.80) was
      4000 mAh usable.
    NOW — nameplate 4000, usable 3200. Some cells sold as 706090 deliver what a 606090 does, and with
      no sense line the model cannot find that out. Reading low costs an early warning; reading high
      lets a pack go flat while the readout still shows time.
    Effect — every figure derived from BAT_CAPACITY_MAH moves: time remaining is 20 % shorter from
      full, and the BAT_LOW_PCT and BAT_SHUTDOWN_PCT thresholds are reached 20 % sooner in mAh.
    CAUTION — this display still has the automatic shutdown the 3.5" lost in v1.3.0-35-M9N. On
      BATTERY it will now reach BAT_SHUTDOWN_PCT, and deep-sleep, sooner than before. A unit already
      counting reads lower at first boot, because bat_used in NVS is mAh used, not a percentage;
      press CHARGED after the next full charge.
    Not changed — BAT_USABLE_FRAC, the BAT_I_* draw constants, the shutdown path itself.
    Scope — one constant and its comment.
    Revert — BAT_CELL_NAMEPLATE_MAH 5000.0f.
```

## v1.0.38-43-M9N

```text
  Two menu-text / menu-layout adjustments, plus the new version-string scheme.

  CHANGE 1 — LIMITS screen: the AUDIBLE row is labelled AUDIBLE ALARM.
    WAS — makeLabel(scr_limits, &lv_font_montserrat_22, 15, 231, "AUDIBLE").
    NOW — the same call with "AUDIBLE ALARM".
    Scope — the displayed string only. TOG_AUD_ON / TOG_AUD_OFF, btnAudOn / btnAudOff, toggle_cb,
      confirm_limits_cb, audibleTick() and the buzzer behaviour are untouched.
    Fit — the label is at x 15 and the ON / OFF toggles start at x 262, leaving 247 px; the string
      needs roughly 180 px in Montserrat 22. The label has no explicit width, so LVGL auto-sizes it
      to the text and nothing wraps or clips. "SHOW LIMITS" already sits on the same x with the
      same font two rows above.
    Revert — restore the string to "AUDIBLE".

  CHANGE 2 — main menu row 1: LIMITS and MODE swap places.
    WAS — tileLimits at X0, tileMode at X1 (X0 = 30, X1 = X0 + TW + HGAP = 174, TW 132, HGAP 12).
    NOW — tileLimits at X1, tileMode at X0. DISPLAY stays at X2; row 2 (LINK, F RST/RBT) untouched.
    Scope — one x argument on each makeTile() call. Creation order is deliberately NOT changed, so
      limRoundel and lblLimRoundel remain children of tileLimits and move with it, and the LIMITS
      block keeps its roundel code adjacent. open_limits_cb and open_mode_cb stay on their own
      tiles, as do sizes, styling and both tileLabel() calls.
    Why this is safe — the row-1 tiles are absolutely positioned via lv_obj_set_pos() and do not
      overlap, so creation order affects z-order only. This build registers no lv_group and no
      encoder indev, so there is no focus order that creation order would carry.
    Revert — put X0 back on tileLimits and X1 back on tileMode.

  CHANGE 3 — version string scheme: v[VERSION]-[DISPLAY]-[GPS].
    WAS — v1.0.37-DD43-M9N.
    NOW — v1.0.38-43-M9N. The display field drops the "DD" prefix; the GPS field is unchanged.
    Scope — the header line and FIRMWARE_VERSION_BASE. FIRMWARE_VERSION still appends -RICHO or
      -ARGONAUT under their build flags. Earlier changelog headings keep the names they shipped under.
      The on-screen text is CHANGE 4 below.
    Note — the 3.5" build is currently v1.1.37-M9N-35, which is v[VERSION]-[GPS]-[DISPLAY], the
      opposite field order. It is NOT changed here; aligning it is a separate decision.
    Revert — restore "v1.0.37-DD43-M9N" in both places.

  CHANGE 4 — the menu version line drops the "Altura " prefix.
    WAS — #define MENU_VERSION_TEXT "Altura " FIRMWARE_VERSION, so the menu read
      "Altura v1.0.37-DD43-M9N".
    NOW — #define MENU_VERSION_TEXT FIRMWARE_VERSION, so it reads "v1.0.38-43-M9N".
    Scope — the non-Argonaut branch of the #ifdef only. The ALTURA_ARGONAUT branch above it still
      defines "Argonaut " FIRMWARE_VERSION_BASE and is untouched, so Argonaut units keep their club
      prefix. The RICHO and plain builds both lose it, since both take the #else branch and
      FIRMWARE_VERSION still carries the -RICHO suffix where that flag is set.
    Fit — lblMenuVersion is LV_LABEL_LONG_CLIP and the string is seven characters shorter, so there
      is no new clipping risk.
    Revert — restore "Altura " in front of FIRMWARE_VERSION.
```

## v1.0.37-DD43-M9N

```text
  The 3.5" v1.1.22-v1.1.24 restart work, ported. Nothing here is new design; the 3.5" reasoning
  is in its own changelog under those three versions.

  CHANGE 1 — the REBOOT confirm is amber.
    WAS — frPopRebootConfirm took makeBtn()'s default grey and was passed to menuRegBtn(), so
      applyTheme() restyled it to t.btn on every theme change. frPopResetConfirm sets 0x8B0000 at
      build time and is deliberately NOT registered.
    NOW — 0xB36B00, pressed 0x8A5200, set at build time, and the menuRegBtn() call removed.
    Why the call had to go — MENU_FLAG_BTN drives "if (lv_obj_has_flag(c, MENU_FLAG_BTN)) styleBtn
      (c, t.btn)" in applyTheme(). Leaving it registered would have painted the amber over with the
      theme button colour the first time the theme changed, which is exactly why the F RESET
      confirm was never registered either. This now mirrors it.
    Why amber and not red — red carries "this cannot be undone" and only F RESET qualifies. The two
      confirms sit in the same place in the same panel, so they should differ, but not identically.
    Scope — two style lines added, one menuRegBtn() removed.
    Revert — drop the two colours, restore menuRegBtn(frPopRebootConfirm).

  CHANGE 2 — altRestartShield(), and the countdown written before the restart.
    WAS — reboot_tick_cb() decremented, called ESP.restart() at zero, and only then wrote the
      label; so "REBOOTING IN 1" was the last thing ever drawn and the panel held it for the whole
      of boot. Nothing covered the restart.
    NOW — while counting it writes the text and returns; at zero it paints a full-screen shield on
      lv_layer_top() reading RESTARTING, crosses the splash's loon left to right over
      LOON_TRAVEL_MS (2500), and restarts once the loon is off the right edge.
    Geometry — the only thing that differs from the 3.5". This panel is 272 px tall rather than
      320, so the title, subtitle and loon sit at y 100 / 148 / 196 instead of 124 / 174 / 226.
      The crossing is the same 589 px in the same 2500 ms: both panels are 480 px wide.
    Why it has to finish — ESP.restart() freezes whatever is on the glass until the splash draws.
      A loon stopped in mid-flight reads as a hang, which is worse than the still screen it
      replaced. It exits and comes to rest off-screen, so the frozen frame is the clean shield.
    lv_refr_now(), not lv_anim — this runs inside an LVGL timer callback, where re-entering
      lv_timer_handler() is not safe. x is stepped from millis(), so the crossing takes 2500 ms
      whatever the redraw rate; the trailing printf reports what that rate actually was. Measured
      on the 3.5" at 264.6 fps and 0.9 px per frame, with the smaller hotspot draw buffer, so this
      board should be at least as smooth.
    Flash — the animation code only. loon_argb8888.h was already included at line 20 for the
      splash, so the 16,132 B bitmap costs nothing extra (on the 3.5" the same change was +208 B).
    Scope — one new function, three defines, the body of reboot_tick_cb().
    Revert — delete altRestartShield() and its defines, restore the old three-line tick body.

  NOT DONE — the 3.5" also carries this shield on its hotspot-off restart, through gpxRestartShield
    () in gpx_logger.cpp. This build has no hotspot, so reboot_tick_cb() is the only caller.
```

## v1.0.36-DD43-M9N

```text
  One constant, matching v1.1.19-M9N-35 on the 3.5". The model's shape does not change.

  CHANGE 1 — BAT_CAPACITY_MAH is now usable capacity, not the cell's nameplate rating.
    WAS — "#define BAT_CAPACITY_MAH 5000.0f  /* 706090 cell */", the vendor rating used directly
      as the whole of the charge available. Every percentage, the LOW band, the runtime figure and
      the BAT_SHUTDOWN_PCT backstop divided by it.
    NOW — BAT_CELL_NAMEPLATE_MAH 5000, BAT_USABLE_FRAC 0.80, and BAT_CAPACITY_MAH as their
      product: 4000 mAh. The symbol keeps its name, so none of its six call sites change.
    Why — a LiPo is taken out of service near 3.5 V per cell under load, well before it is flat,
      so roughly a fifth of the nameplate charge is never drawn.
    Effect on this unit — batCurrentMa() here is BAT_I_BASE_MA 100 + BAT_I_RING_MA 20 +
      BAT_I_BL_MA 180 x brightness. At 10% backlight that is 138 mA: the estimate moves from
      5000/138 = 36.2 h to 4000/138 = 29.0 h. At full backlight, 300 mA: 16.7 h becomes 13.3 h.
      The 3.5" carries different BAT_I_* figures and its own BLE, hotspot and SD terms; only the
      capacity is shared between the units.
    Why it matters more than the display — BAT_SHUTDOWN_PCT fires on modelled percentage, not on
      volts, so a model that reads long lets the pack reach its real cut-off before the model
      reaches 5% and the unit browns out instead of giving the 30 s warning. The derate makes the
      backstop fire earlier, which is the safe direction.
    Method unchanged, and deliberately — there is no sense line, so the model coulomb-counts and
      never looks at cell voltage. A LiPo discharge curve has no closed form, holds roughly flat
      from 4.2 V to 3.7 V then falls away below 3.6 V, and sags 0.2-0.4 V per cell under load.
      None of that inverts to a state of charge without measuring the pack; coulomb counting
      sidesteps it.
    Rail — confirmed 2026-12-11 that the board does NOT run from a boosted 5 V rail, so the
      BAT_I_* figures and the cell's mAh share a rail and t = Ah / I needs no energy conversion.
    STILL UNMEASURED — this corrects the denominator only. BAT_I_BASE_MA and BAT_I_BL_MA are both
      marked "(estimate)" and nobody has put a meter on this unit. An inline power meter at a
      known brightness settles the numerator far more cheaply than a discharge test.
      BAT_CELL_NAMEPLATE_MAH should also be checked against the cell's data sheet; 706090 pouches
      are commonly sold at 4000 mAh, which would put usable at 3200.
    Visible consequence on update — NVS stores mAh USED and percentage is (cap - used) / cap, so
      a unit that read 90% before the update reads lower straight after it. That is the correction
      landing, not a fault.
    Scope — one define block. No call site, no NVS key, no screen, no behaviour beyond the numbers
      the model produces.
    Revert — put back "#define BAT_CAPACITY_MAH 5000.0f" and delete the two new defines.
```

## v1.0.35-DD43-M9N

```text
  LVGL's own warnings and errors are routed into Serial. No behaviour, no settings, no NVS keys
  and no layout change; this only gives a silent failure mode a name.

  CHANGE 1 — LVGL logging on, at WARN level, through this unit's own Serial prefix.
    WAS — the shared libraries/lv_conf.h had LV_USE_LOG 0 and LV_LOG_PRINTF 0, while
      LV_USE_ASSERT_NULL and LV_USE_ASSERT_MALLOC were both 1 and LV_ASSERT_HANDLER was
      "while(1);". So a failed LVGL assert was an infinite loop with no message: the task
      watchdog turned it into a reset, which landed in the stored unexpected-restart count
      looking exactly like every other watchdog, with nothing anywhere naming LVGL.
    NOW — libraries/lv_conf.h sets LV_USE_LOG 1 and adds LV_LOG_LEVEL LV_LOG_LEVEL_WARN.
      LV_LOG_PRINTF stays 0 on purpose: this sketch registers lvglLog_cb() with
      lv_log_register_print_cb() immediately after lv_init(), so the lines carry [DD43 LVGL ERR] / [DD43 LVGL WARN] and the
      level, and a newline is added only when LVGL has not already put one there.
      Registration is after lv_init() because that is what initialises the global the callback
      pointer lives in.
    Measured cost on this unit (2026-12-11, same FQBN, build only) —
      flash  2,381,056 -> 2,403,600 B  (+22,544)
      sketch 2,380,825 -> 2,403,341 B  (75% -> 76% of 3,145,728), 742,387 B free
      RAM    globals 25,692 -> 25,772 B (+80), 301,908 B left for locals
    Shared-file note — libraries/lv_conf.h is shared by every sketch in this sketchbook, so the
      ARGONAUT, RICHO and sim variants pick this up the next time they are built. That is the
      intent (one diagnostic policy for all builds), but it is wider than these two sketches.
    Scope — three lines of libraries/lv_conf.h, one function above setup(), one call after
      lv_init(). Nothing else reads or writes the log.
    Revert — put LV_USE_LOG back to 0, remove the LV_LOG_LEVEL line, and delete lvglLog_cb()
      and its lv_log_register_print_cb() call. Every site carries this version in its comment.
```

## v1.0.34-DD43-M9N

```text
  One structural change, no behaviour change. Every toggle does exactly what it did before; what
  changes is how toggle_cb works out which one was tapped.

  CHANGE 1 — toggle_cb dispatches on user_data instead of on widget pointer identity.
    WAS — toggle_cb() read lv_event_get_target(e) and compared it, in a thirteen-branch if/else
      chain, against the file-scope pointers btnShowYes, btnShowNo, btnModeLimit, btnModeSpeedo,
      btnModeRecce, btnRecYd, btnRecM, btnRoundYes, btnRoundNo, btnAudOn, btnAudOff, btnOneP and
      btnTwoP. makeToggle() attached the callback with NULL user_data.
    NOW — a TogId enum (TOG_SHOW_YES = 1 .. TOG_TWO_PRESS) sits beside the existing StepId enum.
      makeToggle() takes a TogId and passes it as user_data; toggle_cb() switches on
      (TogId)(intptr_t)lv_event_get_user_data(e). This is character-for-character the idiom
      step_cb() and makeStepBtn() have used since v1.0.4-DD43 CHANGE 4.
    Why — the pointers are nulled by forgetChild() when a screen is freed, and the screens here
      are built on demand and freed on exit (v1.0.20-DD43-M9N CHANGE 1). A pointer missed there
      left a dangling value that a block LVGL had since reused could equal, so a tap on an
      unrelated widget could match a toggle branch and write a setting the user never touched.
      That is exactly what v1.0.31 CHANGE 1 and CHANGE 2 repaired, by adding the five missing
      nulls — a correct fix of the symptom, not of the exposure. Dispatch by id removes the
      exposure: the id travels with the widget, and a stale pointer can no longer reach
      toggle_cb() at all.
      This brings the 4.3" in line with the 3.5", which never had the exposure because it gives
      each control its own callback (41 callbacks, zero widget-pointer comparisons).
    Residual — the thirteen pointers stay, because refreshOptions() reads them to style the
      selected toggle in each pair, and forgetChild() must still null them. A missed null there
      is now a cosmetic no-op on a screen that is not built, never a wrong write to NVS. The
      forgetChild() comment from v1.0.31 CHANGE 2 is corrected accordingly: it claimed toggle_cb
      compares against those pointers, which is no longer true.
    Scope — the TogId enum, makeToggle()'s signature and its one lv_obj_add_event_cb() call,
      toggle_cb()'s body, the thirteen makeToggle() call sites in buildLimitsScr() and
      buildModeScr(), and the forgetChild() comment. No pin, setting, NVS key, screen layout or
      string changes. makeToggle() takes no default argument, matching makeStepBtn(), because
      Arduino's prototype generation does not tolerate one.
    Revert — restore the if/else chain in toggle_cb() reading lv_event_get_target(), drop the
      TogId parameter from makeToggle() and pass NULL as user_data again, and remove the enum and
      the thirteen trailing arguments.
```

## v1.0.33-DD43-M9N

```text
  Menu layout only, from the 2026-12-10 review of both units against the Cornell DEA 3250
  control-and-display-layout notes. No behaviour, no settings, no NVS keys change; nothing is
  added or removed, one tile moves between two screens and two tiles shift sideways.

  CHANGE 1 — the GAUGE tile leaves MENU, and MENU row 2 is centred.
    WAS — MENU held six tiles in a full 3 x 2 grid at X0/X1/X2 = 30/174/318:
      row 1 (y 68) LIMITS | MODE | DISPLAY, row 2 (y 170) GAUGE | LINK | F RST/RBT.
    NOW — five tiles. Row 1 is unchanged. Row 2 holds LINK and F RST/RBT only, centred on new
      locals R2X0 = (480 - (2*TW + HGAP)) / 2 = 102 and R2X1 = 246.
    Why — functional grouping: GAUGE picks a display face, so it belongs with the other display
      settings (the 3.5" already keeps LAYOUT on its DISPLAY screen). Centring row 2 keeps the
      grid outline symmetric rather than 3-then-2 with a gap, and it moves F RST/RBT off the
      bottom-right corner, where the eye and thumb expect a safe CONFIRM. The F RESET / REBOOT
      pop-up confirm is untouched: this is about reflex position, not about risk.
    Cost — reaching a gauge face is two taps now (MENU -> DISPLAY -> GAUGE), was one.
    Scope — buildOptionsUI() only. The deleted tile's three lines are replaced by a comment
      pointing at CHANGE 2. X0/X1/X2 are all still used by row 1, so no unused locals.
    Revert — put back "lv_obj_t *tileGauge = makeTile(scr_menu, X0, 170, TW, 92, open_gauge_cb,
      true);" with its two tileLabel() lines, restore tileLink to X1 and tileFreset to X2, and
      drop the R2X0 / R2X1 locals.

  CHANGE 2 — DISPLAY takes GAUGE as a fourth tile, in one row of four at 102 px.
    WAS — three tiles at TW 132, HGAP 12, X0 = 30: BRIGHT | THEME | FONT, y 68, height 107.
    NOW — four tiles at TW 102, HGAP 10, X0 = 21: BRIGHT | THEME | FONT | GAUGE, same y and
      height. 4*102 + 3*10 = 438, so 21 px margins. buildGaugeScr()'s menuScreen() back target
      changes from &scr_menu to &scr_display.
    Why — one row of four is the only arrangement that fits: a second row of 107 px tiles would
      start at y 187 and end at y 294 on a 272 px panel. 102 x 107 is the tile geometry already
      shipping on the 3.5" logger MENU, and it leaves both units with the same DISPLAY shape —
      BRIGHT / THEME / FONT plus one unit-specific tile (GAUGE here, LAYOUT there).
    Touch target — 102 x 107 px is about 20.2 x 21.2 mm at this panel's 0.198 mm/px, so the
      narrower tile is still TALLER than every 92 px MENU tile and well clear of the ~11.6 mm
      figure the November icon work was judged against.
    Scope — buildDisplayScr() and one line of buildGaugeScr(). The GAUGE tile is carried over
      verbatim: same fa_tachometer_48 icon, same caption, same open_gauge_cb. Deliberately NOT
      given a value label, though BRIGHT, THEME and FONT each show one — that would be new
      behaviour rather than a move, and it needs a new static pointer plus refreshOptions() and
      forgetChild() entries. lv_obj_set_width(lblBrightPct, TW) follows TW, so it is now 102.
      BACK out of GAUGE relies on nav_cb -> menuGo() -> childReady() rebuilding scr_display if
      menuGo() freed it on the way in, exactly as THEME and FONT already do.
    Revert — TW 132 / HGAP 12 / X0 30, drop X3 and the three tileGauge lines, and point
      buildGaugeScr()'s menuScreen() back at &scr_menu.
```

## v1.0.32-DD43-M9N

```text
  One tidy-up from the 2026-12-10 audit of the v1.0.31 buzzer work. No behavioural change.
  CHANGE 1 — audibleTick() stops the buzzer only when the buzzer is making a sound.
    WAS — the silent branch ran "buzLevelState = 0; buzzerStop();" unconditionally. That branch is
      the normal state of the device (under the limit, link stale, SPEEDO mode, AUDIBLE off, or
      limit 0), and audibleTick() is called from loop(), so it fired roughly 200 times a second,
      each call an ledcWriteTone(BUZZER_PIN, 0) register write that changed nothing.
    NOW — "if (buzLevelState) { buzLevelState = 0; buzzerStop(); }". buzzerStop() is idempotent and
      buzLevelState is the sketch's record of the level it last asked for, so the guard cannot
      strand a sounding buzzer: anything that silences it behind audibleTick()'s back
      (confirm_limits_cb when AUDIBLE is switched OFF) leaves buzLevelState non-zero, and the next
      tick still stops and clears it. At boot both are zero and buzzerInit() has already silenced
      the pin.
  NOT CHANGED — the buzzer stays on ledcAttach()'s automatic LEDC channel rather than a pinned one.
    The hazard considered: the Arduino core maps channels to timers as timer = (channel / 2) % 4,
    so two channels can share a timer, and a shared timer would be reconfigured by the buzzer's
    4 kHz / 10-bit attach — the backlight (IO2, 1 kHz / 8-bit) would then take its 8-bit duty
    against a 10-bit range and sit at about a quarter of the requested brightness. Core 4.0.0
    allocates a separate timer when frequency and resolution differ, which is the case here, and
    the hardware confirms it: the backlight is unchanged at v1.0.31. Pinning a channel would
    replace a core-managed allocation with a magic number encoding an undocumented internal
    mapping — wrong silently if that mapping ever changes, where the auto allocation at least
    tries to be right. The failure is also loud and immediate (a visibly dim screen at boot), so a
    core upgrade that regressed it would be caught on the first flash, not in the field.
  Scope — one condition in one function, plus the version strings.
  Revert — drop the "if (buzLevelState)" guard.
  Test — behaviour must be identical to v1.0.31: chime at LIMIT, double blip at ALARM, fast beeps
    about 5% above ALARM, silence under the limit and whenever the link goes stale. Backlight at
    100% BRIGHT must look exactly as it does on v1.0.31.
```

## v1.0.31-DD43-M9N

```text
  Three features from the 2026-12-10 request, implemented after a hardware investigation of the
  M5Stack Unit Buzzer (U132, D:\Altura\hardware\unit-buzzer) and a full pin / UART / settings /
  threshold trace of this sketch. New files buzzer.h / buzzer.cpp (the tone engine); the sketch
  keeps the policy (what sounds when), the module only plays it.
  CHANGE 1 — Recce clear button behaviour is a setting: ONE PRESS / TWO PRESS.
    WAS — fixed two-press: a press while COUNTING froze the figure (STOPPED), the next press
      restarted from zero. The requested one-press behaviour already existed in this file as the
      ALTURA_RICHO compile-time branch ("every press is a new start from this spot; no stop
      state").
    NOW — cfg.recOnePress (NVS "reconep", default false = TWO PRESS, so existing installations
      are unchanged). The standard build's recceButtonPress() branches at runtime: TWO PRESS is
      the original code untouched; ONE PRESS is the RICHO restart-from-this-spot logic minus the
      RICHO-only angle / radius bookkeeping. The RICHO build itself is untouched (its #ifdef arm
      is one-press by definition; the toggle is inert there). UI: fourth row on the MODE screen's
      Recce section — CLEAR BTN, 1-PRESS / 2-PRESS at (221/346, 226), in the Recce dim group,
      edited via pend and applied by CONFIRM like every neighbour. Applies immediately on CONFIRM.
  CHANGE 2 — Audible Alerts ON / OFF on the LIMITS screen.
    WAS — no audible anything existed; all speed-limit feedback was visual.
    NOW — cfg.audible (NVS "audible", default OFF: a unit gaining a buzzer in a firmware update
      must not start beeping unasked). Row AUDIBLE ON / OFF at (262/370, 222) under SHOW LIMITS.
      CONFIRM with OFF calls buzzerStop() at once. The visual bands, limits and calculations are
      untouched in every path — audible is a pure consumer.
  CHANGE 3 — speed-limit buzzer: M5Stack Unit Buzzer on GPIO_D IO38, graduated tiers.
    Hardware (from the U132 schematic): passive buzzer behind an SS8050 NPN low-side driver,
      active-HIGH with a 4.7 k base pull-down (silent at boot and whenever the pin is LOW), Grove
      VCC regulated to 3.3 V on the module by an HT7533 LDO (so 3V3 or 5 V supply sound alike),
      1 k base resistor driven directly by the 3.3 V GPIO, flyback diode on board. Data sheet
      forbids a steady DC high; every stop path ends in tone 0 -> duty 0 -> pin LOW.
      IO38 verified three ways: unused in this sketch (full set 0-18, 21, 37, 39-42, 45-48), not
      an S3 strap / flash / PSRAM / USB pin, and Elecrow's wiki lists GPIO_D = IO38; IO37. IO17
      was REJECTED: it is LINK_TX_PIN (UART1 needs a TX even unwired) and sits on the UART header
      beside the live speed link on IO18. Wiring: a split harness off GPIO_D — button leg IO37 +
      GND, buzzer leg IO38 + power + GND; meter the connector's power pin before pinning the
      Grove cable, whose colour order is not guaranteed to match.
    Tiers (the 2026-12-10 clarification: nothing audible below the limit — the amber visual band
      at limit - warnBelow% keeps the approach-warning job, as RallySafe-style approach warnings
      do visually): crossing cfg.limit = two-tone chime 2800 / 3400 Hz, 120 ms each, 1.1 s rest
      (off-resonance = naturally softer); crossing upperWarn() = 4 kHz double blip 90/90/90/250;
      crossing upperWarn() x 1.05 (computed, never fixed; forced to at least alarm + 1) =
      4 kHz at 60/60. Levels rise at the threshold and fall BAND_HYST_MPH below it — the
      bandColour() pattern — so sound and colour never flutter against each other. audibleTick()
      compares the same spd value bandColour() receives (the link figure as sent), so the limit
      is in the displayed unit for sound exactly as for colour. Silent whenever: AUDIBLE off,
      limit 0, SPEEDO mode, or the link stale / never seen (buzSpdNow -1, set every 40 ms tick);
      a lost fix reads as 0 through speedDeadband() and is silent by being under the limit.
    Engine — buzzer.cpp: LEDC on the core 4.0.0 API (ledcAttach once at 4 kHz / 10 bit, the
      channel auto-allocated alongside the backlight's), ledcWriteTone per step, non-blocking
      ToneStep sequencer advanced by buzzerUpdate() from loop() (~5 ms cadence), no delay(), no
      task, no ISR, nothing allocated. GPS parsing, odometry, recce counting, display refresh,
      button polling and the watchdog are untouched.
  Scope — buzzer.h / buzzer.cpp new; sketch: pin define + include, two Settings fields with
    load / save / defaults, two dirty tests, four toggle branches, two screen rows, two confirm
    lines, the recceButtonPress() branch, audibleTick() + two loop() lines + one setup() line.
  Revert — delete the two files and the v1.0.31 lines; the two NVS keys are ignored by older
    firmware.
  Test — build only on the bench unless a U132 is plugged into GPIO_D (without one IO38 drives
    an open pin — harmless). With one attached: AUDIBLE ON, LIMIT mode, limit 30 / warn above
    10% -> silent to 29, chime 30-32, double blip 33-34, fast beeping at 35 (esc = 35) as the
    3.5" feeds speed; sounds stop within a second of the link dropping; AUDIBLE OFF silences
    mid-tone on CONFIRM. CLEAR BTN: 2-PRESS behaves exactly as v1.0.30; 1-PRESS zeroes and keeps
    counting on every press, survives a power cycle, defaults to 2-PRESS on first boot.
```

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
