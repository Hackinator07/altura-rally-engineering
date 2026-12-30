# altura_rally_ubx_crowpanel_M9N_35 — change history

Newest first. Each version block lists its CHANGE and BUG FIX entries with WAS, NOW, Scope and Revert. Up to v1.0.40-M9N-35 these blocks were the comment header of `altura_rally_ubx_crowpanel_M9N_35.ino`; they were moved here unchanged in v1.0.41-M9N-35 (2026-11-26). The change sites in the code still carry version-keyed comments.

## v1.7.2-35-M9N

```text
  CHANGE 1 — the backlight comes on after the splash is drawn, with a 200 ms fade.
    WHY — a white screen showed at every start. TFT_eSPI::begin() drives TFT_BL high at the end of its
      set-up, and applyBrightness() then set the saved level, both before anything was drawn. In a
      startup video of 2026-12-30 the light was on about 0.2 s before the first drawing and about
      0.4 s before the splash was complete.
    WAS — backlight on from alturaDisplayCreate(), at the saved brightness right after ledcAttach().
    NOW — TFT_BL is driven low and held (gpio_hold_en) just before alturaDisplayCreate(), so the
      library cannot light the panel. After ledcAttach() the duty is 0 and the hold is released.
      After lv_refr_now() and alturaDmaWaitIdle(), blFadeUp() goes from 0 to the saved brightness in
      20 steps of 10 ms and ends in applyBrightness(), so the final level is the saved one.
      The backlight is therefore also off while Bluetooth starts.
      The fade is before gpxLoggerBegin(), not after it: with no card, or a card that fails, SD.begin()
      takes about 950 ms (measured for v1.0.97-M9N-35) and the unit would look dead for that time.
      It is not done earlier in setup(): RESTARTING from altRestartShield() stays readable until the
      display is set up. TFT_BACKLIGHT_ON stays in User_Setup.h, which other sketches share.
    LIMIT — does not keep a nearly empty battery running. The load is the same once everything is on.
      setup() is about 200 ms longer.
    Scope — the .ino: blFadeUp() (new, after applyBrightness()) and three places in setup(). Every
      build gets it. Brightness in DISPLAY, F RESET, the restart screen and the updater are unchanged.
    Revert — remove blFadeUp() and its call, remove the three lines before alturaDisplayCreate(), and
      put applyBrightness() back after ledcAttach().

  FIRMWARE_VERSION_BASE. No settings, screens, web page or partition changes; the updater stays U1.
  Includes the v1.7.1 Bluetooth library fix, which had not been run on a unit when this was built.
  TEST — build   _gpx_logger, arduino-cli 1.3.1 on Linux, core esp32 4.0.0, 8MB, DIO: 2,723,408 B,
              sha256 e5434b38...af751993. This is altura-35-M9N-v1.7.2.bin in the first-flash tool.
              Master builds too.
      unit    To check: cold and warm start, no white screen; saved brightness of 10 % and 100 %;
              hotspot off and F RESET, RESTARTING stays visible; start with no card; brightness in
              DISPLAY after startup; ten cold starts, the restart count does not go up; an update
              over Wi-Fi from this version.
```

## v1.7.1-35-M9N

```text
  BUG FIX 1 — crash in the Bluetooth library when a scan is stopped (library change only).
    WHY — NimBLE keeps a list of buttons and other beacons it is waiting to hear a scan response
      from. Its host task read the head of that list outside the list's lock, in
      NimBLEScan::resetWaitingTimer() and srTimerCb(). NimBLEScan::stop() runs on our task and
      empties the list. If it does so between the check and the read, the host task reads through a
      null pointer and the unit restarts (LoadProhibited). The window is very short.
      This firmware is open to it because it scans actively (v1.0.12-M9N-35 CHANGE 1) and stops the
      scan from the UI: hotspot on with a button paired, the Bluetooth radio switched off, and
      leaving BUTTON with nothing paired. Found in the library's own history, not on a unit: there
      is no record of this crash in altura_serial_log.
    WAS — NimBLE-Arduino 2.6.0, as released. 2.5.2 and 2.6.1 as released have the same fault. The
      2.6.1 release notes list the fix, but the 2.6.1 source does not contain it.
    NOW — NimBLE-Arduino 2.6.1 plus upstream commit d35d507c ("snapshot scan waiting-list head under
      the list lock"), which is on the library's master branch and in no release as of 2026-12-30.
      One file differs from the 2.6.1 release: src/NimBLEScan.cpp,
      sha256 09e504fb...b9b6c61c.
      THE LIBRARY MANAGER DOES NOT KNOW ABOUT THIS. It shows 2.6.1. Reinstalling 2.6.1 or updating
      overwrites the fix. Before taking a later version, look in its src/NimBLEScan.cpp for
      "Snapshot under the list lock"; if it is there, the release has the fix and can be used as is.
      The library is shared: every sketch that includes NimBLEDevice.h gets it at its next build.
    Scope — libraries/NimBLE-Arduino; the .ino: the comment on #include <NimBLEDevice.h>. No code in
      this sketch changed.
    Revert — put altura_backups/pre171_2026-12-30/Arduino/libraries/NimBLE-Arduino-2.6.0 back as
      libraries/NimBLE-Arduino.

  FIRMWARE_VERSION_BASE. No settings, screens, web page or partition changes; the updater stays U1.
  TEST — build   _gpx_logger, arduino-cli 1.3.1 on Linux, core esp32 4.0.0, 8MB, DIO: 2,723,392 B,
              sha256 ebb4d93e...7b704885. This is altura-35-M9N-v1.7.1.bin in the first-flash tool.
              RAM use as v1.7.0. The same tool chain given the v1.7.0 source and NimBLE 2.6.0 makes
              code sections of exactly the published v1.7.0 sizes. Both changed functions were
              checked in the compiled firmware: the list is read inside the lock.
              Not built in the Arduino IDE. _gpx_logger_4mb, master and simulator not built.
      unit    NOT run on a unit yet. To check: the button pairs and works; hotspot on and off about
              twenty times with a button paired and advertising; the Bluetooth radio off and on;
              in and out of BUTTON with nothing paired. No restart, and the button works after each.
```

## v1.7.0-35-M9N

```text
  CHANGE 1 — BATTERY SERVICE and a six-digit service code in place of the open REPLACE BATTERY.
    WHY — the battery is not for the owner to replace, but the ledger still has to be cleared when a
      repairer fits a new one. Plan, with what other makers do: battery-service-code-plan.md in the
      project documents.
    WAS — USAGE had a dark red REPLACE BATTERY button that raised the confirm for anybody.
    NOW — USAGE > BATTERY SERVICE (themed, clears nothing) says who replaces the battery, gives
      support@alturarally.com and the unit's name, and has SERVICE CODE. That opens a keypad. The
      right code raises the same REPLACE BATTERY confirm as before, which runs the same
      usageReplace(). CONFIRM and CANCEL both return to USAGE.
      The code is different for every unit. It is made by the first-flash tool, recorded in
      units.csv and sent once over USB; it is not in this source. Kept in NVS namespace "svc", so
      F RESET and REPLACE BATTERY do not touch it. Three wrong codes start a five-minute wait. The
      count is stored before each compare, so switching off does not save a try, and a restart
      during the wait starts it again.
      A unit without a code (any unit updated over Wi-Fi) shows "This unit has no code yet" and its
      ledger cannot be cleared until the first-flash tool has given it one.
      Serial: "K?" and "K" with six digits (service_code.h). A unit that has a code never takes
      another; a "K" check counts as a try. The code is never printed. gpxLoggerLoop()'s command
      buffer is 12 bytes, was 8. The build without the logger reads "K" itself in loop().
      The unit's name is the hotspot name, ALTURA-xxxx.
    LIMIT — stops an owner clearing the ledger by accident or curiosity. A person with a USB cable
      can erase the flash or build other firmware.
    Scope — service_code.h (new, the same file as in the 4.3" sketch); the .ino: buildUsageUI(),
      the new block after open_usage_cb(), applyTheme(), forgetChild(), altScrId() 17 and 18,
      pop_cancel_cb(), confirm_freset_cb(), the hotspot clean-up list, setup(), loop();
      gpx_logger.cpp gpxLoggerLoop(), gpx_logger.h. usageReplace(), the confirm pop-up, CHARGED and
      the estimate are unchanged.
    Revert — restore usage_replace_ask_cb() on the USAGE button and take the block out.

  FIRMWARE_VERSION_BASE. No partition, web page or settings change; the updater stays U1.
  TEST — PC: tests/test_service_code.cpp 69 / 0, tests/test_battery.py 0 failed.
      screens host renders through the real key callbacks: no code, typing, wrong code, the wait and
              its end, accepted, CONFIRM. The keypad checked in all 18 themes. Every other screen is
              pixel for pixel as in v1.6.1 apart from the version text.
      build   _gpx_logger, arduino-cli 1.3.1 on Linux, core esp32 4.0.0, 8MB, DIO: 2,723,328 B,
              sha256 e1f1c14c...b3c43beb. This is altura-35-M9N-v1.7.0.bin in the first-flash tool.
              Not built in the Arduino IDE this time. The same tool chain given the v1.6.1 source
              makes code sections of exactly the published v1.6.1 sizes; only read-only data differs,
              by the length of the folder names compiled into it.
      unit    2026-12-27, one 4 MB unit, written by the first-flash tool: five regions verified,
              started, code set and recorded. On the unit: the code is accepted; three wrong codes
              start the wait, and it is still there after power off and on.
      Still to check: an 8 MB unit; an update to this version over Wi-Fi, and that it keeps the
              code; F RESET; the keypad with gloves; a drive.
```

## v1.6.1-35-M9N

```text
  Both found in the 2026-12-22 road test on v1.6.0 (seven GPX files and runs_mph.csv).

  BUG FIX 1 — a timer run was lost when the car slowed a little just after rolling off.
    WHY — a standing start to 70 mph at 18:07:23 UTC is in 20261222_180057.gpx but has no line in
      runs_mph.csv. The GPX shows 5.6 mph falling to 4.8 mph in the first four seconds.
      The lift rule ends a run at 5 km/h (3.1 mph) under its highest speed, and it was active from
      the first sample. A run ended that early has reached no target, so it is discarded, and the
      timer cannot arm again until the car has stood for a second. The GPX has no points in the
      first 2.3 s, so the early peak itself is inferred, not recorded.
    WAS — v <= v_max - ACC_LIFT_KMH ended the run at any speed.
    NOW — the lift rule applies once the run has reached ACC_LIFT_MIN_KMH (24.14 km/h, 15 mph).
      The clock is not touched: it still starts at the first roll-off, so the time includes the
      dip. The other endings (all targets reached, under 2 km/h, 60 s, lost samples) are unchanged.
      Consequence: a creep forward that never reaches 15 mph stays an open run until the car stops
      or 60 s pass. Pull away for real without stopping first and the creep is part of the time.
    Scope — accel_timer.c run_step(), accel_timer.h (ACC_LIFT_MIN_KMH and the header text),
      tests/test_accel.c test_rolloff_dip().
    Revert — take the ACC_LIFT_MIN_KMH condition out of `lifted` in run_step().

  BUG FIX 2 — track points dropped at speed.
    WHY — above 30 mph about 3 to 5 % of the points are missing, one at a time; the widest gap was
      13.7 m at 70 mph. 20261216_220104.gpx (v1.2.0) shows the same 3 %, so v1.6.0 did not cause it.
      A point is about 440 B and GPX_PEND_BYTES is 1536, so the buffer holds three. The flush mark
      (921 B) is passed on the third, the fourth arrives 200 ms later, and the writer task looked
      only every 250 ms. Found by reading the code and timing the gaps; the "drops" counter on
      USB serial was not captured during the drive.
    WAS — vTaskDelay(250 ms) in gpxWriterTask().
    NOW — GPX_WRITER_TICK_MS, 100. No new buffers. The flush conditions are the same, and the card
      check, free-space scan and stall limit run on their own clocks. The timer trace did follow
      the tick (each pass opens, appends to and closes runs/<id>.csv), so it gets its own clock,
      GPX_TRACE_MS, 250: a timed run loads the card as before. It is still drained at once when a
      run ends, so the last samples go in ahead of the run line.
      Task load: GPXWR is priority 1 on core 0, under gpsTask (priority 2, same core), which
      preempts it; the screen is on core 1.
    Scope — gpx_logger.cpp: GPX_WRITER_TICK_MS, GPX_TRACE_MS, gpxWriterTask(), gpxAccWriterWork(),
      four comments that named 250 ms.
    Revert — GPX_WRITER_TICK_MS 250u.

  FIRMWARE_VERSION_BASE. No settings, screens, web page or partition changes; the updater stays U1.
  TEST — PC: tests/test_accel.c 88 / 0 (the new checks fail 7 on the v1.6.0 timer),
      tests/test_gpx.c 134 / 0.
      model   writer task at 250 and 100 ms with card operations of 10 to 90 ms, rare 300 ms stalls,
              with and without a timed run: 250 ms drops points in every case, 100 ms in none; with
              GPX_TRACE_MS the task is as busy as before (within about 4 points of core 0's time).
      build   _gpx_logger, Arduino IDE 2.3.11, core esp32 4.0.0, Flash Size 8MB, Flash Mode DIO:
              2,719,232 B, sha256 6f5cee3a...fb03e61a. This is the published file,
              altura-35-M9N-v1.6.1.bin, and the one in the first-flash tool. _gpx_logger_4mb was
              built as well (4MB, Huge APP, DIO, 2,719,232 B). Master and simulator not built.
      units   2026-12-22, both written over USB from the IDE (each its own folder's build), data
              verified, started normally, no crash recorded, drops 0, errs 0:
        8 MB  GPS fix, standing still: 250 epochs per 10 s, so the full 25 Hz with the 100 ms tick.
              Heap 84,692 B free, 77,444 B lowest; writer stack 1,364 B spare.
        4 MB  no GPS fix at the time. Heap 84,600 / 80,116 B; writer stack 1,492 B spare.
      NOT driven yet. To check: a roll-off, dip and pull should give a line in RUNS, and "drops" on
              USB serial should stay at 0 above 30 mph.
```

## v1.6.0-35-M9N

```text
  CHANGE 1 — firmware update over Wi-Fi on 4 MB units, by way of the SD card.
    WHY — a 4 MB unit holds one 3 MB app slot. v1.5.5 CHANGE 3 made such a unit say "USB only".
      The card cannot be a second slot (the ESP32 runs code from its own flash), but it can hold
      the new file while a small separate program copies it in. Plan and bench record:
      sd-card-updater-plan.md in the project documents.
    NEW PROGRAM — altura_35_updater (its own sketch folder), UPDATER U1, 402,960 B. Lives in a
      "factory" partition at 0x310000. No Wi-Fi, Bluetooth, LVGL or GPS: card (VSPI, 10 MHz),
      flash, settings, plain text on the screen through TFT_eSPI. It
        1. checks /update/new.bin against the length and SHA-256 recorded in settings
           (bad file: nothing is changed)
        2. copies the running firmware to /update/old.bin and checks the copy
        3. writes new.bin into app0; the ESP32's own image check must pass
        4. points the bootloader at app0 and restarts.
      A new firmware that does not confirm itself sends the bootloader back to the updater, which
      puts old.bin back. Power lost at any point leaves the bootloader pointed at the updater,
      and it carries on from the recorded stage.
    LAYOUT — _gpx_logger_4mb/partitions.csv: the unused spiffs after app0 becomes
        updater, app, factory, 0x310000, 0xE0000
      nvs, otadata, app0 and coredump do not move. The 8 MB layout is not changed.
    WAS (this firmware) — gpxOtaAvail() true or false; a unit without a spare slot refused the
      upload and its page showed the USB-only line.
    NOW — three modes, worked out once in gpxLoggerBegin():
        second slot      two app slots (8 MB). Nothing changes.
        card + updater   one slot and a valid image in the factory partition (4 MB with the
                         updater). The upload is saved to /update/new.bin under gpxCardMx, with
                         GPX logging paused as for any upload; SHA-256 is taken as it arrives.
                         Refused before anything is touched: no card, under 8 MB free, not an
                         ESP32 image, over 3 MB, not an Altura GPX logger image, a short card
                         write. Then length + SHA-256 + req=1 go to NVS namespace "altupd", the
                         bootloader is pointed at the updater, and the unit restarts.
        USB only         one slot, no updater: the v1.5.5 behaviour.
      gpxOtaConfirmTick(), at the 15 s confirmation: in card mode it also clears the updater's
      stage / req, turns result 1 (written) into 10 (installed) and removes new.bin.
      /api/status gains "otam":"slot"|"card"|"none" and "upd":<last result>; "ota" stays, true
      for slot and card. Buffer 560 -> 600.
      The page: with "card" the FIRMWARE tab offers the upload again with its own text (saved to
      the card, the unit restarts twice, card in, stay switched on) and a "Last update:" line for
      the updater's result (installed / file not usable / new firmware did not start, previous
      put back / could not be written, previous put back / could not save the running firmware).
    NEW FILE — sha256_small.h, a plain C SHA-256, in this folder and in the updater's. ESP32 core
      4.0.0 does not offer <mbedtls/sha256.h> to sketches. Checked on the PC against sha256sum
      (three files and the 55 / 56 / 64-byte padding edges, fed in 1, 63 and 4096-byte pieces).
    /ALTURA is not touched: rides, DELETE ALL and the RIDES list never see /update.
    Scope — gpx_logger.cpp (gpxOtaModeInit, gpxHandleStatus, gpxHandleUpdateDone,
      gpxHandleUpdateChunk, gpxUpdDiscard, the stalled-upload branch of gpxWriterTask,
      gpxOtaConfirmTick, gpxLoggerBegin), web/index.html (#fwCard, #fwLast, loadStatus, the upload
      reply), web_index.h regenerated (57,608 -> 59,201 B of HTML, 22,444 -> 22,888 B gzipped),
      sha256_small.h, _gpx_logger_4mb/partitions.csv. FIRMWARE_VERSION_BASE.
    Revert — restore gpx_logger.cpp, web/index.html and the 4 MB partitions.csv from v1.5.5 and
      run tools/make_web.py. A unit left with the updater in flash and the old table simply never
      starts it.
    TEST — bench, 4 MB unit (MAC 20:50:0d:a3:f6:a0), 32 GB SanDisk card, 2026-12-20:
      step 0  two test sketches proved the stock bootloader: a factory partition after app0 is
              started when selected; an image that restarts unconfirmed sends the bootloader
              back to it; a confirmed image stays.
      step 1  the updater against stand-in firmwares (altura_updtest_main, variants A / B / C):
              normal update; wrong SHA-256 (refused, nothing changed); a firmware that never
              confirms (previous one put back from the card); a restart half way through the
              write (resumed, finished on the second try); file missing (refused). All five as
              intended. NOT covered: power actually pulled, a card removed or failing mid-copy,
              a failed backup.
      page    under jsdom with a mocked unit, 8 cases (slot, none, card, card with result 10 and
              3, v1.5.5 replies with ota true / false, a reply with no field): 8 of 8.
      tests/test_stage.js 243 / 0 unchanged.
      build   _gpx_logger_4mb, Arduino IDE 2.3.11, core esp32 4.0.0, Flash Size 4MB + Huge APP
              set by hand: 2,718,816 B (86 % of 3,145,728).
      build   _gpx_logger, same IDE and core, Flash Size 8MB + "8M with spiffs" set by hand:
              2,718,832 B. This was the published file, altura-35-M9N-v1.6.0.bin,
              until CHANGE 2 replaced it.
      units   2026-12-20, from the FIRMWARE page over the unit's own hotspot, filmed:
        4 MB  real upload of the 4 MB build: 2.72 MB saved to the card in about 19 s, checked
              and the running firmware saved in about 13 s, written in about 11 s, back on the
              main screen about 50 s after OK. Page afterwards: "Last update: installed."
        4 MB  a ride file (.gpx) chosen by mistake: refused, "nothing installed", unit carried on.
        4 MB  power pulled at about 55 % of INSTALLING NEW FIRMWARE: with power back the unit
              started the updater by itself, checked the file, skipped the save (already on the
              card), wrote again from the start and came up on the new firmware about 20 s
              later. Page afterwards: "Last update: installed."
        8 MB  real upload of the 8 MB build: the second-slot path as before v1.6.0, no updater
              screen, Slot app0 -> app1. Power pulled once on this unit as well; it came back
              on v1.6.0.
        ONE FILE FOR BOTH — the 8 MB build was then uploaded to the 4 MB unit through the card
              path and installed ("Last update: installed."). The firmware works out its update
              mode when it starts, so the same .bin serves every 3.5" unit; only the files for
              a first flash by USB (bootloader, partition table, and the updater on 4 MB boards)
              depend on the flash size. The two compiled files are not byte-identical (the
              header's flash-size byte, and 16 B of length), which is why this was settled on
              the unit and not by comparing files.
      CONDITION, not a test: the card stays in the unit. A card removed or failing during an
              install is not tested, by decision (2026-12-20). Also not run: a file over 3 MB,
              a failed backup, the wrong-file case on the 8 MB unit, and the master and
              simulator builds of this version.

  CHANGE 2 — every GPX point also carries <fix>, <vdop> and <pdop>. Marked "GPX1.1-STD" in the code.
    The version number stays v1.6.0 by decision (2026-12-21); the file was rebuilt and republished.
    WHY — these are the standard GPX 1.1 accuracy fields that go with <sat> and <hdop>, and the
      receiver already sends all three.
    WAS — <sat> and <hdop> only.
    NOW — in the order the GPX 1.1 schema fixes: ele, time, type, fix, sat, hdop, vdop, pdop,
      extensions. <fix> is none / 2d / 3d from the NAV-PVT fixType. <vdop> and <pdop> come from the
      same NAV-DOP message as <hdop> and share its validity. GPX_POINT_MAX 512 -> 600: the three
      fields add up to 51 B, so the longest point is 534 B, 552 B with a segment break in front.
    Scope — gpx_format.c/.h (gpx_point_t, gpx_fmt_point(), GPX_POINT_MAX), gpx_logger.cpp/.h
      (gpxLoggerFix() takes three more values), the .ino (reads vDOP / pDOP, passes all three),
      sim_route.cpp (the simulator's call, same three values), tests/test_gpx.c.
    Revert — restore those files from repository commit 47e8e6b.
    TEST — tests/test_gpx.c 134 / 0, tests/test_stage.js 243 / 0 (PC).
      build   _gpx_logger, core esp32 4.0.0, Flash Size 8MB, Flash Mode DIO (the first build was
              QIO): 2,719,184 B, sha256 8440c29f...58cb685d. This is the published file,
              altura-35-M9N-v1.6.0.bin, and the one in the first-flash tool.
      units   no run on a unit is on record yet.
```

## v1.5.5-35-M9N

```text
  BUG FIX 1 — the acceleration timer's start clamp. Found by running tests/test_accel.c during the
    pre-production audit: it was failing 8 of 64 and had been since v1.1.33-M9N-35. Nothing in that
    version's own entry records a test run, which is how it shipped.
    WAS — v1.1.33-M9N-35 BUG FIX 1 changed the lower bound on the extrapolated run start from
      last_rest_ms (last epoch below ACC_REST_KMH, 0.5 km/h) to clamp_base() = the later of that and
      a new stand_last_ms, written on EVERY standing epoch (below ACC_STAND_KMH, 2.0 km/h).
      A launching car is below 2.0 km/h for the first part of its own run — about 139 ms at
      4 m/s^2 — and those epochs are still ARMED, so stand_last_ms tracked forward INTO the run and
      the clamp then truncated its start. accel_timer.h says this in as many words on its own line
      7-8: the bound is the last sample truly at rest, and "the standing line itself cannot be that
      bound". v1.1.33 made it exactly that bound, against the file's own documentation.
      Cost, measured on the constant-acceleration test at 25 Hz — every from-zero split short, so
      every time the unit reported was FLATTERING, and worse the slower the launch:
        4.0 m/s^2  t0 clamped to  80 ms  0-60 read 6.643 s against a true 6.706 s
        3.0 m/s^2  t0 clamped to 120 ms
        2.0 m/s^2  t0 clamped to 200 ms
        1.5 m/s^2  t0 clamped to 320 ms
      0-30, 0-60, 0-100, 1/8 and 1/4 all carry it; the rolling 60-100 split does not, because both
      of its crossings are inside the run. At 1 Hz the bound goes negative and never binds, which is
      why the low-rate path was clean and only 8 of the 64 checks failed.
    NOW — clamp_base() uses last_rest_ms when it belongs to the CURRENT standing window
      (last_rest_ms >= stand_since_ms, signed, so a week rollover still compares correctly), which
      is the documented rule and the normal case. Otherwise the car never came to rest in this
      window — the real problem v1.1.33 was solving — and the bound falls back to stand_since_ms,
      which is before the run rather than inside it. A run can only begin from ACC_ARMED, and
      ACC_ARMED is only reached through the branch that sets stand_since_ms, so the fallback is
      always a real time and never zero.
      stand_last_ms is REMOVED, field and assignment. It existed only to serve the broken bound,
      and leaving it would invite the same wiring back. accel_timer.h carries a note not to add a
      tracker of the standing line in its place.
    REJECTED — snapshotting the clamp base at begin_run(). Proposed first and wrong: stand_last_ms
      stops updating the moment the run starts, so the damage is already done by the pre-trigger
      epochs between 0.5 and 2.0 km/h. A snapshot would have captured the same bad value.
    ALSO REJECTED — a plain revert to last_rest_ms alone. It passes the existing 64 checks but
      restores the v1.1.33 defect, and the new test below fails it.
    Scope — clamp_base() in accel_timer.c, the struct field in accel_timer.h, one added test.
      No thresholds, no targets, no CSV format, nothing else in the timer. Both 3.5" folders.
    Revert — restore clamp_base() and the stand_last_ms field and assignment, and accept that every
      standing-start time the unit reports is optimistic.

  TEST — tests/test_accel.c: test_creep_arm_bounded(), + 4 checks, 68 total, 0 failures under
    -Wall -Wextra and ASan/UBSan. The clamp is now pinned from BOTH sides, which is the point:
      the fix                              68 checks, 0 failures
      last_rest_ms alone (no bound)        68 checks, 1 failure  (t0 ran 6000 ms back)
      v1.1.33 standing-line bound          68 checks, 8 failures (t0 only 80 ms back)
    A car creeps at 1.5 km/h through the whole arming window, never below ACC_REST_KMH, then trips
    the trigger and ramps slowly through the fit window so the fitted line wants to run far back.
    Correct behaviour puts t0 at the standing window plus one period, 2040 ms before the trigger.

  ---- added to v1.5.5 on 2026-12-19, WITHOUT a version bump, at Jason's direction (the manual
       names v1.5.5). A unit flashed with v1.5.5 before this date does not have what follows, and
       nothing on its screen says so: the RIDES tab shows no "Stage" line on such a unit. ----

  CHANGE 1 — stage marks in the GPX file (gpx_marks.c / .h, new).
    WAS — a ride held the track, the TRIP-reset point (<type>trip0</type>) and every stop, and
      nothing else about a stage. Two instants a stage needs were not in it:
        the launch. A file opens only once the car has held GPX_MOVE_KMH for 2 s, and the launch
          ring keeps one fix a second, so the first recorded speed of a launch is already well up.
          Measured in real file 20261216_220104.gpx, three launches: 5.5, 3.6 and 8.0 mph.
        the flying finish. GPS cannot see the board; only the co-driver's tap on the stopwatch can.
    NOW — three marks, each ONE extra field on a point that is being written anyway:
        <altura:mk>go UTC</altura:mk>   the fix on which the car first passed the MIN SPEED gate
                                        after the gate had been false for 1 s. It is the gate
                                        StageTrigger starts on and the odometer counts from, so a
                                        stage can start where the stopwatch would have, armed or not.
        <altura:mk>sw0 UTC</altura:mk>  StageTrigger went ARMED -> RUNNING, with that fix's UTC.
        <altura:mk>sw1 MS</altura:mk>   StageTrigger was paused; MS is the elapsed time frozen on
                                        the pill, so the page can show the co-driver's own figure.
      Each carries an absolute value, so it may be written late without losing anything.
    Why a field and not a point — the pending buffer holds three worst-case points and a launch
      already writes three (two ring fixes and the current one). A fourth would be dropped, and a
      point stamped earlier than the ring fixes in front of it would run time backwards.
    Why one per point — a worst-case point is 432 B against GPX_POINT_MAX 512. One mark (51 B at
      most) leaves 11 B with a segment break in front; two do not fit, and gpxLoggerFix() drops an
      oversized point silently. Several pending marks leave on successive points, oldest first.
    Rules that came out of auditing the plan, each pinned by a test:
      a mark is consumed only once its point is in the pending buffer, so a point dropped for a
        full buffer cannot take its mark with it;
      a newer launch replaces one not yet written (a creep the decider never logged), and a launch
        mark nothing has carried for 60 s is dropped, not written late;
      a new file (TRIP / TOTAL / factory reset) drops a pending PAUSE only. The launch and the
        stopwatch start are kept: a reset pressed in the 2 s after the car moves off must not cost
        the new stage its start;
      logging off, no card, no UTC or a firmware upload clears everything pending;
      if a mark ever made a point too long, the mark is dropped and the point is written.
    Threading — gpxMarks belongs to the task that calls gpxLoggerFix(). gpxLoggerGate(),
      gpxLoggerSwStart() and gpxLoggerSwPause() only raise a volatile request, consumed at the top
      of that call, the pattern v1.5.4 BUG FIX 3 set for the TRIP mark. The gate and the start are
      raised by gpsTask earlier in the same epoch, so the logger stamps them with that epoch's fix;
      the pause comes from the UI task.
    Sketch — three call sites, all inside #if defined(ALTURA_GPX_LOGGER) && !defined(ALTURA_SIM):
      the StageTrigger motion gate (gpxLoggerGate, and gpxLoggerSwStart at the latch) and
      clock_pill_tap_cb (gpxLoggerSwPause, on RUNNING -> PAUSED only). The master build, without
      the logger, compiles none of it. Nothing in the gate, the latch or the stopwatch changed.
    Simulator — sim_route.cpp makes the gate call itself, since its task feeds the logger. Also
      brought into line with the unit: a TRIP reset now starts a new file there too (the unit has
      since v1.3.1; the simulator was still only marking the point), and the points carry running
      TRIP / TOTAL figures (were a constant 0.0), starting part way through a day (41.7 / 163.4 km)
      so the opening transit does not read as a ride begun at a TRIP reset. STAGE 1 is scripted
      with the stopwatch; a second stage with a pull-forward and no stopwatch is appended. The run
      is about 3 minutes longer.
      A "[GPX] mark go|sw0|sw1 written" serial line, simulator build only.
    Host renderer — tools/screens/render.cpp gains stubs for the three new calls.
    Scope — gpx_marks.c/.h (new), gpx_format.c/.h (the field, three mk members at the END of
      gpx_point_t), gpx_logger.cpp/.h, the three sketch sites, sim_route.cpp, render.cpp. No change
      to the decider, to what becomes a point, to file or segment boundaries, or to any existing
      field. A reader that does not know <altura:mk> ignores it, as it does the other altura fields.
    Cost — at most 51 B on three points a stage. No RAM beyond one small struct.
    Revert — remove the three sketch call sites, the %s and mk[] in gpx_fmt_point(), the mk members,
      and the marks code in gpx_logger.cpp; delete gpx_marks.c/.h. Rides already written keep
      their marks, which nothing but the page reads.

  BUG FIX 2 — the star on a leg that starts with a TRIP reset never showed on a standing start.
    WAS — web/index.html starred a leg when its FIRST point carried <type>trip0</type>. The mark
      sits on the point written when the decider confirms the car is moving, and the launch-ring
      fixes are written in front of it, so on a standing start it is the second or third point.
      In 20261216_220104.gpx all three TRIP marks are the third point of their leg. The star, the
      "most likely a stage" note and the _stage suffix on a leg's download therefore appeared only
      for a reset pressed while already moving — the opposite of the intent. Present since the
      Legs table and the launch ring arrived together in v1.0.64. The files were always correct.
    NOW — legTrip0(): the mark anywhere in the first four points of the leg; and the star, like the
      stage finder, goes by legStage() (CHANGE 2), which also accepts a leg whose TRIP figure starts
      from zero. The Legs table appears for a one-leg ride on the same test.
    Scope — the star test in showLegs(). Revert — put g[0].k=="trip0" back in showLegs().

  CHANGE 2 — RIDES: a stage line on each ride, and a stage block in an opened ride.
    A ride that begins with a TRIP reset is a stage and the transit after it (one ride per TRIP
    reset since v1.3.1). The page now works out the stage inside it:
      which    legStage(): a leg that carries <type>trip0</type> in its first four points, OR whose
               TRIP figure is back at zero — the ride's first leg starting within 50 m of zero, or
               a later leg whose figure fell from the leg before. The figure is the sturdier sign
               and was added after the bench run below showed the mark is not always there: it
               rides on one point, and a reset pressed while the logger still counts the car as
               moving (rolling, or in the 3 s after it stops) puts that point at the END of the
               ride being closed (the writer changes file on its next pass, 250-440 ms later), or
               spends the mark on the stop point, whose <type> is "stop". THAT IS HOW THE UNIT HAS
               BEHAVED SINCE v1.3.1 AND IT IS NOT CHANGED HERE; the page no longer depends on it.
               The few points such a reset leaves at the end of the closed ride are not reported
               as a stage of it.
      start    the launch mark; of two launches inside the first 300 m, the later one wins if the
               car stood 10 s before it (a pull-forward to the line). A TRIP reset pressed while
               moving has no standing start and is labelled so, unless there is a launch within
               300 m (the unit only marks one after the car has stood). A ride without marks
               starts at its first point, up to 2 s late, and says "start estimated".
      finish   the stopwatch's pause when its start is this launch: its own elapsed figure is
               shown unchanged, cut to tenths as the pill cuts it. A stopwatch started earlier (on
               the pull-forward) still gives the finish instant, timed from the real launch. One
               started after the stage start timed something else and is ignored.
               Otherwise ESTIMATED: the first time the car is under 5 km/h for 10 s, more than
               300 m in; back to the last point at 60 % of the stage's average speed; then back up
               the braking while the car was more than 1 km/h faster a second earlier. That is
               where the driver lifted, not the flying finish, and the block says so.
      distance the unit's own TRIP figure, carried on every point, so it is what the co-driver
               read; the track length when a ride has no usable TRIP.
    In the list: "Stage 8:26.6 · 7.50 mi · 96 max mph", with a leading "≈" unless both ends are
    exact, "Stage: no finish found" when the ride ends without a stop, and "(+n more)" for an older
    ride holding several TRIP resets. In an opened ride: time, distance, average, max, the two
    instants, and a tag — from stopwatch / finish from stopwatch / finish estimated / start and
    finish estimated / start estimated / TRIP reset while moving / no finish found.
    The list's cache key changes from "st:" to "s2:" and every "st:" entry is removed: a ride
    cached by the older page had no stage figures and would never have got any.
    Not proven — the 10 s, 300 m, 60 % and 1 km/h thresholds are reasoned, not measured. There is
      no ride yet with an official time to check them against.
    Limits — the stage has no name and no number. A ride split by a restart mid-stage shows "no
      finish found". A stop of 10 s or more on the stage (a puncture) ends the estimate there.
    Scope — web/index.html (parseGpx reads altura:trip_km and altura:mk; stageOf, stagesOf,
      legStage and helpers; loadFiles, listStats, view1, showLegs; CSS), web_index.h regenerated:
      45,462 -> 57,110 B of HTML, 17,863 -> 22,273 B gzipped in flash. No change to any route or to
      the unit's handlers.
    Revert — restore web/index.html and run tools/make_web.py.

  TEST — tests/test_gpx.c: test_marks(), test_mark_format(), + 33 checks, 134 total, 0 failures,
      no warnings under -Wall -Wextra with ASan/UBSan. gpx_marks.c is added to its build line.
      Sizes are pinned: point 432 B, + sw0 51, + go 50, + sw1 34; launch burst within 1536 B.
    tests/stage_gpx.c (new) writes 20 scripted rides through the real decider, mark logic and
      formatter; tests/test_stage.js (new) lifts the real functions out of web/index.html and runs
      them on those rides: 243 checks, 0 failures. The same 243 pass with jsdom's XML parser in
      place of the test's stand-in. Scenarios: clean with and without the stopwatch, brake then
      roll, a corner before the finish, pull-forward, a spin, no finish, stopwatch started on the
      creep, TRIP reset while moving (with and without the writer's lag), the same then a wait on
      the line, creeping to the line across a reset, a reset pressed 1 s after stopping, a ride
      without marks (and one with a pull-forward), a stall off the line, a reset pressed 1 s after
      the launch, a stopwatch armed only at the stop control, 30 % of points dropped (with and
      without the stopwatch), and a launch mark missing from the file.
      Start: 0 ms from the true gate fix wherever a mark exists. Estimated finish: within 160 ms
      of the braking on these scripted ramps — a real driver will not be that tidy.
    Thirteen deliberate breakages of the page each fail the suite (the old star test, marks
      ignored, no pull-forward rule, no walk up the braking, a late stopwatch accepted, the
      stopwatch time recomputed, the finish taken at the stop, the near-line guard off, a 4 s rest,
      a rolling reset that never becomes a start, the no-mark wait ignored, the TRIP-zero rule off,
      the closed ride's tail reported).
    What lg_fix() in stage_gpx.c is NOT: gpxLoggerFix() itself. That function needs the SD card and
      FreeRTOS, so its point assembly is repeated there by hand. It was checked against the unit:
      fed the simulator's own script it opens its rides on the same fixes the unit did (below).
    The page in Chrome at 390 px, light and dark, served a mock of the unit's API with those rides:
      the stage line, the stage block and the starred leg draw as intended, no script errors.
    tools/screens/render.sh builds and renders all screens with the three new stubs.
    tests/test_accel.c 68 checks, 0 failures. tests/test_battery.py unchanged and passing.
    Arduino IDE 2.3.11, core esp32 4.0.0, the FQBN in sketch.yaml:
      logger build   2,713,257 B (81 % of 3,342,336), globals 86,792 B — the final source
      simulator      2,715,729 B (81 %), globals 86,792 B — the final source
      master build   2,010,975 B (60 %), globals 58,816 B — compiled before the last page changes
                     and not again: it carries none of the logger code or the page
    The simulator build on the bench (2,715,440 B) was one page revision and the TRIP starting
      figure behind the final source. The firmware side of the marks has not changed since.

  BENCH — simulator build flashed to a 3.5" unit (COM3, SanDisk card), 2026-12-19, 14 legs, 27 min.
    The unit's own write path carried every mark: serial showed "[GPX] mark go written" five times
    (one per launch), sw0 once and sw1 once, in the right places, with the ride files changing at
    both TRIP resets. No restart, 0 write errors.
      SIM_20261129_083202.gpx  2061 points   opening transit
      SIM_20261129_084322.gpx  1825 points   STAGE 1 with the stopwatch, then service
      SIM_20261129_091152.gpx   798 points   transit; its last points are the creep's reset
      SIM_20261129_091811.gpx  1101 points   pull-forward wait and STAGE 2
    What the run found:
      the reset before the pull-forward landed its marked point in the ride being closed ("mark go
        written" came BEFORE "...091152.gpx closed"), so the stage-2 ride has no trip0 point. The
        page as first written showed no stage for it. legStage() above is the answer.
      the pause mark was written on a later point than the one it was raised on: the point it
        first rode on was dropped. That is the consume-only-when-queued rule working.
      28 % of points dropped (2,207 of 7,986). Not new and not from this change: at 2x the script
        feeds 10 points a second, and the writer managed 3 points a flush at 2.3 flushes a second,
        about 6.8. sim_route.cpp's note that 2x "comes out whole" dates from before the point grew
        to ~396 B (v1.1.14), when four fitted the buffer. A car writes at most 5 a second; the
        real ride 20261216_220104.gpx peaks at 4.6.
      GPX writer task stack: 1,492 B free before the first write, 704 B after it, 688 B by the
        end, of 4,096. Measured, not changed by this entry (the writer is untouched). It is thin.
      gpsTask stack 6,260 B free of 8,192; heap low-water 36,116 B.
    NOT done on the bench: the ride files were not read back from the card (that needs a device on
      the unit's hotspot), so the page has not been seen on the unit's own files. The PC copy of
      the script, with the writer's lag and 28 % drops modelled, gives for those four rides:
      no stage, "Stage 7:59.8 · 7.46 mi · 57 max mph" (from stopwatch), no stage, and
      "Stage ≈4:59.8 · 4.14 mi · 51 max mph" (start exact at the second launch, finish estimated).
      (The first ride was logged before sim_route.cpp started its TRIP above zero, so on the unit
      it will also show a stage line, "Stage ≈9:59.8".)

  ALSO added to v1.5.5 on 2026-12-19, WITHOUT a version bump (owner's decision, as above):

  CHANGE 3 — FIRMWARE tab on a unit with no spare app slot (4 MB flash); new variant _gpx_logger_4mb
    FOUND — a 3.5" unit whose ESP32-WROVER-B module carries 4 MB of flash, not 8 (same board;
      esptool: manufacturer 46, device 4016, "Detected flash size: 4MB"; MAC 20:50:0d:a3:f6:a0).
      The 8 MB image was flashed to it and boot-looped: "spi_flash: Detected size(4096k) smaller
      than the size in the binary image header(8192k). Probe failed". Built by hand for 4 MB with
      the core's huge_app layout it booted and ran.
    WAS — nothing in the firmware or the page knew whether a second app slot existed. The page
      always offered the upload; the handler always called Update.begin(). On a layout with ONE
      OTA slot esp_ota_get_next_update_partition() does not return NULL: it wraps round to the
      slot that is running, and the Update library writes to whatever it is given. Read from the
      library source, NOT tried on a unit: an upload on such a unit would have erased the running
      firmware and left it needing USB.
    NOW — gpxOtaAvail(): a next update slot exists AND is not the running one.
      /api/status carries "ota":true|false.
      POST /update on a unit without a spare slot is refused before Update.begin(), 409, "this
        unit has one firmware slot and cannot be updated over Wi-Fi: update it by USB. Nothing
        installed"; serial "[GPX] firmware upload refused: no spare app slot on this unit".
      The page, when "ota" is false, hides the help text, the file picker and UPLOAD and shows
        "This unit has one firmware slot, so it cannot be updated over Wi-Fi. Update it by USB."
        Running version and slot stay. A status without the field (older firmware) is treated
        as true.
      On an 8 MB unit nothing changes to look at.
    NEW FOLDER — altura_rally_ubx_crowpanel_M9N_35_gpx_logger_4mb: the logger build for 4 MB
      units. Same source and build_opt.h (-O2 -DALTURA_GPX_LOGGER) as _gpx_logger. It differs in
      three files, not two:
        the .ino name
        partitions.csv   nvs 0x9000/0x5000 and otadata as on 8 MB (ODO, TRIP and settings sit in
                         the same place), ONE app slot app0 0x10000/0x300000, spiffs
                         0x310000/0xE0000 (unused), coredump 0x3F0000/0x10000 — the core's
                         huge_app layout, the one the bench unit booted from
        sketch.yaml      FlashSize=4M, PartitionScheme=huge_app
      The app slot is the same 3 MB, so the image limit is 3,145,728 B.
      A 4 MB unit: USB only. The 8 MB image must never go on it (boot loop, harmless, USB to
      recover). The 4 MB image on an 8 MB unit is expected to run, without Wi-Fi update; not
      tried.
    Scope — gpx_logger.cpp (gpxOtaAvail, gpxHandleStatus, gpxHandleUpdateDone,
      gpxHandleUpdateChunk), web/index.html (#fwHelp, #fwUsb, #fwGoP, loadStatus), web_index.h
      regenerated: 57,110 -> 57,608 B of HTML, 22,273 -> 22,444 B gzipped.
    Revert — remove gpxOtaAvail() and its three uses; remove the "ota" block from loadStatus()
      and the #fwUsb paragraph; run tools/make_web.py.
    TEST — the page under jsdom with a mocked unit: "ota":false hides the upload and shows the
      USB line; "ota":true and no field leave it as it was; 3 of 3, and the page before this
      change fails it. tests/test_stage.js 243 / 0 and tests/test_gpx.c 134 / 0 unchanged.
    FLASHED — _gpx_logger_4mb, Arduino IDE 2.3.11 with Flash Size 4MB and Huge APP set BY HAND
      in the Tools menu (the IDE did not take them from sketch.yaml; they were put back to 8MB /
      8M with spiffs afterwards), to the 4 MB bench unit on COM3: 2,713,984 B written, hash
      verified, the unit runs and sends link data. The FIRMWARE tab has not been looked at on it.
      _gpx_logger (Flash Size 8MB, 8M with spiffs) to an 8 MB unit on COM7: 2,713,984 B written,
      hash verified, the unit runs and sends link data.
```

## v1.5.4-35-M9N

```text
  The three faults from the 2026-12-17 audit, plus two small additions.

  BUG FIX 1 — HOLD now freezes a running stopwatch pill.
    WAS — v1.2.0 CHANGE 2 decided the pill freezes with the rest of the display while the stopwatch
      keeps counting underneath, and the changelog said so, but st_tick_cb() repainted the pill every
      100 ms without consulting holdDisplay. A running stopwatch was the one field HOLD did not
      freeze. The elapsed time was always correct; only the freeze was missing.
    NOW — the 100 ms tick skips the repaint while HOLD is on, and hold_cb() repaints once on release
      so the pill is live again immediately rather than up to 100 ms later. Taps on the pill during
      HOLD still show their new state: those are deliberate acts, not display updates. The paused
      flash still runs under HOLD, as v1.2.0 intended — it is a state indicator, not data.
    Revert — restore the unconditional repaint and drop the call in hold_cb().

  BUG FIX 2 — leaving StageTrigger can no longer lose to an autostart.
    WAS — the v1.2.0 threading note argued that gpsTask's ARMED -> RUNNING latch could not contend
      with the UI because the UI never writes stMode while ARMED. That holds for a tap, which is
      ignored in ARMED, but not for the 2 s hold: clock_pill_hold_cb() takes its exit branch from
      any state. Read-decide-write on each side could interleave so the latch landed after the UI
      had set ST_OFF, leaving a stopwatch running on a pill the user had just returned to the clock.
      It needs the car to cross the speed gate in the same instant as the release — rare, but a
      stage start is exactly where both happen at once. Another 2 s hold cleared it.
    NOW — stMux, a portMUX spinlock, covers the mode word and its stSeenStopped guard on both sides.
      It is a handful of instructions and holds no lv_* call; gpsTask takes it once per epoch.
    Revert — remove stMux and the two critical sections.

  BUG FIX 3 — a TRIP reset can no longer lose its GPX stage marker.
    WAS — clearInt_cb() called gpx_decide_mark_trip() straight from the UI task, setting
      trip_pending / seg_pending while gpsTask was inside gpx_decide() reading and clearing those
      same flags. A reset landing in that window had its mark dropped, so the first point of the new
      stage lost its TRIP0 type. The odometer, the new file and the track were never affected.
    NOW — gpxLoggerTripMark() sets gpxTripMarkReq and gpsTask consumes it at the top of
      gpxLoggerFix(), where nothing else is touching gpxDec. Always consumed, so a reset made while
      logging was off cannot mark a later session; applied only when there is a session to mark.
    Revert — restore the direct call and remove the flag.

  CHANGE 1 — "Modelled use" shows whole mAh below 1 Ah.
    WAS — one decimal of an amp-hour is a 100 mAh step, which this unit takes about 20 minutes to
      draw, so a new ledger read "0.0 Ah" for the first third of an hour on battery and looked
      broken. Seen on the 4.3" during bench testing on 2026-12-17.
    NOW — under 1000 mAh it reads "10 mAh"; at or above, "3.1 Ah" as before.

  CHANGE 2 — the link carries the UTC date: "$ADAT,YYYYMMDD*HH", once a second.
    WHY — the 4.3" has no receiver and no battery-backed clock, so its USAGE ledger had no
      "Tracking since" or "Battery age" row. The link carried speed, distance, heading and button
      presses but no date.
    Rate — once a second, not once an epoch. The date changes once a day, and the four existing
      sentences already put about 1.8 kB/s on a 115200 wire (roughly 16 % of it) at 25 Hz. This adds
      17 bytes a second. Sent only while rally.dateValid, from gpsTask, beside the other senders.
    No effect on an older 4.3" — its parser returns silently on any sentence it does not recognise
      and does not count it as bad, so a mixed pair is safe in either direction.
    Revert — remove dateLinkSend() and its two call sites.

  CHANGE 3 — the track breaks at a halt of 150 s, not 20 s.
    WAS — GPX_SEG_STOP_MS 20000u, chosen from the LSPR 2024 itinerary to catch the shortest control
      wait (30 s). That intent is deliberately reversed here.
    WHY — measured on a real file, 20261216_220104.gpx: 7.18 mi and 38.6 min came out as 13 segments.
      Of the 12 boundaries, 10 were stop-driven, and 8 of those were 24-119 s — traffic lights. The
      web page's leg table was unreadable, listing legs of 0.00 mi and 0:01.
      A control wait is 30-60 s (crew report, 2026-12-17: hand card, record, receive, go), which is
      the same duration as a traffic light. No threshold can separate them, so the stop rule cannot
      carry rally structure; it was only chopping up the track.
      The TRIP reset does carry it — the co-driver clears TRIP at the start line — and it forces its
      own break regardless of this constant. That also matches the field: Gaia GPS has no stop
      detection at all and reports stopped time as a statistic instead; onX Offroad and the rally
      tripmaster apps pause on a button press. Breaks there are a deliberate act, which is what the
      TRIP reset is here.
    NOW — 150000u. It clears the longest light measured (119 s) by half a minute and still breaks at
      the 175 s and 382 s halts in that file, which takes it from 13 segments to about 3. Every stop
      is still in the file either way, written as <type>stop</type> — 14 of them in that file.
    Unchanged — the break on a gap in fixes (GPX_SEG_GAP_MS, the GPX standard's own case), the break
      on a TRIP reset, and the 15 min file split.
    Also — the "Legs" wording on the FIRMWARE page, in web/index.html and web/preview.html, with
      web_index.h regenerated.
    Revert — GPX_SEG_STOP_MS 20000u and the old wording.

  BUG FIX 4 — a gap in fixes no longer opens a segment on a stationary point.
    WAS — the rate and distance gates in the MOVING path were skipped whenever a segment break was
      pending, so the first fix after a gap was written whatever it was. With the car standing still
      that opened a new segment on a stationary point and left it there alone. The real file above
      carried two such segments, of one point and of four, covering no distance. A one-point segment
      has zero duration, which is what trips a reader that averages per segment.
    NOW — the gates always apply, so a pending break survives until the first point that has actually
      moved and is spent there. The jump test stays behind the pending flag: after a gap or a jump
      run the speed reference is stale and testing against it would re-arm the break every fix.
    Known remaining case — a gap during a halt longer than 150 s can still leave the stop point alone
      in its segment. Narrow, and the alternative (letting the stop point join the pre-gap segment)
      would draw a false line across a gap, which is worse.
    Revert — restore the `if (!d->seg_pending)` guard around all three gates.

  CHANGE 4 — the wired battery readout says "USB" again.
    WAS — blank. v1.3.4 CHANGE 1 emptied it while renaming the power state to WIRED everywhere: the
      readout still printed the retired name, "WIRED" did not fit the slot, so the text was dropped.
      Its stated reason was that the slot carries a quantity and a wired unit has none.
    WHY — the slot is not free to be empty. batTxt is at screen x 356 and "HDOP:" is at x 356;
      batIcon centres on x 427 and ledHdop centres on x 427. The two rows are a pixel-aligned column,
      so blanking one cell reads as a missing value under its label.
      The width objection also never applied to this word. Measured against lv_font_montserrat_16:
      "WIRED" 58.50 px against 56 px available, but "USB" 34.69 px — narrower than "1h45" at
      36.69 px, which the slot displays routinely. Only "WIRED" ever failed to fit.
      The 4.3" pill already prints "USB" beside the same glyph while its own buttons say WIRED, so
      the 3.5" was the odd one out of the pair.
    NOW — snprintf(buf, sizeof(buf), "USB") in the wired branch of batRefresh(). One line; nothing
      else moves. batTxtCache is char[12] and txCol is already the theme foreground when wired, so
      the word takes the same colour as the glyph beside it.
    NOT changed — every control that names the state in words still says WIRED (the POWER tile, the
      source pop-up's middle button, the low-battery panel's button). WIRED stays correct for a
      hardwired 12 V feed, where "USB" would not be; this is the readout, not a control.
    Revert — buf[0] = '\0';

  BUG FIX 5 — a long halt no longer strands the stop point in a segment of its own.
    WAS — BUG FIX 4 made a pending break survive until the car had actually moved, but the STOP
      branch still spent it unconditionally. A gap that ended with the car stationary therefore put
      the break on the stop point, and if the halt then ran past GPX_SEG_STOP_MS the resume opened a
      second segment immediately after — leaving that stop point alone in its own, zero duration
      over zero distance. The same artefact BUG FIX 4 removed, reached by the other path.
    NOW — gpx_decide_t carries pts_in_seg, incremented in take() (the only write) and zeroed at each
      of the four NEWSEG sites. The START path's long-stop test now reads
      (stopped >= GPX_SEG_STOP_MS && d->pts_in_seg > 1), so the resume joins the stop point instead.
      An ordinary segment holds hundreds of points by the time the car stops, so the new term is
      only ever false in the degenerate case and ordinary breaking is untouched.
    Reproduced before fixing — drive, a 9 s gap, a stop, a 160 s halt, then away: 3 segments with the
      middle one holding a single point. After: 2 segments, 41 points in the second.
    Cost — two bytes in the decider struct and one increment per written point.
    Note — the field is uint16_t. It saturates only past 65535 points in one segment, about 2 hours
      of unbroken movement at the 10 Hz write rate, and a wrap there would read as > 1 regardless.
    Revert — drop pts_in_seg and restore `stopped >= GPX_SEG_STOP_MS || d->seg_pending`.

  COMMENTS — three notes corrected, no behaviour change.
    gpsTask's StageTrigger block still asserted the two writers "cannot contend", the claim BUG FIX 2
      exists to refute, sitting directly above the spinlock that handles the race. It now states the
      hold case and says not to drop the critical section.
    The BUG FIX 2 note said "the v1.2.0 note below" when that note is above it.
    clearInt_cb() said gpx_decide_mark_trip() "has already set trip_pending and seg_pending above".
      After BUG FIX 3 it runs on gpsTask at the next fix instead, so the mark now lands after the
      new-file request; the conclusion is unchanged, because the request never touches gpxDec.

  Checked off the device: tests/test_battery.py still passes 29 of 29. tests/test_gpx.c is 101 checks,
  0 failures, including test_gap_then_stationary(), which reproduces segments 5 and 6 of the real
  file, and test_lone_stop_point() for BUG FIX 5. Built against the decider as it stood before each
  fix, those two fail on their own assertions and pass after, so both are real regression tests.
```

## v1.5.3-35-M9N

```text
  No change to what a production build does. Two additions for testing.

  CHANGE 1 — ALTURA_BAT_TEST, a bench build for looking at the low-battery badge and panel.
    WAS — the only way to see the badge or the panel on glass was to run a pack down, or to edit
      BAT_CAPACITY_MAH by hand and remember to put it back.
    NOW — adding -DALTURA_BAT_TEST to build_opt.h gives a build that starts on BATTERY with the
      estimate at ALTURA_BAT_TEST_PCT (4 %), waits 20 s instead of 5 min for "confirmed still", and
      writes nothing about the battery or the usage ledger to NVS. The version reads
      "v1.5.3-35-M9N-GPX-BATTEST". Reaching zero from 4 % takes about 25 minutes at full backlight;
      set -DALTURA_BAT_TEST_PCT=0.5f to see EMPTY sooner. CHARGED clears the badge until the next
      restart, which puts the test figure back.
    Without the flag every added line compiles away: the tag is an empty string, BAT_STILL_MS is
      300000, and the NVS writes are as before.
    To leave it — remove the flag from build_opt.h, CHANGE THE TEXT OF THE SKETCH (the "Flag last
      toggled" date in the comment will do) and flash. The IDE does not recompile the sketch when
      only build_opt.h changes: on 2026-12-16 the first attempt to return to production uploaded the
      cached test build again ("No changed sectors found"). Confirm the version on MENU has no
      -BATTEST. The unit's stored state was never touched, so it comes back as it was.
    Scope — the tag and its use in FIRMWARE_VERSION (GPX branch), BAT_STILL_MS, batSave(),
      batRestore(), usageSave(), the CHARGED handler's ledger write.
    Revert — remove the #ifdef blocks.

  CHANGE 2 — tests/test_battery.py: the warning logic run off the device.
    NOW — python3 tests/test_battery.py lifts the battery block out of the sketch as it stands,
      compiles it with g++ against stub headers, and drives it with a fake clock, fake GPS and fake
      touches: 29 checks covering WIRED, the badge tiers, the 5-minute rule, motion, a GPS blackout,
      DISMISS, the tap that answers the warning, the POWER pop-up, CHARGED, the three save rates and
      the 49-day millis() wrap. It tests the logic, not the drawing. It names the pop-up buttons by
      the order batBuildUI() creates them, so a change to that order needs the test updated.
```

## v1.5.2-35-M9N

```text
  CHANGE 1 — the FIRMWARE page names the variant in the current field order.
    WAS — "Choose an Altura firmware file (.bin) for this unit — an M9N-35-GPX build, matching the
      one shown above." The version shown above has read vX.Y.Z-35-M9N-GPX since the scheme became
      v[VERSION]-[DISPLAY]-[GPS], so the sentence asked for a match and spelled it differently.
    NOW — "a 35-M9N-GPX build". web/preview.html carries the same sentence and gets the same words.
    Scope — one phrase in web/index.html, web_index.h regenerated by tools/make_web.py, and the
      same phrase in web/preview.html. No behaviour changes; /update checks nothing about the name.
    Revert — restore "an M9N-35-GPX build" in both pages and run tools/make_web.py.

  BUG FIX 1 — a unit that boots WIRED showed "--" beside the USB glyph.
    WAS — batTxt is created with the text "--" while batTxtCache starts empty. v1.3.4 CHANGE 1 made
      the wired state write an empty string, so at the first batRefresh() of a unit booting WIRED
      the new text ("") matched the cache ("") and the label was never written. "--" stayed until
      the source was changed. v1.4.0 made WIRED the default, so this is the first thing a new unit
      shows. Present in v1.5.1 as flashed 2026-12-16. Found while porting the battery code to the
      4.3", which had the same fault and was fixed before its first build.
    NOW — batBuildUI() sets the cache to "--" when it sets the label, so the first refresh sees a
      difference and clears it.
    Scope — one line. Nothing else in the estimate, the warning or USAGE changes.
    Revert — remove the strncpy().
```

## v1.5.1-35-M9N

```text
  CHANGE 1 — the cell is modelled as 4000 mAh, was 5000.
    WAS — BAT_CELL_NAMEPLATE_MAH 5000, so BAT_CAPACITY_MAH (nameplate x BAT_USABLE_FRAC 0.80) was
      4000 mAh usable.
    NOW — nameplate 4000, usable 3200. Some cells sold as 706090 deliver what a 606090 does, and with
      no sense line the model cannot find that out. Reading low costs an early warning; reading high
      lets a pack go flat while the readout still shows time.
    Effect — every figure derived from BAT_CAPACITY_MAH moves: time remaining is 20 % shorter from
      full, the red time (15 %) starts at 480 mAh left (was 600) and the badge (5 %) at 160 mAh left
      (was 200).
    On a unit already counting — bat_used in NVS is mAh used, not a percentage, so the stored figure
      is now measured against the smaller pack and the readout drops at the first boot. A unit that
      had used 3000 mAh read 25 % and will read 6 %. Press CHARGED after the next full charge to
      start clean.
    Not changed — BAT_USABLE_FRAC, the BAT_I_* draw constants, the USAGE ledger (it counts mAh, not
      a fraction of capacity).
    Scope — one constant and its comment.
    Revert — BAT_CELL_NAMEPLATE_MAH 5000.0f.

  Two faults in v1.4.0 / v1.5.0, found in audit before the first compile and fixed here.

  BUG FIX 1 — the panel could open straight after the tap that answered it.
    WAS — batBackstop() arms the panel once a second, so batPanelArmed was stale for up to a second
      after a tap. With the warning due and the unit parked, tapping the POWER source tile to WIRED
      (or WIRED / CHARGED in the pop-up) removed the cause, and batTouchPoll() then opened the panel
      on the release of that same tap; it stayed until the next tick hid it. Separately, a hold on
      the battery readout opened the POWER pop-up and the panel then landed on top of it, so WIRED
      could be pressed on the panel while the pop-up underneath kept a middle button labelled for
      the old state.
    NOW — batTouchPoll() re-reads the condition itself (same terms as warnDue) and disarms if it is
      no longer due, and it does not open while the POWER pop-up or the F RESET / REBOOT / REPLACE
      confirm is showing. It stays armed and opens once that pop-up has been closed.
    Revert — remove the due test and the two lv_obj_has_flag() tests.

  BUG FIX 2 — the POWER source tile went stale when the source was changed from a pop-up.
    WAS — both pop-ups show over any screen since v1.3.2, and POWER's CHARGED tile opens one of them.
      Its middle button, and the panel's WIRED button, changed batUsb without calling powerRefresh(),
      so the tile kept the old caption and glyph until POWER was left and re-entered. Present since
      v1.3.2; touch-to-open makes it likelier.
    NOW — both handlers call powerRefresh() when scr_power exists.
    Revert — remove the two calls and the forward declaration.

  BUG FIX 3 — "Modelled use" would drift low and eventually stop counting.
    WAS — useMah, one float, with about 0.08 mAh added every second. A float carries 24 bits, so
      each addition is rounded more coarsely as the total grows: 0.4 % low after 600 Ah in a
      simulation at 300 mA, tens of per cent past about 1000 Ah, and past about 2000 Ah the addition
      rounds to nothing and the counter stops.
    NOW — useMahWhole (uint32, saved as NVS "mah") holds whole mAh and useMahFrac holds the part of
      a mAh not yet carried. The same simulation reads 599,999 of 600,000. The fraction is not
      saved: under 1 mAh is lost per power cycle. No migration is needed; v1.5.0 was never flashed.
    Found in the second audit, before the first compile.
    Revert — restore the float, putFloat / getFloat and the "%.1f Ah" format.

  BUG FIX 4 — hotspot ON now frees the POWER family of screens.
    WAS — gpxLockCheck() frees the screen that was showing and deletes MENU. Since v1.3.2
      open_power_cb() builds scr_freset for its confirm pop-up and nothing frees it, so after one
      visit to POWER that screen and its top-layer pop-up stayed allocated through the whole hotspot
      session — the mode where RAM is shortest. Over the serial H1 route scr_power (built under
      USAGE) could be left as well.
    NOW — the lock also deletes scr_usage, scr_power and scr_freset when built, deletes the confirm
      pop-up by name (it is a child of lv_layer_top(), not of scr_freset) and nulls every frPop*
      pointer, after stopping any REBOOT countdown that would write to it. The hotspot only ends by
      restarting, so none of it has to be rebuilt.
    Not changed — the battery pop-up and the low-battery panel, which are built once with MAIN and
      were already present in hotspot mode; and a parent screen left under another child on the
      serial route (DISPLAY under THEME), which is older behaviour.
    Found in the third audit, before the first compile.
    Revert — remove the block from gpxLockCheck().

  Checked off the device: the battery block, the pop-up modes, POWER and USAGE were built against
  stub headers with g++ -Wall -Wextra and compile clean; usageDayNo() gives 0 for 1970-01-01, 349
  from 1 Jan to 16 Dec 2026, and 2 across 29 Feb 2028. That checks syntax and types, not LVGL
  behaviour or the Arduino build.
```

## v1.5.0-35-M9N

```text
  CHANGE 1 — USAGE: a battery ledger under POWER.
    WAS — nothing recorded how long a pack had been in service. The only battery figures were the
      estimate itself and "On since last reset" in the pop-up, and CHARGED zeroes both.
    NOW — POWER has a fifth tile, USAGE, at row 2 slot 1 (PX0, PY1 = 188), the slot v1.3.2 CHANGE 4
      left for it. It opens a screen of six rows:
        Tracking since   first valid GPS date the ledger saw (UTC), e.g. 16 Dec 2026
        Battery age      days from that date to today's GPS date; "--" without a date
        Powered on       hours and minutes powered, WIRED or BATTERY
        On battery       hours and minutes in BATTERY mode
        Charges          CHARGED presses
        Modelled use     Ah the model has counted in BATTERY mode
      A fielded unit has no history to recover, so its ledger starts at the first boot of this
      build and "Tracking since" says so.
    Why no health percentage — there is no sense line, so the firmware cannot observe capacity. Any
      health or cycle figure would be the model's own constants shown back as a measurement. Every
      row is something the unit observed or was told.
    Survives F RESET — the ledger is in its own NVS namespace, "usage" (keys since, on, bat, chg,
      mah). F RESET is prefs.clear() on "rally" and cannot reach it. It describes the pack, not the
      settings.
    Cadence — usageTick() runs from batTick_cb() once a second in both power modes and saves every
      USE_SAVE_MS (60 s). The power button gives no notice, so up to a minute of the hour counters
      is lost per session. NVS skips a key whose value is unchanged, so on WIRED only "on" is
      rewritten. "chg" is written at the press.
    Also — ALT_SCR_NAMES gains "POWER" (id 15, was reported as "?") and "USAGE" (id 16) for the
      restart log and the status page.
    Scope — new: scr_usage and its handles, usagePrefs, the use* counters, usageSave / usageRestore /
      usageTick / usageReplace / usageDayNo / usageRefresh, buildUsageUI, open_usage_cb,
      back_to_power_cb. Touched: altScrId, applyTheme, forgetChild, batTick_cb (dMah named and passed
      on), the CHARGED handler (count), setup (restore), buildPowerUI (tile). No change to the
      estimate, the warning or the GPS path.
    Revert — remove the items above; the "usage" namespace is then simply never opened.

  CHANGE 2 — REPLACE BATTERY, on the USAGE screen.
    NOW — a red button under the six rows opens the existing confirm pop-up in a third mode,
      POP_REPLACE ("Clears the usage history kept for the old battery. Cannot be undone."). CONFIRM
      clears the "usage" namespace and zeroes the counters; the start date is taken again from the
      next GPS date. Nothing in "rally" is touched, and neither is the estimate or the power source:
      those remain CHARGED and BATTERY / WIRED.
    Why here and not a POWER tile — it is rare and destructive, and on the POWER row it would sit one
      tile from CHARGED, which is pressed routinely.
    How — frPopMode records which question the pop-up is asking; the red CONFIRM is shared with
      F RESET and confirm_freset_cb() returns early for POP_REPLACE before any reset code runs.
    Revert — remove POP_REPLACE, frPopMode, the early return and the button.

  Not compiled here. Check on the bench: the tile and screen in each theme; F RESET leaves the rows
  unchanged; REPLACE BATTERY > CANCEL changes nothing; CONFIRM zeroes them; F RESET still resets.
```

## v1.4.0-35-M9N

```text
  The low-battery warning reworked: it informs, it never decides. Follows v1.3.0 (no shutdown).

  CHANGE 1 — the power source defaults to WIRED.
    WAS — prefs.getBool("bat_usb", false): a unit that had never been told ran as BATTERY and counted
      an estimate down from first power-on. On vehicle power that is the 2026-12-14 state.
    NOW — default true. WIRED counts nothing and warns about nothing. A unit with a stored choice
      keeps it. There is no first-run prompt: a unit moves between pack and vehicle power in service,
      so one answer at first boot is no more reliable than the default.
    Cost — a crew running on the pack must select BATTERY once (POWER > WIRED tile, or hold the
      battery readout) to get an estimate at all.
    Note — F RESET clears the stored key but not the value in RAM; the next save writes the current
      choice back. Unchanged by this build.
    Revert — restore the false default.

  CHANGE 2 — "still" must be confirmed by the receiver.
    WAS — moving = (rally.currentSpeed >= BAT_MOVING_MPH). The stall block zeroes rally.currentSpeed
      after GPS_STALL_MS with no epoch, so a tunnel, a canyon or an antenna fault made a moving car
      read as parked, and the panel could then open over the odometer at speed.
    NOW — in batBackstop(), under the mutex it already took:
        loc    = rally.locValid
        moving = loc && speed >= BAT_MOVING_MPH
        still  = loc && !moving
        confirmedStill = still for BAT_STILL_MS (5 min) without interruption
      Moving OR unknown restarts the clock. The panel arms only on confirmedStill and an open panel
      is hidden as soon as still is false. gpsTask is not touched.
    Basis — the unit's own accel timer (acc_step drops ARMED to IDLE on an invalid fix), the GPX
      decider (a stop is measured across fixes), cyd-gps (fix flag needs location.age() < 3000),
      ArduPilot AP_GPS (state wiped after GPS_TIMEOUT_MS) and gpsd's loggers all treat no data as
      unknown, never as stopped.
    Consequence — a unit with no fix (indoors, bench) never opens the panel. It still shows the badge.
    Revert — restore the one-line moving test and (!warnDue || moving).

  CHANGE 3 — LOW / EMPTY badge in the battery readout.
    WAS — at <= BAT_SHUTDOWN_PCT (5 %) the readout looked the same as at <= BAT_LOW_PCT (15 %): red
      glyph, red time. The only stronger signal was the panel.
    NOW — a solid red box, white montserrat_14 on two lines, replaces the glyph and the time:
        <= 5 %          LOW   / PLUG IN
        estimate at 0   EMPTY / PLUG IN
      Steady, not flashing. Independent of motion, touch and DISMISS. The red time at <= 15 % is
      unchanged, and the readout is still time only — there is no percentage on this screen.
    Geometry — 108 x 36 at screen x 369-476, y 80-115, not the box's full 126 px. In COLUMNS with the
      speed hidden TOTAL is centred in x 100-380; its widest value reaches about x 365 with its top
      near y 108, which a box from x 352 would clip. From x 369 it clears all four layouts. The
      digit-top figure is from font metrics, not measured on glass — check 100.00+ in COLUMNS with
      SHOW SPEED = NO.
    Revert — remove batBadge / batBadgeLbl / batBadgeCache and the block at the end of batRefresh().

  CHANGE 4 — the panel opens on a touch, never on absence.
    WAS — batWarnShow() after BAT_IDLE_MS (60 s) stationary AND untouched: evidence that nobody was
      there, which is when the 2026-12-14 countdown ran to an empty room.
    NOW — while the warning is due and the unit is confirmedStill, the panel is armed; batTouchPoll(),
      called from loop() after lv_task_handler(), opens it once a press that began after arming has
      been released. The tap does what it was for first; the panel lands on top of the result.
      DISMISS holds it off for BAT_POSTPONE_MS (15 min), then the next touch opens it again. WIRED
      answers it for good. BAT_IDLE_MS is removed.
    Also — the panel's first line follows the tier: "Estimated charge is low." at <= 5 %, "empty"
      only at zero (was "empty" at both).
    Revert — restore BAT_IDLE_MS and the idle test; remove batPanelArmed, batArmTouchMs,
      batTouchPoll() and its call in loop().

  CHANGE 5 — the estimate is saved every 15 s at the badge tier.
    WAS — 60 s at <= 15 %, 5 min above.
    NOW — BAT_SAVE_CRIT_MS 15000 at <= 5 %. Nothing shuts the unit down, so the pack's protection can
      cut power at any moment there. TOTAL / TRIP are saved by distance and are not affected.
    Revert — remove BAT_SAVE_CRIT_MS and the crit term.

  Not compiled here. Check on the bench: BATTERY + CHARGED, then run the estimate down (or lower
  BAT_CAPACITY_MAH for the test) to see the badge at 5 % and 0 %, the panel on the first touch after
  5 minutes parked with a fix, and no panel with the antenna unplugged.
```

## v1.3.4-35-M9N

```text
  BUG FIX 1 — CHARGED no longer changes the power source.
    WAS — the pop-up's CHARGED handler set the estimate full, set batKnown, AND set batUsb = false
      ("charged: back on battery"). Found on the bench 2026-12-16: BATTERY -> CHARGED -> the middle
      button then offered WIRED, i.e. the user had to undo a side effect CHARGED had applied.
    The worse direction — on WIRED, topping up the pack and pressing CHARGED silently switched the
      unit to BATTERY and started counting down while still on mains. That is the exact state behind
      the 2026-12-14 incident. v1.3.0 removed the shutdown, so the consequence is now a wrong estimate
      rather than a dark screen, but the button was still re-arming the state the rework removes.
    Cause — CHARGED folded two independent facts together: "the pack is full" (the battery) and "I am
      running on battery" (the power source). Each already has its own control.
    NOW — CHARGED sets the estimate full and batKnown, and leaves batUsb alone. On BATTERY it counts on
      from full, as before; on WIRED it counts nothing, and the estimate starts from full whenever the
      user switches to BATTERY. Both pop-up message branches now read "CHARGED: set the estimate to
      full", because that is now the whole of what it does.
    Scope — one assignment removed, two message strings. No change to the estimate model.
    Revert — restore batUsb = false in the CHARGED handler and the old message text.

  CHANGE 1 — the WIRED unification, finished.
    WAS — v1.3.3 CHANGE 1 renamed the state at four sites and missed two: the scr_main battery
      readout still printed "USB", and the pop-up's middle button was created with "USB" before
      batShowPopup() overwrote it.
    NOW — the pop-up button is created as "WIRED". The scr_main readout shows NO text when wired,
      only the USB glyph.
    Why the readout shows no word — that slot always carries a quantity (remaining time, or "--" when
      unknown) and the glyph beside it carries the mode. Wired has no quantity and the glyph already
      states the mode. "WIRED" would also not fit: 58.5 px in montserrat_16 against the 56 px between
      the text origin (x 4) and the glyph column (x 60), which is pinned to the HDOP LED column above.
      Every control that names the state in words says WIRED.
    Revert — restore snprintf(buf, sizeof(buf), "USB") and the "USB" initial label.
```

## v1.3.3-35-M9N

```text
  CHANGE 1 — the mains state is called WIRED, everywhere.
    WAS — one flag, batUsb, named three different ways: "HARDWIRED" on the POWER tile, "USB" on the
      scr_main pop-up's middle button, and "ON POWER" on the low-battery panel's button, with the
      panel text saying "already hardwired". "HARDWIRED" also overran its tile: the POWER grid moved
      to 102 px in v1.3.2 CHANGE 4, and nine characters do not fit where "CHARGED" at seven does.
    NOW — "WIRED" at all four sites, and the panel line reads "WIRED: already on mains."
    Why WIRED and not USB — the glyph already says USB, and in a car the unit is wired to vehicle
      power through an adapter rather than to a USB host, so WIRED describes the installation while
      USB describes only the connector. Five characters also clears the tile.
    Scope — four strings. No change to batUsb, to what any control does, or to the estimate.
    Revert — restore "HARDWIRED", "USB", "ON POWER" and the old panel line.
```

## v1.3.2-35-M9N

```text
  POWER screen corrections from the first run on hardware.

  BUG FIX 1 — the pop-ups open over whatever screen is showing.
    WAS — batPopBackdrop was created as a child of scr_main. A backdrop parented to a screen can
      only be drawn over THAT screen, so CHARGED on the POWER screen unhid a panel on a screen that
      was not showing: nothing appeared, and the pop-up was waiting on scr_main after BACK. Caught
      on video 2026-12-16. frPopBackdrop had the same parenting to scr_freset.
    NOW — both are children of lv_layer_top(), as the low-battery panel already was since
      v1.1.30-M9N-35 BUG FIX 3, and both keep their move_to_index(-1) so a later overlay on that
      layer cannot cover them.
    Scope — two lv_obj_create() parents and two comments. Nothing about when either pop-up is
      raised, what it says, or what its buttons do.
    Revert — parent batPopBackdrop to scr_main and frPopBackdrop to scr_freset.

  CHANGE 2 — F RESET and REBOOT are separate tiles on POWER.
    WAS — one F RST/RBT tile opening scr_freset, where the two actions were chosen. v1.3.0 inherited
      that tile wholesale from the menu.
    NOW — two tiles on row 2, each raising its own confirm directly: F RESET (ask_freset_cb, red, as
      its CONFIRM button) and REBOOT (reboot_freset_cb, amber, as its CONFIRM button). Only possible
      because BUG FIX 1 moved that pop-up to the top layer.
    Why — they are different actions with different consequences and one is irreversible; a shared
      tile made the caller choose twice, and it left row 2 holding a single tile off to the left
      while row 1 held two. Two tiles balance the row and name what each does.
    scr_freset is now built but never navigated to: open_power_cb calls childReady() on it so the
      confirm objects that buildFResetUI() creates exist. Retiring that screen is a separate job;
      leaving it costs nothing and keeps this revertible.
    Revert — restore the single ask-free tile pointing at open_freset_cb and drop the childReady().

  CHANGE 3 — POWER SOURCE reads BATTERY and carries a glyph that tracks the state.
    WAS — caption "HARDWIRED" / "ON BATTERY" with a fixed LV_SYMBOL_CHARGE bolt.
    NOW — "HARDWIRED" / "BATTERY", with LV_SYMBOL_USB on mains and LV_SYMBOL_BATTERY_2 on battery.
      The icon handle is kept in iconPwrSrc so powerRefresh() swaps both together.
    Why — the tile names a state, so it should read as one; "ON BATTERY" reads like an activity. The
      bolt is the PWR/RST menu tile's mark and said nothing about which source was set, and a full
      cell would have collided with the CHARGED tile beside it, so the part-filled cell is used.
    Revert — restore the two strings and the fixed bolt.

  CHANGE 4 — POWER uses the house 4-across tile grid.
    WAS — a tile size of its own: two 132 px tiles per row, centred at x 102 / 246, over two rows.
    NOW — 102 x 107 at HGAP 10 from x 21 (4*102 + 3*10 = 438, 21 px margins), one row of four:
      POWER SOURCE, CHARGED, F RESET, REBOOT.
    Why — MENU and DISPLAY both already use that grid, and the 4.3" DISPLAY was given the same shape
      in v1.0.33-DD43-M9N, so POWER was the only screen with its own metric. It also puts every
      POWER action at the tap size the crew already use on MENU.
    SERVICE LIFE takes the first slot of row 2 in a later revision, which is how MENU fills its own
      second row; nothing has to move when it lands.
    Scope — the geometry block and the x of two tiles. No change to what any tile does.
    Revert — restore TW 132 with PX0 102 / PX1 246 and put F RESET and REBOOT back on PY1.
```

## v1.3.1-35-M9N

```text
  The rides list stops claiming a file is recording after LOGGING has been switched off.

  BUG FIX 1 — /api/files reports logon, and the RIDES tab reads it.
    WAS — the payload began {"rec":"<path>","files":[ , built from gpxFileOpen alone. gpxLoggingSet()
      clears gpxLogWanted and gpxLogOn but deliberately does NOT close the open file, so gpxFileOpen
      stayed true and the web UI went on showing the REC tag and the word "recording" after LOGGING
      had been switched off on the unit. The GPX LOG screen itself was right the whole time — it
      renders gpxLogOn ? "REC %lu" : "LOG OFF" — so the screen read LOG OFF while the phone read
      recording. Two sources, one of which did not know about the flag.
    Nothing was ever written in that state: gpxLoggerFix() returns early while gpxLogOn is false. The
      fault was purely in what the page was told, but it misled in the dangerous direction — a user
      would reasonably believe the ride was still being captured.
    NOW — the payload is {"rec":"<path>","logon":<bool>,"files":[ . The rides list badges REC and
      "recording" only when logon is true, and PAUSED / "logging off" when it is false.
    Why logon was added rather than gating "rec" on it — "rec" also tells the page which file is
      open, and that is what disables its DEL button. Suppressing it would have offered a delete on
      the file in use. The server-side guard would still have refused, but the UI should not ask.
    Note — /api/status already carried logon and the STATUS tab already read it correctly
      ("Logging: off"). Adding it to /api/files as well means the rides list does not depend on a
      status poll having landed first.
    Scope — one snprintf in gpxHandleFiles(), three expressions in web/index.html, and web_index.h
      regenerated by tools/make_web.py (45,252 bytes of HTML, 17,758 gzipped; was 45,187 / 17,722).
      No change to when a file opens or closes, to the logging flag, or to the delete guard.
    Revert — restore the two-field snprintf and the three plain expressions, then re-run make_web.py.

  CHANGE 2 — StageTrigger: ARMED shows 00:00.0 and IDLE shows --:--.- (they were the other way round).
    WAS — v1.2.0 CHANGE 2 put "--:--.-" on ARMED and "00:00.0" on IDLE, following the brief's
      suggestion that a placeholder separates an armed stopwatch from a running one.
    NOW — swapped. Every dedicated rally timer checked sits at ZERO while armed and auto-starts from
      there. Brantz is explicit that Auto Start happens "only if the stopwatch is at zero", so on
      that unit zero IS the armed state and there is no placeholder at all; Monit's Special Stage
      Recorder clears the counters and arms in one act.
    Why not simply adopt zero for both — Altura has a state those units do not. IDLE exists so that
      leaving a finish control does not re-arm and time the transit out (Brantz by contrast
      deliberately re-zeroes and restarts to time the next section). With two non-running states,
      only one should look ready: zero now means ready to count, and the placeholder moves to IDLE
      where "nothing staged" is what it means.
    Unchanged — entry still arms immediately on the 2 s hold, which is what all three do; only the
      two strings moved. No change to the state machine, the trigger, or the timer lifecycle.
    Revert — put "00:00.0" back on ST_IDLE and "--:--.-" back on ST_ARMED.

  CHANGE 3 — a TRIP reset starts a new GPX file too (TOTAL already did).
    WAS — only clearOdo_cb (TOTAL) and F RESET called gpxLoggerNewFile(), from v1.0.48-M9N-35
      CHANGE 1. clearInt_cb (TRIP) called gpxLoggerTripMark() alone, which breaks the track into a
      new <trkseg> and marks the next written point GPX_F_TRIP0, but left the file open.
    NOW — clearInt_cb requests a new file as well, immediately after the mark.
    Why — in stage rally TOTAL accumulates across a leg of several stages, and TRIP is zeroed at each
      stage start line to measure that stage. So TRIP is the per-stage boundary and TOTAL the
      per-leg one, and both are genuine file boundaries. cyd-gps, which shares this lazy-open
      design, wires its only gpx_log_new_track() call to on_reset_trip for the same reason, and its
      delete guard even reads "file is being written (reset the trip to close it first)".
    The TRIP0 mark is kept, not replaced — gpx_decide_mark_trip() sets trip_pending and seg_pending
      on gpxDec, and the gpxNewFileReq path touches only the pending buffers and gpxStemSet, never
      gpxDec. The flags outlive the file change, so the first point of the NEW file still carries
      GPX_F_TRIP0 and opens its first segment.
    Both at once is harmless — gpxNewFileReq is a latch, not a queue. Two calls before the writer
      services it collapse into one; two with a service pass between close a file that lazy-open
      never created. No empty files either way.
    Context — general-purpose loggers pair an automatic gap split with an explicit manual one
      (gpsd's gpxlogger and gpxloggerd both start a new track after a fix-gap timeout; Garmin
      exposes a manual Split). Altura's long-stop split is the automatic half and the resets are
      now the manual half on both counters.
    Scope — one call in clearInt_cb. No change to the mark, the decider, the writer or the odometer.
    Revert — delete the gpxLoggerNewFile() call from clearInt_cb.

  For reference, what actually ends a GPX file — unchanged by this fix: a TOTAL reset (or F RESET)
    via gpxLoggerNewFile(); a long stop, where the decider's MOVING -> STOPPED marks a split and the
    file ends inside that buffer; or card full, card removed, or a write error. Switching LOGGING
    off is not one of them, which is why the file stays open and why this fix was needed.
```

## v1.3.0-35-M9N

```text
  The battery estimate can no longer switch the unit off, and POWER becomes a screen.
  Step 1 of the power-mode rework recorded in PLAN.md and in the battery design doc.

  CHANGE 1 — automatic shutdown retired; the low-battery panel warns and nothing more.
    WAS — batBackstop() armed on !batUsb && batKnown && !batHold && SoC <= BAT_SHUTDOWN_PCT, showed
      a BAT_WARN_SEC (30 s) countdown once the unit had been stationary and untouched for
      BAT_IDLE_MS, then called batShutdown(): save, bat_bs breadcrumb, TFT_BL low and pin-held, GPS
      to backup, esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL), esp_deep_sleep_start().
      Deliberately unwakeable, recoverable only by cycling power.
    Incident — 2026-12-14, a bench unit on USB power left in BATTERY mode ran the modelled estimate
      down overnight, counted down to an empty room and slept. It was indistinguishable from dead.
    Cause — the estimate is an open-loop integrator over fixed BAT_I_* constants. There is no ADC
      and no sense line in either sketch, and the 4.3" schematic shows VBUS, BAT+, VIN and VIN2
      reach no GPIO, so USB cannot be detected and the integrator can never be contradicted. It
      only ever falls. A guess must not be allowed to terminate anything.
    NOW — warnDue replaces armed, the countdown branch is gone and batShutdown() is deleted
      outright rather than left dormant. The panel appears on the same condition as before, is
      static, and is cleared by DISMISS (BAT_POSTPONE_MS) or ON POWER (sets batUsb).
    Why no replacement SHUT DOWN control — the unit has a physical power button. Deep sleep was
      only ever the firmware impersonating a button the user had not pressed, in a state they had
      no reason to suspect. Both former justifications are also gone: over-discharge is handled by
      the pack's own protection PCB, which is hardware where this is a guess, and state is covered
      by the periodic saves.
    Guards kept unchanged because they were already right — batKnown means a unit never told it was
      CHARGED has no baseline and so warns about nothing, and the moving test hides the panel
      rather than raising it at speed.
    Clear-on-resolve — CHARGED resets batUsedMah and ON POWER sets batUsb; either makes warnDue
      false on the next tick, which lands in the hide branch. POWER SOURCE additionally calls
      batWarnHide() directly so it does not wait out the postpone.
    Wording — "Shutting down in %lu s / CANCEL: 15 more minutes / USB: running hardwired" became
      "Estimated charge is empty. / Connect power to this unit. / ON POWER: already hardwired.",
      and the buttons are DISMISS and ON POWER. The old text named internal mode flags and left the
      reader to translate them, which is useless for a decision taken in seconds.
    Also removed — BAT_WARN_SEC and batWarnEndMs, both unused once nothing expires. The boot-time
      read of bat_bs is deliberately KEPT: a fielded unit may carry the flag from an earlier build,
      and that path reports it once and clears it.
    Scope — batBackstop(), batWarnText(), batWarnShow() and the two panel buttons. No change to the
      estimate itself, the indicator, the scr_main pop-up, the save cadence, GPS, odometer or GPX.
    Revert — restore batShutdown() and the countdown branch from v1.2.0.

  CHANGE 2 — POWER screen; F RESET and REBOOT move inside it.
    WAS — the menu grid was full at eight tiles (GENERAL, GPS, CLOCK, TIMER / DISPLAY, BUTTON,
      GPX LOG, F RST/RBT), and there was no POWER screen at all: the battery controls were only the
      scr_main pop-up. The in-code comment describing the grid as 3 x 2 was already stale.
    NOW — the F RST/RBT slot carries PWR/RST, keeping its red styling and taking LV_SYMBOL_CHARGE
      (FontAwesome's bolt, already in LVGL's built-in symbol set, so no new font file). It opens
      scr_power: POWER SOURCE and CHARGED on row 1, F RST/RBT on row 2, both rows centred at
      x 102 / 246. Row 1 takes a third tile (SERVICE LIFE) in a later revision; centring now means
      no empty slot sits there in the meantime.
    POWER SOURCE writes the same batUsb flag the scr_main pop-up writes, so the two mirror with no
      second piece of state, and its caption reads the current value (HARDWIRED / ON BATTERY).
      CHARGED opens that same pop-up rather than duplicating its confirm.
    No SHUT DOWN tile — see CHANGE 1.
    Scope — new screen, altScrId id 15, applyTheme block, and the child-rebuild list so a theme or
      font change rebuilds it with the rest. The menu tile handles were renamed tileFreset ->
      tilePower (and icon/cap likewise); they are the same objects with a new destination.
      scr_freset itself is untouched and still owns its own confirm pop-up.
    Revert — point the tile back at open_freset_cb, restore LV_SYMBOL_WARNING and "F RST/RBT", and
      drop scr_power with its four registrations.

  NOT DONE HERE — banner tiers, touch-to-open panel, sticky motion and the first-run POWER SOURCE
    prompt are step 2 and stay batched into one later revision, since each pulls a manual rebuild.
    Battery service life is step 3. The 4.3" needs all of this mirrored; see PLAN.md.
```

## v1.2.0-35-M9N

```text
  StageTrigger: the clock pill becomes a stage stopwatch with GPS AutoStart.
  Minor version bump, not a patch — this is a new operating mode, not a fix.

  CHANGE 1 — StageTrigger state, and the HOLD flash constants it shares.
    NEW — StMode { ST_OFF, ST_IDLE, ST_ARMED, ST_RUNNING, ST_PAUSED }, plus stStartMs,
      stElapsedMs and stSeenStopped, all volatile because gpsTask (core 0) and the LVGL task
      (core 1) both touch them. Each is a naturally aligned 8- or 32-bit scalar so access is
      atomic on this part; there is no composite needing a mutex. gpsTask writes stMode in
      exactly one place (ARMED -> RUNNING) and the UI never writes it while ARMED, because a
      tap there is ignored — so the two writers cannot contend.
    ALSO — the HOLD flash period and red are now BLINK_PERIOD_MS (500) and BLINK_RED
      (0xFF2200), replacing literals at the two hold_blink sites. StageTrigger's paused flash
      uses the same two constants, so it is the same behaviour rather than a second one.
    Revert — remove the state block and put the literals back.

  CHANGE 2 — the pill becomes interactive, and renders StageTrigger.
    WAS — lblClock was a plain lv_label: no LV_OBJ_FLAG_CLICKABLE, no callbacks. It could not
      receive touch at all, so there is no prior behaviour to preserve.
    NOW — CLICKABLE, with LV_EVENT_SHORT_CLICKED and LV_EVENT_LONG_PRESSED. SHORT_CLICKED and
      not CLICKED: CLICKED also fires on release after a long press, so entering or leaving
      StageTrigger would be followed immediately by a phantom tap. The 2 s hold is the existing
      global lv_indev_set_long_press_time(indev, 2000) that the TRIP/TOTAL adjust controls
      already use; no new constant, and TRIP/TOTAL are untouched.
    State machine — OFF +hold -> ARMED; ARMED tap ignored, motion gate -> RUNNING; RUNNING tap
      -> PAUSED; PAUSED tap -> IDLE; IDLE tap -> ARMED; any StageTrigger state +hold -> OFF.
    Why IDLE exists — the brief had the reset tap re-arm. Every dedicated rally timer surveyed
      resets to a stopped, disarmed watch and treats arming as a deliberate act at the start
      line: Brantz Rally Timer V2 (RESET returns the top display to current time and the
      stopwatch to 00.00), Monit G-Series+ (a switch input clears the trips and arms at the
      start line, then AutoStart fires on motion), Terratrip (auto-restart exists only as a
      distinct regularity mode). Re-arming on reset would quietly time the transit out of the
      finish control, so the pill would read transit time at the next start line.
    Display — MM:SS.S, clamped at 99:59.9 rather than rolled over, since a wrapped stage time
      reading 00:0x is worse than one that visibly pegs. "--:--.-" armed, "00:00.0" idle.
      FONT_SEGMENT7_32 covers ASCII 32-127, so the decimal point needs no font work, and its
      digits are monospaced, so the elapsed figure cannot jitter.
    Indicator — the pill carried border_width 0, so the border is free and costs no layout:
      2 px t.btn idle, 3 px t.gps armed, 3 px t.fg running, 3 px flashing BLINK_RED paused.
      All theme-derived, so contrast holds across every theme; applyTheme() now calls
      stApplyPillStyle() so a theme change re-derives the border with everything else.
    Tenths — a 100 ms lv_timer created on RUNNING and deleted on leaving it, the same
      conditional-timer pattern holdBlinkTimer / gpsBlinkTimer / satsBlinkTimer already use.
      ui_update() runs at 200 ms, which would visibly skip tenths; raising it globally would
      tax every screen for one field.
    Threading — gpsTask never calls an lv_* function. It latches the state only; ui_update()
      notices and creates or deletes the tick timer on its own thread. Worst case the first
      tenths repaint waits one 200 ms tick, and no elapsed time is lost because the elapsed is
      measured from stStartMs rather than accumulated.
    HOLD — the pill freezes with the rest of the display, and the stopwatch keeps counting
      underneath for the same reason. Exiting StageTrigger during HOLD forces one pill repaint,
      because ui_update() skips lblClock entirely while holdDisplay is set and the stopwatch
      value would otherwise stay frozen on the pill after the mode had gone. A paused flash
      keeps running under HOLD: it is a state indicator, not data.
    Revert — drop the CLICKABLE flag, the two callbacks, the stApplyPillStyle() call in
      applyTheme(), the lifecycle block in ui_update(), and restore the unconditional
      if (!holdDisplay) lv_label_set_text(lblClock, timeBuf).

  CHANGE 3 — AutoStart, observed at the odometer's own motion gate.
    NEW — at the gate in gpsTask: stGate = lastLocOK && currentSpeedMph > cfgMinSpdMph. When it
      is false, stSeenStopped is set; when it is true and the mode is ARMED and stSeenStopped,
      stStartMs is latched and the mode becomes RUNNING.
    Read-only — nothing in the distance path is altered. No new motion algorithm, no duplicated
      speed test: the same comparison, at the same place, on the same variables.
    Deliberately WITHOUT the rally.hdop < GPS_MAX_HDOP_ODO term the distance gate carries. HDOP
      describes position geometry, which a stopwatch does not use. Failing it costs the
      odometer one 40 ms step; it would cost the stopwatch the entire start. Under tree cover
      at a forest stage start, HDOP above 3.5 is ordinary, and the clock would simply never
      begin with nothing on screen to explain it. Speed comes from Doppler and holds up when
      geometry does not, and it already has its own quality gate: this block only runs when
      spdTrust held, i.e. sAcc <= GPS_MAX_SACC_MPH.
    stSeenStopped — the armed-while-already-moving guard. Without it, arming during a transit
      starts the clock on the next epoch, and since taps are ignored in ARMED the only way out
      would be to hold out and back in while stopped. One sub-threshold epoch since arming is
      required, which makes ARMED mean genuinely waiting.
    Known characteristics, documented rather than fixed:
      - the start threshold is cfgMinSpdMph, the user-configurable MIN SPEED (0.5-5.0 mph). A
        high setting delays the stage start by roughly the time taken to reach it. Keep it low.
      - the clock starts when the threshold is EXCEEDED, not when the car first moves, so there
        is a consistent late bias of the 0-to-threshold acceleration time plus one epoch. It is
        consistent rather than random, so stage-to-stage comparisons stay fair.
    Revert — delete the braced stGate block. Nothing else depends on it.
```

## v1.1.39-35-M9N

```text
  The clock adjustment arrows now line up with the time segments they control, under every font.
  Brief item 6, held back from v1.1.38 so it can be reverted on its own.

  CHANGE 1 — scr_clock: the time is three fixed-width labels, not one centred label.
    WAS — lblClockBig, a single 480 x 78 label at x 0 holding "HH:MM:SS" with LV_TEXT_ALIGN_CENTER.
      The arrow columns are fixed at CX = { 45, 185, 325 }, i.e. centres of 100 / 240 / 380, but the
      position of each digit pair inside a centred string follows the selected font's metrics, and
      f56 is user-selectable. Under montserrat_56 the pairs centre near 162 / 240 / 318: MM lined up
      and HH and SS sat roughly 60 px out, and the error changed with every font choice.
    NOW — lblClockSeg[3] (110 x 78, centred, one per arrow column at CX[i]) and lblClockColon[2]
      (34 x 78 at CX[i] + 110 - 2). Each pair is centred in its own fixed box, so alignment holds for
      every font and every theme.
    Why the text moved and not the arrows — the digit pairs are only 78 px apart, so three arrow
      buttons could only centre on them by shrinking from 110 px to about 76 px. They are 110 px to
      stay usable with gloves in a moving car, so that was the wrong side to give way on.
    Sizing — from the glyph tables of the eight selectable 56 px faces. Widest digit advance is
      45.7 px (dseg7_56, dseg14_56), so a pair is at most 91.4 px inside a 110 px box, clearing
      9.3 px each side. Widest ':' is 30.2 px (sharetechmono_56), hence 34 px separators. At those
      extremes a pair ends at x 145.7 and its separator starts at 154.9, 9.2 px clear. The separator
      boxes overlap the segment boxes by 2 px, which is harmless — labels draw transparently and the
      glyphs sit well inside.
    Coupling — the segment labels are positioned from CX, the same array the arrow buttons use, so
      moving a column moves both. Nothing can drift.
    Scope — five sites: the declaration, the theme colour applier, the font applier, buildClockUI()
      and the per-tick text update, which now splits timeBuf across the three labels. Both branches
      that build timeBuf produce exactly 8 characters (tod is reduced modulo 86400, so %02d never
      widens), and the update is guarded by a strlen check that skips rather than over-reads. The
      footCache / clkBuildGen footer path, the arrows, hold-repeat, pendingClkOff preview,
      btnClockConfirm and the offset logic are all untouched. Comments naming lblClockBig were
      updated to lblClockSeg[].
    Revert — restore the single lblClockBig at 480 x 78, x 0, LV_TEXT_ALIGN_CENTER, the four
      collapsed call sites and lv_label_set_text(lblClockBig, timeBuf).

  CHANGE 2 — scr_clock footer: seven fixed-position labels, not one. Finishes v1.1.38 CHANGE 3.
    WAS — one label, left-aligned at x 92 since v1.1.38 CHANGE 3. That pinned the start of the
      string and nothing else. Confirmed on the bench video of 2026-12-16: "GPS UTC" held still
      while the bullet and the whole offset field slid about once a second.
    Cause — lv_font_montserrat_16 is proportional, and its digits differ far more than expected:
      '1' advances 5.94 px against 10.69 px for '0' (':' is 3.62 px). The eight-character time
      field therefore ranges from 42.88 px for "11:11:11" to 68.38 px, a 25 px swing, and inside a
      single label every glyph after the time inherits all of it. No format string could fix that;
      v1.1.38 CHANGE 3 removed the symptom at the left edge only.
    NOW — lblClockFootPre (static "GPS UTC", 76 px at x 77), lblClockFootSeg[3] (22 px centred
      boxes at 153 / 181 / 209, widest pair "00" is 21.38 px), lblClockFootCol[2] (6 px at
      175 / 203), and lblClockFootTail ("bullet  offset +-hh:mm:ss", left-aligned at x 241, width
      239). Every glyph position on the line is now fixed. The tail's own width still varies with
      its digits, but nothing follows it, so nothing moves.
    Geometry — all from the real montserrat_16 advances, not estimates. The line spans x 77 to
      about 403, centred on 240 as the original centred label was.
    Scope — the footer only: declaration, theme colour applier, buildClockUI() and the footer
      branch of the tick. Each field is still written only when its own text changes, as the single
      label was, and the clkBuildGen invalidation now clears both caches. Text content, the
      btnClockConfirm enable/disable and the offset logic are unchanged.
    Revert — restore the single lblClockFoot per v1.1.38 CHANGE 3 and the combined snprintf.

  CHANGE 3 — the menu version line drops the "Altura " prefix and the EXPERIMENTAL marker.
    WAS — "Altura " FIRMWARE_VERSION, and "Altura " FIRMWARE_VERSION " EXPERIMENTAL" on the GPX
      logger build, so the menu read "Altura v1.1.38-35-M9N-GPX EXPERIMENTAL".
    NOW — FIRMWARE_VERSION on both, so the menu reads "v1.1.39-35-M9N-GPX". The prefix goes to
      match the 4.3" from v1.0.38-43-M9N CHANGE 4; EXPERIMENTAL goes because the logger build is
      no longer experimental. The -GPX suffix on FIRMWARE_VERSION still identifies the build.
    Note — with EXPERIMENTAL gone, the ALTURA_GPX_LOGGER branch and the #else branch now define
      MENU_VERSION_TEXT identically. Left in place rather than collapsed, so the logger build keeps
      somewhere to diverge.
    Scope — the two non-Argonaut branches of the #ifdef. ALTURA_ARGONAUT still defines
      "Argonaut " FIRMWARE_VERSION_BASE and is untouched. The RICHO build takes the #else branch
      and so also loses the prefix, keeping its -RICHO suffix from FIRMWARE_VERSION.
    Revert — restore "Altura " in front of FIRMWARE_VERSION in both branches.
```

## v1.1.38-35-M9N

```text
  Four menu / screen refinements from the 3.5" adjustments brief, plus the new version scheme.
  Items 2 and 3 of that brief produced no code change; see the notes at the end.

  CHANGE 1 — GENERAL row 4 is labelled TOTAL PRESS TIME.
    WAS — ROWS[4] = "TOTAL HOLD".   NOW — "TOTAL PRESS TIME".
    Scope — label text only. cfgHoldTot / pendHoldTot, genHoldLabel(), genTotMinus / genTotPlus and the
      clear-fill timing are untouched. The label is at x 15 with a 260 px width; 16 characters need
      roughly 145 px, so nothing wraps.
    Revert — restore "TOTAL HOLD".

  CHANGE 2 — GENERAL row 5 is labelled TRIP PRESS TIME.
    WAS — ROWS[5] = "TRIP HOLD".   NOW — "TRIP PRESS TIME".
    Scope / Revert — as CHANGE 1, for cfgHoldTrip and clrIntFillTicks.

  CHANGE 3 — scr_clock footer no longer jitters.
    WAS — lblClockFoot was 480 wide at x 0 with LV_TEXT_ALIGN_CENTER, and the offset hours were
      printed with %ld. Centring re-positions the whole string whenever its rendered width changes,
      so both ends moved. Two things changed that width: the offset hour field between one and two
      digits, and — the cause of the once-a-second jitter actually reported — the time digits
      themselves. lv_font_montserrat_16 does not render digits at a uniform advance, so a fully
      %02u zero-padded clock still changes width as it ticks.
    NOW — the offset hours print as %02ld, making the string a constant 37 characters, and the label
      is LV_TEXT_ALIGN_LEFT at x 92 with a width of 388. Pinning the start of the string means no
      rendered-width change can move it, whatever the font metrics do.
    Scope — geometry and alignment of lblClockFoot plus one printf width. Text content, the footCache
      comparison, clkBuildGen invalidation and the btnClockConfirm enable/disable are unchanged.
    Note — x 92 was chosen so the constant-length string sits where centring used to place it. If it
      reads off-centre on the panel, move x; nothing else depends on the value.
    Revert — 480 wide at x 0, LV_TEXT_ALIGN_CENTER, and %ld on the offset hours.

  CHANGE 4 — SATS USD shows a (+n) suffix for SBAS and QZSS.
    WAS — the NAV-SAT switch counted gnssId 0 / 2 / 3 / 6 and dropped everything else into default:.
      SBAS (1) and QZSS (5) are enabled in CFG-SIGNAL and are used in the solution, so they were
      included in NAV-PVT numSV — the SATS USD figure — but appeared in no row. SATS USD could
      therefore exceed GPS/GAL + BDS/GLO with nothing on screen to account for the difference. The
      existing code comment already recorded the gap.
    NOW — gnssId 1 and 5 accumulate into ubxSatOth, propagated to rally.satOth at both snapshot sites
      and rendered as "14 (+2)". At n = 0 the suffix is suppressed, so the normal North American
      display is unchanged.
    Why this and not a new row — scr_gps is full: GPS_NUM_FIELDS 20 over GPS_NUM_ROWS 10 in two
      columns is exactly 20 slots. The suffix costs no slot.
    Scope — one counter, one switch arm, two snapshot assignments, one cell format. No change to
      navigation, odometer accumulation, the GPX writer or any CFG key. gnssId 4 is unused and 7
      (NavIC) is disabled in CFG-SIGNAL, so both remain in default:.
    Revert — drop ubxSatOth / rally.satOth and restore the single gpsCellFmt(GPS_ROW_SATS, "%d", sat).

  CHANGE 5 — version scheme v[VERSION]-[DISPLAY]-[GPS].
    WAS — v1.1.37-M9N-35.   NOW — v1.1.38-35-M9N, matching the 4.3" from v1.0.38-43-M9N.
    Scope — the header line and FIRMWARE_VERSION_BASE. The -RICHO / -ARGONAUT suffixes and
      MENU_VERSION_TEXT are unchanged on this build. Earlier changelog headings keep their names.
    Follow-up — the manual generator hardcodes FW_35 in content.py and still reads v1.1.35-M9N-35-GPX.
    Revert — restore "v1.1.37-M9N-35" in both places.

  NOT CHANGED — brief item 2, MIN GPS SPEED unit awareness.
    Already implemented. genRefresh() sets lblGenRow[6] from pendSpdUnit, and genMinSpdTenths() /
    genMinSpdSet() convert through genSpdFac(). The SPEED UNITS toggle sets pendSpdUnit and falls
    through to genRefresh(), so label and value both already follow the setting. The literal in
    ROWS[6] is only the build-time placeholder. No edit made.

  NOT CHANGED — brief item 3, PDOP / VDOP / QZSS rows on scr_gps.
    Recommendation was to add none. pDOP (+6) and vDOP (+10) are free to read from the NAV-DOP frame
    already parsed for hDOP (+12), but H ACC already gives a direct accuracy figure in metres rather
    than a geometry proxy, VDOP describes an axis this product does not use, and a QZSS row reads
    zero in North America. The grid is also exactly full. CHANGE 4 addresses the real diagnostic gap
    the item was pointing at.

  DEFERRED — brief item 6, scr_clock arrow alignment. Its own revision; see v1.1.39.
```

## v1.1.37-M9N-35

```text
  Warm boots stop wasting a probe timeout on a baud the module is not using.

  CHANGE 1 — baud probe order reversed: 115200 is tried before 38400.
    WAS — probeBauds[] = { 38400, 115200, 9600 }, probed in order at 700 ms each. The ordering dated
      from before v1.0.91-M9N-35, when VALSETs were written to the RAM layer only and the module
      genuinely did return to its 38400 power-up default on every power cycle.
    NOW — probeBauds[] = { 115200, 38400, 9600 }. Since v1.0.91-M9N-35 the VALSETs go to RAM + BBR, so
      a module whose V_BCKP has backup power retains 115200 across a power cycle. Confirmed on the
      bench 2026-12-15: the module was unplugged from the unit, moved to a USB adapter and came up in
      u-center at 115200 with CFG-RATE MEAS 40 ms — factory defaults are 38400 and 1000 ms, so BBR
      survived full power removal on this board. Under the old order every normal boot therefore spent
      a full 700 ms gpsProbe() timeout failing at 38400 before finding the module at 115200.
    Scope — gpsConfigure() only, which is the boot probe and the GPS_RECOVER_MS re-probe. No change to
      what is configured, to any CFG key, to the message set or rates, to the link sentences, to the
      GPX format or to the serial command set. The 115200 CFG-UART1-BAUDRATE write still goes out at
      whichever rate was found, and still at all three rates when none was. The ALTURA_GPS_DIAG text
      was reordered to match the new probe order; it is diagnostic output only.
    Effect — roughly 700 ms off the GPS acquisition path on a warm boot, and the same 700 ms off each
      recovery re-probe. A genuinely cold module (backup drained, or never configured) now pays the
      700 ms it used to save, which is the rarer case.
    Revert — restore probeBauds[] to { 38400, 115200, 9600 } and the diag string to "38400 / 115200 /
      9600". Nothing else depends on the order.
```

## v1.1.36-M9N-35

```text
  A receiver that never speaks is no longer dead for the whole power cycle.

  Found on 2026-12-13/14 while debugging a NEO-M9N that was silent on IO25. The module turned out to be
  the fault, but the hunt exposed a firmware hole that would have hidden a working module behind a late
  boot.

  BUG FIX 1 — the GPS recovery re-probe can arm before the first epoch.
    WAS — the recovery ran only `if (gpsStalled && ...)`. gpsStalled is set in one place, and that block
      requires gpsSeen; gpsSeen only becomes true when an epoch arrives. So for a module that had NEVER
      spoken, gpsSeen stayed false, gpsStalled never became true, and the GPS_RECOVER_MS re-probe never
      ran. The single gpsConfigure(true) in setup() — three rates x 700 ms, a window of roughly t=0.3 s
      to t=2.4 s after power-on — was the only probe for the entire power cycle. A receiver that boots a
      moment later than the ESP32, or a connector that seats on the second try, was dead until someone
      power-cycled the unit, with nothing on screen but CFG FAIL and no R count to say it had tried again.
      Confirmed in the field logs of 2026-12-13: two boots, "nothing heard at 38400 / 115200 / 9600",
      and not one "[GPS] no data for N s" line afterwards.
    NOW — the condition is `if ((gpsStalled || !gpsSeen) && ...)`. A unit that has heard nothing since
      boot re-probes every GPS_RECOVER_MS (10 s) until something answers, exactly as a unit that has lost
      a module it previously had.
    Why this cannot fire on a receiver that is merely acquiring — lastSetMs and gpsSeen are both set on
      EVERY epoch, together, before the no-location path. They track "the module talked", not "the module
      has a fix". A module that is streaming while it cold-starts keeps lastSetMs fresh, so the elapsed
      test never reaches GPS_RECOVER_MS. Verified on the bench at 25 Hz with no fix: epochs arriving,
      gpsSeen true, zero recoveries.
    Deliberately unchanged — the stall block above still requires gpsSeen. That block clears the speed,
      satellites, hDOP, fix type and clock so the screen stops showing stale values, and there is nothing
      stale to clear before the first epoch. Only the re-probe arms early; the display path is untouched.
    Known consequence — a unit with no receiver attached at all now re-probes every 10 s for as long as
      it is on, instead of giving up after boot. On a build with ALTURA_GPS_DIAG that is a block of
      diagnostic text down UART0 each time, which the 4.3" link shares. The existing post-fix recovery
      already behaved this way; this only widens when it applies.
    Scope — one condition, one comment.
    Revert — drop "|| !gpsSeen" from the recovery condition.
```

## v1.1.35-M9N-35

```text
  The REJECTS cell gains a fourth figure so the two bounds added in v1.1.34 can be told apart
  from the step test they were folded into.

  CHANGE 1 — split the speed-bound rejections out of REJ SAN into their own counter.
    WAS — a rejection by GPS_MAX_SPEED_MPH or GPS_MAX_SACC_MPH incremented
      rally.sanityRejections, the same counter as a rejection by GPS_SPEED_SANITY_MPH. The GPS
      screen showed step / sanity / blackout, so a climbing second figure could mean the step
      from the reference was too large, the speed was over 200 mph, or sAcc was over 10 mph —
      three different faults, one number. ARC-UM-01 called the second figure "sanity", which had
      been accurate until v1.1.34 widened what it counted.
    NOW — rally.speedBoundRejections counts the two new bounds; rally.sanityRejections counts the
      step test alone, as it did up to v1.1.33. The cell reads step / sanity / blackout /
      speed-bound. The split is decided by !spdTrust, which is already in scope at the rejection
      branch and is exactly the condition that distinguishes them.
    Why appended and not placed beside the sanity count — step / sanity / blackout is the order
      printed in ARC-UM-01 and the order the driver has learned. Appending leaves the first three
      positions where they are.
    Why one counter for two bounds and not two — both mean "this fix's own speed is not
      trustworthy", and S ACC sits four rows up in the same column, so the cause is one glance
      away. A fifth figure would buy nothing the screen does not already show.
    Fit — the value cell is 120 px with pad_left 8 and pad_right 4, leaving 108 px of
      Montserrat 16. "0/0/0" is about 37 px, "0/0/0/0" about 51 px, "99/99/99/99" about 87 px.
      Only four-digit counts on all four figures would overflow.
    Deliberately unchanged — the amber and red bands on the row still come from the step and
      sanity counts only (the worse of the two, v1.1.0 CHANGE 1). A speed-bound rejection is
      information, not a fault: on a clean receiver the fourth figure can climb under canopy
      without the row claiming something is wrong. The run counter, the GPS_SANITY_RESEED_RUN
      reseed, the catch-up disarm and the max-speed candidate reset also treat both kinds alike,
      because either kind means the fix was not usable.
    Side effect — REJ SAN counts read on a v1.1.34 unit are not comparable with v1.1.35 counts
      from the same conditions: v1.1.34 totals include speed-bound rejections, v1.1.35 does not.
    Scope — one uint32_t in the rally struct, two reset sites, one snapshot, a two-line if/else
      at the rejection branch, and one more %lu in the REJECTS cell. Manual: two passages in
      content.py.
    Revert — delete the field, the two resets, the snapshot and the if/else (restoring the bare
      rally.sanityRejections++), and drop the fourth %lu and its argument.
```

## v1.1.34-M9N-35

```text
  The sanity gate judges a fix on its own terms as well as against the last accepted one. From a
  review of what ArduPilot, PX4 and u-blox do that this firmware did not; the rest of that review
  came back already covered (gnssFixOK, fixType, flags3 invalidLlh, hAcc, sAcc, MON-RF jamming,
  diffSoln, dynamic model with ACK and readback, VALSET to RAM + BBR, stall detection, the
  GPS_RECOVER_MS re-probe, the step cap, the hDOP gate, the three-fix max-speed confirmation and
  a 4 kB RX buffer).

  CHANGE 1 — an absolute speed ceiling and a speed-accuracy bound.
    WAS — GPS_SPEED_SANITY_MPH asks only how far this fix is from the last ACCEPTED one. Nothing
      asked whether the speed was possible at all, and nothing read sAcc, the receiver's own
      estimate of how wrong its speed may be, even though the GPS screen has displayed it with
      colour bands since v1.0.10. v1.0.20's reseed stopped the gate latching, but a run of spikes
      that each clear the 25 mph step still walks prevSpeedMph up with them, and v1.0.18's seeding
      would take its reference from whatever the first fix after a reseed happened to be —
      including a spike.
    NOW — spdTrust is computed before the reference is consulted:
        currentSpeedMph <= GPS_MAX_SPEED_MPH (200) and, when the fix has a location,
        ubxSAccMph <= GPS_MAX_SACC_MPH (10).
      It is required both to seed the reference and to accept a fix, so neither an impossible
      speed nor one the receiver distrusts can become the reference. The ratchet is closed, not
      just the latch.
    Why 200 mph — with CFG-NAVSPG-DYNMODEL = 4 (automotive) the M9N applies its own "altitude and
      velocity" sanity check at 100 m/s = 223.7 mph, so this sits just under the receiver's own
      bound. It covers the window where that bound is not in force: the power-up default is
      Portable, whose limit is 310 m/s = 694 mph and would pass a 300 mph multipath spike. The
      window is bounded — VALSETs go to RAM + BBR (v1.0.91 CHANGE 1) and gpsConfigure() re-runs
      after GPS_RECOVER_MS of silence — but it is not zero, and it is the window the M8 field
      failure of 2026-12-12 fell into: that firmware wrote CFG-NAV5 to RAM only, so a module
      brownout reverted it to Portable and made the reported 300+ mph readings possible.
    Why 10 mph of sAcc — deliberately loose: twice the GPS screen's red band and about nine times
      the 0.5 m/s PX4 requires before it will fly on a fix. It cannot fire on a usable fix, so it
      cannot stop the odometer under tree cover, where GPS_MAX_HDOP_ODO (3.5) already governs
      accumulation. Tighten it only with field data from a real event.
    Side effect, deliberate — NaN fails both comparisons, so a NaN speed can no longer be
      accepted or seeded. Before, it failed the relative test and was rejected, which gave the
      same outcome by accident.
    Scope — two #defines beside GPS_SPEED_SANITY_MPH, one const bool, and spdTrust added to the
      seeding condition and the gate condition.
    Revert — remove the two #defines, the spdTrust line, and the two uses of it.

  Logic audit of the result, by state:
    - normal driving, trusted fix: unchanged, accepted.
    - first fix after boot, trusted: seeds, then passes trivially. Unchanged.
    - first fix after boot is a spike: no longer seeds (v1.1.33 did), rejected; the next trusted
      fix seeds and is accepted.
    - 60 mph then a 300 mph spike: rejected on the ceiling, reference stays 60, the next real fix
      is accepted and clears the run. No ratchet.
    - five spikes in a row: the reseed fires, and because seeding now needs spdTrust the sixth
      spike cannot become the new reference. v1.1.33 would have seeded from it and then rejected
      every real fix until the next reseed — a thrash rather than a latch, but wrong.
    - sustained sAcc of 6 mph (tree cover): under the bound, normal operation, no regression.
    - sustained sAcc above 10 mph: every fix rejected and the odometer holds, which is what
      GPS_MAX_HDOP_ODO already does in the same conditions; on recovery the reseed re-anchors
      without charging the gap as distance.
    - fix.valid.location false: cannot reach the gate (the no-location path continues earlier);
      the guard keeps sAcc from being read when it does not belong to this fix.
    Checked clean — fixCount++ sits outside the accept branch, so observed Hz still counts epochs
      and not acceptances: a rejection run still reads as healthy HZ with REJ SAN climbing and LLF
      static, which is the signature that separates a firmware-side discard from a receiver-side
      loss of fix. gpsNew is likewise still set on a rejected fix, so the screen keeps refreshing.
    Known gap, not addressed — a ceiling or sAcc rejection is counted in rally.sanityRejections
      alongside a step rejection, so REJ SAN does not say which bound fired. A separate counter
      would need a RallyData field and a GPS screen row.
```

## v1.1.33-M9N-35

```text
  Audit findings 16 and 17, from the read of accel_timer.c, gpx_decide.c, gpx_format.c and the
  hotspot page. That read completed the code base: every source file in the sketch has now been
  read, and altqr.c / altqr.h were instead verified byte-identical to LVGL 9.6's copy of Project
  Nayuki's encoder by diff, their only differences being the include prelude and the header
  comment. gpx_decide.c and gpx_format.c came back clean.

  BUG FIX 1 — the acceleration timer's start-time clamp always has a valid base.
    WAS — start_ms() and fit_t0_done() clamp the extrapolated start of a run to no earlier than
      last_rest_ms minus one sample period. last_rest_ms is only written when speed falls below
      ACC_REST_KMH (0.5 km/h), but arming only needs it below ACC_STAND_KMH (2.0 km/h) for
      ACC_STAND_MS. A car creeping between the two for the whole arming window never updates it,
      and it is zero until the first time the car is at rest after a power-on or a unit change
      (acc_init memsets the state), so the clamp was stale or absent altogether.
      The .ino's multipath rule (v1.0.64 CHANGE 7) forces a noisy low speed to exactly zero and so
      updates last_rest_ms, but only when sAcc is large; a genuine slow creep with a good fix is
      not caught by it.
      The back-extrapolation in start_ms() is self-limiting — the trigger is 3.0 km/h and the last
      standing sample at most 2.0, so the slope cannot be tiny and the shift is about one sample
      period. fit_t0_done() is where the clamp earns its keep: its slope comes from a least-squares
      fit over the first 400 ms of moving samples, and a noisy fit can give a small positive slope
      with a large negative intercept, which puts t0 far in the past with nothing to stop it.
    NOW — stand_last_ms records every standing epoch, and clamp_base() returns the later of it and
      last_rest_ms by signed difference, so a GNSS week rollover between the two still picks the
      later. last_rest_ms keeps its meaning and its setter.
    Effect — only where the old clamp did not bind and the new one does, which is a start time that
      was not physically defensible. Times there get shorter, so a best time recorded before this
      from a bad fit was pessimistic rather than flattering.
    Not reproducible on the bench M8N, which never gets a fix.
    Scope — one struct field, one helper, two clamp lines, one setter line.

  BUG FIX 2 — MAP on a ride with no points no longer breaks the viewer.
    WAS — view1() assigns track = segs before it tests all.length and returns, so a .gpx with no
      track points, or one parseGpx() could not repair, left track as an empty array. The MAP
      button guards on (!track) only, and an empty array is truthy, so mapBuild() ran: all[0] is
      undefined and L.polyline([]).getBounds() is invalid, so the handler threw after mapShow(true)
      had already hidden the track drawing. "Loading the map..." stayed on screen, the drawing was
      gone and the button read TRACK. Pressing TRACK recovered it.
      Reachable without a corrupt card: a TOTAL reset while parked opens a new file with a header
      and tail and no track point, so viewing that ride and pressing MAP did it.
    NOW — the guard tests for an actual point, not for track being non-null.
    Scope — one line of web/index.html; web_index.h regenerated (45,187 B of HTML, 17,722 gzipped).
```

## v1.1.32-M9N-35

```text
  The four items the v1.1.31 bench run and the code audit left actionable. Audit findings 3, 7
  and 8 are deliberately not here: all three are in the GPS path and none can be exercised on the
  bench M8N, which never gets a fix. They wait for an M9N.

  CHANGE 1 — THEME builds one page of tiles, not all of them.
    WAS — buildThemeUI() created a tile for every one of NUM_THEMES, each being a button, a name
      label, three colour chips and a check mark, and themeShowPage() hid the ones off the page.
      Measured on the bench at v1.1.31: opening THEME took the free internal heap from 49,884 to
      15,052 B, the deepest point of the whole session, against 4-13 kB for most screens and
      about 21 kB for GENERAL and BUTTON.
    NOW — themeBuildTiles(p) builds the nine tiles of page p and deletes the page before it;
      themeShowPage() calls it when the page changes or the list is empty, so a page flip costs a
      rebuild of nine tiles and an open costs one page. buildThemeUI() opens straight on the page
      of the current theme rather than page 0.
    Measured on the unit at v1.1.32 — DISPLAY alone left 79,676 B free, DISPLAY with THEME open
      60,832 B: THEME costs 18,844 B, against 34,832 B at v1.1.31. A 46 % cut, not the full half,
      because the title, divider, themeList and pager are built either way and only the tiles
      halved. A second open came out 56 B from the first, so the rebuild path does not leak.
      Cross-check on the method: DISPLAY itself measures 6,832 B here against 7,300 B in the
      v1.1.31 cycle.
    Consequence — picker_highlight_row() matched the tile by child index, which was the theme
      index while all tiles existed. It now reads the index the tile already carried in its
      user_data, which is right either way.
    Not a leak — two consecutive 20-round screen cycles at v1.1.31 came out at -36,412 B and
      then -116 B (-5 B a round, against +-356 B of round-to-round noise), so the build and
      delete paths are clean. This is headroom, not a fix.
    Scope — themeShowPage(), the tile loop moved into themeBuildTiles(), two lines of
      buildThemeUI(), one line of picker_highlight_row(), two forward declarations.

  BUG FIX 2 — the BRIGHT tile writes NVS once, on release.
    WAS — blStep() runs through hold_repeat_cb, which repeats every HOLD_REPEAT_MS (150 ms)
      while the tile is held, and each step called prefs.putUChar("brightness", blPct): about a
      hundred synchronous flash writes on the LVGL task over a fifteen-second hold, when only the
      value left on screen matters. Every other hold-repeat action (clock, GENERAL, ADJUST) only
      stages a value and commits on CONFIRM; BRIGHT was the one that wrote per step.
    NOW — blStep() sets blNvsDirty and blCommit() does the write, called from hold_repeat_cb on
      RELEASED and PRESS_LOST and from goBack() in case the screen is left mid-press. A single
      tap still commits: PRESSED runs the action, RELEASED commits.
    Not about flash wear, which was never close — about a flash write per 150 ms on the task that
      draws the screen.
    Scope — blNvsDirty and blCommit() beside blStep(), one line in hold_repeat_cb, one in
      goBack(), one forward declaration.

  BUG FIX 3 — the GPS screen honours the unit settings.
    WAS — ALT always read in feet and S ACC always in mph, whatever SPEED UNITS and DISTANCE
      UNITS were set to, on a screen where every other row follows them.
    NOW — ALT is metres under DISTANCE UNITS = KM and S ACC is km/h under SPEED UNITS = KM/H.
      The conversion for S ACC is done in the snprintf and not in sAccSnap, because the colour
      band below it judges the value against thresholds in mph.
    Scope — the alt local, its snprintf, and the S ACC snprintf.

  BUG FIX 4 — the pairing countdown no longer writes to a deleted screen.
    WAS — switching the hotspot on during BUTTON pairing runs gpxLockCheck(), which deletes
      scr_button and its pop-up labels but leaves btnLearning set, so bleTick_cb() went on
      writing btnPopMsg and btnPopCount once a second for up to the rest of the learn window.
      Only the serial "H1" command reaches this: from the touch screen the hotspot is switched on
      from GPX LOG, which is not reachable while the BUTTON screen is up.
    NOW — bleTick_cb() returns after the countdown check when scr_button is gone. The countdown
      itself still runs, so the learn ends on time, and btnLearnFinish() already checked
      scr_button.
    Scope — one guard in bleTick_cb().
```

## v1.1.31-M9N-35

```text
  Memory diagnostic. Nothing in this version is compiled into a production build: every change is
  inside #if defined(ALTURA_MEMDIAG) && defined(ALTURA_GPX_LOGGER), and no build_opt.h in the
  repository defines ALTURA_MEMDIAG. Built by adding -DALTURA_MEMDIAG to build_opt.h by hand,
  flashing, taking the numbers, then putting build_opt.h back and reflashing the production build.

  Why a diagnostic build at all — lv_conf.h sets LV_USE_STDLIB_MALLOC to LV_STDLIB_CLIB, so LVGL
  allocates from the system heap and every LVGL object is already inside the
  heap_caps_get_free_size() figures the 10 s status line prints. What was missing was not a
  counter but a way to drive the build/delete paths repeatably: screens are opened and closed by
  touch, and a leak of a few hundred bytes a visit is invisible by hand.

  CHANGE 1 — MEMDIAG is defined.
    WAS — childReady() has called MEMDIAG("child-pre") and MEMDIAG("child-post") inside
      #ifdef MEMDIAG since v1.0.11-M9N-35 CHANGE 9, and MEMDIAG was never defined anywhere in the
      sketch. Both hooks were dead code and had never run.
    NOW — the diagnostic build defines MEMDIAG(tag) as gpxHeapTrace(tag), so a child screen's
      build prints the heap either side of it.
    Scope — one macro beside the existing GPX_TRACE definition.
    Revert — remove the macro; the hooks go back to being dead.

  CHANGE 2 — "X" cycles every child screen and reports the heap.
    WAS — the serial commands (L, S, H0/H1, M0/M1, R, B, A) could drive the hotspot and a
      restart but nothing in the UI, so the screen build/delete paths — ten screens through
      childReady / forgetChild / goBack, plus the LAST RUNS top-layer overlay — could only be
      exercised by hand.
    NOW — "X" runs MEMCYC_ROUNDS (20) rounds. Each round opens and closes GPS, CLOCK, DISPLAY,
      GENERAL, THEME, FONT, F RESET, ADJUST, BUTTON and TIMER once, and the TIMER entry also
      builds and deletes the LAST RUNS overlay. After each round it prints free internal heap,
      the round's delta, the running total and the all-time minimum; at the end, bytes per round.
      F RESET is opened only — the reset itself needs CONFIRM, which the cycle never taps.
    Structure — a state machine advanced one step per loop() iteration, not a loop of its own.
      loop() is the LVGL task and the only thing feeding the watchdog on core 1, so a blocking
      cycle would reset the unit. Each open and each close is followed by MEMCYC_SETTLE (20)
      iterations, about 100 ms, because goBack() only queues the delete through
      lv_obj_delete_async(): reading the heap before the handler has run would measure nothing.
    Scope — the state machine and its table before loop(), one memCycStep() call inside loop(),
      one boot line naming the build, the "X" branch in gpxLoggerLoop()'s command parser, and the
      alturaMemCycStart() declaration in gpx_logger.h.
    Revert — delete the four #if blocks and the declaration.
```

## v1.1.30-M9N-35

```text
  Audit findings 9, 10 and 11, all three user-facing.

  BUG FIX 1 — F RESET puts the acceleration timer back on the default speed unit.
    WAS — confirm_freset_cb() reset SPEED UNITS to CFG_SPD_UNIT_DEF (mph on this build, km/h on
      RICHO) but never told the timer, so after an F RESET taken while in km/h the TIMER screen kept
      its km/h target set and the hotspot STATUS page kept reporting kmh until the next boot. A
      GENERAL save (confirm_general_cb) and boot both call gpxAccelSetUnit(); F RESET was the one
      path that did not.
    NOW — the same guarded gpxAccelSetUnit(cfgSpdUnit != 0) call runs here, right after the default
      is applied. v1.1.27 BUG FIX 2 means gpxAccelView() reports the pending set at once, so the
      screen reads correctly before the next epoch lands.
    Scope — one call in confirm_freset_cb(), inside #ifdef ALTURA_GPX_LOGGER.
    Revert — remove that #ifdef block.

  BUG FIX 2 — F RESET erases the timer best times.
    WAS — the pop-up says all saved data will be erased and cannot be undone, but prefs.clear()
      only empties the sketch's own NVS namespace. The six best times per unit set are kept in
      namespace "acc" (keys m0..m5, k0..k5), so they survived an F RESET on screen and in NVS. The
      TIMER screen's CLR BEST was the only way to erase them.
    NOW — confirm_freset_cb() calls gpxAccelClearBest(), the same request CLR BEST uses: the flag
      is honoured on the next epoch fed to gpxAccelFeed(), which zeroes both sets and marks them
      dirty so the writer task rewrites namespace "acc".
    Known limit, unchanged from CLR BEST — the clear is applied by the feed, so with no epochs
      arriving at all (no receiver attached) it stays pending and NVS keeps the old times until
      epochs resume. Epochs do arrive without a fix, so the bench M8N applies it.
    Scope — one call in the existing #ifdef ALTURA_GPX_LOGGER block at the top of
      confirm_freset_cb().
    Revert — remove that line.

  BUG FIX 3 — the low-battery warning is drawn above the LAST RUNS overlay.
    WAS — batWarnBackdrop is built on lv_layer_top() at boot; the LAST RUNS overlay
      (timerRunsPanel) is built on the same layer when RUNS is tapped, so it became the later child
      and drew over the warning. Parked on a nearly flat battery with LAST RUNS left open, the
      30-second countdown and its CANCEL and USB buttons were both hidden and unreachable, and the
      unit went to sleep with no visible warning. The warning still took no touches of its own
      because the overlay is clickable.
    NOW — batWarnShow() moves batWarnBackdrop to the last index of lv_layer_top() as it unhides
      it, the same idiom as the F RESET and battery pop-up backdrops. Nothing else lives on that
      layer except the restart shield, which is painted immediately before ESP.restart().
    Scope — one line in batWarnShow().
    Revert — remove that line.
```

## v1.1.29-M9N-35

```text
  Audit finding 6: the odometer's accuracy gate judged each step on the previous fix's hDOP.

  BUG FIX 1 — rally.hdop is updated before the gates that read it.
    WAS — gpsTask() decided each odometer step with rally.hdop < GPS_MAX_HDOP_ODO, but stored the new
      fix's hDOP in rally.hdop only after that decision. Every step was gated on the previous fix:
      the first good fix after a poor patch was dropped and the first poor fix after a good patch was
      counted. The lost-fix catch-up confirm count (CATCHUP_CONFIRM_FIXES) had the same one-fix lag.
    NOW — the fix's hDOP is stored first, under the same mutex, so both gates see the fix they judge.
      The later assignment stays and writes the same value. A fix with no NAV-DOP this epoch keeps
      the last hDOP, as before.
    Effect — about one fix's distance at each transition across GPS_MAX_HDOP_ODO; at 25 Hz and
      100 km/h that is about 1 m.
    Not testable on the bench unit — its M8N gives no fix.
    Scope — one line at the top of the accepted-fix block in gpsTask().
    Revert — remove that line.
```

## v1.1.28-M9N-35

```text
  Three fixes from the code audit of v1.1.27.

  BUG FIX 1 — a non-number saved odometer value is reset at boot.
    WAS — setup() reset TOTAL, TRIP, average and max speed read from NVS when they were negative or
      too large. A NaN fails both comparisons, so it was kept: the odometer would read "nan" on every
      boot until F RESET. The RTC restore beside it already tested isfinite().
    NOW — isfinite() first in all four checks, as the RTC path does.
    Not seen on a unit — a latent risk; no path that writes NaN is known.
    Scope — the four NVS restore checks in setup().

  BUG FIX 2 — one unlistable file name no longer empties RIDES and RUNS.
    WAS — /api/files wrote each name from /ALTURA into the JSON raw, in a 112-byte line. A name with a
      quote, backslash or control character, or longer than about 80 characters, made the list
      unparseable and both tabs showed nothing. Only files copied onto the card by hand can do this.
    NOW — such names are left out, with a serial line. /dl and /api/del already accept only short
      plain names (gpxNameOk), so a left-out file could not be downloaded or deleted from the page
      before either. Paging counts listed and left-out entries alike, so none is met twice. The
      72-character limit keeps a batch of 8 inside gpxListBuf, so nothing is sent with the card
      locked (v1.0.74 BUG FIX 1 unchanged).
    Scope — gpxHandleFiles() in gpx_logger.cpp.

  BUG FIX 3 — the button advert queue drops the oldest when full.
    WAS — 8 entries, emptied every 20 ms by bleTick_cb. If the LVGL task was held up for more than
      about 0.6 s with one button in range, the scan callback wrote over entries not yet read and
      the reader, more than a ring behind, walked them out of order: a press could be missed.
    NOW — 16 entries (+224 B RAM), and a full queue drops its oldest entry under the same lock.
      The newest adverts, which carry the press, are kept and stay in order.
    Not measured — how long the LVGL task stalls in normal use.
    Scope — BTN_RING and BtnAdvCb::onResult() in the sketch.

  Not in this version — audit findings 3 (a run trace start can be lost when a run with no target
    reached is followed at once by another) and 6 (the odometer's HDOP gate uses the previous fix's
    HDOP).
  Revert — restore the four checks, BTN_RING 8 and the old write in onResult(), and the old
    gpxHandleFiles() loop.
```

## v1.1.27-M9N-35

```text
  The TIMER screen's LAST RUNS list is rebuilt to be readable, a units change shows on the TIMER
  screen without waiting for the GPS, and the TIMER tile gets a stopwatch icon.

  CHANGE 1 — LAST RUNS is a list and a detail card.
    WAS — one table on a full-screen overlay: eight 58 px columns (UTC, six targets, MAX) by up to
      eight rows, headers at 14 px and values at 16 px. One 16 px title line carried the name,
      "since power-on", the units and "tap to close"; a tap anywhere left the screen. With no runs
      it was one 18 px line on an empty panel.
    NOW — the header every other screen has: LAST RUNS at 22 px, the 150 x 48 BACK button, the 2 px
      divider. Under it, the five newest runs are listed on the left (142 x 40 px rows: end time
      at 22 px, top speed at 16 px, or "abort" in red). The selected run's results are on a card
      on the right: end time with seconds and MAX with its unit at 18 px, then the six targets in
      two columns, label at 16 px and time at 32 px. The newest run is selected on opening; a tap
      on a row selects it. With no runs: NO RUNS YET at 32 px, "Stand still, then drive off." at
      22 px, "Shows runs since power-on." at 16 px.
    A run keeps the labels and the speed unit of the target set it was timed with, through the new
      gpxAccelLabel(mph, i). Before, a run from the other set was only dimmed under the current
      set's column headers.
    Five runs, not eight — the session buffer still holds eight (GPX_RECENT_N); the screen lists
      the five newest. The full history is on the phone page as before.
    Leaving — BACK only. The overlay still takes every touch, so nothing underneath is pressed.
    Colours — from the theme: bg, fg, btn for BACK and the selected row, gps for the secondary
      text and the hairlines. The card is the background mixed towards white (59 % on a light
      theme, 8 % on a dark one).
    Scope — timer_runs_open_cb() and its helpers in the sketch; gpxAccelLabel() in gpx_logger.

  CHANGE 2 — a units change shows on the TIMER screen at once.
    WAS — gpxAccelSetUnit() left a request that gpxAccelFeed() applied on the next GPS epoch, and
      gpxAccelView() reported the set the timer was still on. A receiver that sends no epochs (the
      bench unit's M8N) left the TIMER screen on mph rows for good after SPEED was set to km/h,
      while the hotspot's STATUS page already said km/h.
    NOW — gpxAccelView() reports the set that was asked for while the request is pending: its
      labels, its unit and its bests, with the last run blanked because it belongs to the other
      set. The timer itself is still switched by the feed, under its own lock, as before.
    Scope — gpxAccelView() in gpx_logger.cpp. TIMER follows SPEED units only; DISTANCE units do not
      affect it, unchanged.

  CHANGE 3 — TIMER tile icon is a stopwatch.
    WAS — LV_SYMBOL_CHARGE (a lightning bolt) in lv_font_montserrat_48.
    NOW — Font Awesome 5 Free Solid "stopwatch" (U+F2F2) at 48 px, 2 bpp, in the new
      fa_stopwatch_48.c, generated the same way as fa_route_48.c (lv_font_conv 1.5.3 from
      @fortawesome/fontawesome-free 5.15.4, fa-solid-900.woff). Listed in FONTS.md with the other
      fa_*.c files.

  Not tested on the bench — LAST RUNS with runs in it. The bench unit's receiver gives no fix, so
    the timer cannot produce a run there; the list and card need a unit with a working M9N.
  Revert — restore the three blocks from v1.1.26 (the LAST RUNS block in the sketch, gpxAccelView()
    and gpxAccelLabel() in gpx_logger, the two iconTimer lines) and remove fa_stopwatch_48.c and
    its FONTS.md line.
```

## v1.1.26-M9N-35

```text
  The FIRMWARE tab's message after an upload told the user to rejoin a hotspot that is no longer
  there. Firmware code is untouched: only web/index.html and the web_index.h generated from it
  changed.

  CHANGE 1 — the "Installed" message says the hotspot has to be switched back on.
    WAS — "Installed. The unit is restarting; join the hotspot again in about 20 s and check the
      version." The unit restarts with the hotspot off (nothing brings it back after a restart),
      so waiting 20 s and looking for the network finds nothing.
    NOW — "Installed. The unit is restarting with its hotspot off; switch the hotspot on from the
      unit's MENU, join it again and check the version."
    Found — testing an upload from the Altura app v2.1.8 over its own connection to the unit: the
      upload took (Slot app0 -> app1), and the hotspot had to be switched on by hand afterwards.
    Size — index.html 44,940 -> 45,012 B; gzipped in flash 17,623 -> 17,652 (+29) B.
    Scope — web/index.html (one string), web_index.h (regenerated by tools/make_web.py), the
      version strings.
    Revert — restore the old string in web/index.html and rerun tools/make_web.py.
```

## v1.1.25-M9N-35

```text
  The hotspot page gets a dark theme, so it stops flipping the screen from dark to light when it is
  opened inside the Altura app. Firmware code is untouched: only web/index.html and the web_index.h
  generated from it changed.

  CHANGE 1 — dark theme for the hotspot page, chosen before first paint.
    WAS — one palette, ten custom properties on :root, light only. Inside the Altura app (dark by
      default) every visit to the page was a white screen between two dark ones.
    NOW — a second palette under :root[data-theme=dark]. A six-line script in <head> sets
      data-theme before the stylesheet is applied: "?theme=dark" or "?theme=light" in the address
      wins (the app passes its own Auto / Dark / Light choice that way from v2.1.6), otherwise the
      device's prefers-color-scheme decides. There is no switch on the page itself, on purpose: the
      app already has one, and a second control for the same setting would only let them disagree.
    Palette — the dark values are the app's own dark palette (surface 0B1020, card 161D38, ink
      E3E7F7, secondary 9AA7CF, line 262E52, accent 9FAEE8 with 10194A on it), so the page and the
      app are the same colours rather than similar ones.
    --navy was doing two jobs — header background and ink. The header keeps 1A2A6C in both themes
      through a new --hdr, because the app paints its bar that navy above the page and the two are
      meant to read as one surface; --navy is now the ink and turns light in the dark theme.
    Three literals became properties — --onacc (text on buttons and tags, was #fff), --pan (chart
      and stat panels, was #eef1f8 in four places) and --ul (footer link underline, was #b9c2dd).
      Their light values are the old literals, so the light page is unchanged pixel for pixel.
    Charts — SVG presentation attributes cannot take var(), so the script reads the resolved ink,
      secondary, line and card colours once and the track, scale bar, axes and run chart use those
      instead of five hex literals. The Leaflet map markers keep their fixed navy and white: map
      tiles are light in both themes. The speed-band ramp is unchanged.
    color-scheme is set with the palette, so the file chooser, checkboxes and progress bar on the
      FIRMWARE and RUNS tabs follow the theme instead of staying light.
    Older firmware ignores ?theme and stays light, and an older app that does not send it gets the
      phone's own setting; neither combination breaks.
    Checked — both script blocks parse under node; rendered in Chromium at 390 px in both themes
      on STATUS, FIRMWARE and RUNS with no page errors.
    Size — index.html 43,555 -> 44,940 B; gzipped in flash 17,050 -> 17,623 B (+573).
    Scope — web/index.html, web_index.h (regenerated by tools/make_web.py), the version strings.
    Revert — restore web/index.html from v1.1.24 and rerun tools/make_web.py.
```

## v1.1.24-M9N-35

```text
  CHANGE 1 — LOON_TRAVEL_MS 1200 -> 2500.
    WAS — 589 px of travel in 1200 ms: 491 px/s, 76 mm/s on the glass, on screen for one second.
    NOW — 2500 ms: 236 px/s, 36 mm/s, on screen for about two seconds.
    Why — at 1200 ms the crossing read as a flash rather than a wait. The time is added to every
      restart on purpose; it is the only part of the wait that shows the unit is alive rather than
      hung. 3500 (matching SPLASH_DURATION_MS, so both waiting screens share a rhythm) was the
      other candidate and was not taken: on a healthy M9N it would be most of the restart.
    Scope — one define. Revert — 1200u.

  CHANGE 2 — the crossing reports its own frame rate.
    NOW — "[SHIELD] loon N frames in M ms = F fps, P px/frame" on Serial, flushed before the
      caller restarts.
    Why — x is stepped from millis(), so the crossing always takes LOON_TRAVEL_MS whatever the
      panel manages; what that does not say is whether it looks smooth. Under roughly 20 fps the
      loon jumps more than 12 px a frame and lengthening the crossing will not help — the answer
      then is fewer invalidated pixels (smaller bitmap, no alpha, narrower travel band), not a
      slower one. This measures which problem we have before anyone changes anything else.
    Scope — a counter and one printf at the end of altRestartShield().
    Revert — drop both.
```

## v1.1.23-M9N-35

```text
  The loon crosses the RESTARTING shield before the unit restarts.

  CHANGE 1 — altRestartShield() animates the loon left to right, once, then restarts.
    WAS — the shield was painted once with lv_refr_now() and ESP.restart() followed immediately.
    NOW — the splash's loon bitmap is added at y 226 off the left edge and stepped across to off
      the right edge over LOON_TRAVEL_MS (1200), then the restart follows.
    It has to finish — ESP.restart() freezes whatever is on the glass for the whole of boot, so a
      loon stopped in mid-flight would read as a hang, which is worse than the still screen v1.1.22
      introduced. It exits the right edge and comes to rest off-screen, so the frozen frame is the
      clean shield again and the motion is over before the wait starts.
    lv_refr_now(), not lv_anim — this runs inside an LVGL timer callback (reboot_tick_cb), where
      re-entering lv_timer_handler() is not safe. lv_refr_now() is what the rest of the file already
      calls from callbacks, and since the position is set by hand there is nothing for the animation
      timer to do. x is computed from millis() rather than counted per frame, so the crossing takes
      1200 ms whatever redraw rate the panel turns out to give.
    Cost — 1.2 s added to every restart, on both paths, deliberately. Against the boot that follows
      it is noise, and it answers the question the still screen could not: whether the unit is alive
      or hung. Flash is the animation code only; the bitmap is the splash's, 109 x 37 ARGB8888,
      16,132 B, already linked. Drawn at native size: the splash scales it 1.5x, which would make
      every frame's invalidated area 2.25x larger for nothing.
    Include moved — loon_argb8888.h is now included at the top of the file as well. altRestartShield()
      is defined about 3,500 lines above the splash section where it used to be included first. The
      header is #pragma once, so the splash's include is now a no-op and was left where it was.
    Scope — the tail of altRestartShield(), three defines, one include line.
    Revert — drop the loon block and the trailing lv_refr_now(), restore the single flush.

  NOT DONE — the same motion on the splash, and funding it from the hotspot path's existing card
    flush, were both offered and declined in favour of this. The splash remains static.
```

## v1.1.22-M9N-35

```text
  The screen stops lying while the unit restarts, and the two confirm buttons stop looking alike.

  Found by filming the unit on 2026-12-11. Turning the hotspot off, and REBOOT, both left a frozen
  screen for about 26 seconds: the countdown stuck on "REBOOTING IN 1", the GPX LOG screen stuck on
  "Restarting to turn the hotspot off...". Neither was a stuck timer. The ILI9488 holds the last
  image written to it and nothing refreshes it from the MCU, so once ESP.restart() fires the glass
  keeps showing whatever was there until buildSplashUI() runs.

  CHANGE 1 — altRestartShield(), painted before every ESP.restart().
    WAS — nothing. Whatever was on screen stayed on screen for the whole of boot.
    NOW — a full-screen panel on lv_layer_top() reading RESTARTING, with a subtitle, flushed with
      lv_refr_now() immediately before the restart. Both paths use it: reboot_tick_cb() at zero, and
      gpxRestartHotspotOff() via the gpxRestartShield() wrapper, declared in gpx_logger.h beside
      gpxBleOff(). In the hotspot case the call is first in the function, so the shield also covers
      the card flush and the mutex wait, not only the boot.
    Why lv_layer_top — it covers whatever screen is loaded without touching it, and needs no
      knowledge of which screen that is. The GPX LOG path is called from gpx_logger.cpp, which has
      no handle on the screens at all.
    Scope — one function, one wrapper, one header line, one call site in gpx_logger.cpp.
    Revert — delete altRestartShield(), gpxRestartShield(), the header line and the two calls.

  CHANGE 2 — reboot_tick_cb() writes the countdown before restarting, not after.
    WAS — "rebootCountdown--; if (rebootCountdown <= 0) ESP.restart(); lv_label_set_text_fmt(...)".
      At zero the restart ran before the label was written, so the last text ever drawn was the
      previous tick's "REBOOTING IN 1". The countdown looked broken; it had simply stopped.
    NOW — while it is still counting it writes the text and returns; at zero it paints the shield
      and restarts. Nothing ever displays a count it is not about to honour.
    Scope — one function body.
    Revert — restore the old three lines.

  CHANGE 3 — the REBOOT confirm is amber, not the plain theme button colour.
    WAS — frPopRebootConfirm took t.btn, the same grey as CANCEL beside it, while frPopResetConfirm
      took 0x8B0000.
    NOW — 0xB36B00, pressed 0x8A5200, white text.
    Why not red — red is carrying "this cannot be undone", and only F RESET qualifies: a reboot
      costs nothing. The two confirms occupy the same place in the same panel, so they should not
      read alike, but they should not read the same either. Amber says the middle thing.
    Scope — three lines in applyTheme().
    Revert — restore t.btn / btnPr and drop the text colour.

  NOT CHANGED, and why — the proposal that opened this revision had a fourth item, moving lv_init()
    and buildSplashUI() ahead of gpsConfigure(true) so the splash appears two seconds into boot
    instead of twenty-six. The boot trace killed it for now. Every UBX exchange on the bench unit is
    timing out:
      [GPS DIAG]  38400 baud: 501 bytes, 0 '$', 0 UBX syncs -> garbled / wrong baud
      [GPS DIAG]   9600 baud: 112 bytes, 3 '$', 0 UBX syncs -> NMEA
      [GPS DIAG]     text: $GPGSV,1,1,00,0*65$GLGSV,1,1,00,0*79$GNGLL,,,,,,V,N*7A
      [GPS DIAG] VALSET output / nav / interference / rate: no reply on attempt 3
      [GPS DIAG] MON-VER: no reply in 1.5 s
    The module fitted is an M8N. CFG-VALSET (0x06 0x8A) arrived with u-blox protocol 27; the M8N
    runs 18-20 and uses CFG-PRT / CFG-MSG / CFG-RATE, so it ignores every message this firmware
    sends, including the baud change — which leaves it on 9600 NMEA while the ESP32 listens at
    115200. The twelve VALSET attempts at 1-1.5 s each, MON-VER at 1.5 s and the readbacks are the
    whole 26 seconds. On a module that answers, the same sequence costs a second or two and the
    stale-screen window is about five seconds, which the shield already covers. Reordering setup()
    is the riskiest change available here (buildSplashUI()'s timer hands off to scr_main, so the
    build order has to be right) and it should be measured on an M9N before it is attempted.
    delay(3000) was already behind ALTURA_BOOT_SERIAL_WAIT, commented out, so it costs nothing.
```

## v1.1.21-M9N-35

```text
  GPX LOG: HOTSPOT and LOGGING become the same control, and the screen stops misreporting the
  Bluetooth radio now that it can be switched off.

  CHANGE 1 — LOGGING gets a band row, identical to HOTSPOT's.
    WAS — HOTSPOT was a 110 x 40 pair at x 244 / 362 on a band row at y 66, with a montserrat_22
      label. LOGGING was a 90 x 26 pair at x 150 / 245, inline on the last of seven 23 px rows,
      with a montserrat_18 key in the row block. The same kind of control, drawn two different
      ways, on one screen.
    NOW — LOGGING has its own band row at y 110: lblWifiLogMode at (12, 118) in montserrat_22,
      and logTog at 110 x 40 at x 244 / 362. WIFI_ROWS 7 -> 6, KEYS loses "LOGGING:", and the
      i == WIFI_ROWS - 1 -> lblWifiVal = nullptr special case goes with it, as does v[6].
    Why — 13.9 x 4.0 mm against HOTSPOT's 16.9 x 6.2 at this panel's 0.154 mm/px. LOGGING was
      the smallest touch target on the unit, for a control of exactly the same kind as the one
      above it. Matching them costs a row and settles the inconsistency at the same time.
    Scope — buildWifiUI(), the WIFI_ROWS define, one new label, one applyTheme() line.
    Revert — WIFI_ROWS back to 7, restore "LOGGING:" and the nullptr case, put logTog back at
      90 x 26 on the last row, delete lblWifiLogMode.

  CHANGE 2 — rows re-pitched, QR and note moved to suit.
    WAS — rows at 112 + 23 * i, QR at y 108, note at y 276.
    NOW — rows at 158 + 21 * i, QR at y 152, note at y 286.
    Why — the second band row ends at 150. At the old origin the first key sat 2 px under the
      LOGGING buttons, which read as crowded on the unit. The vertical budget below the divider
      is 254 px and the fixed content (two 40 px bands, six 21 px rows, a two-line note) is 238,
      so 16 px of slack existed but was distributed 4 / 2 / 4 / 6. It is now 4 / 8 / 2 / 2: eight
      pixels of air under the buttons, which is what the screen needed, paid for out of the
      bottom margin. 21 px is montserrat_18's exact line height, so the tighter pitch clips
      nothing; the rows end at 284 and montserrat_14's 16 px line height puts the note's second
      line at 318.
    QR — moved because the LOGGING band row now occupies y 110-150. Its side is computed,
      (modules + 4) * WIFI_QR_PX, and is 132 for the present credential lengths, so 152 + 132 =
      284, two pixels clear of the note. A longer SSID or password would push the code to a
      higher QR version and a bigger side; the define carries a comment saying so.
    One layout, both states — nothing is repositioned when the hotspot comes up. BACK keeps its
      place and is merely hidden by gpxLockCheck(); the QR keeps its place and is merely shown.
      The two are mutually exclusive by construction, so neither needs to know about the other.
    Scope — three position constants in buildWifiUI() and the WIFI_QR_Y define.
    Revert — restore 112 + 23 * i, WIFI_QR_Y 108 and note y 276.

  CHANGE 3 — the screen stops claiming the Bluetooth button is on when it is not.
    WAS — v[5] was 'on ? "off (hotspot on)" : (btnPaired ? "on" : "not paired")', and both
      hotspot-on notes ended "OFF restarts to MAIN; the Bluetooth button is on."
    NOW — v[5] tests bleRadioOff ahead of btnPaired and reads "radio off"; the notes end
      "OFF restarts to MAIN; Bluetooth returns to its last setting."
    Why — both were true until v1.1.20 and false after it. With ble_off persisted, a unit whose
      radio the user switched off still reported "on" here as long as a button was remembered,
      and the note promised a restart that would turn the radio back on. The underlying
      behaviour was already right: bleRadioOff is restored at boot and gpxHotspotSet(true) tears
      the stack down through bleShutdown() without touching the flag, so the radio does come
      back exactly as the user left it. Only the two strings were wrong.
    Scope — one snprintf and two string literals in wifiRefresh().
    Revert — restore both.

  NOT CHANGED — wifi_log_cb(), styleLogTog() and the no-card dimming are untouched; only the
    toggles' geometry moved. PASSWORD stays in the row block: dropping it would have bought ten
    pixels rather than eight, but it is content, not layout, and was not part of this change.
```

## v1.1.20-M9N-35

```text
  BUTTON screen: the Bluetooth radio can be switched off, and the status row stops conflating
  the radio with the pairing.

  CHANGE 1 — bleRadioOff, persisted in NVS as "ble_off".
    WAS — nothing. The scan ran whenever a button was paired, for as long as the unit was on.
    NOW — a user flag, default false, restored beside btn_mode and cleared by F RESET. A unit
      updated from v1.1.19 therefore behaves exactly as it did.
    Why — a crew not using the hand button pays about 50 mA for a scan nobody reads. At the
      metered state (backlight 10%, card in, BLE on) the model moves from 4000/233 = 17.2 h to
      4000/183 = 21.9 h. It also takes the unit off the 2.4 GHz band entirely.
    Scope — one bool, one NVS key, one restore line, one F RESET line.
    Revert — delete the four, and CHANGE 3's guard.

  CHANGE 2 — bleShutdown(), lifted out of gpxBleOff().
    WAS — the full teardown (stop scan, NimBLEDevice::deinit(true), clear bleScan/bleInited)
      lived inside gpxBleOff(), which is compiled only under ALTURA_GPX_LOGGER.
    NOW — the same body in a static bleShutdown(); gpxBleOff() is a one-line call to it.
    Why — "off" has to mean the stack is gone, not merely that scanning stopped: bleSetScan(false)
      keeps the ~36 KB. The logger path already proved this teardown works from LVGL context on
      core 1, which is exactly where the new toggle runs. Lifting it also gives the plain build
      the same teardown, so both 3.5" folders stay byte-identical.
    Scope — code moved, not changed. gpxBleOff()'s behaviour is identical.
    Revert — inline the body back into gpxBleOff().

  CHANGE 3 — the switch is the first test in bleWanted().
    WAS — bleWanted() tested the hotspot, then bleSetScan(btnPaired || on the BUTTON screen).
    NOW — "if (bleRadioOff) { bleShutdown(); bleWant = false; return; }" ahead of both.
    Why — put anywhere else, a hotspot cycle would quietly undo the user's setting: gpxHotspotSet
      (false) restarts the unit, and gpxBleOn() calls bleWanted(). bleWant is cleared with it so
      the 1 Hz watchdog in bleTick_cb() has nothing to restart.
    Scope — three lines at the top of one function.
    Revert — remove them.

  CHANGE 4 — three-button action row, with the radio leftmost.
    WAS — PAIR at (8, 248) and FORGET at (248, 248), both 225 x 67.
    NOW — RADIO at (6, 248), PAIR at (164, 248), FORGET at (322, 248), all 152 x 67. That is
      23.4 x 10.3 mm at this panel's 0.154 mm/px, against the 13 mm Colle and Hiszem figure for
      a moving-vehicle target; the row is the largest control block on the screen.
    Why this shape — the radio is a two-state setting, and every other two-state control on the
      unit (HOTSPOT, LOGGING, PRESS RESETS, LOST FIX) is an OFF/ON pair. A pair would not fit:
      the screen has 5 px of vertical slack and a second toggle row needs 44. A single button
      carrying both the glyph and the state word, styled by styleToggle(), keeps the filled /
      outlined language without needing the room. Colour alone was rejected deliberately — with
      18 themes "filled" resolves to t.tile and is not guaranteed to separate from the screen
      background, and GNOME carries this exact defect as an open accessibility bug.
    No CONFIRM, and the tap is silent — this firmware reserves CONFIRM for commits (GENERAL,
      ADJUST, THEME, FONT, CLOCK, which hold pend* copies) and for the irreversible (F RESET,
      REBOOT, FORGET). Radio off is undone by tapping it again, and wifi_tog_cb — also a radio
      switch, and one that restarts the unit — has no confirm either.
    Scope — buildButtonUI() action row, btn_radio_cb(), two globals.
    Revert — restore the two 225 px buttons and delete btnRadio, lblRadioTxt, btn_radio_cb.

  CHANGE 5 — PAIR / RE-PAIR / FORGET are text only, at one font size.
    WAS — LV_SYMBOL_BLUETOOTH " PAIR" at montserrat_40 when unpaired, LV_SYMBOL_BLUETOOTH
      " RE-PAIR" and LV_SYMBOL_TRASH " FORGET" at montserrat_32 when paired.
    NOW — "PAIR" / "RE-PAIR" and "FORGET", both states at montserrat_32.
    Why — measured against the font: in the new 152 px buttons RE-PAIR is 136.7 px and FORGET
      135.4 px, but the Bluetooth glyph adds 28.0 px and a leading glyph would put RE-PAIR at
      173.7 px, past the button. The glyph now lives on the radio button, where it belongs and
      where it fits. A side effect worth having: the old pair changed font size between states,
      so the label visibly shifted on pairing; with no icon and one size, it cannot.
    Flash — this removed the last real reference to lv_font_montserrat_40 (the only remaining
      mentions are in comments), so --gc-sections should drop that archive member, as happened
      with montserrat_36 in v1.1.1. lv_conf.h is untouched; the font stays enabled, merely unused.
    Scope — btnStyleRefresh() and the three label set-ups in buildButtonUI().
    Revert — restore the glyphs and the 40 px branch.

  CHANGE 6 — the status row names the radio and the pairing separately.
    WAS — "PAIRING" / "PAIRED" / "PAIRED - NO SIGNAL" / "BLE FAILED" / "NOT PAIRED", with
      bleFailed tested last.
    NOW — seven states: "BLE FAILED - RESTART", "OFF - PAIRED", "OFF - NOT PAIRED",
      "ON - PAIRING", "ON - PAIRED", "ON - PAIRED, NO SIGNAL", "ON - NOT PAIRED". The row key
      is "RADIO:" (was "STATUS:"), and rows 1-5 read --- whenever the radio is down, since
      nothing is being heard. btnStyleState gains the radio bit: themeIdx << 3.
    Bug fixed in passing — bleFailed was last in the chain, so a stack that failed to initialise
      on a unit with a button already paired displayed "PAIRED". It is now first. This was wrong
      in v1.1.19 and earlier, independent of this feature.
    Widths — measured against lv_font_montserrat_18 in the 260 px LV_LABEL_LONG_CLIP label:
      worst case "ON - PAIRED, NO SIGNAL" is 230.6 px. "BLE UNAVAILABLE - RESTART" was the first
      choice and measured 275.2 px, which would have been clipped silently; "BLE FAILED -
      RESTART" is 209.2 px and keeps the wording people already know.
    Scope — the status block of btnRowsRefresh() and one key string in buildButtonUI().
    Revert — restore the old expression, tint and key.

  CHANGE 7 — enable rules, and PAIR switches the radio on.
    WAS — FORGET greyed when nothing was paired; PAIR always live.
    NOW — FORGET unchanged. PAIR and RADIO grey only when bleFailed. With the radio off, PAIR
      switches it on and then opens the learning window.
    Why — radio off plus nothing paired would otherwise be a dead end: PAIR deaf, FORGET greyed,
      and the radio button the only live control on the screen. A PAIR tap is unambiguous intent,
      and the toggle flips in the same refresh so nothing is hidden. It is also what a phone does.
      FORGET needs no radio at all — btnForgetNow() only clears NVS and local state — so it stays
      live with the radio off, which is what you want for a button you have lost.
    bleFailed is no longer permanent — bleSetScan() latches it and never clears it, and nothing
      else did either, so one transient init failure killed the hand button for the whole power
      cycle. The ON tap now clears it, making the toggle the retry, and the row says RESTART.
    Stale press edge — turning the radio off clears btnLastValid and btnLastVal. The edge
      detector needs "v && !btnLastVal", so a pressed value left behind by the teardown would
      have swallowed the first press after the radio came back. btnTripRelease() is called too,
      for a CO-DRIVER press in progress.
    Scope — the tail of btnRowsRefresh(), pair_cb(), btn_radio_cb().
    Revert — restore the two-line FORGET rule and drop the rest.

  NOT CHANGED — the battery model. batCurrentMa() already adds BAT_I_BLE_MA only while
    bleScanning, which the teardown clears, so the estimate follows the switch with no edit.
    The 4.3" is untouched: it consumes $ABTN over the link, and with the radio off the count
    simply stops advancing. lv_conf.h is untouched. No main-screen indicator was added — the
    header is full (HOLD 9-159, clock 162-318, MENU 321-471) and the indicator row's only gap
    is x 75-140, since speedCont spans (140, 48) 200 x 93 and is a live tap target.
```

## v1.1.19-M9N-35

```text
  One constant. The battery model's shape does not change; its denominator does.

  CHANGE 1 — BAT_CAPACITY_MAH is now usable capacity, not the cell's nameplate rating.
    WAS — "#define BAT_CAPACITY_MAH 5000.0f  /* 706090 cell */", the vendor rating, used directly
      as the whole of the charge available. Every percentage, the LOW band, the runtime estimate
      and the BAT_SHUTDOWN_PCT backstop divided by it.
    NOW — three defines in its place. BAT_CELL_NAMEPLATE_MAH 5000, BAT_USABLE_FRAC 0.80, and
      BAT_CAPACITY_MAH as their product: 4000 mAh. The symbol keeps its name, so none of its six
      call sites change and the diff is one define block.
    Why — a LiPo is taken out of service near 3.5 V per cell under load, well before it is flat,
      so about a fifth of the nameplate charge is never drawn. At the measured idle draw of this
      unit (140 base + 20 ring + 13 backlight at 10% + 10 SD + 50 BLE scan = 233 mA) the estimate
      moves from 5000/233 = 21.5 h to 4000/233 = 17.2 h. The old figure was roughly 25% long.
    Why it matters more than the display — BAT_SHUTDOWN_PCT fires on modelled percentage, not on
      volts. A model that reads long lets the pack reach its real cut-off before the model reaches
      5%, so the unit browns out instead of giving the 30 s warning and shutting down cleanly.
      The derate makes the backstop fire earlier, which is the safe direction.
    Method unchanged, and deliberately — there is no sense line, so the model coulomb-counts:
      it integrates assumed current over time and never looks at cell voltage. That is the right
      method here. A LiPo discharge curve has no closed form, holds roughly flat from 4.2 V to
      3.7 V and then falls away below 3.6 V, and sags 0.2-0.4 V per cell under load before
      recovering at rest; none of that can be inverted to a state of charge without measuring the
      pack. Coulomb counting sidesteps all of it.
    Rail — confirmed 2026-12-11 that the board does NOT run from a boosted 5 V rail. The BAT_I_*
      figures and the cell's mAh are therefore on the same rail and t = Ah / I needs no energy
      conversion. Had it been boosted, the capacity would have needed the 3.7 V -> 5 V conversion
      and its efficiency as well, and the estimate would have been out by about a factor of two.
    STILL UNMEASURED — this corrects the denominator only. Every BAT_I_* constant remains an
      estimate, as their own comments say, and BAT_I_SD_MA is still the weakest of them. Nobody
      has put a meter on this unit. The cheapest way to settle the numerator is an inline power
      meter at a known state (backlight 10%, BLE off, no card) rather than a discharge test.
      BAT_CELL_NAMEPLATE_MAH should also be checked against the cell's own data sheet; 706090
      pouches are commonly sold at 4000 mAh, which would move the usable figure to 3200.
    Visible consequence on update — the stored NVS value is mAh USED, and percentage is
      (cap - used) / cap. With a smaller cap, a unit that read 90% before the update reads lower
      straight after it. That is the correction landing, not a fault. The corruption guard, which
      clamps used to 2 x capacity, tightens with it.
    Scope — one define block in the sketch. No call site, no NVS key, no screen and no behaviour
      other than the numbers the model produces.
    Revert — put back "#define BAT_CAPACITY_MAH 5000.0f" and delete the two new defines.
```

## v1.1.18-M9N-35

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
      lv_log_register_print_cb() immediately after lv_init(), so the lines carry [LVGL ERR] / [LVGL WARN] and the
      level, and a newline is added only when LVGL has not already put one there.
      Registration is after lv_init() because that is what initialises the global the callback
      pointer lives in.
    Measured cost on this unit (2026-12-11, same FQBN, build only) —
      flash  2,746,800 -> 2,773,296 B  (+26,496)
      sketch 2,746,544 -> 2,773,040 B  (82% -> 83% of 3,342,336), 569,296 B free
      RAM    globals 86,212 B (26%) after the change; the v1.1.17 figure was not captured
             before the rebuild, so no delta is claimed here. The 4.3" delta was +80 B.
    Shared-file note — libraries/lv_conf.h is shared by every sketch in this sketchbook, so the
      ARGONAUT, RICHO and sim variants pick this up the next time they are built. That is the
      intent (one diagnostic policy for all builds), but it is wider than these two sketches.
    Scope — three lines of libraries/lv_conf.h, one function above setup(), one call after
      lv_init(). Nothing else reads or writes the log.
    Revert — put LV_USE_LOG back to 0, remove the LV_LOG_LEVEL line, and delete lvglLog_cb()
      and its lv_log_register_print_cb() call. Every site carries this version in its comment.
```

## v1.1.17-M9N-35

```text
  Menu layout only, from the 2026-12-10 review of both units against the Cornell DEA 3250
  control-and-display-layout notes. The 4.3" took the matching change as v1.0.33-DD43-M9N on the
  same day. No behaviour, no settings, no NVS keys change; one tile moves, three get narrower.

  CHANGE 1 — DISPLAY becomes one row of four tiles at 102 px.
    WAS — buildDisplayUI() laid out TW 132, TH 107, HGAP 12, X0 = 30, Y0 = 68: BRIGHT | THEME |
      FONT across row 1, and LAYOUT alone at X0 on a second row at y = Y0 + TH + HGAP = 187.
    NOW — TW 102, TH 107, HGAP 10, X0 = 21, with a new X3: BRIGHT | THEME | FONT | LAYOUT all on
      row 1 at y 68. 4*102 + 3*10 = 438, so 21 px margins. Nothing else in the function changes —
      same callbacks, same icons, same captions, same lblLayoutName.
    Why — functional grouping and a symmetric outline: a single row of four reads as one group of
      display settings, where 3-then-1 reads as a group plus an afterthought. It is also exactly
      the tile geometry the logger MENU already uses (TW 102, HGAP 10, X0 21), so DISPLAY and
      MENU stop disagreeing about tile size on the same unit.
    Touch target — 102 x 107 px is about 15.7 x 16.5 mm at this panel's 0.154 mm/px. That is not
      a new target size on this unit: it is identical to the eight MENU tiles in the logger
      build. It is the smallest tile in either unit, and still roughly 35% above the ~11.6 mm
      figure the November icon work was judged workable at.
    Known consequence — in a NON-logger build the MENU keeps its 3-column 132 px tiles (the
      #ifdef ALTURA_GPX_LOGGER block in buildMenuUI()), so DISPLAY tiles are narrower than MENU
      tiles there. Four 132 px tiles cannot fit (4*132 + 3*12 = 564 > 480), so the alternative
      for that variant would be to keep LAYOUT on a second row under an #ifdef. Left single-path
      deliberately: the logger build is the one in service, and one code path is worth more than
      cosmetic parity in a variant that is not flashed.
    Scope — buildDisplayUI() only: the two geometry const lines and the tileLayout makeTile()
      call. X0/X1/X2 are all still used by the first three tiles, so no unused locals.
    Revert — TW 132 / TH 107 / HGAP 12, X0 = 30, drop X3, and put tileLayout back to
      "makeTile(scr_display, X0, Y0 + TH + HGAP, TW, TH, layout_toggle_cb)".
```

## v1.1.16-M9N-35

```text
  Roadmap step 1 of the memory assessment (claude/memory-assessment-m9n35.md 7.1): read the stack
  gauges that were never instrumented. Diagnostic only; no behavioural change. Both variants carry
  the handle captures; only the logger variant prints (the [GPX] line is logger-only).
  CHANGE 1 — stack high-water marks for GPS, GPXWR, FLUSH and loopTask join the 10 s [GPX] line.
    WAS — only GPXWEB was measured (v1.0.54-M9N-35 CHANGE 2), and measurement is why its 5,120 B
      was known to be right (3.1-3.3 KB used). GPS (8,192 B), GPXWR (4,096 B) and FLUSH (4,096 B)
      were sized by estimate — 16,384 B allocated blind — and loopTask (LVGL + the WDT feed) had
      never been read at all. v1.1.14 added 2 x GPX_POINT_MAX = 1,024 B of launch-path locals to
      gpsTask with no gauge on it. The handles were discarded at creation (NULL), so the numbers
      could not even be sampled.
    NOW — the line ends "stack left web N gps N wr N fl N loop N B" (uxTaskGetStackHighWaterMark;
      bytes on ESP-IDF, where StackType_t is one byte; 0 means no handle, e.g. FLUSH when the DMA
      fallback is in use). GPXWR's handle is kept at creation; GPS and FLUSH are captured in the
      sketch and passed, with xTaskGetCurrentTaskHandle() for loopTask (setup() runs in it),
      through the new gpxLoggerTaskHandles(), called under ALTURA_GPX_LOGGER. gpxStackLeft()
      null-guards all five. gpx_logger.h gains its own freertos includes: it is included before
      Arduino.h in gpx_logger.cpp.
      THE NUMBERS ARE NOT SIZING DATA YET. With the bench M8N the GPS parse path is idle, so
      gpsTask's watermark reads misleadingly roomy (assessment section 4). Sizing waits for an M9N
      soak — hotspot up, logging on — then one task per revision (v1.1.17+), generous margin kept,
      with this line as the regression guard. The instrumentation is permanent, as GPXWEB's has
      been since v1.0.54.
    CORRECTED same day, on the first boot: fl reads 0 on the logger variant BY DESIGN, not as a
      fallback. ALTURA_DMA_FLUSH sits under #ifndef ALTURA_GPX_LOGGER (v1.0.50-M9N-35 CHANGE 2:
      the DMA path's buffers, task and SPI driver, ~11 KB, were given to the hotspot; the logger
      uses the burst flush). The FLUSH task exists only in the master build, so the logger's
      uninstrumented set was GPS + GPXWR = 12,288 B, not 16,384 B as the WAS above assumed. The
      fl field stays: it is the master build's gauge, and on the logger a nonzero fl would now
      be the alarm, not the expectation.
  Scope — gpx_logger.h: two includes, one prototype. gpx_logger.cpp: four statics, one helper, one
    stored handle, the printf tail. Sketch: two handle captures, one guarded call. No new tasks,
    nothing allocated; four extra watermark reads every 10 s.
  Revert — restore the "web stack left %lu B" tail and drop gpxLoggerTaskHandles(), the statics
    and the two handle captures.
  Test — build both variants; on the logger the READY line must show five figures: web in its
    known 1,796-2,024 B band, gps/wr/loop nonzero; fl 0 on the logger (no FLUSH task there, see
    the correction above) and nonzero only on the master build. Values from the
    M8N bench are watched, not acted on. tests/test_gpx.c untouched.
```

## v1.1.15-M9N-35

```text
  Both findings of the 2026-12-09 code audit (v1.1.10-v1.1.14 change sites, concurrency, buffers
  and bounds, time arithmetic, error paths; no high-severity findings). Both variants.
  CHANGE 1 — the stale comment over the Dual Button pinMode lines is corrected.
    WAS — the v1.0.87-NeoGPS paragraph still said "INPUT (no MCU pull) is correct" three lines above
      code that has been INPUT_PULLUP since v1.0.23-M9N-35 BUG FIX 1. A reader taking the paragraph
      at its word would "fix" the code back to INPUT and reintroduce the floating-pin bug — on the
      production unit, which has no button box fitted: the pins are the open I2C header (21/22 on
      the 3.5"), and the internal pull-up is the only thing keeping them from floating and reading
      as active-low presses. B clears TRIP on a single debounced press.
    NOW — the paragraph states the current truth: both the box-fitted case (its pull-up sits in
      parallel with the internal one) and the box-absent case need INPUT_PULLUP. Comment only; no
      code change.
  CHANGE 2 — the /api/log response buffer no longer clips the heap-low diagnostic.
    WAS — gpxHandleLog built into char b[640], but the worst case is gpxRestartLog (479 B) + the
      up/RAM line (~45 B) + gpxLowNote (119 B) + newline = ~645 B. snprintf truncates safely (no
      overflow), and what it truncates is the tail — gpxLowNote, the v1.0.58 note saying when and
      where a new heap low under 10,240 B happened. The diagnostic was clipped exactly when there
      was something to report, and only when the restart log ran near its 480 B cap (a long crash
      line; today's is ~450 B).
    NOW — b[720]. 75 B of headroom over the computed worst case. The web task's measured stack
      floor is 1,776 B free, so the extra 80 B of stack is covered.
  Scope — one comment block, one buffer size. Nothing else.
  Revert — b back to 640; the comment correction has no reason to revert.
  Test — tests/test_gpx.c: 94 checks, 0 failures (untouched by this revision, run as the gate).
    On the device: /api/log renders the full restart log, and when a heap low under 10,240 B is
    next recorded its "lowest at:" line appears complete at the end of the LOG box.
```

## v1.1.14-M9N-35

```text
  Two findings from the u-blox NEO-M9N documents (D:\Altura\gps-module\M9N: interface description
  UBX-21022436, integration manual UBX-19014286, data sheet UBX-19014285), checked against the
  firmware's full VALSET inventory. CHANGE 1 is both variants; CHANGE 2 parses in both and writes in
  the logger variant only.
  CHANGE 1 — the jamming monitor is told the antenna is active.
    WAS — v1.0.24 BUG FIX 1 set CFG-ITFM-ENABLE and left CFG-ITFM-ANTSETTING (0x20410010, E1) at its
      default, which the interface description's defaults table (Table 84) gives as 0 UNKNOWN. The
      fitted antenna is active: a 28 dB LNA, 3.0-18 V, RHCP. The monitor has been running since
      v1.0.24 with less information than it could have had.
    NOW — CFG-ITFM-ANTSETTING = 2 ACTIVE, added to the same ITFM VALSET frame as the enable, so it
      inherits the three-try, ack-checked path and the existing "[GPS DIAG] VALSET interference
      monitor on:" boot line reports the pair.
    NOT CHANGED — CFG-NAVSPG-SIGATTCOMP stays DIS. Considered and rejected: the integration manual
      (3.1.7.6) says the receiver "trusts [weak] signals less in order to preserve the quality of
      the position solution in poor signal environments", and SIGATTCOMP exists to switch that off
      for installations attenuated "due to antenna placement" — under a roof, behind glass. A
      roof-mounted 28 dB active antenna is the opposite case. Enabling it, AUTO or configured,
      would tell the receiver to trust weak reflected signals more, which under trees means
      trusting multipath more. Revisit only if the antenna is ever moved inside the car.
  CHANGE 2 — NAV-PVT headAcc is parsed and written to the GPX as <altura:hdg_acc>.
    WAS — gpxtpx:course has been written on every point since v1.0.57 from NAV-PVT headMot
      (offset 64). headMot is a velocity-vector heading: its accuracy collapses as speed does, so
      a reader had a course on every point and no way to tell a 0.5 degree one from a 90 degree
      one. The receiver reports exactly that in the same message, headAcc at offset 72 (U4,
      1e-5 deg, "Heading accuracy estimate (both motion and vehicle)", interface description
      3.15.14), and it was never read.
    NOW — ubxHeadAccDeg beside ubxHeadDeg in the NAV-PVT parse; a hdgacc_deg parameter on
      gpxLoggerFix (gpx_logger.h / .cpp, the .ino call site, sim_route.cpp passes 1.0); a
      hdgacc_deg field last in gpx_point_t; gpx_fmt_point writes
      <altura:hdg_acc>%.1f</altura:hdg_acc> after altura:total_km, inside <extensions>.
      altura namespace, not gpxtpx: the Garmin TrackPointExtension v2 schema has no accuracy
      element, and v1.0.99 CHANGE 1 is the record of a validating reader rejecting out-of-schema
      content there. Strava and Garmin Connect ignore the altura elements as they already do
      trip_km / total_km; anything parsing the file gets the value.
      Read, not gated on. The display, the odometer and gpx_decide() are unchanged. If a
      heading-based decision is ever added, this is the field that should gate it, not a speed
      proxy.
    GPX_POINT_MAX 448 -> 512. The element adds 36-40 B to every point: measured by the v1.0.68
      method (both hemispheres, six-figure odometer, 99 sats, a <type>, and headAcc at the widest
      the U4 field can print, 42949.7), the worst case is 432 B. That left 16 B under 448, and
      gpxLoggerFix drops an oversized point silently (gpx_logger.cpp:911, no counter). Two of
      these buffers live on the gpsTask stack at once in the launch path, so +128 B of an 8192 B
      stack. The launch burst (2 ring + 1 current, worst case, with the break) is 1278 B of the
      1536 B pending buffer, so GPX_PEND_BYTES is untouched.
    File growth — a typical point goes from 366 to about 402 B, +10%: sustained 5 Hz is now about
      7.2 MB/hr against 6.6.
  Scope — CHANGE 1: one define, one ubxValAdd. CHANGE 2: one static, one parse line, one parameter
    threaded through four call sites, one struct field, one format element, one limit. Nothing
    new is allocated at runtime.
  Revert — CHANGE 1: drop the K_ITFM_ANTSETTING define and its ubxValAdd. CHANGE 2: drop
    ubxHeadAccDeg and its parse, the hdgacc_deg parameter at gpx_logger.h / gpx_logger.cpp /
    .ino:7821 / sim_route.cpp:74, the field in gpx_point_t, the element and argument in
    gpx_fmt_point; GPX_POINT_MAX back to 448; the three test initialisers lose their last value.
  Test — tests/test_gpx.c: 94 checks, 0 failures, no warnings under -Wall -Wextra (the three
    positional gpx_point_t initialisers gained the new field; the worst-case length test now
    carries a <type> and the widest headAcc). On an M9N the boot line "[GPS DIAG] VALSET
    interference monitor on: ACK" confirms CHANGE 1 (the bench M8N answers no VALSET, so it cannot
    be checked there). For CHANGE 2 open any new GPX: every <trkpt> ends
    ...<altura:total_km>N</altura:total_km><altura:hdg_acc>N</altura:hdg_acc></extensions></trkpt>.
    At speed the value should sit in the low single digits of degrees and climb into the tens as
    the car slows; a point written at a stop will carry a large one. Strava / Garmin Connect must
    still accept the file.
```

## v1.1.13-M9N-35

```text
  Makes the [WEB] trace one line per request, correctly attributed. Both variants. Diagnostic only.
  CHANGE 1 — the trace gates on a handler having run, not on the heap having moved.
    WAS — v1.0.53 printed whenever |after - before| >= 512 B across a gpxWeb.handleClient() call,
      on the reasoning that a heap move meant a request was served. It does not. handleClient() is
      a state machine (HC_NONE -> HC_WAIT_READ -> dispatch -> close) and the web task calls it
      every 2 ms, so a single HTTP request spans several calls: accept, read, dispatch, teardown,
      next accept. Only the dispatch runs a handler and so only the dispatch updates gpxLastUri.
      Every other call that happened to move 512 B reprinted whichever endpoint ran last.
      The effect is asymmetric, which is what made it look like real traffic: the LAST request of
      each cycle is over-reported and the ones before it are not, because each is overwritten by
      the next. loadStatus() in web/index.html requests /api/status then /api/log, once each, on
      one setInterval at 5000 ms — strictly 1:1 — yet the 2026-12-09 trace showed 18 /api/log
      against 6 /api/status in 26.8 s. The 6 is right (one per 4.5 s, the 5 s timer); the 18 is the
      instrument. The tell was four consecutive /api/log lines with byte-identical
      "free before 41656 after 42524": four real requests do not produce identical heap numbers.
      This mattered beyond tidiness. The trace is the instrument for chasing the 6,012 B heap floor
      from the v1.1.11 soak, and it was pointing at whichever endpoint happened to be last in the
      cycle rather than the one doing the allocating.
    NOW — gpxUriSeq, bumped inside GPX_URI(), so it increments exactly once per dispatched handler.
      The task samples it before handleClient() and prints only if it changed. Exact where the heap
      delta was a proxy. Written and read on the web task only, so no volatile and no lock.
      The >= 512 B filter is gone: one line per request is already bounded by the request rate, and
      the heap numbers are still printed, so a large move is still visible.
    BEHAVIOUR CHANGE worth knowing — the onNotFound lambda does not call GPX_URI(), so a 404 now
      prints no line at all. Before v1.1.12 it printed a blank URI; in v1.1.12 it printed the
      previous request's URI. Silence is the least wrong of the three, and a 404 allocates little.
      Add GPX_URI() to the lambda if 404s ever need to appear in the trace.
  Scope — one counter, one comparison. No request path changes; nothing new is allocated.
  Revert — restore the >= 512 B condition and drop gpxUriSeq.
  Test — poll the web UI with the status tab open. /api/status and /api/log should now appear in
    equal numbers, alternating, about one pair every 5 s. Any run of repeated identical URIs with
    identical before/after values means this did not take.
```

## v1.1.12-M9N-35

```text
  Makes the [WEB] per-request heap trace name the endpoint. Both variants. Diagnostic only.
  CHANGE 1 — the [WEB] last line prints gpxLastUri instead of gpxWeb.uri().
    WAS — the print sits after gpxWeb.handleClient() returns, and core 4.0.0's
      WebServer::_handleRequest() ends with:
        _currentUri = "";
        _currentRequestTarget = "";
      so uri() is cleared before control comes back. The %s therefore received an empty string
      on every single call since v1.0.53 added the trace. Every line read
      "[WEB] last  | free before ... after ... min ..." with nothing between "last" and the bar.
      Confirmed against the 2026-12-07 soak log, where all ~83,000 [WEB] lines are blank there.
      Not a symptom of anything on the device — the diagnostic itself could never work.
    NOW — gpxLastUri, the 48-byte buffer filled by the GPX_URI() macro from inside each handler,
      before the clear. That is the same source the web UI's "lowest at: ... last web /api/log"
      line uses, which is why that one has always reported a real endpoint while this one did not.
      All nine registered handlers call GPX_URI(): /, /api/status, /api/files, /dl, /api/del,
      /api/delall, /api/runsclear, /api/log, /update.
    KNOWN GAP, deliberately not fixed here — the onNotFound lambda does not call GPX_URI(), so a
      404 prints whichever URI preceded it rather than the one that 404ed. A browser asking for
      /favicon.ico is the realistic case. Left alone because it is a separate behaviour change and
      this revision is meant to be one substitution; add GPX_URI() to the lambda if 404s ever
      matter to a trace.
  Why it matters — this is the only per-request view of heap movement, and the heap floor
    (6,012 B over the 41 h run) is the open question from v1.1.11. Knowing the heap moved without
    knowing which endpoint moved it is most of the trace's value gone.
  Scope — one identifier. No behaviour change on any request path; the string printed is already
    being maintained for the web UI either way.
  Revert — put gpxWeb.uri().c_str() back.
  Test — poll the web UI and confirm the serial lines now read "[WEB] last /api/status | ..."
    rather than "[WEB] last  | ...". Any endpoint name at all proves it.
```

## v1.1.11-M9N-35

```text
  Fixes the task watchdog reset that has been recorded 7 times. Both variants.
  Evidence — a 35 h hotspot soak (D:\Altura\m9n-gpx-hotspot.log, 2026-12-07 to 12-09) with a
    phone and a PC both polling the web UI. Four boots, all SW_CPU_RESET, but only ONE was a
    crash: boot 2 panicked at 6115 s, and boot 3 then ran 41 h 47 m with ~79,000 web requests
    and a client attached for 15,036 of 15,039 telemetry ticks without a single reset.
    So this is intermittent, not cumulative, and not a leak.
    The watchdog named the offender itself, which no amount of source reading would have given:
      E task_wdt: - IDLE0 (CPU 0)
      E task_wdt: Tasks currently running:
      E task_wdt: CPU 0: GPXWEB
    and the backtrace resolves to a coherent stack:
      WebServer::handleClient() -> WebServer::_parseRequest()
        -> readLineWithLimit(NetworkClient&, String&, ...) -> NetworkClient::read() -> lwip
    Heap is NOT the cause. The 41 h run reached a 6,012 B floor, 2.3x lower than the 14,104 B
    recorded at the crash, and did not trip. That theory is dead; treat the floor as a separate
    watch item, not as this bug.
  CHANGE 1 — WDT_TIMEOUT_S 5 -> 12.
    WAS — core 4.0.0 WebServer.h ships WEBSERVER_MAX_LINE_WAIT 5000 ms (one protocol line) and
      WEBSERVER_MAX_HEADER_WAIT 10000 ms (request line plus all headers), and handleClient()
      sets the client timeout to HTTP_MAX_SEND_WAIT, also 5000 ms, immediately before calling
      _parseRequest(). WDT_TIMEOUT_S was 5, so the watchdog window and the single-line window
      were exactly equal, and _parseRequest() as a whole was allowed twice the watchdog.
      GPXWEB runs at priority 1 on core 0; IDLE0 is priority 0 and only runs when nothing above
      it is schedulable. A client that opens a connection and then stalls part-way through its
      request line keeps the web task schedulable for the full timeout, IDLE0 never runs, and
      the TWDT panics. The library header names this exact case: "a peer that trickles one byte
      per stream timeout keeps handleClient() from returning for as long as it likes."
      A phone that sleeps or roams mid-request is that peer, which is why two clients made it
      more likely and why it never reproduced on demand.
    NOW — 12 s, which clears the library's own documented 10 s ceiling. Not a timeout raised to
      hide a hang: the 10 s is a bounded library limit, not a runaway, and 12 s still catches a
      genuine lock-up in the GPS task, the writer or the UI.
      WDT_TIMEOUT_S only began taking effect at v1.0.96 (CHANGE 2), which replaced the no-op
      esp_task_wdt_init() with esp_task_wdt_reconfigure(). Before that an edit here looked right
      and did nothing. That matters: this edit is only meaningful because of that earlier fix.
    REJECTED, and recorded so it is not retried — capping the library's own waits from
      build_opt.h with -DWEBSERVER_MAX_LINE_WAIT=1500 -DWEBSERVER_MAX_HEADER_WAIT=3000. The
      constants are #ifndef-guarded and the header invites overriding them from the build, so
      this looked like the better fix and was written first. It does nothing. build_opt.h
      reaches the sketch translation unit only, never library ones. Proved rather than assumed:
      WebServer.cpp.o was displaced to force a recompile and came back byte-identical,
      md5 532b6fcd4435e44d8a5c1153810af603 before and after. Reaching WebServer.cpp would need
      platform.local.txt, which is global to the IDE and outside version control, so no.
    ALSO REJECTED for now — moving GPXWEB to core 1. It would remove the starvation outright
      rather than widen the window, but it trades a watched idle task for an unwatched one and
      perturbs scheduling around a 25 Hz GPS task. Held in reserve if a soak still trips.
  CHANGE 2 — gpxRemoveAll yields between batches.
    WAS — 200 passes of up to GPX_RM_BATCH (16) files, so up to 3,200 unlinks, with no yield
      anywhere in the function. It runs on the web task, core 0, the same place as CHANGE 1.
    NOW — vTaskDelay(1) at the end of each pass that removed something. The file-list and
      download handlers already do this (v1.0.71, v1.0.73-74); this was the remaining gap.
    Not implicated in the recorded crash — the backtrace is in request parsing, not a handler.
      Fixed because it is the same failure shape waiting for a large enough card.
  Scope — one constant and one vTaskDelay. No task, priority, core or GPS change. build_opt.h
    is unchanged in both variants.
  Revert — WDT_TIMEOUT_S back to 5 and delete the vTaskDelay.
  Test —
    1. Boot and confirm no "[WDT] config not applied" line. Silence means reconfigure took.
    2. Soak with two clients polling for longer than 6115 s and confirm "crashes recorded"
       stays at 7.
    3. Delete a full card from the web UI and confirm no reset.
```

## v1.1.10-M9N-35

```text
  Adds the readback that proves the SBAS PRN mask actually took. Both variants.
  Diagnostic output only — nothing changes in a production build.
  Why — v1.1.8 CHANGE 2 writes CFG-SBAS-PRNSCANMASK and the boot CFG row reports whether the
    VALSET was ACKed, but an ACK only says the frame was well formed and accepted. It does not
    say what the module ended up holding. With the bench unit carrying an M8N, which cannot
    execute a VALSET at all, there has been no way to confirm the eight-byte item landed.
  CHANGE 1 — ubxValGet64, a VALGET for eight-byte items.
    WAS — ubxValGet computes nb = 1, 2 or 4 bytes and returns through a uint32_t*. That is the
      same four-byte ceiling on the read side that ubxValAdd had on the write side until
      v1.1.8 CHANGE 1, so an X8 key could not be read at all.
    NOW — a separate ubxValGet64 handling the eight-byte case and returning a uint64_t.
      Separate rather than widened: ubxValGet has a dozen callers, none of which want 64 bits,
      and changing its signature would touch all of them for no gain.
      It refuses a key whose size bits are not 5, so it cannot be pointed at a 1, 2 or 4-byte
      item by mistake. The VALGET response is version + layer + position + key + value =
      4 + 4 + 8 = 16 bytes, exactly the existing rsp buffer, so nothing grows.
  CHANGE 2 — the mask is read back in the diagnostic block.
    Sits with the existing CFG-RATE-MEAS, DYNMODEL, MINELEV, GNSSSPEED_THRS and UART1OUTPROT-NMEA
    readbacks, inside #ifdef ALTURA_GPS_DIAG, and prints 0 as "scan all SBAS PRNs" or anything
    else as "NOT 0 — the write did not take". 0x0000000000072b88 specifically means the module
    default stands, which leaves EGNOS PRN 121 and WAAS PRN 135 unsearched.
    Printed as two 32-bit halves rather than trusting %llu on this toolchain.
  Scope — one new function and five lines inside the existing #ifdef ALTURA_GPS_DIAG block.
    That block is NOT conditional in practice: line 8097 carries a bare "#define ALTURA_GPS_DIAG"
    with no guard around it, so the diagnostics compile into every build, shipping ones included.
    The readback therefore runs on a normal unit with nothing special flashed — confirmed by
    strings on the production image, which holds 28 [GPS DIAG] literals and the new
    CFG-SBAS-PRNSCANMASK line. The image is 544 bytes larger than v1.1.9 (2,746,464 against
    2,745,920), which is this change compiled in, not alignment drift.
    ubxValGet64 has no symbol of its own in the .elf because it has exactly one caller and -O2
    inlines it; that is not the linker dropping it.
  Revert — delete ubxValGet64 and the readback.
  Test — needs an M9N. No special build: the stock image prints this.
    1. Open the Serial Monitor at 115200 and reset the unit. The boot transcript should carry
       "[GPS DIAG] readback CFG-SBAS-PRNSCANMASK 0x0000000000000000  (0 = scan all SBAS PRNs)".
       Anything else means v1.1.8 CHANGE 2 is not doing what it claims.
    2. "[GPS DIAG] MON-VER hw" in the same transcript confirms the module really is an M9N.
    3. Then the GPS screen checks: CFG reads OK, FIX reads "3D WAAS" outdoors once
       corrections are applied.
    Catching the boot lines means attaching the monitor fast — the 3 s grace period is
    ALTURA_BOOT_SERIAL_WAIT at line 8102, deliberately commented out since v1.0.92 because it
    delayed every power-on in a car. Uncomment it for bench work only.
```

## v1.1.9-M9N-35

```text
  One bug fix in the VALSET builder. Both variants. No functional change on the wire.
  BUG FIX 1 — widen the value before shifting it into the frame.
    WAS — for (uint8_t i = 0; i < n; i++) ... ((value >> (8 * i)) & 0xFF), with value a uint32_t.
      That was correct while n was at most 4. v1.1.8 CHANGE 1 allowed n = 8 for the X8 types, and
      from then on iterations 4 to 7 shifted a 32-bit operand by 32, 40, 48 and 56. A shift at or
      beyond the width of the operand is undefined behaviour.
      It did not misbehave: xtensa-gcc masks the shift count to five bits, so bytes 4-7 repeat
      bytes 0-3. The only eight-byte item this firmware writes is CFG-SBAS-PRNSCANMASK = 0, where
      the repeat is four more zero bytes, so the frame emitted by v1.1.8 was byte-for-byte correct.
      Correct by luck, and only for zero.
    NOW — the value is copied into a uint64_t first and shifted there. Same bytes for every item
      this firmware writes today; defined behaviour, and right for a non-zero eight-byte value if
      one is ever needed.
    Found by hand-checking the byte layout rather than by a failure, because the bench unit has an
      M8N fitted and cannot execute a VALSET at all to test against.
  Scope — two lines in ubxValAdd. Nothing else.
  Revert — shift value directly again, and do not pass n = 8.
  Test — needs an M9N on the bench. v1.1.8 and v1.1.9 should produce an identical VALSET frame, so
    the observable test is the same one v1.1.8 still owes: the GPS screen CFG row reads OK rather
    than FAIL, which is what proves the eight-byte item was accepted.
  Note on the bench unit — the M8N currently fitted reports CFG: FAIL 3 R0, and that is expected,
    not a regression. UBX-CFG-VALSET is a generation-9 message, so the output, navigation and rate
    VALSETs all fail on an M8: three. The constellation block reads back with ubxValGet first,
    that readback also fails, sigReadOk goes false, the write is never attempted and ackSig keeps
    its not-sent sentinel of 2, contributing nothing. Three is the whole count. POLL RATE 0 Hz and
    the dashed fields follow from the same cause: the module stays at its NMEA default while the
    firmware listens for UBX at 115200.
```

## v1.1.8-M9N-35

```text
  SBAS: search for the satellites that actually exist, and show when corrections are being used.
  Both variants. Prompted by a customer taking a unit to Italy for tarmac testing in January.
  Context — the receiver had SBAS enabled and was outputting the right message all along, but the
    firmware set no CFG-SBAS-* item and read no differential flag, so the module ran on u-blox
    defaults and nothing about SBAS ever reached the screen. Reading the SPG 4.04 interface
    description (UBX-21022436) showed the defaults are mostly right and one is badly wrong.
    USE_DIFFCORR already defaults to 1 and USE_INTEGRITY to 0 — exactly what we would have set,
    so no change is needed there and none is made. PRNSCANMASK is the problem.
  CHANGE 1 — the VALSET builder can emit an eight-byte value.
    WAS — size = (key >> 28) & 7, then n = 1, 2 or 4 bytes. Size 5 fell through to 4.
    NOW — size 5 writes eight bytes. Interface description 5.2 lists "0x05: eight bytes" for the
      U8 / I8 / X8 types. CFG-SBAS-PRNSCANMASK is X8, so without this the item would have gone out
      four bytes short, the frame length would not have matched the key, and the module would have
      NAKed the whole VALSET — taking the dynamic model, elevation mask and speed threshold in the
      same frame down with it. Found before flashing, not after.
      value stays uint32_t and an eight-byte item is written zero-extended. Exact for every key
      this firmware sets; a key needing more than 32 bits would truncate, and none does.
  CHANGE 2 — CFG-SBAS-PRNSCANMASK (0x50360006) is set to 0, search all SBAS PRNs.
    WAS — unset, so the module default 0x0000000000072b88 stood: a fixed list of nine PRNs —
      123, 127, 128, 129, 131, 133, 136, 137, 138.
    NOW — 0, which the interface description defines as auto-scanning all SBAS PRNs.
      The default is wrong in both markets. EGNOS operates on PRN 121 and 136; 121 is not in the
      default list at all, and 123, which is, has been in test mode, which USE_TESTMODE=0 refuses.
      So in Europe the module searched for one of the two operational birds. WAAS operates on
      131, 133 and 135; 135 is not in the default list, while 138 — which is — was decommissioned
      in 2022. So in North America it searched two of three and hunted a dead satellite.
      0 is a superset of the default: it can only add satellites, never remove one. Preferred over
      a region-specific mask because EGNOS has reshuffled PRNs repeatedly and a hardcoded list
      would strand a unit in the field with no symptom but silence.
      Placed in the navigation VALSET block: CFG-SBAS does not reset the GNSS subsystem. That
      warning belongs to CFG-SIGNAL (5.9.22) and not to CFG-SBAS (5.9.20), which is why this needs
      none of the read-back-first handling the constellation block does.
  CHANGE 3 — UBX-NAV-SBAS is enabled on UART1 at 1 Hz.
    CFG-MSGOUT-UBX_NAV_SBAS_UART1 = 0x2091006b, rate 25, matching NAV-SAT and MON-RF.
    Payload is 12 + cnt*12, about 56 bytes with three SBAS satellites, against a 115200 link
    already carrying roughly 3.9 kB/s of an 11.5 kB/s budget. Under half a percent.
  CHANGE 4 — diffSoln and the SBAS system are read and published.
    WAS — ubxFillFix read NAV-PVT byte 21 and used bit 0 (gnssFixOK) only.
    NOW — bit 1 of that same byte is diffSoln, "differential corrections were applied". The byte
      was already in hand; only the bit was being thrown away. NAV-SBAS byte 6 (sys) gives the
      augmentation system: 0 WAAS, 1 EGNOS, 2 MSAS, 3 GAGAN. Both travel to the UI the way
      fixType already does — global, then rally under dataMutex, then snapshot.
  CHANGE 5 — the FIX row names the system when corrections are applied.
    WAS — "3D", "2D" or "NONE".
    NOW — "3D EGNOS" while corrections are being applied, "3D" when they are not.
      It shares the FIX cell rather than taking a row: the GPS table is full at 20 fields over two
      columns of ten, and the one attempt at an eleventh row was reverted as a bug in
      v1.3.5-NeoGPS-35. "3D EGNOS" is eight characters in a 120 px cell at about 8 px per
      character in montserrat_16. The system name is shown rather than the PRN so the reading
      means the same thing in Europe, North America or Japan.
  Scope — gpsTask configuration and parsing, one VALSET builder fix, two rally fields, one display
    string. No threshold, no navigation parameter, no constellation change, no NVS key.
  Not changed — USE_DIFFCORR, USE_INTEGRITY, USE_TESTMODE and USE_RANGING are left at their
    defaults, which the interface description confirms are already the values we want. Writing
    them would be a no-op and would only add items that could NAK.
  Revert — drop the PRNSCANMASK item and the NAV-SBAS message; the rest is read-only and display.
  Test — on hardware, outdoors with sky view:
    1. The FIX row should read "3D WAAS" here in Wisconsin once a WAAS GEO is acquired and
       corrections are applied. Before this change it read "3D" whatever SBAS was doing.
    2. hAcc on the GPS screen should settle slightly lower with corrections applied than without.
    3. The boot CFG row must still read OK: a NAKed VALSET from CHANGE 1 would show there.
    4. For the Italy unit the same row should read "3D EGNOS".
```

## v1.1.7-M9N-35

```text
  Two fixes found by auditing v1.1.6. Both variants. No new behaviour.
  BUG FIX 1 — HOLD voids a pending catch-up.
    WAS — v1.1.6 CHANGE 4 tested holdDisplay where the catch-up fires, not where it was armed.
      That closed the case where a whole blackout sat inside a hold, and left open the case that
      straddles the release: HOLD on, fix lost (catch-up arms, anchored mid-hold), RES, fix
      regained. At the regain holdDisplay is false, the test passes, and the straight-line distance
      from the drop point to the regain point is added — including every mile driven while held.
      Only reachable with LOST FIX set to CATCH-UP; FREEZE, the default, already cancels at 3495.
    NOW — hold_cb sets cuCancelReq on both transitions.
      On engage it drops a catch-up armed before the hold; on release it drops one armed during it.
      Any blackout straddling a HOLD edge is dropped whole. That loses at most one blackout and can
      never invent distance, which is the trade FREEZE already makes.
      This is the established idiom, not a new mechanism: CLR TOTAL (3246), CLR TRIP (3261),
      ADJUST CONFIRM (2658), lost-fix FREEZE (3495) and F RESET (3808) all do exactly this. HOLD
      was the one event that invalidates pending distance and did not.
  BUG FIX 2 — the HOLD flag is read once per fix.
    WAS — three separate reads of holdDisplay inside one fix iteration: the distance guard, the
      moving-time guard and the catch-up test. A tap landing between two of them could count a
      step into distance but not into moving time, or the reverse.
    NOW — const bool held, taken once beside reAnchor, used by all three.
      One fix interval is about 0.0007 mi and 40 ms at 25 Hz, so nothing was measurably wrong.
      But holding distance and moving time in step is the entire purpose of v1.1.6 CHANGE 3, and
      a guard that can disagree with itself does not serve it.
  Scope — hold_cb gains one line; gpsTask gains one local and three guards change which flag they
    read. No threshold, no pin, no display path, no NVS key, no label.
  Verified unchanged by the same audit — the anchor and lastFixMs still advance unconditionally,
    which is what keeps the first fix after RES to one interval; the sanity-rejection path still
    withholds lastFixMs deliberately (7809-7815) and HOLD does not disturb it; gpx_logger reads no
    rally distance at all, so GPX logging is structurally independent of the hold, not merely
    intended to be; avgDistBase stays untouched; rejectedSteps stays outside the guard.
  Revert — drop cuCancelReq from hold_cb and return the three guards to reading holdDisplay.
  Test — needs LOST FIX = CATCH-UP to exercise BUG FIX 1:
    1. Set LOST FIX to CATCH-UP. Note TOTAL. HOLD on. Drive. Block the antenna to drop the fix.
       Keep driving. Press RES. Unblock. TOTAL must not jump when the fix returns.
    2. Repeat without the hold: a normal blackout must still catch up as before.
    3. Re-run the v1.1.6 tests; none of their outcomes should change.
```

## v1.1.6-M9N-35

```text
  HOLD now stops the odometer, not just the screen. Both variants.
  Why — HOLD froze the display and nothing else: distance kept accumulating behind the frozen
    numbers, so backing up to a missed junction added miles the crew then had to nudge out with
    ADJUST. holdDisplay was read in three places (4562, 6692, 6903), all display paths, and never
    by gpsTask.
  CHANGE 1 — holdDisplay is volatile.
    WAS — static bool. Written by the LVGL task, read only by the LVGL task.
    NOW — static volatile bool. gpsTask on core 0 reads it, as it already reads cfgMinSpdMph,
      cfgLostFix and cfgDistUnit, each volatile for the same reason.
    Scope — one declaration.
  CHANGE 2 — the distance step is skipped while held.
    WAS — inside the GPS_MAX_STEP_MI test, intervalTrip / totalTrip / linkDistMi each took the
      step unconditionally.
    NOW — the three adds and the rollover sit behind if (!holdDisplay).
      The step is discarded, not deferred. Miles driven while held are gone, which is the point.
      linkDistMi is inside the guard, so the 4.3" Recce distance freezes with the 3.5" odometer.
      The anchor is untouched and still advances unconditionally at every valid fix, as it always
      has. That is what makes this safe: the first fix after RES measures one interval, not the
      whole held leg. Without it that fix would either land the entire hold in one step or exceed
      GPS_MAX_STEP_MI and be struck out, leaving the odometer short and rejectedSteps up by one.
      rejectedSteps stays outside the guard — a spike is a data-quality fact whether held or not.
  CHANGE 3 — moving time freezes with the distance.
    WAS — movingTimeMs += dtMs on every gate-passing fix.
    NOW — behind the same guard, with the avgSpeed recompute.
      AVG is (totalTrip - avgDistBase) / movingHours. Freeze the numerator and not the denominator
      and AVG decays for the length of every hold and reads low from then on.
      This is the opposite treatment to ADJUST, deliberately. ADJUST excludes itself from AVG via
      avgDistBase because it is a correction to a reading. A hold is not a correction: the time and
      the distance both genuinely did not count, so both stop and avgDistBase is not touched.
  CHANGE 4 — a catch-up cannot hand back what the hold refused.
    WAS — on regain after a fix loss, the straight-line blackout distance was added if plausible.
    NOW — && !holdDisplay added to that test, so the leg is dropped rather than applied on RES.
      The arming state is cleared above the test regardless, so a catch-up that falls during a hold
      is spent, not carried over to fire later.
  Scope — gpsTask accumulation only, plus the one declaration and the version strings. No change to
    the button, the label, the blink, the NVS set, or any display path.
  Not changed, deliberately — session max speed still rises while held (it is a speed, not a
    distance, and the ask was distance). Worth revisiting: a crew holding through a fast transit
    will see maxSpeed climb while everything else is frozen, which is arguably inconsistent.
    HOLD also remains indefinite with no auto-timeout, confirmed as wanted. The cost of forgetting
    to release is now real distance rather than a stale screen, and the 500 ms blink is the only
    cue. The label stays HOLD / RES.
  Revert — drop the four guards and return holdDisplay to static bool.
  Test — on hardware, with a drive:
    1. Note TRIP, press HOLD, drive a measured distance, press RES. TRIP must be unchanged.
    2. Confirm the first reading after RES is not a jump — the anchor test. Watch for one large
       step or a rejectedSteps increment on the GPS screen at the moment of release.
    3. Hold stationary for a minute, release, confirm AVG has not dropped.
    4. GPX: a track logged across a hold should still contain the held leg — logging is untouched
       by design, so the track and the odometer will disagree across a hold. That is intended.
    5. If a fix drops and regains during a hold, the blackout distance must not appear on RES.
```

## v1.1.5-M9N-35

```text
  Notices only. No code change, no behaviour change, no size change. Both variants.
  NOTICES — the Font Awesome icon files are added to OFL.txt and FONTS.md.
    WAS — both sketches have always carried eight fa_*.c files (fa_circle_half_48, fa_clock_48,
      fa_desktop_48, fa_font_48, fa_route_48, fa_sliders_48, fa_undo_32, fa_undo_48) and neither
      notice mentioned them. FONTS.md listed 49 files in the sketch root and the real number was
      57. The omission was found on 2026-12-05 while writing the 4.3" sketch's own notices, by
      reading the generator header of every font file in both sketches rather than trusting the
      existing list.
    NOW — both files cover them. OFL.txt gains a Font Awesome 5 Free notice and FONTS.md lists the
      eight files and explains why they fall under the same carve-out.
      The licence is the OFL, not CC BY 4.0. Font Awesome Free splits its terms: CC BY 4.0 for the
      icons packaged as .svg and .js files, the SIL OFL 1.1 for the web and desktop font files,
      MIT for the rest. These arrays were generated from
      FontAwesome5-Solid+Brands+Regular.woff — a web font file — so the OFL governs them and they
      sit beside the eight text faces rather than needing an attribution notice of their own.
      Font Awesome does carry a Reserved Font Name, "Font Awesome", copyright Fonticons, Inc.
      Condition 3 is not engaged: these are icon glyphs drawn in the interface and the name is
      never presented to the user, unlike the four faces relabelled in v1.1.3 and v1.1.4. No
      rename is needed and the filenames are unchanged.
    Scope — OFL.txt and FONTS.md in both 3.5" folders, which remain byte-identical to each other.
      No .c, .h or .ino content touched beyond the version strings. The same entry was added to
      the 4.3" M9N sketch's notices under v1.0.29-DD43-M9N.
    Revert — drop the Font Awesome notice from OFL.txt and the eight fa_* lines from FONTS.md.
      Not advisable: the files ship in the firmware and the OFL requires the notice to travel
      with them.
    Test — documentation only; nothing to test on the unit. Confirm the compiled size is
      unchanged from v1.1.4-M9N-35, which is the check that no code was altered.
  STILL OUTSTANDING — the DIN 1451 digitisation remains the one unresolved licence, and the
    per-file headers recommended in FONTS.md are still not written.
```

## v1.1.4-M9N-35

```text
  One change and a notice correction, following the two outstanding font source files being
  located. Licence compliance, not behaviour. Both variants.
  CHANGE 1 — the Carrois face is relabelled "Tech Mono"; its reserved name is "Share".
    WAS — the picker read "ShareTechMono" and the DISPLAY tile "Share Tech Mono". v1.1.3-M9N-35
      left both alone because the source TTF had not been found and OFL.txt recorded the font as
      unidentified. The file has now been read: "Copyright (c) 2012, Carrois Type Design, Ralph du
      Carrois (post@carrois.com www.carrois.com), with Reserved Font Name 'Share'", SIL Open Font
      License 1.1, family "Share Tech Mono".
      The reserved word is "Share" alone — the distinctive part of the name, not the whole of it.
      That is the pattern the OFL FAQ recommends to authors: reserve the unique word and leave
      generic typographic terms free, its own example being that the author of "Foobar Sans" would
      reserve "Foobar" but not "Sans". Condition 3 covers a name containing the reserved word as
      well as one equal to it, so a Modified Version may not be called "Share Tech Mono" either.
      The arrays here are Modified Versions on the same reasoning as v1.1.3-M9N-35 CHANGE 1, and
      the FONT screen is where the name reaches the user.
    NOW — both lists read "Tech Mono": the remainder of the family name once the reserved word is
      removed, which reserves nothing. The two lists previously held different spellings because
      the tile column is 112 px and needed the name in three words to wrap; at nine characters one
      spelling now serves both, and the comment explaining the split is gone.
      The sharetechmono_*.c filenames are unchanged. They are internal and never presented to a
      user, which is what condition 3 addresses.
  NOTICES — OFL.txt and FONTS.md corrected.
    WAS — OFL.txt carried a "NOT YET IDENTIFIED" section saying no source file could be found for
      LCD or Share Tech Mono and that their terms were unknown and had to be settled before units
      were sold. FONTS.md listed confirming the LCD licence as outstanding.
    NOW — both are identified from their own name tables and have proper notices.
      LCD is "Copyright (c) 2015 Fredrick Brennan <copypaste@kittens.ph>", SIL Open Font License
      1.1, and declares NO Reserved Font Name — so the "LCD" label needs no change and the font
      does not need replacing. That was the one expected to be the problem; it is clean, and the
      Carrois face, expected to be fine, is the one that needed the rename.
      The "NOT YET IDENTIFIED" section is removed, the "RESERVED FONT NAMES — ACTION NEEDED"
      section is rewritten as a record of all four relabellings with the version each happened in,
      and the licence now lists LCD and Share Tech Mono among the fonts it covers. The DIN 1451
      digitisation is now the only unresolved licence in the project.
    Scope — .ino, both variants: FONT_NAMES[], TILE_NAMES[] and the comment above it; header
      version string and FIRMWARE_VERSION_BASE. OFL.txt: two notices added, one section removed,
      one rewritten, the licence scope line extended. FONTS.md: the OUTSTANDING list. The 4.3"
      driver display carries the same label change as v1.0.29-DD43-M9N. _sim stays at
      v1.0.87-M9N-35; _RICHO and _ARGONAUT at v1.0.42-M9N-35.
    Revert — restore "ShareTechMono" and "Share Tech Mono" and the comment. Not to be done without
      written permission from Carrois Type Design.
    Test — on the FONT screen, the eighth entry reads "Tech Mono" in the picker and on the DISPLAY
      tile, and the face itself is unchanged. Host suite is unaffected: no logger code is touched.
```

## v1.1.3-M9N-35

```text
  One change. Licence compliance, not behaviour: nothing on the unit works differently.
  CHANGE 1 — the FONT screen no longer shows three names it is not entitled to show.
    WAS — the picker and the DISPLAY tile labelled the faces "B612", "DSEG14", "DSEG7" and
      "Segment7". Three of those are claimed by their authors. The DSEG fonts carry
      "Copyright (c) 2018, keshikan, with Reserved Font Name \"DSEG\"" and Segment7 carries
      "Copyright (c) 2014, Cedric Knight, with Reserved Font Name \"Segment7\"". Condition 3 of
      the SIL Open Font License forbids a Modified Version from using a Reserved Font Name, and
      says the restriction applies to the primary font name presented to users. The faces here
      ship as rasterised, subset C arrays, which makes them Modified Versions, and the picker is
      exactly where the name is presented to the user. B612 is a separate matter: no reserved
      name, but the font carries "PolarSys, PolarSys B612 and B612 are trademarks of The Eclipse
      Foundation", and a product offered for sale should not display someone else's trademark as
      a feature name.
    NOW — B612 reads "Cockpit", the face's purpose and what the manual already called it.
      DSEG14 reads "Seg 14", DSEG7 reads "Seg 7", Segment7 reads "Calc", after its author's
      description of it as a calculator display face. Montserrat, DIN1451, LCD and Share Tech
      Mono reserve nothing and are unchanged.
    Scope — FONT_NAMES[] and TILE_NAMES[] only. The fonts themselves, their order, the glyph
      data and the NVS key font_idx are all untouched; a unit that comes up on index 1 still
      comes up on the same face, now called Cockpit.
    Revert — restore the two arrays to the names above. Doing so puts the reserved names back on
      screen, so it should not be done without permission from keshikan and Cedric Knight.
```

## v1.1.2-M9N-35

```text
  One change, from a survey of other open-source GPX loggers and of how Strava, Garmin and similar
  readers actually treat the format. Both variants.
  CHANGE 1 — a <trkseg> break that spans unobserved movement is marked <type>gap</type>.
    WAS — seg_pending is set from three places: a gap in fixes longer than GPX_SEG_GAP_MS
      (gpx_decide.c, the tunnel case), a run of GPX_JUMP_MAX rejected jumps (the old reference was
      wrong), and a TRIP reset. All three produced an identical GPX_F_NEWSEG, so the written file
      could not say why a segment ended.
      That matters because <trkseg> is widely mishandled. Strava's own forum answer to a report
      that its importer ignores trkseg was that excluding the distance between segments "is
      currently not possible. This is the way our system currently works" — so Strava adds the
      straight line from the last point of one segment to the first of the next into total
      distance. It is not a Strava quirk: the same defect keeps being found independently in other
      GPX readers, where flattening segments into one point list "invents movement across recording
      gaps".
      Altura's two-tier segmentation already limits the damage, which is worth recording because it
      was not designed for this. A 20 s junction stop breaks the segment where the car is
      stationary, so a flattening reader adds about nothing. A stop of GPX_FILE_STOP_MS or more
      starts a new file, and no reader can join two files. The exposure is the middle case only:
      a break from lost fixes or a jump run, where the car genuinely moved while the receiver was
      not watching. That is the one join a flattening reader turns into phantom distance.
    NOW — the two unobserved-movement sources also set gap_pending, and the point that opens the
      new segment carries GPX_F_GAP, written as <type>gap</type>. A stop-driven or TRIP-driven
      break does not set it: the car was stationary there and the join costs no distance.
      <type> already carried "stop" and "trip0" (v1.0.64-M9N-35 CHANGE 1), so this adds a third
      value to an existing element in its existing schema position, between <time> and <sat>.
      GPX_F_GAP is 0x80, the last free bit of the uint8_t gpx_decide() returns.
      In gpxLoggerFix() the kind precedence is STOP, then TRIP0, then GAP, because only one <type>
      can be written and the first two say more about the point itself. A TRIP reset happens at a
      control with the car stationary, so a gap masked by trip0 is not the dangerous case.
      This does not make Strava behave. Strava will still join the segments and still count the
      line across the gap. What changes is that the file now says which joins are fictional, so
      our own tooling, the phone page, and any reader that cares can tell the difference. The
      honest summary is that this is a marker, not a fix; the format gives us no way to force a
      reader to honour a break it has decided to ignore.
    Scope — gpx_decide.h: GPX_F_GAP, gap_pending, the header comment. gpx_decide.c: the two sites
      that set it (fix gap, jump run) and the three that emit and clear it. gpx_format.h:
      GPX_KIND_GAP. gpx_format.c: the <type> ternary. gpx_logger.cpp: the kind precedence.
      tests/test_gpx.c: test_gap_marker() plus assertions in test_jump() and test_format().
      .ino: header version string and FIRMWARE_VERSION_BASE. _sim stays at v1.0.87-M9N-35;
      _RICHO and _ARGONAUT at v1.0.42-M9N-35.
    Revert — drop GPX_F_GAP, gap_pending, GPX_KIND_GAP, the <type>gap</type> branch, the third
      term of the kind precedence, and the five new checks.
    Test — host suite 92 checks, 0 failures under -Werror with ASan and UBSan (was 87). The new
      test drives a 6 s tunnel in which the car covers 100 m and asserts NEWSEG and GAP together,
      that GAP does not leak onto the following point, and that a GPX_SEG_STOP_MS stop produces
      NEWSEG without GAP. One note from writing it: basing the restart clock on the last written
      point rather than on the current clock makes t - last_fix_ms underflow and look like a fix
      gap. That cannot happen in the firmware, where t is millis() and monotonic, but it is a
      trap for anyone writing further tests.
```

## v1.1.1-M9N-35

```text
  Two changes: the wording of one hotspot note, and the font on the two paired-state Bluetooth
  buttons. Both variants. No behaviour changes. The partition work discussed alongside these
  (reclaiming the unused spiffs region, and the matching PartitionScheme=custom in sketch.yaml) is
  deliberately NOT in this release; it is a separate change with a USB-reflash requirement.
  CHANGE 1 — the hotspot-on note is shortened so it holds two lines with margin.
    WAS — NOTES[2] and NOTES[3] both ended "OFF restarts the unit to MAIN with the Bluetooth button
      on." — 59 characters. lblWifiNote is a 456 px box at y 276 on a 320 px screen, in
      lv_font_montserrat_14. At the ~8.0 px per character that the timer-panel comment measures
      ("12.34" at 16 px is ~40 px), that line is about 472 px against a 456 px box at 16 px, and
      about 431 px at 14 px. It fits today, but within roughly 3% of the box: one reworded sentence
      from wrapping to a third line and running off the bottom of the screen.
    NOW — both read "OFF restarts to MAIN; the Bluetooth button is on." — 49 characters, about
      392 px at 16 px, roughly 64 px of clearance. A semicolon joining two complete statements
      rather than a clause trailing a modifier. "Bluetooth button" is kept deliberately: it is the
      wording v1.0.62-M9N-35 CHANGE 1 chose over the vaguer "the button", and it names the Altura
      Button accessory rather than a screen control.
      This does not enable a move to lv_font_montserrat_14 -> _16. That would leave two lines
      ending near y 316 on a 320 px screen, 4 px of clearance, with the LAST RUNS column headers at
      58 px pitch as a second unverified risk, all for 13.3 KB. montserrat_14 stays.
  CHANGE 2 — the paired-state Bluetooth button labels drop from 36 px to 32 px.
    WAS — with the button paired, lblPairTxt and lblForgetTxt used lv_font_montserrat_36. The
      comment at that site recorded why 40 px was not used: with LV_SYMBOL_BLUETOOTH and
      LV_SYMBOL_TRASH in front, 40 px text is wider than the 225 px buttons.
    NOW — both use lv_font_montserrat_32, which is narrower again, so the fit only improves. The
      unpaired state still uses 40 px, as before.
      The size saving is a link effect, not a configuration change. The map file shows the font
      arriving as libraries/lvgl/font/objs.a(lv_font_montserrat_36.c.o) at 56.1 KB of .flash.rodata
      — an archive member, pulled in only because something referenced it. These were the last two
      references in this sketch, so the linker no longer pulls it.
      LV_FONT_MONTSERRAT_36 is deliberately left enabled in libraries/lv_conf.h. That file is shared
      by every sketch in the Arduino folder, and more than twenty of them still reference the font:
      the 4.3" driver display and its M9N / ARGONAUT / RICHO variants, altura_rally_4910, the
      neogps 6M / imu / M8 / M8_35 / cyd builds, the m9v and udr builds, and _bench, _sim,
      _TOUCHCAL and _v1042. Disabling it there would break all of their builds and save this sketch
      nothing it does not already get from gc-sections.
    Scope — .ino, both variants: the two NOTES strings; the two lv_obj_set_style_text_font calls in
      the paired branch and the comment above them; header version string and
      FIRMWARE_VERSION_BASE. lv_conf.h untouched. _sim stays at v1.0.87-M9N-35; _RICHO and
      _ARGONAUT at v1.0.42-M9N-35.
    Revert — CHANGE 1: restore the 59-character line in both NOTES entries. CHANGE 2: put
      lv_font_montserrat_36 back at the two sites; the archive member returns on its own.
    Test — on the BLE screen with the button paired, RE-PAIR and FORGET must still read clearly and
      must not touch the button edges. On the WI-FI screen with the hotspot on, the note must hold
      two lines and clear the bottom of the screen, with and without a card. Compare the reported
      sketch size against v1.1.0's 2,802,784 bytes to confirm the font left the link.
```

## v1.1.0-M9N-35

```text
  One change, and a minor version rather than a patch because it changes what the GPS LIVE DATA
  screen shows, not only how it behaves. Both variants. Nothing outside scr_gps and the MON-RF
  handler is touched.
  CHANGE 1 — GPS LIVE DATA: three rejection rows become one, and the two freed rows show the
    receiver's AGC and noise floor.
    WAS — the right column ended LLF / REJ STP / REJ SAN: rally.lastLocFalse (blackout events,
      valid -> invalid location transitions), rally.rejectedSteps (odometry ticks dropped by
      GPS_MAX_STEP_M, a jump over 30 m) and rally.sanityRejections (ticks dropped by
      GPS_SPEED_SANITY_MPH). All three are declared together, commented "session diagnostics", and
      reset together with the ODO and on factory reset. REJ STP and REJ SAN used identical bands
      (0 clean, 1-4 amber, 5+ red); LLF had none. All 20 field slots were occupied
      (GPS_NUM_FIELDS 20 across GPS_NUM_ROWS 10 in two value columns), so nothing new could be
      added without growing the table.
      MON-RF has been polled at 1 Hz since v1.0.10-M9N-35 CHANGE 1 (CFG-MSGOUT-UBX_MON_RF_UART1,
      key 0x2091035A, rate 25 against the 25 Hz nav rate). The handler read jammingState from block
      byte +1 and jamInd from +16, then discarded the rest of a frame it already had in hand.
    NOW — field 16 is REJECTS, carrying step/sanity/blackout in one cell, e.g. "0/0/0". Its band is
      the worse of the old two; both used the same thresholds, so nothing is lost. Fields 17 and 18
      become AGC and NOISE, read from the same MON-RF block the jamming state comes from:
      noisePerMS at block +12 and agcCnt at +14 (NEO-M9N interface description section 3.14.9 puts
      them at payload 16 + n*24 and 18 + n*24; the block starts at 4). AGC is shown as a percentage
      of full gain rather than the raw 0..8191, because "96%" says the front end is straining and
      "7864" does not. Both read "---" until a MON-RF frame has arrived.
      AGC deliberately carries no colour band. A disconnected active antenna drives AGC toward
      maximum and that is the value worth flagging, but what counts as high on this board is
      unknown until it has been seen on real hardware, and a guessed threshold would either cry
      wolf or stay silent when it matters. The band slot freed by the merge is left zeroed and
      reserved for it.
      Nothing moves on screen: indices 16, 17 and 18 are reused in place, so GPS_NUM_ROWS stays 10
      and every other row keeps its position. No font change, no scrolling, no renumbering — unlike
      v1.3.2 CHANGE 3, which grew the table to 11 rows and was reverted by v1.3.5 CHANGE 1.
    Not done — an ANTENNA row, which is what prompted this work. See v1.0.99-M9N-35 CHANGE 1's
      note: MON-RF antStatus (+2) and antPower (+3) report what an external antenna supervisor
      circuit detects through ANT_DET / ANT_SHORT_N, and with no such circuit they mirror the
      supply setting — the v1.3.5-NeoGPS-35 CHANGE 1 fault. AGC is the honest substitute: measured
      inside the receiver, so it cannot report healthy for a disconnected antenna.
    Scope — .ino, both variants: GPS_ROW_REJECTS / GPS_ROW_AGC / GPS_ROW_NOISE replacing
      GPS_ROW_LLF / GPS_ROW_REJSTP / GPS_ROW_REJSAN; GPS_HEADERS; the ubxRfNoise / ubxRfAgc
      statics; rally.rfNoise / rally.rfAgc and both copy sites; the MON-RF handler; the ui_update
      snapshot, the three cell writes and the band merge; the gps_table_draw_cb case; the
      ALTURA_TOUCH_DIAG cell, moved from LLF to NOISE; header version string and
      FIRMWARE_VERSION_BASE. _sim stays at v1.0.87-M9N-35; _RICHO and _ARGONAUT at v1.0.42-M9N-35.
    Revert — restore the three GPS_ROW_ names and their headers, put back the two cell writes and
      the LLF #else branch, drop the rfNoise / rfAgc fields and their reads, and drop the two band
      lines.
    Test — on the GPS screen with a fix: REJECTS reads 0/0/0 on a clean session, and the row tints
      amber then red as the step or sanity count rises. AGC and NOISE read "---" until MON-RF
      arrives, then a percentage and a count. Note the bench unit is an M8N: the VALSET
      configuration interface is u-blox 9, so MON-RF is likely not enabled there and all three
      MON-RF rows — RF / JAM included — will read "---". Real values need an M9N unit, and those
      values are what the AGC band should later be set from.
```

## v1.0.99-M9N-35

```text
  One change, found by reading a second implementation of the same job against ours:
  PurpleSentinel/neo-m9n-ui, a GTK4 desktop diagnostic app for the M9N. None of its code ports to
  an ESP32; the value was in the comparison. Logger-only. Nothing else touched.
  CHANGE 1 — GPX course is folded into 0..359 instead of being printed with "%.0f".
    WAS — gpx_fmt_point() printed <gpxtpx:course> with "%.0f" from p->hdg_deg (since
      v1.0.57-M9N-35 CHANGE 4). Any heading from 359.5 up rounds to the string "360". GPX 1.1's
      degreesType, which Garmin's TrackPointExtension course inherits, is xsd:decimal with
      minInclusive 0.0 and maxExclusive 360.0, so "360" is out of range and a validating reader
      rejects the file. Headings are roughly uniform over a stage, so about one point in 700
      carried one. headMot is signed in NAV-PVT, so a small negative printed "-0" or "-1", also
      out of range. Strava, Garmin Connect and Google Earth do not validate, which is why this
      was never seen in use. The test fixture at tests/test_gpx.c already used a heading of 359.9
      for the longest-point length check and so had been emitting "360" all along, unasserted.
    NOW — the heading is rounded half away from zero into a long, folded with
      crs %= 360; if (crs < 0) crs += 360, and printed with "%ld". 359.9 becomes 0, which is the
      correct bearing and not a wrap bug; 359.4 becomes 359; -1.0 becomes 359. Integer arithmetic
      rather than fmod() because gpx_format.c includes only stdio.h and string.h — and fmod would
      not fix it anyway, since fmod(359.9, 360) is 359.9, which "%.0f" still prints as "360".
    Scope — gpx_format.c: gpx_fmt_point(), the crs computation and the conversion specifier.
      tests/test_gpx.c: seven checks in test_format() over 359.9, 359.4, 360.0, 0.0, -0.4, -1.0
      and 271.5. .ino: header version string and FIRMWARE_VERSION_BASE. _gpx_logger and master
      both carry it. _sim stays at v1.0.87-M9N-35.
    Revert — put "%.0f" and (double)p->hdg_deg back, drop crs and the seven checks.
    Test — host suite 87 checks, 0 failures under -Werror with ASan and UBSan (was 80). The seven
      new checks were also run against the pre-fix formatter, where 4 of them fail, so they do
      catch the defect rather than merely describing the new behaviour.
    Not done — an ANTENNA row on the GPS LIVE DATA screen, weighed at the same time and rejected.
      MON-RF carries antenna status at block byte +2 and antenna power at +3, and the receiver
      already sends the block jammingState and jamInd are read from, so it looked free. It is not.
      u-blox antenna status reports what an external antenna supervisor circuit detects, through
      ANT_DET and ANT_SHORT_N with a current sense (open below about 16 mA, short above about
      215 mA), and needs CFG-HW-ANT_CFG_OPENDET / SHORTDET enabled. With no such circuit the field
      mirrors the supply setting — which is exactly the v1.3.5-NeoGPS-35 CHANGE 1 fault, where the
      row read "OK, power on" with the antenna unplugged. Adding it back from MON-RF would
      reinstate that bug through a different message. It would also need GPS_NUM_ROWS back to 11
      (v1.3.2 CHANGE 3 did, v1.3.5 CHANGE 1 reverted): all 20 field slots are in use.
```

## v1.0.98-M9N-35

```text
  One change. GPX track points were spaced 5 m apart, which visibly cut corners on tight radii.
  Found while specifying a cross-track corner trigger; that trigger was implemented and host-tested,
  then dropped in favour of this, which measured strictly better. Logger-only. Nothing else touched.
  CHANGE 1 — GPX_MIN_DIST_M 5.0 -> 3.0: closer track points through corners.
    WAS — gpx_decide.h set GPX_MIN_DIST_M 5.0 (since v1.0.48-M9N-35 CHANGE 1). While MOVING a point
      was taken every 5 m of travel, capped by GPX_MIN_DT_MS at 5 a second. Point spacing is what
      sets how much of a corner is lost: a chord d across a radius R leaves a gap of about d^2/8R
      between the drawn line and the road actually taken. At 5 m that is 0.63 m on a 6 m hairpin and
      0.35 m on a 10 m radius. A 10 km mixed stage simulated at 5 m gave 2281 points, 0.80 MB at
      about 350 B a point.
      A cross-track trigger was specified first: take an extra point when the path has bent away from
      the heading recorded at the last point by more than a tolerance. It was implemented in full and
      host-tested — great-circle bearing helper, hAcc-scaled tolerance with a floor, consecutive-fix
      confirmation, a low-speed gate because headMot is not the figure u-blox quotes below about
      15 km/h, and a minimum baseline — then measured against this change across a 36-build sweep of
      its three thresholds, with two noise models (slow correlated wander, which largely cancels over
      the short baseline, and pessimistic white per-fix noise with the receiver under-reporting its
      own hAcc). It lost on every count. Beating the 5 m rule at a 10 m radius needs a tolerance
      under 0.88 m, while 0.3 m of fix-to-fix noise puts the perpendicular error at 0.42 m: no
      setting was both quiet and useful. Its best quiet setting improved only radii under about 8 m
      (0.57 m -> 0.36 m) and left 10 m and 15 m untouched. With GPX_MIN_DIST_M at 3.0 it fires zero
      times at every radius tested (6, 10, 15, 25 m), because the distance rule reaches every
      decision first — it would have been dead code carrying a heading dependency and a noise-tuning
      knob. Not committed; no part of it is in this release.
    NOW — GPX_MIN_DIST_M is 3.0. Worst corner cutting on the simulated stage drops 0.63 m -> 0.23 m.
      By radius: 6 m 0.63 -> 0.23, 10 m 0.35 -> 0.14, 15 m 0.23 -> 0.09, 25 m 0.15 -> 0.07. The same
      stage gives 2755 points, 21% more, 0.96 MB. The rise is 21% and not the 67% the spacing change
      implies because GPX_MIN_DT_MS is unchanged at 200 ms: on straights, where most of the distance
      lies, the rate cap already bound and still does, so the additional points fall in corners,
      which is where they are wanted. At 100 km/h both settings give the same 5 points a second.
      No new RAM: GPX_PEND_BYTES, GPX_FLUSH_FILL, GPX_POINT_MAX and the writer task are untouched,
      and peak write rate is unchanged at 5 points a second, so SD throughput and flush cadence are
      as before.
    Scope — gpx_decide.h: the GPX_MIN_DIST_M value and its comment. tests/test_gpx.c:
      test_start_and_rate()'s 30 km/h leg, whose expected point count was calibrated to 5 m spacing
      (17-20, now 28-32; measured 30), and its two comments. .ino: header version string and
      FIRMWARE_VERSION_BASE. _gpx_logger and master both carry it. _sim stays at v1.0.87-M9N-35 and
      keeps 5 m. _RICHO and _ARGONAUT remain at v1.0.42-M9N-35.
    Revert — set GPX_MIN_DIST_M back to 5.0 and the test range back to 17-20.
    Test — host suite: 80 checks, 0 failures at 3.0 m under -Werror with ASan and UBSan. On the
      bench, log a drive and confirm in a viewer that corners read rounder than a v1.0.97 log of the
      same road, and that size per km is up about 20% and not 70%. Not yet confirmed on a real
      stage: the noise model behind these figures is synthetic, so the point budget and spacing
      should be checked against a logged drive before this goes on a customer unit.
    Flashed — 2026-12-04 17:45 to the 3.5" bench unit on COM3 from the Arduino IDE, GPX-logger
      variant (build_opt.h carries -DALTURA_GPX_LOGGER; the artifact is
      altura_rally_ubx_crowpanel_M9N_35_gpx_logger.ino.bin). sketch.yaml now pins the FQBN, so the
      Tools menu no longer shows Board or Port entries and the board options cannot drift from the
      menu — note that for next time: it looks wrong but is the intended state. esptool reported
      the hash verified. The image was then checked directly rather than taken on trust: it
      contains the string v1.0.98-M9N-35 and no v1.0.97-M9N-35, and the flashed partition table
      decodes to the custom partitions.csv and not default_8MB — app0 and app1 3.000 MB each, nvs
      at the production 0x9000 / 0x5000, so ODO, TRIP and settings survive the flash as intended.
      Image 2,802,544 bytes: 89.1% of app0, 343,184 bytes free. Worth watching — the slot is
      filling, and the next feature should budget against that figure rather than against 3 MB.
      The unit came up and the GPX status line streams clean: NO CARD (the bench unit has none),
      0 errs, 0 drops, int free 53804 min 49224. "web stack left 0 B" there means the hotspot task
      has not started (ap off), not that it is exhausted.
      Not yet exercised: a card in with active logging, and any real drive — the corner-fidelity
      figures above remain simulation-only until one is logged.
      Not a scenario, and not to be added to that list: the hotspot up alongside logging. The
      hotspot locks the UI to the GPX LOG screen and deletes MENU to reclaim RAM (v1.0.56-M9N-35
      CHANGE 1), power-on always starts with it off (v1.0.56-M9N-35 CHANGE 3), and turning it off
      restarts the unit — gpxLoggerNewFile() closes the file and the restart waits on gpxCardMx so
      it cannot land mid-write. It is a stopped-unit review mode. The realistic sequence is: drive
      with a card in, stop, hotspot on to review and download, hotspot off. That last step is
      itself the natural test of v1.0.88-M9N-35 CHANGE 1, the interrupted flush that must not
      leave a broken ride file — better than contriving one, because it is how it would fail in
      the field.
```

## v1.0.97-M9N-35

```text
  One change. The GPX LOG screen opened slowly on every single open when no card was fitted, found
  on the bench 2026-12-04 while testing v1.0.96. Logger-only. Nothing else touched.
  CHANGE 1 — opening the GPX LOG screen no longer mounts the card on the UI task.
    WAS — open_wifi_cb() began with gpxSdRetry(). With a card mounted that returns at once on the
      v1.0.68-M9N-35 CHANGE 2 early path, so a normal unit never saw it. With no card it falls
      through to xSemaphoreTake(gpxCardMx, portMAX_DELAY), SD.end() and SD.begin(). The boot trace
      times that pair at about 950 ms ("sd spi bus" 14:53:23.478 to "SD: no card" 14:53:24.424),
      and the take is unbounded, so it can also wait on the writer's own GPX_CARD_WATCH_MS beat
      holding the same mutex. The loop task is the LVGL task, so nothing was drawn until it
      returned: the screen took one to two seconds to appear, every open rather than only the
      first. Confirmed against the BLE button screen, which is slow only on its first open — that
      one is childReady() lazy construction and is left alone deliberately, since pre-building it
      would hold its RAM from boot and spend the margin v1.0.96-M9N-35 recovered.
      The call dated from v1.0.57-M9N-35 CHANGE 1, when it was the only way a card inserted after
      power-on was ever noticed. v1.0.64-M9N-35 CHANGE 5 gave the writer task its own 5 s card
      beat and v1.0.66-M9N-35 CHANGE 1 pointed that beat at gpxSdRetry() too, which left the UI
      copy redundant; the note at gpx_logger.cpp:1358 records that handover.
    NOW — open_wifi_cb() calls gpxCardWatchNudge(), which returns immediately. It sets gpxCardReq,
      exactly as the mounted path of gpxSdRetry() did, so the CARD row's free-space figure is still
      requested on every open; and it zeroes gpxCardWatchAt so the writer's beat runs on its next
      pass. The writer loop turns every 250 ms, so any mount attempt happens within a quarter of a
      second, on the writer task. The WI-FI screen re-reads the CARD row once a second
      (v1.0.94-M9N-35 CHANGE 1), so a card found that way shows up about a second later instead of
      the screen having waited for it. gpxSdRetry() itself is unchanged and still has one caller,
      the writer beat at gpx_logger.cpp:1360.
    Scope — gpx_logger.cpp: gpxCardWatchNudge() added above gpxSdRetry(). gpx_logger.h: its
      declaration. .ino: the one call in open_wifi_cb(), header version string and
      FIRMWARE_VERSION_BASE. _gpx_logger and master both carry it. _RICHO and _ARGONAUT remain at
      v1.0.42-M9N-35.
    Revert — put gpxSdRetry() back in open_wifi_cb() and drop gpxCardWatchNudge().
    Test — with no card: open the GPX LOG screen repeatedly. It must appear at once every time,
      and the CARD row must still read "no card". With a card in: open it, confirm the CARD free
      figure is current and not stale, then pull the card and confirm NO CARD still appears within
      about five seconds, and put it back and confirm it mounts again within about five seconds.
      That last pair is the writer beat, which this change leans on rather than alters.
```

## v1.0.96-M9N-35

```text
  Two changes. CHANGE 1 buys back the RAM that v1.0.95-M9N-35 BUG FIX 1 had to give up, and more,
  without touching the Wi-Fi bring-up; its effect is logger-only, as the master build carries the
  constant but never calls gpxDrawBufSmall(). CHANGE 2 removes a boot-time ERROR line that has been
  printed since v1.0.92-M9N-35 CHANGE 8 and never meant anything; it applies to both builds. Both
  measured on the bench rather than estimated. Nothing else touched.
  CHANGE 1 — the hotspot draw buffer is 1/40 of the screen, was 1/20.
    WAS — DRAW_BUF_SIZE_HOTSPOT was SCREEN_WIDTH * SCREEN_HEIGHT / 20 * (LV_COLOR_DEPTH / 8) =
      15,360 B, 16 rows of 480 px (v1.0.54-M9N-35 CHANGE 1). Measured on the 3.5" bench unit
      2026-12-04 running v1.0.95-M9N-35 on ESP32 core 4.0.0, no SD card, no GPS fix: hotspot up and
      idle gave 41,840 B free and a 31,000 B low-water mark; a phone joining took the mark to
      28,292 B; the STATUS page being served took it to 16,932 B on Serial and then to 15,324 B as
      the page refreshed, which is where the unit's own RAM row and the restart log both read it.
      It was still finding new lows. The Wi-Fi driver abort()s into a boot loop when an allocation
      fails (the reason GPX_WIFI_MIN_FREE exists at all), and that margin had to cover a card and
      an active log as well, neither of which was present in the measurement.
    NOW — / 40, so 7,680 B and 8 rows. That returns 7,680 B, more than the 6,516 B that core
      4.0.0's default Wi-Fi buffer counts cost over the v1.0.53-M9N-35 CHANGE 2 tuning the core
      will no longer accept. The cost is more flush passes per full redraw. v1.0.56-M9N-35 CHANGE 1
      locks the unit to the GPX LOG screen for the whole time this buffer is in use and that screen
      is static, so there is nothing animating to pay it. 8 rows of 480 px is eight times LVGL's
      one-line floor of 960 B, and the DMA flush path (v1.0.34-M9N-35) is unchanged.
    Scope — .ino: DRAW_BUF_SIZE_HOTSPOT and its comment, header version string,
      FIRMWARE_VERSION_BASE. DRAW_BUF_SIZE (1/10, hotspot off) and DRAW_BUF_SIZE_FALLBACK are
      untouched, as is gpxDrawBufSmall() itself. gpx_logger.cpp / .h and web/ unchanged from
      v1.0.95. _gpx_logger and master both carry the change. _RICHO and _ARGONAUT remain at
      v1.0.42-M9N-35.
    Revert — set the divisor back to 20. That reinstates the 15,324 B low-water mark on core 4.0.0.
    Test — measured 2026-12-04 on the 3.5" bench unit, no SD card, no GPS fix, hotspot ON with a
      phone joined and the STATUS page served and tabbed through. Figures are v1.0.96 then v1.0.95:
      after the draw buffer swap 103,556 B free (95,636 B), Wi-Fi driver 47,412 B (43,416 B), web
      server 39,552 B (31,456 B), hotspot idle 49,944 B (41,840 B). The low-water mark settled at
      28,460 B against 15,324 B — 13,136 B better, which is more than the 7,680 B the constant
      itself returns, because the smaller buffer also removes a transient allocation peak. It then
      held at 28,460 B through about fifty seconds of continuous page serving without finding a new
      low, where v1.0.95 dropped further on every interaction: the margin is stable rather than
      eroding, which matters more for shipping than the figure. The unit's own RAM row and the
      restart log both read it, and the serial trace showed "[GPX] draw buffer 7680 B (hotspot)".
      Not improved by this change: web stack left fell to 1,784 B, still under the 2 KB aim set at
      gpx_logger.cpp:35. That is stack, not heap. GPX_WEB_TASK_STACK 5120 -> 6144 would cost 1,024 B
      of the 13,136 B recovered here and is now affordable, but was not done in this version.
    Open — the measurement was taken with no SD card and no active log, so the worst case for this
      margin is still untested. A unit with a card in it, logging, hotspot up and the page open is
      the case that decides whether the v1.0.53-M9N-35 CHANGE 2 tuning has to be restored through
      raw esp_wifi_* calls as well.
  CHANGE 2 — the task watchdog is reconfigured first and only initialised as a fallback.
    WAS — v1.0.92-M9N-35 CHANGE 8 called esp_task_wdt_init() and fell back to
      esp_task_wdt_reconfigure() on ESP_ERR_INVALID_STATE. That applied the settings correctly, and
      the bench boot of v1.0.94-M9N-35 on 2026-12-04 proved it: ALTURA_GPS_DIAG was on, so the
      "[WDT] config not applied" print was armed, and it did not fire. But the IDF logs
      "E (22910) task_wdt: esp_task_wdt_init(517): TWDT already initialized" at ERROR level from
      inside esp_task_wdt_init() before returning, so every boot carried an alarming line that
      meant nothing. With CONFIG_ESP_TASK_WDT_INIT=y in the core's sdkconfig the TWDT is always
      already running when setup() is reached, so that path was taken on every single boot.
    NOW — esp_task_wdt_reconfigure() is called first and succeeds silently; esp_task_wdt_init() is
      the fallback. The guard is "!= ESP_OK" rather than a test for the one error code, so a
      reconfigure failure for any reason still falls back to init. WDT_TIMEOUT_S, idle_core_mask
      and trigger_panic are applied exactly as before, and the "[WDT] config not applied" print
      still reports a genuine failure of both calls. This is a log change, not a behaviour change.
    Scope — .ino, the IDF 5.x branch of the watchdog block in setup(). The IDF 4.x branch below it
      is untouched. Both builds carry it.
    Revert — swap the two calls back and restore the ESP_ERR_INVALID_STATE test.
    Test — boot with a diag switch on and watch Serial: the "E ... TWDT already initialized" line
      should be gone, and "[WDT] config not applied" must still not appear.
  CHANGE 3 — version strings, master and _gpx_logger, now v1.0.96-M9N-35.
```

## v1.0.95-M9N-35

```text
  One bug fix. An ESP32 core 4.0.0 regression found on the bench while testing v1.0.94; the
  firmware was unchanged from v1.0.94 and the fault does not exist on core 3.3.13. Logger-only
  code; the master build carries the source but does not compile it. Nothing else touched.
  BUG FIX 1 — the hotspot restarted the unit on every ON tap under ESP32 core 4.0.0.
    WAS — gpxHotspotSet(true) called gpxWifiPreInit() (v1.0.53-M9N-35 CHANGE 2), which runs
      Network.begin() and then esp_wifi_init() directly with small buffer counts, to bring the
      Wi-Fi driver up on less RAM than the core's defaults use. The WiFi.mode(WIFI_AP) that
      follows goes through the core's WiFiGeneric. Core 3.3.13 accepted that. Core 4.0.0 checks
      and refuses: "E wifi_init: Failed to init, WiFi is initialized by esp_wifi_init", logged
      twice — once for WiFi.mode() and once for WiFi.softAP(). softAP() therefore returned false,
      the trace read "hotspot ALTURA-CB81 / ... FAILED at http://0.0.0.0", and the !gpxApUp branch
      called gpxRestartHotspotOff(). Restarting on a failed AP is correct; the AP failure was the
      fault. Measured 2026-12-04 on the 3.5" bench unit: free internal was 43,932 B before the tap,
      79,824 B after gpxBleOff() returned 35,892 B, and 95,696 B after gpxDrawBufSmall() — 35 KB
      clear of the GPX_WIFI_MIN_FREE 60,000 floor, so the heap guard never fired and RAM was not
      involved. The 43,932 B starting figure is itself lower than the 88,508 B seen on an earlier
      boot because a bonded BLE button costs about 36 KB from "ble started" onward; that is
      expected and is reclaimed by gpxBleOff() before the check.
    NOW — the pre-init sits behind a //#define GPX_WIFI_PREINIT switch at its definition, off. The
      call site takes an #else branch that keeps the Network.begin() the pre-init used to do and
      lets WiFi.mode() bring the driver up with the core's defaults: static RX 4, dynamic RX 32,
      dynamic TX 32, AMPDU on. Define the switch again to restore the tuning on a core that allows
      a pre-initialised driver.
    Scope — gpx_logger.cpp: the GPX_WIFI_PREINIT switch, the #ifdef around gpxWifiPreInit(), and
      the call site in gpxHotspotSet(). .ino: header version string and FIRMWARE_VERSION_BASE only.
      gpx_logger.h and web/ unchanged. _gpx_logger and master both carry the change. _RICHO and
      _ARGONAUT remain at v1.0.42-M9N-35.
    Revert — define GPX_WIFI_PREINIT, or restore the unconditional gpxWifiPreInit() call. Either
      reinstates the restart loop on core 4.0.0.
    Risk — the core's default buffer counts use more RAM than the tuned ones; v1.0.53-M9N-35
      CHANGE 2 added the tuning for that reason. Unmeasured on core 4.0.0, because the AP has never
      come up there, so there is no figure for what the hotspot now costs. The first run with this
      build must be watched on Serial: the "[GPX] wifi driver", "[GPX] ap" and "[GPX] web" heap
      traces, with the free figure compared against the GPX_WIFI_MIN_FREE 60,000 floor.
  CHANGE 2 — version strings, master and _gpx_logger, now v1.0.95-M9N-35.
    Test — hotspot ON with no SD card and no GPS fix: the AP must come up ("hotspot ALTURA-XXXX /
      ... up at http://192.168.4.1") instead of restarting. Then join with a phone and watch
      CLIENTS go 0 -> 1 within about a second — the v1.0.94-M9N-35 CHANGE 1 test, which has not
      been runnable until now.
```

## v1.0.94-M9N-35

```text
  One regression from v1.0.93, found auditing that release rather than in use. Logger-only
  code; the master build carries the source but does not compile it. Nothing else touched.
  CHANGE 1 — the WI-FI screen refreshes once a second by the clock, not by a call count.
    WAS — ui_update() carried a static counter that called wifiRefresh(false) every 25th time
      it ran. That is one second only while ui_update() is called every 40 ms, which it was
      until yesterday: the lv_timer fired at 40 ms and epoch arrival called it again at 25 Hz.
      v1.0.93-M9N-35 CHANGE 2 made the timer a 200 ms fallback and left epoch arrival alone, so
      with a fix nothing changed, but with no epochs arriving the only caller is the timer and
      25 calls take 5 s. That is the WI-FI screen's own case: the hotspot is used parked, often
      indoors or in a garage, where there is no fix. Only two values on that screen are polled —
      CLIENTS and the CARD free figure (everything else is cached and its change paths call
      wifiRefresh(true) directly) — but the hotspot locks the unit to this screen, so a five
      second lag reads as the whole interface being dead rather than one stale field.
    NOW — the test is (uint32_t)(millis() - wifiMs) >= 1000u, so a second is a second whatever
      the call rate is. Joining with a device, deleting rides from the page and a card's
      "counting..." resolving all land within a second again, as they did at v1.0.92 and before.
      This is a repair, not an improvement: it restores the v1.0.92 behaviour.
      The form also removes the fault class from the site — a count of calls standing in for a
      measure of time. This was the only such counter in the sketch; it was checked for siblings.
      Unsigned subtraction, so it is millis()-rollover safe.
  CHANGE 2 — version strings, master and _gpx_logger, now v1.0.94-M9N-35.
    Scope — .ino: header version string, FIRMWARE_VERSION_BASE, the wifiDiv block in
      ui_update(). gpx_logger.cpp / .h and web/ unchanged from v1.0.92. _gpx_logger synced from
      this master. _RICHO and _ARGONAUT remain at v1.0.42-M9N-35.
    Revert — CHANGE 1: restore the static uint8_t wifiDiv counter and the ++wifiDiv >= 25 test
      (note that doing so reintroduces the 5 s staleness while the lv_timer is at 200 ms).
    Test — built to be flashed. Hotspot on, no GPS fix: join with a device and watch CLIENTS go
      0 -> 1 within about a second, and delete a ride from the page and watch the CARD free
      figure follow within about a second. Everything else on that screen is unchanged.
```

## v1.0.93-M9N-35

```text
  Three items left open by the v1.0.92 audit: one comment that misstated flash wear by ten
  times, one timer that made ui_update() run twice per fix, and one dead constant that was a
  second statement of the fix rate. No change to the odometer, the UBX layer, the link or the
  logger's writing path. Both variants. Built for a hardware test: see the test note below.
  CHANGE 1 — the ODO_SAVE_INTERVAL_MI rationale matches the value in force.
    WAS — the fourteen-line comment above the define was the v4.9.8 CHANGE 7 one, written to
      argue for a 1 mile threshold. v1.3.2-NeoGPS-35 CHANGE 2 set the value to 0.1 and left the
      prose. It claimed "60 writes/hour, 480 writes/day, NVS life extended to ~5000 days"; at
      0.1 mi the rate is 600/hour and ~4 800 in an 8-hour day at 60 mph, so ~500 days by the
      comment's own model, within 1.6x of the 100 m interval the same text rejects as
      approaching the wear limit. A reader checking whether wear was a problem got the wrong
      answer from the line directly above the number.
    NOW — rewritten per mile rather than per day, which is what the threshold actually counts
      and what stopped the old text rotting when the value changed: 10 saves per mile, 4 doubles
      each, a 20 KB wear-levelled partition, a 4 KB page erased every few miles, so 100 000-cycle
      flash lasts on the order of several hundred thousand miles. That matches the analysis in
      the v1.3.2-NeoGPS-35 CHANGE 2 block, which was correct and is now cross-referenced from
      the define so the two stay in step. The non-IRAM UART interrupt cost recorded there is
      carried across too. The value is unchanged at 0.1 mi: this is a comment fix, not a
      behaviour change.
  CHANGE 2 — the ui_update() timer is a fallback, not a second driver (40 ms -> 200 ms).
    WAS — ui_update() had two callers running at the same rate and out of phase. v1.0.2-M9N-35
      CHANGE 1 made loop() call it the moment an epoch arrives, which at 25 Hz is every 40 ms,
      and the lv_timer from v1.0.0-M9N-35 CHANGE 4 also fired every 40 ms. So it ran about 50
      times a second to present 25 epochs: every other pass took dataMutex, copied the whole
      rally struct and compared about thirty cached fields to find nothing had changed.
    NOW — 200 ms. On-arrival remains the only thing that paces the display, so nothing on screen
      is slower than before while fixes are arriving. The timer's job is the case where no epoch
      arrives at all (GPS stalled, or never acquired): at 5 Hz it still runs crumbTick(), the
      GPS / SATS / HDOP state machines and the clock placeholder. The LED blink timers (250 /
      800 ms) and the battery timer (1 s) are separate lv_timers and were never driven by this
      one. Worst case for the crash breadcrumbs is a screen change recorded up to 200 ms late
      instead of 40 ms.
  CHANGE 3 — GPS_CONFIGURED_HZ removed.
    WAS — #define GPS_CONFIGURED_HZ 25u, with no reader anywhere in the sketch. It restated the
      fix rate about 8 000 lines above M9N_MEAS_MS (40 ms), which is the value actually VALSET
      into CFG-RATE-MEAS. Two independent statements of one rate, and only one of them real.
    NOW — gone, with a note in its place naming M9N_MEAS_MS as the single declaration and
      pointing at the two constants that are genuinely coupled to it: GPS_SPEED_SANITY_MPH and
      GPS_MAX_STEP_MI are per-fix limits sized for a 40 ms interval and must be revisited if the
      rate changes. That coupling was undocumented before.
  CHANGE 4 — version strings, master and _gpx_logger, now v1.0.93-M9N-35.
    Scope — .ino: header version string, FIRMWARE_VERSION_BASE, the ODO_SAVE_INTERVAL_MI
      comment block, the ui_update lv_timer_create call, the GPS_CONFIGURED_HZ define.
      gpx_logger.cpp / .h and web/ unchanged from v1.0.92. _gpx_logger synced from this master.
      _RICHO and _ARGONAUT remain at v1.0.42-M9N-35.
    Revert — CHANGE 1: comment only. CHANGE 2: lv_timer_create(ui_update, 40, NULL).
      CHANGE 3: restore #define GPS_CONFIGURED_HZ 25u.
    Test — built to be flashed (v1.0.93-M9N-35-GPX). First build since v1.0.87 that will reach
      hardware: v1.0.88 to v1.0.92 were build-and-archive only, units out with testers. The
      deferred hotspot / phone-page test from v1.0.88 CHANGE 1-5 is the one to run, plus the
      v1.0.91 GPS recovery check and the v1.0.92 CHANGE 7 ADJUST check.
```

## v1.0.92-M9N-35

```text
  Housekeeping from the v1.0.91 audit: two diagnostic switches that were left
  on in shipping builds, one missing volatile, one dead NVS key, one stale
  header and one comment. No change to the odometer, the UBX layer, the link
  or the logger's writing path. Both variants.
  CHANGE 1 — the 3 s boot wait for the Serial Monitor is its own switch.
    WAS — setup() ran delay(3000) inside #ifdef ALTURA_GPS_DIAG, to give the
      IDE Serial Monitor time to reattach after an upload reset. ALTURA_GPS_DIAG
      is #define'd unconditionally (unlike ALTURA_TOUCH_DIAG, ALTURA_BTN_DIAG and
      ALTURA_GPS_UART0, all commented out), so every power-on in a car spent three
      seconds waiting for a Serial Monitor that was not there.
    NOW — the delay sits behind ALTURA_BOOT_SERIAL_WAIT, declared next to
      ALTURA_GPS_DIAG and commented out. The [GPS DIAG] output is untouched and
      still on: the probe results, the VALSET ACKs, MON-VER and the readbacks are
      what a GPS problem in the field is diagnosed from, and they cost nothing
      when the module answers. Uncomment the switch when working over USB.
  CHANGE 2 — ALTURA_FLUSH_DIAG off.
    WAS — on since v1.3.3-NeoGPS-35 CHANGE 3, against its own note "Comment out
      when done". The DMA flush path (v1.0.34-M9N-35) has been settled since.
      It cost a micros() pair and a portENTER_CRITICAL per band inside
      alturaFlushCb() / alturaFlushTask(), a 150-character [FLUSH] line every 5 s
      from loop() down the same UART0 the 4.3" listens on, and the two or three
      full-screen redraws alturaFlushBenchmark() does at every boot.
    NOW — commented out. Every reference to flushUs / flushPx / flushCount /
      frameCount / refrT0 / alturaRefrCb / alturaFlushBenchmark sits inside its
      own #ifdef, so nothing else is affected; the "[FLUSH] DMA on/off" line at
      the end of setup() stays, as it is gated on ALTURA_DMA_FLUSH. Serial.begin()
      and altCrashPrint() are gated on ALTURA_SPEED_LINK || ALTURA_GPS_DIAG ||
      ALTURA_FLUSH_DIAG and ALTURA_SPEED_LINK is on, so crash reporting over
      serial is unchanged. Uncomment to measure the flush path again.
  CHANGE 3 — cfgDistUnit is volatile.
    WAS — gpsTask (core 0) reads cfgDistUnit on every accepted fix through
      ODO_ROLL() / DIST_FAC(), and confirm_general_cb() writes it on core 1, but
      it was a plain uint8_t. cfgMinSpdMph and cfgLostFix, declared six lines
      away and carrying the same cross-core comment, are both volatile.
    NOW — volatile, and split from pendDistUnit, which stays a plain uint8_t
      because it is core 1 only. The practical effect is a stale rollover limit
      for a few iterations after a unit change at most; the inconsistency was
      the reason to fix it.
  CHANGE 4 — version strings.
    The file header said v1.0.52-M9N-35 and FIRMWARE_VERSION_BASE said v1.0.91-M9N-35;
    both now read v1.0.92-M9N-35, with v1.0.92 prepended to the version list. The
    generated _gpx_logger folder is synced to this master and carries the same
    strings (its header had been left at v1.0.52 and its base at v1.0.91).
    _RICHO and _ARGONAUT are still at v1.0.42-M9N-35 and were not touched.
  CHANGE 5 — NVS key "wifi_on" removed.
    WAS — gpxWifiSettingSave() wrote it on every hotspot toggle. Its only
      reader was commented out in v1.0.56-M9N-35 CHANGE 3, when power-on became
      "always start with the hotspot off", so since then every toggle has written
      a flash key nothing ever read.
    NOW — the function, its declaration and both call sites are gone, and
      setup() does prefs.remove("wifi_on") beside the cal_* removals so units
      already in the field drop the key on their next boot.
  CHANGE 6 — comment only: the accumulation gate's HDOP is one epoch old.
    The gate at the top of the accumulation block tests rally.hdop, which this
    epoch does not write until after the block. It is the previous epoch's
    value, 40 ms stale at 25 Hz. Left as it is; now said so in place.
  CHANGE 7 — ADJUST: "no change" is judged at the resolution the screen shows.
    WAS — adjRefresh() and confirm_adjust_cb() compared adjDeltaMi with 0.0 exactly.
      adjDeltaMi accumulates by += / -= of adjStepMi(), and in binary that does not
      return to zero: three presses up then three down leave about -3.5e-18 at the
      0.01 step and +2.8e-17 at 0.10 (one or two presses do round-trip exactly). So
      after adjusting up and back down the footer read "change +0.00" instead of
      "no change", CONFIRM stayed armed, and pressing it took dataMutex, wrote the
      odometer and NVS and pushed an ADJ OK crumb for a 5e-18 mile correction.
    NOW — adjNoChange() quantises |adjDeltaMi| through the same helpers the screen
      formats with, recceUnits() or distHundredths() (v1.0.88-M9N-35 CHANGE 6), and
      the three sites test that. fabs() first because both helpers truncate toward
      zero and would read -0.01 as 0. Two consequences by design: a delta smaller
      than the displayed resolution now reads as no change rather than "+0.00", and
      in RECCE10 with the 1-unit step a single press reads as no change, because
      rounding to 10 m cannot show it.
  CHANGE 8 — the task-watchdog config is actually applied.
    WAS — setup() built an esp_task_wdt_config_t and called esp_task_wdt_init()
      without checking the result. The core's sdkconfig has CONFIG_ESP_TASK_WDT_INIT=y,
      so the IDF had already started the watchdog before setup() ran and the call
      returned ESP_ERR_INVALID_STATE and did nothing. WDT_TIMEOUT_S and trigger_panic
      were never applied; they agreed only because sdkconfig says 5 s and panic too.
      An edit to WDT_TIMEOUT_S would have looked right and changed nothing.
    NOW — the result is checked and ESP_ERR_INVALID_STATE falls through to
      esp_task_wdt_reconfigure(); a remaining error prints one [WDT] line on the
      diagnostic build. idle_core_mask is 1 << 0, not 0: sdkconfig has
      CHECK_IDLE_TASK_CPU0=y, so IDLE0 is subscribed today and the 2026-11-29 record
      read in v1.0.71-M9N-35 CHANGE 2 came from exactly that. Passing 0 once the call
      takes effect would have dropped that coverage, which is the one behaviour this
      change is careful not to alter.
  CHANGE 9 — gpsRecoverN and gpsCfgFails are volatile.
    WAS — plain uint32_t / uint8_t. gpsRecoverN is incremented by gpsTask (core 0) in
      the recovery block, outside any dataMutex region, and read by ui_update()
      (core 1) for the CFG row. gpsCfgFails is written inside gpsConfigure(), which
      v1.0.91-M9N-35 CHANGE 1 began calling from gpsTask as well as setup(), and is
      read by ui_update(); its comment still said "set in setup()".
    NOW — both volatile, and the gpsCfgFails note corrected. Same reasoning as
      CHANGE 3; the practical effect is at most a stale CFG row for a frame.
  CHANGE 10 — the 64 px tier of the seven selectable families is gone.
    WAS — b612_64.c, din1451_64.c, dseg14_64.c, dseg7_64.c, lcd14_64.c, segment7_64.c
      and sharetechmono_64.c sat in the sketch folder with an extern and a
      FONT_<fam>_64 macro each. Nothing had used those macros since
      v1.3.8-NeoGPS-35 CHANGE 1 moved the speed readout to the digit-only spd35_*
      fonts, and the linker dropped all seven from the image (checked against the
      .map: none of the seven objects appears in a flash section). They were still
      compiled on every build of every folder: 1 383 355 bytes, 30 361 lines.
    NOW — the files are parked in unused_64px/ with a README, and the fourteen
      extern / #define lines and the four Montserrat _64 fallbacks are removed. The
      IDE builds only the sketch root and src/, as the existing tools/, tests/ and
      web/ folders already show, so nothing there is compiled. Source compiled per
      build falls from 5 406 151 to 4 022 796 bytes, 25.6 % less, in both folders.
      No change to the image. montserrat_64.c stays in the root: the splash wordmark
      uses it. The LV_FONT_<fam>_64 guard names in lv_conf.h are unchanged, so the
      _32 / _56 Montserrat fallback still keys off them; the name now outlives the
      tier it was named for.
    Scope — .ino: header version string, FIRMWARE_VERSION_BASE,
      ALTURA_BOOT_SERIAL_WAIT and the delay it guards, ALTURA_FLUSH_DIAG,
      cfgDistUnit / pendDistUnit, the accumulation-gate comment, the
      gpxWifiSettingSave() definition and call, prefs.remove("wifi_on"),
      adjNoChange() and its three call sites, the esp_task_wdt block,
      gpsRecoverN / gpsCfgFails, the font _64 externs and macros.
      Folder: unused_64px/ (seven *_64.c + README). _gpx_logger: synced from this
      master (.ino, gpx_logger.cpp, gpx_logger.h) and its own unused_64px/.
      gpx_logger.cpp: the call in gpxRestartHotspotOff(). gpx_logger.h: the
      declaration. web/ unchanged from v1.0.91.
    Revert — CHANGE 1: delete the ALTURA_BOOT_SERIAL_WAIT block and put
      delay(3000) back under #ifdef ALTURA_GPS_DIAG. CHANGE 2: uncomment
      #define ALTURA_FLUSH_DIAG. CHANGE 3: rejoin the two declarations and drop
      volatile. CHANGE 5: restore the function, the declaration and the two
      calls, and remove the prefs.remove line. CHANGE 6: comment only.
      CHANGE 7: put adjDeltaMi == 0.0 / != 0.0 back at the three sites and drop
      adjNoChange(). CHANGE 8: drop the result check and the reconfigure call and
      set idle_core_mask back to 0 (note that this restores a call that does
      nothing). CHANGE 9: drop the two volatile qualifiers. CHANGE 10: move the
      seven files back from unused_64px/ and restore the extern / #define pairs
      and the four Montserrat _64 fallbacks.
```

## v1.0.91-M9N-35

```text
  From the survey of cyd-gps outside its logger (main, gps, bootlog, tools):
  one robustness gap and two small things. Both variants: CHANGE 1 is in
  the shared sketch; CHANGE 2 and 3 are logger-only (the master has no
  serial console and no timer screen).
  CHANGE 1 — GPS module reset recovery (both variants). Second audit:
    the recovery closes the port (GNSS.end, TX idle high) before
    gpsConfigure(), so the sequence starts from the same state as at boot
    instead of re-opening an open UART.
    WAS — the M9N was probed and configured once, in setup(), with the
      VALSETs written to the RAM layer only. If the module alone reset (a
      momentary drop on its connector under vibration while the ESP32 stayed
      up, or a brief dip the ESP32's brownout detector rode out) it came back
      at 38,400 baud talking NMEA. gpsTask saw the stall within a second,
      zeroed speed and fix, and that was the end of it: nothing re-probed,
      GPS stayed dead until a power cycle. cyd-gps re-scans its baud rates
      when a locked rate stops producing sentences.
    NOW — the probe-and-configure sequence is gpsConfigure(boot), called
      from setup() as before and from gpsTask once an epoch has been missing
      for GPS_RECOVER_MS (10 s), then again every 10 s while the module stays
      silent. From gpsTask the blocking waits (gpsProbe, ubxReadFrame) feed
      the task watchdog (gpsFeedWdt) and stamp altWdtFedGps. The UBX parser
      is reset after the UART is re-opened. The MON-VER poll, the readbacks
      and the twelve constellation readbacks run at boot only (the latter
      would cost 12 s against a silent module; after a reset the
      constellation set is the module's default, all on). The VALSETs now go
      to the RAM and BBR layers (0x03, was 0x01), so a module with backup
      power keeps its configuration across a short dip and the probe finds
      it at 115200 at once. The GPS screen CFG row shows "OK  R<n>" after n
      recoveries this boot ("FAIL <k>  R<n>" when VALSETs were not ACKed).
      A module that is gone for good costs gpsTask ~15 s of configuring per
      25 s; the UI runs on the other core and already shows NO FIX.
  CHANGE 2 — serial B prints the crash record on demand (logger).
    altCrashPrint() ran at boot only. B now prints it plus the uptime and
    the restart-log text the page shows. gpxCrashPrint() is the sketch
    hook, beside gpxBleOn().
  CHANGE 3 — LAST RUNS on the TIMER screen (logger).
    The RUNS line (now with a list symbol, a 240 x 32 px target) opens an
    overlay on the top layer: the runs finished since power-on, newest
    first, up to 8: UTC hh:mm, the six targets in seconds, max speed in the
    page unit; "abort" for an aborted run, "*" after a low-rate max; a run
    timed with the other target set is dimmed. Built on tap, deleted on any
    tap, closed by BACK and by the hotspot lock (it does not belong to the
    screen being replaced). gpx_logger.cpp keeps the ring (GPX_RECENT_N 8)
    under gpxAccMux where a run is counted; gpxAccelRecent() copies it out
    under the same lock. Session only by design: the full history with
    every run's trace is on the phone page.
    Scope — .ino: GPS_RECOVER_MS, gpsConfigure(), gpsFeedWdt, gpsRecoverN,
      ubxParserReset(), the recovery block in gpsTask, the CFG row, VALSET
      layers, gpxCrashPrint(), the LAST RUNS overlay, version string.
      gpx_logger.cpp / .h: gpxRecent ring, gpxAccelRecent(), gpx_acc_run_t,
      the B command. web/ unchanged from v1.0.90.
    Revert — CHANGE 1: valBuf[1] back to 0x01, remove the recovery block,
      gpsFeedWdt lines and the boot gates (the sequence can stay in its
      function). CHANGE 2: drop the B line and gpxCrashPrint(). CHANGE 3:
      remove the overlay functions, the three timerRunsClose() calls, the
      label flags and the ring.
```

## v1.0.90-M9N-35

```text
  Second pass over honzo90/cyd-gps (v1.0.18, 2026-11-24), read in full against
  this logger: gpx_core, gpx_log, web.cpp, rides.js, runs.js, net.cpp,
  bootlog, odometer, main, the host tests and the project notes. Five things
  worth taking; the rest this logger already has or has declined. No change to
  the logging path itself, the decider or the driver link.
  CHANGE 1 — climb on the page no longer sums GPS altitude noise.
    WAS — every rise of more than 2 m above the running low was added and any
      dip reset the low. On synthetic flat data with 1.5 m altitude noise at
      5 Hz (10 minutes, 3,000 points) that reported 2,101 m of climb; a 100 m
      hill came out as 2,192 m. Real M9N noise is correlated, so the field
      figure was smaller, but the climb shown for the 2026-12-01 demo drive
      was inflated by a large factor.
    NOW — cyd-gps's rule: altitude smoothed over ELE_SMOOTH (5) points, a
      rise counted only once the smoothed value is ELE_HYST_M (5 m) above the
      reference, the reference following a fall of the same size. The same
      synthetic rides: flat 0 m, hill within 6 m of 100, downhill-only 0.
  CHANGE 2 — a firmware upload is refused while the running image is
    unconfirmed (cyd-gps web.cpp). In the first 15 s after an update restart
    the other slot is the last known-good image; a second upload then would
    have overwritten the only fallback. 409 with a plain message; nothing
    written.
  CHANGE 3 — a new image is confirmed only once the web path works
    (cyd-gps net.cpp confirm_image). WAS — 15 s of running, whatever the
    hotspot did. NOW — if the hotspot was asked for this boot (saved WI-FI
    setting, or H1), the AP and the web server must also be up. A build with a
    broken hotspot stays unconfirmed and the next reset rolls back, instead of
    leaving a unit that can only be updated over USB. With the hotspot off, 15 s
    as before.
  CHANGE 4 — the RIDES list shows each ride's numbers (cyd-gps rides.js).
    Distance, moving time, average, max and climb on every row, in the page
    units. Each file is fetched once, newest first, one at a time, and the
    numbers are kept in localStorage under name:size, so a reload costs the
    unit nothing and the file being recorded (size changes) says "recording"
    instead. rideStats() is now the one place those numbers are computed, for
    the list and the viewer alike. Every ride download, list or VIEW, goes
    through a queue (dlSerial): the unit refuses a second transfer below its
    heap floor (v1.0.71), so the two must never overlap.
  CHANGE 5 — the open ride lives in the URL hash (cyd-gps rides.js route()).
    VIEW sets #r=<file>, the hashchange handler opens it, CLOSE steps back in
    the history. The phone's back gesture now closes the viewer instead of
    leaving the page; a reload or a shared link reopens the ride and switches
    to the RIDES tab. Opened from a link (no list entry behind it) CLOSE
    clears the hash in place instead of stepping back; closing while a ride
    is still loading aborts the download and re-enables the VIEW buttons
    (both found in the self-audit before the build).
    Scope — gpx_logger.cpp: CHANGE 2 (gpxRunningImagePending, refusal 3),
      CHANGE 3 (gpxHotspotWanted, gpxOtaConfirmTick). web/index.html:
      CHANGE 1, 4, 5; web_index.h regenerated (43,555 B page, 17,050 B gzip,
      +1.7 kB over v1.0.89). .ino: version string only.
      Tests: 17 new jsdom assertions (t90: climb on flat / hill / downhill,
      rideStats, list rows and cache, two downloads for two files and none on
      reload, VIEW sets the hash, CLOSE goes back, a hash opens the ride, the
      viewer uses the queue); the v1.0.88 suite still passes (8/8).
      gpx_logger.cpp passes g++ -Wall -Wextra -fsyntax-only. Not built on the
      PC yet.
    Not taken from cyd-gps, with reasons: Basic auth + cookie sessions + QR
      login (this logger is hotspot-password-only by decision; the X-Altura
      header covers cross-site posts); 8-entry reset-reason log (the crash
      record and crumbs cover it); home network, GitHub OTA, NTP, rotation,
      developer mode (declined earlier); 10 Hz rate switching for the timer
      (25 Hz always here); keep-open + flush() file handling (one file slot is
      shared with the web server here, by design).
    Side result: cyd-gps reads its auth header inside the upload callback at
      UPLOAD_FILE_START, the same place as the X-Altura check of v1.0.88
      CHANGE 5, so that check is known to work with this core.
    Revert — CHANGE 1: restore the inline gain loop in view1(). CHANGE 2:
      remove gpxRunningImagePending() and refusal 3. CHANGE 3: drop
      gpxHotspotWanted and its test. CHANGE 4: remove listStats/dlSerial/
      statsLine and the i.st element. CHANGE 5: VIEW back to view(f.n),
      vClose back to hiding directly, drop route(). Then tools/make_web.py.
```

## v1.0.89-M9N-35

```text
  Re-audit of the v1.0.88-M9N-35 diff, same day. Two gaps in CHANGE 3 of
  that version (CARD FULL), both one line. Not built on hardware: units out.
  CHANGE 1 — a file cut by a full card is repaired when space returns.
    WAS — the flush that fills the card writes its points but not the tail
      (that is what fails), so the file is left unterminated. The repair
      pass of v1.0.88 CHANGE 1 only ran on a mount, and CARD FULL keeps the
      card mounted, so after rides were deleted and logging resumed that
      file stayed broken until the next power cycle.
    NOW — gpxCardSetFull(false) sets gpxRepairReq; the writer walks /ALTURA
      on its next beat, now that there is room for a tail.
  CHANGE 2 — the free-space rescan runs while full whatever the decider says.
    WAS — the rescan ran on request or when the decider reported the car
      stopped. While full the decider is frozen (no fixes reach it), so a
      moving flag left true held the 60 s rescan off; only a delete from the
      page or opening the GPX LOG screen (both request one) got the unit out
      of CARD FULL.
    NOW — gpxCardFull || !gpxDec.moving gates the 60 s rescan.
    Scope — gpx_logger.cpp, two lines plus comments; .ino version string.
      web/index.html and web_index.h unchanged from v1.0.88.
    Revert — remove the gpxRepairReq line in gpxCardSetFull() and the
      gpxCardFull || in the rescan condition.
```

## v1.0.88-M9N-35

```text
  Full audit of the master sketch and the GPX logger (2026-12-02, units out
  with testers, no flashing possible: build-and-archive only). Findings 1-6
  of that audit, in one revision. Nothing else touched; the driver link is
  unchanged.
  CHANGE 1 — an interrupted flush no longer leaves a broken ride file.
    WAS — a flush writes the new points over the old closing tags and then
      the tags again. A power cut, reset or card error between those two
      writes left the file without </trkseg></trk></gpx>, and nothing ever
      repaired it: Firefox showed nothing, Chrome a partial track, GPX tools
      rejected it. A write error also unmounted the card and, after the
      remount, started a new file, so the broken one stayed broken.
    NOW — on every mount the writer task walks /ALTURA once (gpxRepairFiles,
      batches of 8 names, mutex released per file, never the file being
      recorded) and for any .gpx that does not end with GPX_TAIL writes the
      tail after the last complete <trkpt> and blanks whatever the cut
      flush left past it with newlines (whitespace after the root element is
      legal XML, and it avoids relying on ftruncate). A file with no complete
      point at all is removed. One serial line per file touched, one summary.
      The page does the same on the way in: parseGpx() cuts after the last
      </trkpt> and closes the document when the XML parser rejects a file,
      so a ride downloaded before the next mount, or copied off the card,
      still opens; the viewer says so in its status line.
      Host test: nine fixtures (intact, header only, cut mid-point, cut
      inside the tail, cut then zero fill, cut after a segment break, empty,
      header fragment, 61 kB cut) through the exact gpxRepairOne() — every
      survivor parses with the right point count, the two empties go.
  CHANGE 2 — one bad card operation no longer unmounts the card.
    WAS — one failed SD.exists() on the 5 s watch, or one failed write, was
      "card gone": unmount, pending points dropped, remount in 5 s, ride
      split into two files. Vibration or a contact bounce can do that once.
    NOW — the watch needs GPX_CARD_MISS_N (2) misses in a row; a flush is
      retried GPX_WRITE_RETRIES (2) times, 100 ms apart. gpxAppendOnce()
      moves the tail position only after both writes succeed, so a retry
      starts from the same place and cannot duplicate points (it used to
      advance between the two writes). Only after the retries is the card
      judged: full (CHANGE 3) or gone.
  CHANGE 3 — a full card stops the logger instead of looping.
    WAS — no handling. Every write failed, the card was unmounted, remounted
      5 s later, a new file opened (an empty one left behind each time),
      and round again, for as long as the unit ran.
    NOW — below GPX_CARD_MIN_FREE_MB (8 MB, about three hours of driving)
      the writer goes to CARD FULL: logging off, file closed (it is valid,
      every flush leaves the tail in place), card kept mounted so the page
      can delete rides. Seen on the free-space scan and on a write failure
      that the card survives (gpxWriteFailed asks the card for its free
      space before giving it up). Shown as CARD FULL on the GPS screen LOG
      row, "FULL" on the GPX LOG screen CARD row, "off: card full (delete
      rides)" on the page STATUS; /api/status gains "full". LOGGING ON is
      refused while full. Deleting rides on the page requests a rescan and
      logging resumes by itself. gpxOpenFile() now removes the file it
      created when its header or tail cannot be written.
  CHANGE 4 — the firmware update refuses anything but a logger image.
    WAS — the Update library installs any ESP32 app image. A tester picking
      the master .bin by mistake would install it, lose the hotspot and the
      web update path with it; only USB gets that unit back.
    NOW — the upload is scanned as it streams (gpxOtaScan, a byte matcher
      with a carry across chunks) for either "#altura-gpx-logger-image~",
      added here and present in every logger build from now on, or the
      "[GPX] SD mounted: " line every earlier logger build prints, so a
      downgrade to any logger version still works. The master build has
      neither. Decided at UPLOAD_FILE_END, before Update.end(): end() is what
      points the bootloader at the new slot, and an abort after it would not
      point it back. Refused: 400, nothing installed, logging resumes.
      Host test: seven images x five chunk sizes (1 B to 100 kB) through the
      exact matcher, including patterns split across chunks and false
      prefixes.
  CHANGE 5 — POST routes need a header only the page sends.
    WAS — /api/del, /api/delall, /api/runsclear and /update took any POST. A
      phone on the hotspot that still has mobile data could be sent to a
      hostile page that posts to 192.168.4.1 in the background.
    NOW — every request from the page carries X-Altura: 1 (api() adds it to
      fetch, the firmware uploader to its XMLHttpRequest). The four POST
      handlers answer 403 without it; the upload handler decides at
      UPLOAD_FILE_START and writes nothing. A custom header makes a
      cross-origin request a CORS preflight, which this server answers 404,
      so a foreign page cannot get the request through. collectHeaders()
      keeps the header, which WebServer otherwise drops.
  CHANGE 6 — the adjust screen and MAIN show the same odometer.
    WAS — MAIN truncates to hundredths; the adjust screen rounded, and
      CONFIRM stored the unrounded sum of floating-point steps. Set TOTAL to
      0.90 there and MAIN could read 0.89 (nine 0.10 steps sum to
      0.8999999999999999); in km with the 1.00 step, 10.00 came back as
      9.99. 2,281 of 5,000 values at the 0.01 step disagreed. Separately,
      MAIN's own (int32_t)((d - i) * 100) lost a digit on exact hundredths
      (0.29 * 100 is 28.999999999999996 in binary).
    NOW — distHundredths() is the one place a distance becomes the
      hundredths shown: unit factor, the 999.99 wrap and the truncation,
      with a 1e-6 guard against the binary case. MAIN and the adjust screen
      both use it (recceUnits() likewise for the RECCE modes, unchanged
      arithmetic). CONFIRM stores adjSnapMi(v): the value snapped to the
      hundredth (or whole recce unit) the screen showed, so what was set is
      what is stored and what MAIN shows. MAIN still truncates while
      driving, as it always has. 400,000 random adjust cases in both unit
      systems: zero disagreements.
    Scope — .ino: version string, distHundredths/recceUnits/adjSnapMi,
      adjFmt, confirm_adjust_cb, ui_update, wifiRefresh CARD row.
      gpx_logger.cpp: CHANGE 1-5 (gpxRepairOne/gpxRepairFiles,
      gpxAppendOnce/gpxAppend, gpxCardSetFull, gpxWriteFailed, gpxOtaScan,
      gpxPostOk, GPX_ST_FULL). gpx_logger.h: gpxCardIsFull().
      web/index.html: api() header, uploader header, tolerant parseGpx,
      STATUS row; web_index.h regenerated (39,019 B page, 15,336 B gzip).
      Not built: the units are away and the build PC's agent shell was out
      of disk; gpx_logger.cpp passes g++ -Wall -Wextra -fsyntax-only against
      stub headers, both host suites still pass (80/0, 64/0), 8 jsdom
      assertions on the page. Build and archive before the next flash.
    Revert — CHANGE 1: drop gpxRepairReq and the two functions, the parseGpx
      fallback. CHANGE 2: GPX_CARD_MISS_N 1, GPX_WRITE_RETRIES 0. CHANGE 3:
      gpxCardSetFull/gpxWriteFailed back to gpxCardGone("write failed").
      CHANGE 4: remove gpxOtaScan and the UPLOAD_FILE_END test. CHANGE 5:
      remove gpxPostOk() calls, collectHeaders and the page header. CHANGE 6:
      restore the four display lines and the rounding in adjFmt. Then
      tools/make_web.py.
```

## v1.0.87-M9N-35

```text
  The crosshair could not be driven from the map. Reported 2026-12-01 with a
  screen recording: in map mode a drag pans the map instead of moving the
  crosshair, which works by dragging in track mode.
  CHANGE 1 — the map places the crosshair on a click.
    WAS — v1.0.83-M9N-35 bound the crosshair to three surfaces: the track SVG
      and both profiles. Once v1.0.86-M9N-35 made MAP hide the SVG, map mode
      was left with only the profiles, and the map itself had no handler. The
      recording shows the marker tracking the profiles correctly while a drag
      on the map just panned it.
    NOW — lmap.on("click") finds the nearest recorded point and shows it.
      Click places, drag still pans. Drag cannot scrub here the way it does on
      the track SVG: the map needs that gesture for panning, and taking it
      would cost more than it gained.
      chNearLatLng() does the search in lat/lon with a cos(lat) correction on
      longitude, not in screen coordinates: the SVG can cache its projection
      because it never changes, the map reprojects on every zoom. One linear
      scan per click, which is free at click rates.
      Every path and marker is now interactive:false. This is the part that
      would have silently broken it: Leaflet paths capture clicks by default
      and stop them reaching the map, so tapping the track itself — the
      obvious gesture — would have done nothing at all.
  CHANGE 2 — the map nudges itself when the marker would scrub out of view.
    Scrubbing a profile moves the marker, and once zoomed in it walks off the
    edge. Strava, Garmin Connect, Ride with GPS and GPXSee all leave the map
    still, which works for them because the map is fit to the whole activity
    and the marker cannot leave. This page does the same fitBounds, so at the
    default zoom panInside with padding never fires and the behaviour matches
    the convention exactly. It only acts once the user has zoomed in, which is
    the normal thing to do when studying one stretch of a stage and precisely
    the case the convention handles badly.
    animate:false, because an animated pan per pointermove would queue during
    a drag. Guarded on mapOn: no panning a map that is not showing.
    Scope — web/index.html only. The .ino differs from v1.0.86-M9N-35 on the
      version string alone; gpx_logger.cpp and gpx_format.c are untouched.
      11 new jsdom assertions: inert paths, click handler registered, a click
      80% along the ride reading back as 80%, panInside called with
      animate:false and padding while the map shows and not while it is
      hidden, and the track-mode crosshair still working. The t86 Leaflet stub
      gained on() and panInside(); no assertion in it changed.
    Revert — drop chNearLatLng, the lmap.on("click") line, the four
      interactive:false options and the panInside call, then re-run
      tools/make_web.py.
```

## v1.0.86-M9N-35

```text
  MAP showed the same ride twice. Reported 2026-12-01 from a desktop screenshot:
  the coloured track drawing with the map stacked underneath it.
  CHANGE 1 — MAP swaps the basemap into the track's slot instead of appending.
    WAS — the handler only ever set #map to display:block. #vSvg was never
      hidden by anything, so the ride appeared twice, at two different sizes:
      the SVG at width:100% with max-height:70vh, and the map at a fixed
      320 px. Every GPS tool worth copying — Strava, Garmin Connect, Ride with
      GPS, GPXSee — shows one map view, not a schematic above a tiled one.
    NOW — mapShow(on) hides #vSvg and shows #map in its place, and the button
      relabels MAP <-> TRACK. The SVG is hidden, never replaced: served from
      the unit's own hotspot there is no route to tile.openstreetmap.org, so
      the drawing is the view that always works and the map is the upgrade
      when the phone also has mobile data. Pressing MAP with no route still
      leaves the track up and prints the existing "no internet" message.
      Height: mapShow() measures the rendered height of svg.trk BEFORE hiding
      it and sets #map to exactly that, so the card does not jump and a
      desktop map fills the same space the track had instead of a third of it.
      The 320 px in the stylesheet stays as the fallback if the measurement
      comes back under 120 px (not laid out yet).
      Leaflet is now built once per ride, not rebuilt on every press: mapBuild()
      runs only when lmap is null, otherwise invalidateSize() is called, which
      it needs because the container was resized while hidden. view1() drops
      the old map (lmap.remove()) so the next MAP builds for the new ride.
  CHANGE 2 — the speed ramp moved out of #vSvg into its own #vBand row.
    WAS — drawTrack() appended the legend to #vSvg, which was fine when the
      SVG was the only banded view. With CHANGE 1 hiding #vSvg the legend would
      have gone with it, and the map is banded too since v1.0.83-M9N-35.
    NOW — #vBand sits between #map and #vProf and is cleared by view1(), so one
      legend stays readable under whichever view is showing.
    Scope — web/index.html only. The .ino differs from v1.0.85-M9N-35 on the
      version string alone; gpx_logger.cpp and gpx_format.c are untouched.
      Tested with a stubbed Leaflet in the jsdom harness: 20 new assertions on
      the state transitions (swap, relabel, measured height, build-once,
      invalidateSize on reuse, reset and map removal when another ride opens),
      plus the 21 + 34 + edge-case assertions already there. Three assertions
      in the older suites looked for the legend under #vSvg and were repointed
      at #vBand; nothing else in them changed.
    Revert — restore the old $("#mapBtn").onclick, drop mapShow/mapBuild/mapOn
      and #vBand, append the legend to #vSvg again, then re-run tools/make_web.py.
```

## v1.0.85-M9N-35

```text
  The battery model never learned about the GPX logger. Asked 2026-12-01
  whether it needed reworking now the SD card and the hotspot exist.
  CHANGE 1 — the model gains the logger's two loads.
    WAS — batCurrentMa() returned base 140 + ring 20 + backlight 0-130, plus
      50 while the BLE scan runs. That is the whole model, and there is no
      battery ADC anywhere in the firmware: batUsedMah is an open-loop
      integral of a modelled current, so an unmodelled load is invisible for
      ever and the error only ever runs one way, optimistic. BAT_I_BASE_MA
      was set in v1.0.4-M9N-35, 39 revisions before the logger existed.
      Worse than a missing term, there was an inversion. BLE and the hotspot
      cannot both fit in RAM, so gpxHotspotSet(true) calls gpxBleOff(), which
      clears bleScanning and drops BAT_I_BLE_MA from the model. Nothing
      replaced it. Starting the hotspot therefore made the gauge read 50 mA
      LOWER at the moment the unit got about 100 mA more expensive: at 50%
      backlight the model fell 275 -> 225 mA while the real draw rose to
      roughly 325. About 150 mA, 46%, in the optimistic direction.
    NOW — two terms, both inside #ifdef ALTURA_GPX_LOGGER because
      gpxHotspotOn() and gpxSdOk() are declared behind the same guard in
      gpx_logger.h and the master build would not link without it:
        if (gpxHotspotOn()) ma += BAT_I_AP_MA;   /* 100 mA */
        if (gpxSdOk())      ma += BAT_I_SD_MA;   /*  10 mA */
      BAT_I_AP_MA 100: a SoftAP beacons and listens continuously and cannot
      sleep, so the radio sits in receive; published ESP32 Wi-Fi RX is
      95-100 mA, TX 180-255 mA in bursts.
      BAT_I_SD_MA 10, gated on the card being MOUNTED, not on writing. This
      is the part that is not obvious. The flush policy is 921 B or 2000 ms,
      and the 2026-11-30 drive wrote 300 B per point at 718 B/s moving, so a
      flush every 1.3 s. Even at a pessimistic 100 ms of card-busy per flush
      that is a 7.8% duty cycle and under 5 mA; at a realistic 25 ms it is
      about 1 mA. What actually costs is the card sitting there powered,
      which published measurements put between 1.25 and 28 mA depending on
      the card. So the term tracks the card being present, and 10 is a
      midpoint of a range the firmware cannot narrow.
    Effect — master build unchanged at 275 mA. Logger driving with a card in
      goes 275 -> 285 mA, so nominal runtime drops about 40 min, 18.2 h to
      17.5 h. Hotspot up goes 225 -> 335 mA, which is the correction: the
      hotspot is now the most expensive state instead of apparently the
      cheapest. No card fitted gives 275 mA, identical to the master build.
    Not changed — BAT_I_BASE_MA stays 140. Replacing one unmeasured estimate
      with another is not progress, and no published board-level figure for
      the CrowPanel 3.5" HMI exists; Elecrow's "5V 500mA" is for the RGB/S3
      Terminal, a different product. The base is continuous, so a 10% error
      in it is 14 mA, larger than the whole SD term: it is the first thing
      to measure, not the SD figure.
    Caveat — BAT_SHUTDOWN_PCT is 5%, a 250 mAh reserve, and a 10 mA error in
      BAT_I_SD_MA over an 18 h day is 180 mAh of that. The model is now
      structurally right, but it rests on an estimate, and the sign of any
      remaining error is no longer predictable the way it used to be. If the
      card idles low the unit will shut down earlier than it needs to.
    Scope — the .ino only: two #define lines and four lines in
      batCurrentMa(). gpx_logger.cpp, gpx_format.c and the web page are
      untouched; web_index.h is byte-identical to v1.0.84-M9N-35.
      Verified by extracting the real constants and the real function from
      the sketch and compiling them against stubs with -Wall -Wextra both
      with and without -DALTURA_GPX_LOGGER.
    Revert — delete BAT_I_AP_MA, BAT_I_SD_MA and the #ifdef block in
      batCurrentMa(). batUsedMah in NVS is unaffected either way: only the
      rate changes, never the stored total.
```

## v1.0.84-M9N-35

```text
  Two things the v1.0.83-M9N-35 audit turned up. Neither is a fault in the
  firmware; both are a label or a claim being wrong.
  BUG FIX 1 — a negative elevation range ran its two minus signs together.
    WAS — the elevation chart label is Math.round(lo)+"-"+Math.round(hi), which
      reads fine at 844-863 ft and becomes "-23--10 ft" below sea level. Found
      by an audit fixture, not on the road: Madison is about 850 ft, so this has
      never shown on a real file.
    NOW — " to " instead of the hyphen, which is unambiguous at any sign:
      "844 to 863 ft", "-23 to -10 ft".
  CHANGE 2 — the v1.0.83-M9N-35 claim about banding was looser than its data.
    WAS — the CHANGE 3 comment in web/index.html, and the matching paragraph in
      the v1.0.83-M9N-35 block above, both said banding "collapses a few thousand
      points into tens of polylines". The measured table beside it was right
      (81 / 95 / 167 / 270 for 1800 points at rising noise) but the prose was
      not: an 11000 point file with realistic noise produces 827 polylines.
      Tens to low hundreds describes an ordinary ride, not a long rough one.
    NOW — both say what was measured: 81 for 1800 clean points, 827 for 11000
      noisy ones. Still 13x better than one element per band crossing.
    Also recorded, because the v1.0.83-M9N-35 build report got it wrong: the
    same 2.4 MB / 11000 point file through both pages, twice each, took
    671 and 707 ms on v1.0.82-M9N-35 against 708 and 709 ms on v1.0.83-M9N-35.
    The five new features cost nothing measurable; the download and the XML
    parse dominate. The "4003 ms" figure first reported was an artefact of a
    fixed sleep in the test, not a measurement.
    Scope — web/index.html: one expression and one comment. No C changed; the
      .ino differs from v1.0.83-M9N-35 on the version string alone.
    Revert — put back the hyphen in the elevation label and the old comment
      wording, then re-run tools/make_web.py.
```

## v1.0.83-M9N-35

```text
  Ride viewer: the recorded data that was never shown, and reading a point off a
  chart. web/index.html only — the .ino differs from v1.0.82-M9N-35 on the
  version string alone, and no GPX field changed.
  CHANGE 1 — stop markers.
    WAS — the unit has written <type>stop</type> on every point where the car
      stopped since v1.0.64-M9N-35, and parseGpx() has always read it into p.k,
      but only "trip0" was ever used (the stage star in the legs table). Every
      stop in every file logged so far was recorded and thrown away.
    NOW — a white dot with a navy ring at each stop, on the track SVG and on the
      Leaflet map. No new data: these are annotations already in the files.
  CHANGE 2 — an elevation profile beside the speed one.
    WAS — <ele> was parsed, and climb was computed from it, but the only chart
      was speed. GPXSee shows elevation next to it; this page did not.
    NOW — profSvg() builds both. Speed is scaled from zero, elevation from its
      own minimum: today's drive spans 844-863 ft and on a zero based axis that
      is a flat line. A file with constant elevation (the test fixture is flat
      at 262.0 m) falls back to lo..lo+1 rather than dividing by zero.
  CHANGE 3 — the track is coloured by speed, red slow to green fast.
    Six bands. The band comes from a 5 point moving average, not the raw sample.
    That is not cosmetic: an unsmoothed trace crosses band edges constantly, and
    one SVG element per crossing is what would make a long file unusable on a
    phone. (This paragraph originally said banding collapses a few thousand
    points into "tens of polylines"; corrected in v1.0.84-M9N-35 — see there.)
    Measured on 1800 synthetic points at realistic GPS speed noise:
    81 polylines clean, 95 at +/-3 km/h, 167 at +/-8, 270 at +/-15, against 81 /
    293 / 628 / 956 unsmoothed. Runs overlap by one point so the line has no gap
    at a band change; a coverage check confirms every point is drawn.
    The map polyline is banded the same way from the same helper.
  CHANGE 4 — tap or drag any chart to read the ride at that point.
    A crosshair on the track and both profiles, a readout of distance, speed,
    elevation and elapsed time, and a marker on the Leaflet map when it is open.
    The profiles map x straight to distance and binary search it. The track has
    no such ordering, so it scans for the nearest point; the projected screen
    coordinates are computed once at draw time and cached, which is what keeps
    that scan cheap on a file with thousands of points.
    CSS touch-action:pan-y on the charts, so a vertical swipe still scrolls the
    page and only a sideways drag moves the crosshair.
  BUG FIX 5 — the muted text colour failed WCAG AA.
    WAS — --dim #6A7AAC measured 4.21:1 on white, 3.89:1 on the page background
      and 3.72:1 on the chart panels, against the 4.5:1 minimum for normal text.
      It carries every .msg line, the footer and all SVG axis labels at 11-13px.
    NOW — #5A6A9C: 5.28 / 4.88 / 4.67:1, the lightest value that clears AA on all
      three. Note the colour existed as the CSS variable AND as three hardcoded
      literals in the JS that set SVG fill attributes; changing only the variable
      would have left every axis label behind. That is exactly the v1.0.78
      failure, where a CSS-only restyle left the scale bar white on white.
    Scope — one file. Verified with the jsdom harness: the 21 existing assertions
      still pass, plus 34 new ones across both unit settings.
    Revert — restore drawTrack/drawProf, drop profSvg, BANDS, bandOf, smoothV,
      bandRuns, chFind, chShow, chBind, CH, #vRead and the new CSS, put #6A7AAC
      back in all four places, then re-run tools/make_web.py.
```

## v1.0.82-M9N-35

```text
  Measurements on the web page that ignored the unit setting. Reported from a
  real drive on 2026-11-30: the ride panel read "4.84 mi / 41 mph / 21 m".
  The GPX files are NOT touched and must not be: <ele> is metres, gpxtpx:speed
  is m/s and altura:trip_km / total_km are genuinely km (the .ino call site
  multiplies the internal miles by 1.609344). That is the GPX spec, and it is
  independent of what the screen shows. Every fix here is display-side.
  BUG FIX 1 — climb was always metres.
    WAS — the stats row built its climb tile as Math.round(gain)+" m". Every
      other tile goes through spd()/spdU() or dist()/distU(); this one went
      through neither and hardcoded the unit. gain is accumulated from the
      GPX <ele> values, so the number was right and only the unit was wrong.
    NOW — new helpers beside the existing pair:
        const elevU=()=>ST.unit=="kmh"?"m":"ft",elev=m=>ST.unit=="kmh"?m:m*3.28084;
      and the tile becomes Math.round(elev(gain))+" "+elevU(). 21 m -> 69 ft.
      dist() could not be reused: it converts to miles, not feet.
  BUG FIX 2 — the track scale bar was always metres.
    WAS — drawTrack() ended with tx.textContent = m>=1000 ? m/1000+" km" : m+" m",
      so a 4.84 mi ride in mph mode carried a bar reading "100 m".
    NOW — scaleBar(target_m) returns [metres, label]. The metric branch is the
      same power of ten it has always chosen, verified identical over 11 spans
      from 20 m to 300 km, so km/h users see no change at all. The imperial
      branch walks a 1-2-5 ladder: 50, 100, 200, 500, 1000, 2000 ft, then 1, 2,
      5, 10, 20, 50 mi, picking the largest that fits the target.
      Note the imperial bar is drawn longer than the metric one at the same
      span, because a power of ten can land far below the target (at 800 m
      metric picks 100 m, imperial picks 2000 ft). The metric ladder was left
      exactly as it was rather than widened: it is long-standing behaviour and
      no one asked for it to change.
  BUG FIX 3 — the runs comparison chart could plot two units on one axis.
    WAS — drawRuns() converted each trace by the unit of the run's own set,
      r.U=="mph" ? x/KMH_MPH : x, and the Y axis carried no unit label at all.
      Runs are filed into runs_mph.csv or runs_kmh.csv by whichever unit was
      active when they were driven, and nothing stops two runs being ticked
      from different files. A 60 mph trace and a 60 km/h trace would then be
      drawn against one shared unlabelled axis and look like the same speed.
    NOW — both traces go through the page-wide spd(), so everything on the
      chart is in one unit whatever set it came from, and a caption above it
      reads "speed, <unit>" in the same style drawProf() already uses. The
      legend said "(mph)" as though that were the trace's unit; it now reads
      "(mph targets)", matching the wording of the table headers above it and
      naming the target set instead.
    Scope — web/index.html only: the three helper/function additions and four
      edited expressions. No C changed; the .ino differs from v1.0.81-M9N-35
      on the version string alone.
    Revert — restore the four expressions and drop elev/elevU/SCALE_FT/scaleBar,
      then re-run tools/make_web.py.
```

## v1.0.81-M9N-35

```text
  The nit from the v1.0.80-M9N-35 audit, folded in on its own.
  BUG FIX 1 — the two footer links leaked the referrer.
    WAS — v1.0.80-M9N-35 CHANGE 3 gave both GPXSee links target="_blank"
      with rel="noopener". noopener is the one that matters: it severs
      window.opener so the opened tab cannot reach back into this one. But
      it says nothing about the Referer header, so a tap sent
      "http://192.168.4.1/" to gpxsee.org and to play.google.com. Harmless
      in substance -- an RFC1918 address means nothing to either host, and
      it reveals only that the visitor came from some device's hotspot
      page -- but there is no reason to send it at all.
    NOW — rel="noopener noreferrer" on both. noreferrer implies noopener,
      so noopener is now redundant; it stays because an explicit pair is
      what a reader expects and costs nothing after gzip.
    Scope — web/index.html line 80 only, two attributes. The page grew
      22 raw bytes and 11 gzipped (10691 -> 10702), the second
      "noreferrer" being a back-reference. No C changed: the .ino differs
      from v1.0.80-M9N-35 on the version string alone, and gpx_logger.cpp,
      gpx_format.c and the driver link are untouched.
    Revert — put rel="noopener" back on both anchors in web/index.html and
      re-run tools/make_web.py.
```

## v1.0.80-M9N-35

```text
  The page on a landscape PC browser, reported 2026-11-30. Phone layout is
  deliberately untouched: every cap added is a max-width a ~390 px phone
  never reaches, so nothing below 900 px changes.
  BUG FIX 1 — the drawn panels scaled with the window and had no ceiling.
    WAS — drawTrack(), drawProf() and drawRuns() all build a 600 unit wide
      viewBox and the CSS gives them width:100%. On a 1900 px window the
      track rendered about 1876 px square, two screens of scrolling for one
      ride, and its 12 px scale text came out at 37 px. The nav tabs spread
      across the full width as well. Nothing capped any of it.
      The track is never taller than wide, incidentally: H = wy*sc + 2P and
      wy*sc caps at W-2P, so the viewBox is between 600x160 and 600x600.
    NOW — main, .brand and nav are capped at 900 px and centred, so the
      navy bar stays full width while its contents sit in a column. That
      one change fixes the track, the speed profile, the runs chart and the
      tabs together. svg.trk also gets max-height:70vh for the square case.
  BUG FIX 2 — the speed profile stretched its own caption.
    WAS — drawProf() sets preserveAspectRatio="none" so that a 600x110
      viewBox fills a fixed 110 px tall box at any width. That is a
      non-uniform scale, and it applied to the <text> inside as well: at
      1900 px the caption was stretched 3x horizontally.
    NOW — the caption moves out of the SVG and becomes an HTML .msg above
      the chart, so preserveAspectRatio and the fixed height can stay and
      nothing can distort. The polyline gains vector-effect of
      non-scaling-stroke so the trace keeps an even weight too.
      The other three sv("text") calls (the track scale bar, the two runs
      chart axes) are in SVGs with the default preserveAspectRatio, so they
      were only oversized, not distorted, and the column cap handles them.
  CHANGE 3 — the footer points at GPXSee.
    A second footer line: "View rides in GPXSee - free, for desktop and
    Android", linking gpxsee.org and the Play Store listing
    (org.gpxsee.gpxsee, Martin Tuma, free). Two links, not three: GPXSee
    itself is the desktop one, so a separate "desktop" link to the same URL
    would only be a duplicate. Both carry target=_blank, because a tap that
    navigated away from the unit's own page could not come back - a phone
    on the ALTURA hotspot has no internet, which is why MAP already warns
    about it. The wording says what the thing IS rather than "tap here", so
    it still reads usefully when the tap goes nowhere.
```

## v1.0.79-M9N-35

```text
  Fallout from v1.0.78, caught by auditing the page's own JavaScript after
  the restyle. The CSS moved the chart and map panels to a light background,
  but the strokes and fills drawn inside them are set as SVG attributes in
  JS, not by CSS, so they stayed on the old dark-theme palette.
  BUG FIX 1 — the ride map scale bar was invisible.
    WAS — drawTrack() drew it stroke "#e6eaee", a near-white chosen for a
      near-black panel. v1.0.78 made that panel #eef1f8. White on white.
    NOW — #1A2A6C.
  BUG FIX 2 — the runs chart grid was near-black on a light panel.
    WAS — "#26303b" gridlines, a subtle dark-on-dark that became a harsh
      black cage once the panel went light.
    NOW — #DDDDE8, the brand rule colour.
  CHANGE 3 — the rest of the drawn colours moved onto the brand palette:
    the track polyline, the Leaflet polyline and the first run series from
    the old accent #3d7be0 to navy #1A2A6C, and every axis and scale label
    from #8d99a6 to #6A7AAC. The amber second series (#c98a12) and the
    green/red start and end markers are kept: they read correctly on light
    and carry meaning.
  CHANGE 4 — the firmware upload confirm still said "Stand still"; v1.0.78
    changed only the paragraph above it. Both now say "Do this parked".
  web_index.h 10,317 -> 10,335 B gzipped (+18 B).
  Audited this pass with nothing found: accel_timer.c in full (the week
  rollover and repeat-timestamp guard in acc_step is what makes the
  divisions in dist_fraction and the cross interpolation unreachable with a
  zero or negative step), the wired hand control debounce, and every
  themeIdx / fontIdx assignment site (all five are either clamped or come
  from a table walk).
```

## v1.0.78-M9N-35

```text
  The phone page gets the Altura identity, and the FIRMWARE tab stops
  talking like a build script. Page only: no firmware behaviour changes.
  CHANGE 1 — FIRMWARE tab wording.
    WAS — "Choose a firmware .bin built for this unit
      (altura_rally_ubx_crowpanel_M9N_35_gpx_logger)." The sketch folder
      name is not something a user can check anything against.
    NOW — "Choose an Altura firmware file (.bin) for this unit - an
      M9N-35-GPX build, matching the one shown above." The Running row is
      directly above it, so the instruction is checkable. Also "the spare
      slot" for "the other slot", and "Do this parked".
  CHANGE 2 — Altura branding, matching the Altura Button Android app.
    Palette from BRAND.md: navy #1A2A6C, rules #DDDDE8, secondary text
    #6A7AAC. The navy is the same value the firmware's own splash asset
    uses, sampled from loon_argb8888.h to confirm it.
    Header: the Rally Engineering lockup - ".altura" in heavy grotesk, a
    hairline rule, letterspaced "RALLY ENGINEERING", the loon to its right
    and the running version where the app puts its Scanner button. Tabs
    moved into the navy bar with a white underline on the active one.
    Body: light (#f4f6fb) with white cards, 14 px radius, soft shadow.
    Buttons: pills - navy fill primary, navy outline on white secondary,
    red destructive. Chart and map panels moved to a light blue-grey so
    they sit on a light page. "Altura Rally Engineering" footer.
    THE LOON — traced from the firmware's own asset, not re-drawn and not
    embedded as a raster. loon_argb8888.h is a 109x37 ARGB8888 bitmap,
    16,132 B; its alpha channel was contour-traced and simplified to 80
    points, with the 3 pixel eye becoming a circular cut-out. The result is
    626 B of SVG that scales to any size. A base64 PNG would have added
    5-15 kB that gzip cannot compress further - more than the whole page.
    COST — web_index.h 9,688 -> 10,317 B gzipped, +629 B, which is 0.16% of
    the app slot's 389,824 B of free space. No RAM: the page is streamed
    from PROGMEM by send_P and never reaches the heap. No CPU: the phone
    renders it, the unit only streams the bytes.
    Scope: web/index.html, web_index.h (regenerated by tools/make_web.py).
    Also added: web/brand/loon.svg (the traced mark) and web/preview.html
    (the page with the API stubbed, for reviewing the design in a browser).
    Neither is compiled - the IDE only recurses into src/.
```

## v1.0.77-M9N-35

```text
  From the master .ino audit, 2026-11-29. The only finding in the non-GPX
  core, and it was inert.
  BUG FIX 1 — an unvalidated table index outlived its read.
    WAS — themeIdx was read from NVS, batRestore() was called, and only then
      was themeIdx range-checked against NUM_THEMES. A corrupt or
      downgraded "theme" key was therefore live across that call, and
      THEMES[themeIdx] is read all over the UI.
    NOW — clamped on the next line. batRestore() reads only battery keys and
      never touches THEMES[], so no fault was reachable; this is about the
      index not outliving its validation.
    Scope: .ino (setup, NVS restore).
  Everything else in the master audit was clean, including the parts most
  likely to hide something: the UBX parser (three independent length checks,
  the payload write bounded while the index keeps counting, NAV-SAT
  cross-checking declared length against the embedded numSvs), the BLE
  advert path (length clamped before the memcpy, power-of-two ring, the
  btnIdx + 1 bound that btnPairAt() actually needs), the odometer RTC
  restore (magic, layout, FNV-1a hash, isfinite and range per field), LVGL
  object lifetime (forgetChild() nulls the screen pointer before the async
  delete and every periodic path gates on it), and avgSpeed's divide.
```

## v1.0.76-M9N-35

```text
  The last of the 2026-11-29 audit: the third unguarded snprintf return, in
  the crash record this time, and the only one in the .ino rather than the
  logger. Not reachable today either.
  BUG FIX 1 — the crash record accumulator could carry n past the buffer.
    WAS — altCrashBoot() builds rec[640] with four appends of the form
      n += (size_t)snprintf(rec + n, sizeof(rec) - n, ...).
      snprintf returns the length it WANTED, and n is a size_t, so one
      truncated append would carry n past 640 and the NEXT call would
      compute sizeof(rec) - n as about 1.8e19 and write at rec + n with no
      bound. Only the crumb loop tested n, in its own loop condition, which
      covered the tail but not the header into the starved line.
    NOW — ALT_REC_CLAMP() after every append. The appends are short fixed
      strings, about 170 B against 640, so nothing changes in practice; the
      record simply stops growing instead of wrapping into nonsense.
    Scope: .ino (altCrashBoot).
  With this the sweep is complete: every site in the firmware that computes
  a length and then uses it now tests it. gpx_fmt_point, acc_csv_header,
  acc_csv_line, gpxTraceDrain (v1.0.75), gpx_fmt_header (v1.0.75), the four
  driver-link emitters ($ASPD, $ADST, $AHDG, $ABTN, which already did), and
  this. gpxAppend and the GPX tail use compile-time constants. cat() in
  accel_timer.c overshoots the same way but is contained twice over: its
  own "*len >= n" re-entry test keeps buf + *len in bounds, and both
  callers bound-check what it returns.
```

## v1.0.75-M9N-35

```text
  Two unguarded snprintf returns, from the second pass of the 2026-11-29
  audit. Neither is reachable from real data; both are the one test every
  other formatting site in the file already makes.
  BUG FIX 1 — the speed-trace line wrote snprintf's wanted length.
    WAS — gpxTraceDrain() did
      int k = snprintf(line, sizeof line, "%ld,%.2f\n", ...);
      f.write((const uint8_t *)line, (size_t)k);
      snprintf returns the length it WANTED, not the length it wrote, so a
      truncated line would make f.write() read past the 32 byte buffer.
      gpx_fmt_point(), acc_csv_line() and acc_csv_header() are all used with
      "n > 0 && n < (int)sizeof line"; this site was not.
    NOW — the same test, and a line that does not fit is dropped rather than
      written short. Overflow needs kmh near 1e19, so this is the missing
      test rather than a fault anyone would have hit.
    Scope: gpx_logger.cpp (gpxTraceDrain).
  BUG FIX 2 — the GPX header checked n <= 0 but not n >= sizeof hdr.
    WAS — gpxOpenFile() rejected a negative return and then wrote n bytes
      from a 512 byte buffer, so a truncated header would have run past it.
    NOW — n >= (int)sizeof hdr fails the open as well. Today's inputs cannot
      reach it (about 330 B of fixed text, a creator capped at 48 by
      gpxCreator, a 15 character stem), but the file is the deliverable and
      the test costs one comparison.
    Scope: gpx_logger.cpp (gpxOpenFile).
```

## v1.0.74-M9N-35

```text
  Four from the 2026-11-29 audit. No new behaviour.
  BUG FIX 1 — the RIDES list held the card lock across TCP writes.
    WAS — gpxHandleFiles() took gpxCardMx for the whole directory walk, and
      gpxListPut() flushes through gpxWeb.sendContent(), so writes to the
      phone happened with the card locked. A client whose window was full,
      or one that walked out of range, blocked the writer for as long as it
      took; the pending buffer holds four points, 800 ms at 5 Hz, and then
      drops them. The same shape as the free-space scan that v1.0.67
      CHANGE 2 moved off the flush path.
    NOW — batches. Entries are collected under the lock, the lock is
      dropped, and only then is anything sent. The directory is reopened per
      batch and the first `sent` entries skipped, because a DIR left open
      across an unlocked gap can be invalidated by the writer creating a
      file. GPX_LIST_BATCH is 8 so one batch can never fill gpxListBuf
      (8 x 112 = 896 < 1099), which is what keeps gpxListPut()'s own flush
      out of the locked region. A file created mid-list can shift the skip
      by one row until the next refresh; that is the price of not holding
      the card, and it is cosmetic.
    Scope: gpx_logger.cpp (gpxHandleFiles, gpxListFlush, two constants).
  BUG FIX 2 — that walk never yielded either.
    WAS — no vTaskDelay anywhere in it, so it starved IDLE0 on core 0
      exactly as the download did before v1.0.71. The 400 file cap kept it
      under the 5 s watchdog, but only by being capped.
    NOW — one tick between batches.
    Scope: gpx_logger.cpp (gpxHandleFiles).
  BUG FIX 3 — gpx_pending_clear() left points behind.
    WAS — the count was the caller's job, so all seven sites carried their
      own "x.points = 0", and v1.0.66-M9N-35 CHANGE 4 was a site that had
      been missed. All seven were correct as of v1.0.73; the next one added
      would not have been.
    NOW — cleared with the bytes it counts, and the seven are plain calls.
      Every site adds points to gpxFilePoints before clearing, so nothing
      reads a count that this zeroes. 80 host checks still pass.
    Scope: gpx_format.c (gpx_pending_clear), gpx_logger.cpp (7 sites).
  BUG FIX 4 — RTC forensics trusted uninitialised memory.
    WAS — altWdtTrip (v1.0.71-M9N-35 CHANGE 2) is RTC_NOINIT, random until
      a sketch writes it, so a cold power-on could read it as the magic by
      chance and record a crash that never happened; the two feed stamps
      could likewise print nonsense gaps.
    NOW — altWdtSeen is written once per boot in altCrashBoot() and says a
      running sketch has been here. Both words must match before any of the
      three is read, so the chance is 1 in 2^64 rather than 1 in 2^32, and
      the first boot after a flash reports no starved line rather than a
      guess. Cable and upload resets stay ignored as v1.0.37 intended.
    Scope: .ino (ALT_WDT_SEEN_MAGIC, altWdtSeen, altCrashBoot).
```

## v1.0.73-M9N-35

```text
  The five items left on the deferred list from the v1.0.65-v1.0.68 audits,
  cleared before the branch goes in a car. No new behaviour.
  BUG FIX 1 — DELETE ALL was quadratic.
    WAS — gpxRemoveAll() reopened the directory and walked it from the start
      to find ONE victim, then did it again: n scans of n entries.
    NOW — a scan collects up to GPX_RM_BATCH (16) names into a static
      1.3 kB buffer, then deletes them; 16x fewer scans. The mutex is also
      released between the scan and the removes and retaken per file, so a
      long delete no longer locks the writer out for a whole batch. Cap is
      200 passes x 16 = 3200 files, against the old 1000.
    Scope: gpx_logger.cpp (gpxRemoveAll, GPX_RM_BATCH, gpxRmNames).
  BUG FIX 2 — the delete / writer race.
    WAS — gpxHandleDelete() tested gpxFileOpen and gpxPath from the web task
      OUTSIDE the card mutex, while the writer task could be assigning both
      in gpxOpenFile(): a torn read of gpxPath, and a window between the
      test and SD.remove() in which logging could claim the file about to
      be deleted.
    NOW — gpxRemoveGuarded() does the test and the remove in one mutex hold
      and reports "still recording" separately from "not found", so the 409
      is unchanged. gpxRemoveAll() goes through it too, which also re-tests
      each batched name at the moment it is deleted.
    Scope: gpx_logger.cpp (gpxRemoveGuarded, gpxHandleDelete, gpxRemoveAll).
  BUG FIX 3 — SD.cardSize() outside the mutex.
    WAS — gpxSdRetry() released gpxCardMx and then called SD.cardSize() for
      its log line, touching the card with no lock held.
    NOW — read into szMb before the give. (The other call, in
      gpxLoggerBegin(), runs before any task exists and is left alone.)
    Scope: gpx_logger.cpp (gpxSdRetry).
  BUG FIX 4 — the card watch was not watching.
    WAS — the 5 s beat called SD.cardType(), which returns the value cached
      at mount. It never touches the card and keeps answering SD/SDHC after
      the card is pulled, so the beat detected nothing. Removal was actually
      caught by the next write failing — which is why the bench measured
      15-30 s for something advertised as 5 s.
    NOW — SD.exists(GPX_DIR) as well: a real directory lookup that has to
      reach the card. One or two sectors, usually cached, under the same
      mutex. cardType() stays as a free first gate.
    Scope: gpx_logger.cpp (writer task card watch).
  BUG FIX 5 — the heap floor margin, and a low-water mark that was lying.
    WAS — GPX_DL_HEAP_FLOOR 8192 B, while the unit's own all-time low hit
      9468 B during a perfectly healthy 1.1 MB download: 1.3 kB from
      aborting a good transfer. The [DL] lines reported 17400 B as the
      lowest, because sampling once per chunk misses the troughs between
      samples — it was wrong by 8 kB.
    NOW — floor 6144 B, and the done line reports the allocator's own
      low-water mark (heap_caps_get_minimum_free_size), read at both ends
      so it says whether this transfer set a new low. Sampled minimum is
      still printed, now labelled as sampled.
    Scope: gpx_logger.cpp (gpxHeapLow, GPX_DL_HEAP_FLOOR, done line).
```

## v1.0.72-M9N-35

```text
  v1.0.71 verified on the unit, 2026-11-29: the 1,140,823 B file both views
  and downloads, 852 kB in 3.83 s = 222 kB/s against 64 kB/s on v1.0.70, so
  the whole file moves in about 5.2 s where it needed 17.8 s and could never
  survive. Heap through the transfer: start 28,808 B, lowest sampled
  17,400 B, 24,328 B after. No abort, no reset.
  BUG FIX 1 — the starved-task line named a healthy task.
    WAS — v1.0.71-M9N-35 CHANGE 2 treated a stamp as fresh only when
      gap >= 0. The gap is upMs minus the stamp, and upMs is set by
      ui_update(), so a task still running at the reset normally stamps
      AFTER it and the gap comes out negative. The 2026-11-29 record read
      "starved: gpsTask (gps fed -20 ms before, loop -33 ms before)" — both
      tasks plainly alive, and gpsTask blamed for being 13 ms less recent.
    NOW — only the upper bound is tested, so a negative gap counts as fresh
      and that record would read "an idle task, core 0 never yielded".
    Scope: .ino — one condition in altCrashBoot().
  Note for later: the unit's own all-time low-water mark hit 9,468 B during
  a download, about 8 kB below anything the per-chunk sampling sees and
  1.3 kB above GPX_DL_HEAP_FLOOR. lwIP queues more now that the transfer is
  3.5x faster. Nothing failed; if the floor ever does fire the result is a
  failed download, not a reset.
```

## v1.0.71-M9N-35

```text
  The download reset, fixed. v1.0.70's instrumentation found it in one run
  and ruled out both standing hypotheses: the heap was never the problem.
    MEASURED 2026-11-29, 1,140,823 B over the hotspot —
      17:09:47.172  [DL] 1140823 B, heap 30916 B at start
      17:09:48.217  [DL]   65536 B, heap 30056 B (min 29952)
      17:09:51.336  [DL]  262144 B, heap 31236 B (min 29344)
      17:09:52.170  E task_wdt: Task watchdog got triggered.
                    did not reset the watchdog in time: - IDLE0 (CPU 0)
                    Tasks currently running: CPU 0: GPXWEB, CPU 1: loopTask
    Heap moved 1.5 kB across 262 kB and came nowhere near either floor.
    ROOT CAUSE — the starved task is IDLE0, not an app task. The web task
      runs open/seek/read/write at priority 1 on core 0 and nothing in it
      blocks, so IDLE0 at priority 0 on the same core is never scheduled,
      and the IDF watches it on the same 5 s timeout. The transfer began at
      47.2 s and aborted at 52.2 s: five seconds, to the tick. Size is the
      only trigger — at 64 kB/s a 134 kB ride is done in 2 s and lives, and
      anything past about 320 kB cannot finish in time and always resets.
      Logging on or off makes no difference, which is what was observed.
  CHANGE 1 — the download loop yields, and does less work per byte.
    vTaskDelay(1) after each chunk hands core 0 to IDLE0. The chunk buffer
    goes 1 kB to 4 kB: each chunk costs an SD.open plus a seek(off) whose
    cost grows with the offset, so a 1.1 MB file was paying for 1,114 of
    them; now 279. +3 kB .bss. GPX_DL_HEAP_ENTRY drops 20480 to 14336,
    since a real transfer starts at about 31 kB and 20 kB would refuse a
    legitimate download on a heavier screen.
    Scope: gpx_logger.cpp (gpxHandleDownload, gpxDlBuf, one constant).
  CHANGE 2 — the crash record can see this class of fault at all.
    WAS — nothing was recorded. A task-watchdog abort surfaces as
      ESP_RST_WDT, which v1.0.37-M9N-35 BUG FIX 1 deliberately stopped
      counting because an RTS cable or upload reset gives the same reason.
      The breadcrumbs cannot separate them: the ROM's second reset happens
      before the sketch runs, so the previous session's trail is in RTC
      memory either way. The phone page showed a stale v1.0.69 SIM record
      while the real crash wrote none.
    NOW — esp_task_wdt_isr_user_handler() is weak in the IDF; overriding it
      stores one word in RTC memory from the watchdog ISR. ESP_RST_WDT
      counts as a crash only with that flag set, so cable resets stay
      ignored exactly as v1.0.37 intended. The flag is cleared each boot.
      The starved line also learns to say "an idle task, core 0 never
      yielded" when both app stamps are fresh, instead of naming whichever
      healthy task happened to be stamped marginally earlier.
    Scope: .ino — the ISR override, ALT_WDT_TRIP_MAGIC/altWdtTrip,
      altCrashBoot() condition and starved line.
```

## v1.0.70-M9N-35

```text
  Instrumentation for the download reset, 2026-11-29. Nothing here fixes it:
  this version is to measure the fault and stop it rebooting the unit while
  we do. Downloading a 1.1 MB ride over the hotspot resets the unit, with
  logging on or off, so it is not the writer competing for the card. The
  files that trigger it are ordinary: 1.1 MB is about 15 km of continuous
  driving at 5 Hz, and an LSPR leg is 227 miles. The bug predates the
  logger's current shape; no ride had been large enough to reach it.
  CHANGE 1 — the crash record names the task that starved the watchdog.
    WAS — "TASK WDT at 668 s on GPX LOG, heap min 12984": the screen, not the
      task. Only gpsTask (core 0, priority 2) and loop()/LVGL (core 1) are
      subscribed, and nothing in the record said which stopped feeding.
    NOW — altWdtFedGps and altWdtFedLoop are RTC_NOINIT and each task stamps
      millis() where it calls esp_task_wdt_reset(). RTC memory survives the
      reset, so after a TASK WDT the record reads
      "starved: loop/LVGL (gps fed 12 ms before, loop 5300 ms before)".
    Scope: .ino — two declarations, two stamps, one line in the record.
  CHANGE 2 — the download logs its heap and stops before it dies.
    WAS — gpxHandleDownload() streamed 1 kB chunks until the allocator
      failed somewhere out of sight and the unit reset.
    NOW — free internal heap at the start, every 64 kB and at the end, with
      the running minimum, so a steady bleed across the transfer (lwIP
      queuing, which pacing would fix) can be told from one large allocation
      up front (which freeing the LVGL draw buffer would fix). Two floors:
      below GPX_DL_HEAP_ENTRY (20 kB) the request is refused with 503 before
      any headers go out; below GPX_DL_HEAP_FLOOR (8 kB) mid-transfer the
      loop stops and closes the socket. The client sees a failed download
      either way, which is what it sees now — but the unit stays up, and the
      serial log says how far it got and on how little memory.
    Scope: gpx_logger.cpp (gpxHandleDownload, three constants, gpxHeapFree).
    Next: v1.0.71 fixes it, from what these numbers say.
```

## v1.0.69-M9N-35

```text
  Two development tools, 2026-11-29. Neither changes the production firmware:
  the renderer is host-only, and the simulator lives behind -DALTURA_SIM,
  which only the generated _sim folder sets.
  CHANGE 1 — simulator variant: a scripted drive feeds the GPX logger.
    WAS — the v1.0.64 decider (launch detection, stop marks, segment breaks,
      the 15 min file split, TRIP-0 stage marks) could only be exercised by
      driving, or by the host tests in tests/test_gpx.c, which do not touch
      the card, the writer task or the web page.
    NOW — sim_route.cpp / .h, compiled only when ALTURA_SIM is defined,
      runs a 9-leg route on its own task: parked with drift, transit, a TC
      stop, a stage with a TRIP reset at the line, a 20 min service and a
      run home. It drives the logger's own virtual clock (gpxLoggerFix()
      already takes t_ms as an argument), so at SIM_SPEEDUP 10 a 48 min
      itinerary takes about 5 minutes on the bench and writes real GPX to
      the real card. Parked legs report 0-3 km/h with a 1.5 km/h speed
      accuracy, so the multipath rejection is tested rather than assumed.
      In the .ino: the include, simRouteBegin() after gpxLoggerBegin(), and
      the real gpxLoggerFix() call guarded with !defined(ALTURA_SIM) so the
      receiver and the script cannot both write. Generated by
      work/gen_sim_variant.py into
      altura_rally_ubx_crowpanel_M9N_35_sim (build_opt.h: -DALTURA_GPX_LOGGER
      -DALTURA_SIM).
    Scope: sim_route.cpp, sim_route.h (new), three lines of the .ino.
    Revert: delete both files and the three .ino sites.
  CHANGE 2 — host screen renderer: a PNG of every screen without the unit.
    WAS — a layout could only be checked by building, flashing and
      photographing the display.
    NOW — sh tools/screens/render.sh builds the sketch for the host against
      the real LVGL 9.6.0 and the device's own lv_conf.h (copied at build
      time with LV_USE_TFT_ESPI switched off, so it cannot drift) and writes
      16 PNGs to tools/screens/out: every screen, plus the GPX LOG screen in
      its four states (card + logging on, logging off, no card, hotspot on).
      tools/screens/host holds stub headers for Arduino, TFT_eSPI, SPI,
      XPT2046, NeoGPS, NimBLE, Preferences and the esp_* APIs; render.cpp
      includes the .ino itself, so the pixels come from the shipping code.
    Scope: tools/screens/** only. No file the firmware compiles is touched.
  CHANGE 3 — the simulator says so, on the screen and in the files it writes.
    WAS — the sim build reported itself as "Altura v1.0.69-M9N-35-GPX", the
      same string as the real logger, and wrote its invented drives to
      /ALTURA with the same YYYYMMDD_HHMMSS names and the same GPX creator
      attribute. Flashed by mistake, the unit would have looked normal while
      feeding itself a scripted route, and a fabricated track would have sat
      in the RIDES list indistinguishable from a stage actually driven.
    NOW — under ALTURA_SIM, FIRMWARE_VERSION ends "-GPX-SIM", which marks the
      MENU screen, the GPX creator attribute and the restart log in one
      place since all three derive from it; and GPX_NAME_PREFIX puts "SIM_"
      in front of every file the sim writes. gpxDropRide() tests only the
      .gpx suffix and gpxNameOk() allows underscores, so delete-all,
      per-file delete and download are unaffected. gpxPath (40 B) still
      fits: 7 + 1 + 4 + 15 + 4 + 1 = 32, 35 with the _99 collision suffix.
    Scope: .ino (FIRMWARE_VERSION), gpx_logger.cpp (GPX_NAME_PREFIX,
      gpxOpenFile). Both empty in every non-sim build.
  CHANGE 4 — three fixes to the simulator, from its first run on the unit.
    The run did what it was built for: the 20 min service produced a clean
    file split (SIM_20261129_083202.gpx -> SIM_20261129_091152.gpx), which
    is the v1.0.64 GPX_FILE_STOP_MS path proven on hardware for the first
    time. It also showed three things wrong with the harness itself.
    a) SIM_SPEEDUP 10 -> 2. The writer flushes on a 250 ms tick into a
      buffer holding 4 points, so the write path absorbs about 16 points a
      second; at 10x the sim fed it 50 and the unit dropped 1469 of 3181
      points (46 %). The decider still saw every fix, so the logic under
      test was exercised, but the files had holes and were no use for
      review. At 2x it feeds 10 a second and the run takes about 24 min.
    b) The route runs once per power-on. A TASK WDT reset at 668 s restarted
      it from leg 1, which rewrote the first file and collided into
      SIM_..._1.gpx, leaving three files from one intended drive. simRan is
      RTC_NOINIT, set before the task starts: RTC memory survives a watchdog
      or software reset but not a power cycle, so a crash part way through
      cannot start the drive again.
    c) The driver link is muted for the duration. Four sentences per fix on
      the same UART as the console buried every [SIM] and [GPX] line.
      gpxLinkMuteSet(true) at the start, false at the end and also on the
      skip path, so a reset part way through does not leave the 4.3" display
      silent.
    Not changed: the watchdog reset itself. The sim build allocates 76,792 B
      of statics against the normal build's 57,364 - 19.4 kB less heap, all
      of it the sim task and route table - and it reached 6.8 kB free with
      the hotspot up, a phone attached and a 598 kB download in flight. That
      is the sim's cost, not a fault in the logger; v1.0.68 bottomed at about
      14.5 kB under a phone and did not crash.
    Scope: sim_route.cpp only.
```

## v1.0.68-M9N-35

```text
  Two defects from the third audit, 2026-11-29.
  BUG FIX 1 — a firmware upload that stops part way no longer leaves logging
    off until the unit is power-cycled.
    WAS — gpxOtaBusy gates gpxLoggerFix(), the accel feed and the whole
      writer loop. It was cleared on an Update.begin() failure, on
      UPLOAD_FILE_ABORTED and in gpxHandleUpdateDone() on a failed install,
      but an upload that simply stops (client out of range, phone asleep,
      Wi-Fi dropped) does not reliably reach any of them: the WebServer
      usually raises UPLOAD_FILE_ABORTED, but not when the client stalls
      without closing the socket. The unit then looked normal, screens and
      all, with logging and every card operation dead.
    NOW — gpxOtaAt is stamped on every upload event and the writer releases
      gpxOtaBusy after GPX_OTA_STALL_MS (60 s) without one, aborting the
      Update first so a later upload can call Update.begin() again (begin()
      refuses while isRunning(), so not aborting would have blocked every
      future upload instead). A real upload sends continuously, so 60 s of
      silence only ever means it is dead. gpxOtaStarted is volatile now:
      the writer task can clear it too.
    Scope: gpx_logger.cpp (gpxOtaAt, GPX_OTA_STALL_MS, gpxOtaStarted,
      gpxHandleUpdateChunk, writer loop).
    Revert: drop the stall check and the stamp.
  BUG FIX 2 — opening the GPX LOG screen asks for a fresh free-space count.
    WAS — v1.0.67 made the scan run only on request or at a stop, but
      gpxSdRetry() returns early when a card is already mounted, so opening
      the screen never set gpxCardReq. The CARD row therefore froze for as
      long as the car kept moving, and a card put in just before driving off
      could read "counting..." until the next stop. Logging was unaffected.
    NOW — the early return sets gpxCardReq, so the row is current whenever
      the screen is opened, however long the car has been under way.
    Scope: gpx_logger.cpp (gpxSdRetry).
  BUG FIX 3 — the launch ring is 2, not the 3 of v1.0.67.
    WAS — v1.0.67 sized the ring from a typical point of 366 bytes. The
      measured worst case is larger: 374 bytes for a launch point and 393
      for a current point carrying a <type>, in the southern and western
      hemispheres with a six-figure odometer and 99 satellites. With the
      18-byte segment break that a stop of 20 s to 15 min always produces,
      3 + 1 points came to 1533 bytes against a 1536-byte buffer. It fits,
      by three bytes, which is luck rather than headroom: one more field on
      a point and launch fixes would silently start dropping again.
    NOW — GPX_LAUNCH_N 2. Worst case 1159 bytes, a whole point of room to
      spare, and 2 points at GPX_LAUNCH_MS still span the 2 s confirmation
      window the ring exists to recover.
    Scope: gpx_logger.cpp (GPX_LAUNCH_N).
  Tests: tests/test_gpx.c, 80 checks, 0 failures (gpx_decide.c /
    gpx_format.c unchanged).
```

## v1.0.67-M9N-35

```text
  Two write-path defects from the second audit, 2026-11-28. Both are about
  buffer timing, not logic; no change to what a point contains.
  BUG FIX 1 — the launch ring is sized to the pending buffer.
    WAS — GPX_LAUNCH_N was 12, filled one fix per GPX_MIN_DT_MS (200 ms). A
      formatted point measures 366 bytes (383 with a <type>), so the
      1536-byte pending buffer holds 4. At GPX_F_START the writer loop was
      handed 12 launch points plus the current one; the per-point bound
      check kept it from overflowing but silently stopped after about 3, so
      roughly a quarter of the launch window reached the file. The buffer
      was cut from 3072 to 1536 in v1.0.50 for hotspot RAM, two versions
      before the ring existed in v1.0.64, and the arithmetic was never
      redone.
    NOW — GPX_LAUNCH_N 3, one fix per GPX_LAUNCH_MS (1000 ms): the same ~2 s
      of pre-launch history, in points that fit. The burst is 3 + 1 = 4
      points = 1532 bytes against a 1536-byte buffer, and it always fits
      because nothing is added to the pending buffer while the car is
      stopped, so the writer drained it long before the car moved off.
      Also frees 9 gpx_point_t of BSS.
    Scope: gpx_logger.cpp (GPX_LAUNCH_N, GPX_LAUNCH_MS, gpxLoggerFix).
    Revert: GPX_LAUNCH_N 12 and GPX_MIN_DT_MS as the fill interval.
  BUG FIX 2 — the free-space scan is off the recording path.
    WAS — the writer task ran SD.totalBytes() / SD.usedBytes() every 60 s
      before the flush check. That walks the FAT; at 5 Hz the pending buffer
      fills in 800 ms, so any scan longer than that cost points, once a
      minute, for as long as the unit was recording. v1.0.57 CHANGE 2 had
      moved the scan off the UI and web tasks but left it in front of the
      flush.
    NOW — it runs when the GPX LOG screen asks for it (gpxCardReq) or when
      the car is stopped, never on a timer under way. The figure on the
      screen is refreshed on arrival at a stop, which is when anyone reads
      it. The 5 s SD.cardType() watch stays where it is: it is cheap and it
      is the card-removal safety net.
    Scope: gpx_logger.cpp (writer loop).
    Revert: restore the unconditional 60 s timer.
  Tests: tests/test_gpx.c, 80 checks, 0 failures (gpx_decide.c /
    gpx_format.c unchanged).
```

## v1.0.66-M9N-35

```text
  Four defects found in the v1.0.65 audit, 2026-11-28.
  BUG FIX 1 — a card put back in is mounted by the writer task, not only when
    the GPX LOG screen is opened.
    WAS — gpxSdRetry() had one caller, open_wifi_cb(). The writer's loop did
      "if (!gpxSdMounted) continue;" and never retried, so after a card was
      pulled and put back the unit stayed on NO CARD with logging off until
      the user navigated to MENU > GPX LOG. v1.0.64 had specified that
      logging returns by itself when a card returns.
    NOW — the writer calls gpxSdRetry() every GPX_CARD_WATCH_MS (5 s) while
      no card is mounted, on the same beat as the card watch. gpxSdRetry()
      now takes gpxCardMx for the SD.end() / SD.begin() / mkdir sequence,
      because it is reached from the writer task and the loop task while the
      web task also uses the card. open_wifi_cb() still calls it, so opening
      the screen is still an immediate retry.
    Scope: gpx_logger.cpp (writer loop, gpxSdRetry).
    Revert: drop the retry from the writer loop and the mutex from
      gpxSdRetry().
  BUG FIX 2 — the NEW FILE button and its /api/newfile route are gone.
    WAS — both still shipped, though v1.0.64 made LOGGING ON / OFF on the
      unit the only logging control and the logger splits files by itself
      after a 15 min stop.
    NOW — button, click handler and route removed; the page is 24,902 B
      (9,688 B gzipped), was 25,171 B / 9,757 B. gpxLoggerNewFile() and the
      writer's gpxNewFileReq block stay, unused, for a future serial command.
    Scope: web/index.html, web_index.h, gpx_logger.cpp.
  BUG FIX 3 — gpx_decide is reset when logging is switched on, and the reset
    in gpxSdRetry() now happens before gpxLogOn goes true.
    WAS — gpxLoggerFix() returns before gpx_decide() while logging is off, so
      the decider kept the moving / stopped state and the last position from
      the moment logging was switched off. Switching it back on after driving
      left a stale state: no launch window, a stale stop timer. gpxSdRetry()
      did reset the decider, but after setting gpxLogOn, so gpsTask could be
      inside gpx_decide() during the reset.
    NOW — gpxLoggingSet() calls gpx_decide_init() before gpxLogOn goes true
      (while it is false gpsTask cannot be inside the decider), and
      gpxSdRetry() does the same in that order.
    Scope: gpx_logger.cpp (gpxLoggingSet, gpxSdRetry).
  BUG FIX 4 — the NEW FILE path in the writer resets gpxPend.points.
    WAS — it called gpx_pending_clear(&gpxPend) without the
      "gpxPend.points = 0" that every other clear site pairs with, because
      gpx_pending_clear() does not touch points. Harmless only because
      gpxFlushing.points is always 0 at that point in the loop; any new early
      continue in the flush path would have made the next file's point count
      wrong.
    Scope: gpx_logger.cpp (writer loop).
  Tests: tests/test_gpx.c, 80 checks, 0 failures (gpx_decide.c / gpx_format.c
    unchanged in this version).
```

## v1.0.65-M9N-35

```text
  CHANGE 1 — the LOGGING row on the GPX LOG screen is an OFF / ON pair, as
    HOTSPOT is.
    WAS — one value that showed the state and flipped it when tapped:
      "ON", "OFF", or "OFF (NO CARD)" with no card. Ambiguous (does "ON"
      mean it is on, or that tapping turns it on?), inconsistent with the
      HOTSPOT pair two rows above, and "OFF (NO CARD)" repeated the CARD
      row, which already reads NO CARD.
    NOW — two toggles, 90 x 26 at x 150 and x 245 on the same row (y 249),
      ending at 335 so they clear the QR at 340; filled is the state the
      unit is in, outlined is the one a tap selects. With no card, OFF is
      filled and ON is drawn at 30 % opacity and is not clickable, so the
      row says "you cannot turn this on" without words and nothing repeats
      NO CARD. The LOGGING row no longer has a value label at all
      (lblWifiVal[WIFI_ROWS - 1] is nullptr; the pair is the value), which
      also frees one LVGL label object.
    Scope: altura_rally_ubx_crowpanel_M9N_35.ino only — declarations
      (logTog[2], logTogShown), styleLogTog(), wifiRefresh(),
      wifi_log_cb(), buildWifiUI(), back_wifi_cb(), gpxUiTheme().
      No change to gpx_logger.cpp, gpx_decide.c, gpx_format.c, the web
      page or /api/status: gpxLoggingSet() / gpxLoggingOn() are unchanged.
    Revert — restore the single clickable lblWifiVal[WIFI_ROWS - 1] control
      and the "OFF (NO CARD)" string from v1.0.64-M9N-35.
```

## v1.0.64-M9N-35

```text
  Automatic rally logging. Thresholds set from the LSPR 2024 itinerary (TC and
    stop-control waits 30 s - 10 min, refuel ~5 min, regroup 15-40 min,
    service 45-60 min) and from the drift recorded on the bench 2026-11-28.
  CHANGE 1 — gpx_decide rewritten: moving / stopped state instead of a
    per-fix speed test.
    WAS — a point every 5 m while the fix read >= 3 km/h, and one every 10 s
      while below it: a parked car wrote its position drift all day, and
      garage multipath (3-12 km/h) counted as moving.
    NOW — STOPPED -> MOVING needs >= 5 km/h, held 2 s, at least 10 m from
      where the car stopped, and the speed must beat 3 x the receiver's own
      speed accuracy (NAV-PVT sAcc, new argument to gpxLoggerFix()).
      MOVING -> STOPPED after < 2 km/h for 3 s, which writes one point
      (<type>stop</type>). Nothing at all is written while stopped.
      While moving: a point every 5 m, at most 5 a second (at 150 km/h that
      is one every 8.3 m; it also bounds the writer's buffer at 25 Hz).
      A jump is dropped, 3 in a row are taken as real and start a new
      segment (as cyd-gps; before, a bad reference point locked the track
      out until a 5 s gap in fixes).
    Scope: gpx_decide.c / .h (flags API), gpx_format.c / .h (<type>,
      gpx_pending_mark_split), gpx_logger.cpp, the .ino call site.
    Tests: tests/test_gpx.c, 80 checks — 30 min of garage noise and 1 h
      parked outdoors write nothing; a simulated LSPR section gives 7
      segments, 1 file split, 2 TRIP marks.
  CHANGE 2 — LOGGING ON / OFF on the GPX LOG screen (7th row; tap the value).
    No card: "OFF (NO CARD)", not tappable. A card at power-on always starts
    logging on; the setting is never saved. /api/status gains "logon".
  CHANGE 3 — launch ring: while stopped the last 12 fixes (one per 200 ms)
    are kept and written in front of the first moving point, so the 2 s the
    confirmation window would swallow at a stage launch is in the file.
  CHANGE 4 — a stop of >= 15 min closes the file and opens the next one
    (regroup, service). One file is then about one itinerary section: LSPR
    section 1 is 87 mi, roughly 10 MB, under Strava's 25 MB upload limit;
    one file for the whole 227 mi leg would have been ~27 MB.
    The split is marked in the pending buffer, so the writer finishes the
    old file and opens the new one at the right point.
  CHANGE 5 — the card is watched while the unit runs: the writer asks
    SD.cardType() every 5 s, and a failed write counts as well. A card that
    has gone unmounts, shows NO CARD and switches logging off; when one is
    found again (GPX LOG opened) logging comes back on by itself.
    WAS — a card pulled while running still read as present, with its size.
  CHANGE 6 — a TRIP reset breaks the track and marks the first point of the
    new segment (<type>trip0</type>): the co-driver's own stage marker.
  CHANGE 7 — the acceleration timer sees 0 km/h when a reading under
    5 km/h is within 3 x sAcc, so garage noise cannot arm and launch it.
  CHANGE 8 — phone page: a ride opens as legs (one per <trkseg>) with start
    time, distance, time and max speed; a leg that begins with a TRIP mark is
    flagged as a likely stage; each leg can be saved as its own GPX.
    STATUS gains a Logging row.
  NOT changed: hotspot behaviour, the lock screen, firmware upload.
```

## v1.0.63-M9N-35

```text
  CHANGE 1 — wording: "device", not "phone" (Jason, 2026-11-28).
    WAS — GPX LOG note "... timer runs on your phone."; page "MAP needs
      internet on the phone." and "No map: the phone has no internet. To see
      the map: turn Wi-Fi off on the phone, ...".
    NOW — "device" in all three. Code comments unchanged.
    Scope: wifiRefresh() NOTES[1]; web/index.html view1() and MAP messages.
```

## v1.0.62-M9N-35

```text
  CHANGE 1 — GPX LOG note line breaks (reported 2026-11-28: "and brings" on a
    line of its own with the hotspot on).
    WAS — first lines of 61-68 characters with a forced break after them: the
      label wrapped the first line, then broke again.
    NOW — break at the sentence: "Hotspot on: unit locked to this screen." /
      "OFF restarts the unit to MAIN with the Bluetooth button on." (was
      "... brings back MAIN and the button."); no-card notes the same way
      ("NO SD CARD: rides and runs unavailable." / "Turn on for firmware
      updates and the restart log."; "NO SD CARD. Hotspot on: unit locked to
      this screen." / the OFF line).
    Scope: wifiRefresh() NOTES[].
```

## v1.0.61-M9N-35

```text
  CHANGE 1 — firmware upload pauses GPX logging and the timer.
    WHY — 2026-11-28 phone upload of v1.0.60: heap minimum 9.4 -> 6.9 ->
      4.5 KB during the upload (v1.0.58 CHANGE 4 notes).
    NOW — gpxOtaBusy set at the first upload chunk (300 ms for a flush under
      way to finish): gpxLoggerFix() and gpxAccelFeed() return at once and
      the writer task does no card work (each flush opened the GPX file:
      FATFS + stdio buffers on the heap). Cleared if the upload fails or is
      aborted; a good upload restarts the unit. A timer run in progress ends
      interrupted afterwards (sample gap).
    Scope: gpx_logger.cpp gpxOtaBusy, gpxLoggerFix(), gpxAccelFeed(),
      gpxWriterTask(), gpxHandleUpdateChunk(), gpxHandleUpdateDone().
  CHANGE 2 — wording: "PHONES:" -> "DEVICES:" and "BUTTON:" -> "BT BUTTON:" on
    the GPX LOG screen; "Phones on hotspot" -> "Devices on hotspot" on the
    phone page STATUS tab. The MENU tile stays BUTTON.
```

## v1.0.60-M9N-35

```text
  CHANGE 1 — web task stack 4096 -> 5120 B (v1.0.54-M9N-35 CHANGE 2 undone).
    WHY — v1.0.59 bench, phone on the page: "web stack left 1108 B" at the
      lowest; the rule set for 4096 was about 2 KB spare. Costs 1 KB of heap
      (v1.0.59 lowest point 14.5 KB with the phone).
    Scope: gpx_logger.cpp GPX_WEB_TASK_STACK. Revert: 4096.
    Built for a phone firmware-upload test (FIRMWARE tab); not flashed by USB.
```

## v1.0.59-M9N-35

```text
  Found 2026-11-28 on v1.0.58 (v1.0.58 CHANGE 4 note): "lowest at: 1940 B,
    542 s, screen GPX LOG, last web /api/files" — the RIDES file list of ~25
    files took the heap minimum from 27.5 KB to 1.9 KB; web stack 932 B left.
  CHANGE 1 — folder listing without opening files, sent in ~1 KB pieces.
    WAS — SD.open(dir) + openNextFile(): every entry was opened (FATFS handle
      + read buffer) to get its size; one sendContent() (one TCP packet,
      one Wi-Fi TX buffer) per file.
    NOW — opendir() / readdir() / stat() on /sd/ALTURA; the JSON is batched
      in gpxListBuf (1100 B, web task only). Same readdir() walk in
      gpxRemoveAll() (DELETE ALL / DELETE HISTORY) and the serial L list.
    Scope: gpx_logger.cpp gpxHandleFiles(), gpxListPut(), gpxRemoveAll(),
      gpxListFiles(); includes dirent.h / sys/stat.h; GPX_MNT.
```

## v1.0.58-M9N-35

```text
  Found 2026-11-28 on v1.0.57 (bench, phone on the page): heap minimum 984 B.
    Reproduced: opening rides one after another took it from 36.5 KB to
    2.2 KB in one request (overlapping downloads each hold Wi-Fi buffers);
    DELETE HISTORY (35 files) and one 229 KB download alone did not.
  CHANGE 1 — Wi-Fi dynamic TX buffers 16 -> 8 (GPX_WIFI_DYN_TX).
    Scope: gpx_logger.cpp. Revert: 16.
  CHANGE 2 — phone page: one ride download at a time. VIEW aborts the
    previous download and the VIEW buttons stay disabled until the ride is
    drawn. Scope: web/index.html view() / view1(), class "vw".
  CHANGE 3 — a timer "run" that reached no target is ignored: no runs line,
    no best times, no run count, its trace file is deleted. GPS speed noise
    while parked made 24 such runs (max 3-8 km/h) in one hour.
    Scope: gpxAccelFeed() (gpxAccDiscarded), gpxTraceDrain() (gpxTrDiscard).
  CHANGE 4 — where the heap low happened. Each new low under 10 KB is noted
    ("lowest at: N B, s, screen, last web request") on Serial and under the
    Restart log on the phone page. Each web handler records its request
    (GPX_URI()). Screen names for TIMER and GPX LOG added to the crash
    record names (were "?"); gpxScreenName() in the .ino.
  CHANGE 5 — phone page no-map message: "To see the map: turn Wi-Fi off on
    the phone, then press MAP again. The ride stays loaded."
```

## v1.0.57-M9N-35

```text
  All changes: logger variant only (gpx_logger.cpp / .h, gpx_format.c / .h,
    accel_timer.c / .h, web/index.html -> web_index.h, and #ifdef
    ALTURA_GPX_LOGGER code in the .ino). Master build unchanged apart from
    the version string.
  CHANGE 1 — SD card put in after power-on, and no-card notes.
    WAS — the card was looked for once at boot; GPX LOG screen said nothing
      about a missing card.
    NOW — gpxSdRetry() mounts it when the GPX LOG tile is opened. The note
      reads "NO SD CARD: rides and runs unavailable. ..." without a card
      (hotspot off and on variants). The phone page says "No SD card in the
      unit" on RIDES and RUNS.
    Scope: gpxSdRetry(), open_wifi_cb(), wifiRefresh() notes (wifiNoteKey),
      gpxSdMounted volatile; loadFiles() / loadRuns().
  CHANGE 2 — CARD row on the GPX LOG screen.
    WAS — 5 rows at 28 px; card size / free space counted by the web status
      handler once a minute.
    NOW — 6 rows at 24 px: NAME, PASSWORD, ADDRESS, PHONES, CARD ("29.7/29.7
      GB free", "counting...", "NO CARD"), BUTTON. The writer task counts
      size / free space (slow FAT scan) at most once a minute and after a
      delete or a mount; the screen and /api/status read the cached values
      (gpxCardInfo()).
  CHANGE 3 — phone page: DELETE ALL rides (keeps the file being recorded) and
    DELETE HISTORY on RUNS (runs_*.csv and every trace; best times on the
    unit stay), each with a confirmation. POST /api/delall, /api/runsclear;
    one file removed per directory pass (gpxRemoveAll()).
  CHANGE 4 — GPX points: GPX 1.1 <sat> / <hdop> and Garmin TrackPointExtension
    v2 <gpxtpx:speed> (m/s) / <gpxtpx:course>, which Strava and Garmin
    Connect read.
    WAS — altura:spd_kmh / hdg / sat / hdop.
    NOW — TRIP / TOTAL stay as altura:trip_km / total_km. GPX_POINT_MAX 384
      -> 448. The page reads gpxtpx:speed and still reads altura:spd_kmh in
      older files. Tests: test_gpx.c 70 checks.
  CHANGE 5 — hotspot password per unit.
    WAS — "alturarally" on every unit.
    NOW — 10 letters / digits (no 0 O 1 l I) made on the first boot of
      v1.0.57, kept in NVS namespace "gpxw"; factory reset makes a new one
      (gpxApPassReset() in confirm_freset_cb). Shown on the GPX LOG screen
      and in its QR. "alturarally" only if NVS cannot be opened.
  CHANGE 6 — run history: speed traces, quality, summary, chart.
    WAS — one runs_mph.csv / runs_kmh.csv line per run.
    NOW — each run's speed is written to /ALTURA/runs/<UTC start>.csv
      ("ms,kmh", ms after the first moving sample, the rest sample before
      it first; 64-sample buffer drained by the writer every 250 ms). The
      runs line gets id, t0 ms (start time in the trace's time base) and
      rate Hz. A runs file without the id column is kept as
      runs_xxx_old<k>.csv. RUNS tab: per-target summary (runs, best, mean,
      spread) of complete >= 5 Hz runs; interrupted / low-rate runs dimmed
      with a note; tick one or two runs for a speed-vs-time chart (trace
      downloadable); CSV export kept. Tests: test_accel.c 64 checks; page
      checked in jsdom against a mock unit (14 checks).
```

## v1.0.56-M9N-35

```text
  Built on v1.0.54-M9N-35: v1.0.55-M9N-35 CHANGE 1 (free the screen behind a
    settings screen) is removed — nothing can be navigated while the hotspot
    is up. v1.0.54 CHANGE 1 / 2 (hotspot draw buffer, web stack 4096) stay.
  CHANGE 1 — hotspot mode is a locked screen (decided 2026-11-28: with a phone
    on the page the settings screens do not fit; THEME crashed v1.0.55).
    WAS — with the hotspot up every screen could be opened.
    NOW — once the hotspot is up (ON tap, or serial H1) gpxLockCheck() shows
      the GPX LOG screen, hides its BACK and deletes MENU (~11 KB). MAIN
      stays built but is not shown. OFF restarts the unit as before.
      applyTheme() MENU lines are under if (scr_menu).
    Scope: logger variant — gpxLockCheck() after wifi_tog_cb(), called there
      and from ui_update(); applyTheme() guards (30 lines, also compiled in
      the master, where scr_menu is never null).
    Revert: remove the two gpxLockCheck() calls.
  CHANGE 2 — WI-FI tile and screen renamed GPX LOG.
    WAS — tile "WI-FI" with LV_SYMBOL_WIFI; title "WI-FI"; one fixed note.
    NOW — tile "GPX LOG" with the FontAwesome 5 "route" glyph (new font
      fa_route_48.c, 48 px, 2 bpp, U+F4D7, flash only); title "GPX LOG";
      note "Turn on to download GPX rides and timer runs on your phone."
      with the hotspot off, "Hotspot on: unit locked to this screen. OFF
      restarts the unit and brings back MAIN and the button." with it on.
    Scope: buildMenuUI() WI-FI tile, buildWifiUI() title / note,
      wifiRefresh() note, fa_route_48.c (new file).
  CHANGE 3 — power-on always starts with the hotspot off and the button on.
    WAS — the hotspot came back on at boot if it was on at power-off
      (NVS "wifi_on").
    NOW — the setup() line is commented out; "wifi_on" is still written but
      not read at boot.
    Revert: restore the commented line.
  CHANGE 4 — splash screen deleted after the fade to MAIN (~0.7 KB).
    WAS — scr_splash stayed built for the whole boot.
    NOW — splash_timer_cb() loads MAIN with auto-delete (delete_async with a
      0 ms fade) and clears scr_splash. Logger variant only.
```

## v1.0.55-M9N-35

```text
  CHANGE 1 — free the screen behind a settings screen while the hotspot is up
    (found 2026-11-28 on v1.0.54, phone on the page: MENU -> DISPLAY ->
    THEME took the free internal RAM from 29 kB to 9.5 kB; the Wi-Fi driver
    then failed "fail to alloc timer" and abort()ed on core 0).
    WAS — MAIN and MENU always built; DISPLAY stays built while THEME or FONT
      is open.
    NOW — logger variant with the hotspot up: opening a screen from MENU
      deletes MENU (about 11 KB, boot trace "menu screen built"); opening
      THEME or FONT deletes DISPLAY. BACK / CONFIRM rebuild them (menuScr(),
      displayScr()). Same deletion rule as goBack(): delete_async with 0 ms
      transitions, LVGL auto-delete after a slide. Hotspot off and the
      master build: unchanged.
    Scope: menuScr(), displayScr(), loadFrom() after goBack(); open
      callbacks of GPS, CLOCK, DISPLAY, GENERAL, THEME, FONT, F RST, BUTTON,
      TIMER, WI-FI use loadFrom(); every goBack(scr_menu / scr_display) uses
      menuScr() / displayScr(); menu_cb loads menuScr(); applyTheme() MENU
      lines under if (scr_menu); confirm_theme_cb / confirm_font_cb set the
      DISPLAY tile label only if DISPLAY is built.
    Revert: make loadFrom() always the plain lv_screen_load_anim() call.
```

## v1.0.54-M9N-35

```text
  CHANGE 1 — smaller draw buffer while the hotspot is up (found 2026-11-28 on
    the bench, v1.0.53, phone on the page: MENU -> GENERAL took the free
    internal RAM from 22 kB to 0.6 kB in 70 ms; LVGL's malloc assert
    (LV_ASSERT_HANDLER while(1)) then held loopTask until the task watchdog
    restarted the unit 5 s later).
    WAS — one 30,720 B draw buffer (1/10 screen) for the whole boot.
    NOW — gpxDrawBufSmall() frees it and takes 15,360 B (1/20 screen,
      16 rows) when the hotspot starts (gpxHotspotSet(true), after BLE off,
      before the Wi-Fi heap guard). About 15 KB more free while the hotspot
      is up; full-screen redraws take more flushes. Hotspot OFF restarts,
      so the 1/10 buffer comes back. Serial: "[GPX] draw buffer 15360 B".
    Scope: variant only — gpxDrawBufSmall() and DRAW_BUF_SIZE_HOTSPOT after
      gpxWifiSettingSave() in the .ino; declaration in gpx_logger.h; call
      and "draw buffer" heap trace in gpxHotspotSet() (gpx_logger.cpp).
    Revert: remove the gpxDrawBufSmall() call in gpxHotspotSet().
  CHANGE 2 — web task stack 5120 -> 4096 B.
    WAS — GPX_WEB_TASK_STACK 5120, no stack reading.
    NOW — 4096; the task handle is kept and the 10 s [GPX] line ends with
      "web stack left N B" (uxTaskGetStackHighWaterMark). Back to 5120 if
      N falls under 512 during page loads, downloads or a firmware upload.
    Scope: gpx_logger.cpp GPX_WEB_TASK_STACK, gpxWebTaskH, task create,
      [GPX] status line.
    Revert: GPX_WEB_TASK_STACK 5120.
  Not in this version: freeing MENU while a settings screen is open
    (larger change; only if CHANGE 1 + 2 are not enough).
```

## v1.0.53-M9N-35

```text
  CHANGE 1 — WI-FI screen note fits (reported 2026-11-28: the third line
    was cut off at the bottom of the screen).
    WAS — three lines of 14 px text at y 268 (the first wrapped, making four).
    NOW — two lines: "Join on the phone, open the address. OFF restarts the unit
      / (about 6 s, TRIP/TOTAL kept) and brings the button back."
    Scope: buildWifiUI() lblWifiNote text (variant only).
  CHANGE 2 — Wi-Fi driver buffer cap (found 2026-11-28: with a phone on the
    page the STATUS tab showed 11.5 kB free and a 2.4 kB minimum; 27.6 kB
    was free before the phone joined).
    ROOT CAUSE — the core inits the driver with 32 dynamic RX and 32 dynamic
      TX buffers (about 1.6 KB each, taken from the heap as frames arrive)
      and AMPDU on, so a burst from the phone can take tens of KB.
    NOW — gpxWifiPreInit() calls esp_wifi_init() before WiFi.mode() with
      dynamic RX 8, dynamic TX 16, AMPDU/AMSDU off (static 4 / cache 4 as
      the core). esp_wifi_init() returns ESP_OK and ignores a second call,
      so the core's later init keeps these numbers. Bench traces (Serial
      only): "[GPX] phone joined/left" with the heap, and "[WEB] last <uri>
      | free before/after/min" after any handleClient() that moved the heap
      by 512 B or more.
    Scope: gpx_logger.cpp includes, GPX_WIFI_DYN_RX/TX, gpxWifiPreInit(),
      gpxWifiEvent(), gpxHotspotSet(), gpxWebTask(); FIRMWARE_VERSION_BASE.
    CHECKED (2026-11-28) — "this boot: reset RTC WDT" after a power cycle
      is the known double reset of the CrowPanel's USB cable circuit
      (v1.0.37-M9N-35 BUG FIX 1); not a crash, odometer comes from NVS as
      for a power-on. No change.
    Revert: restore v1.0.52-M9N-35 (altura_backups/m9n35_v1052.ino.bak,
      m9n35_v1052_gpx_logger.cpp.bak in the Arduino folder).
```

## v1.0.52-M9N-35

```text
  GPX-logger variant: join QR code on the WI-FI screen (PLAN.md phase 4), 2026-11-28.
  CHANGE 1 — (variant only) altqr.c/.h: the QR Code generator by Project
    Nayuki (MIT licence, notice kept) as shipped in lvgl/src/libs/qrcode,
    prefix qrcodegen_ -> altqr_ and LVGL includes / asserts removed, so the
    shared lv_conf.h stays as it is (LV_USE_QRCODE / LV_USE_CANVAS off).
    WI-FI screen: "WIFI:T:WPA;S:<ssid>;P:<password>;;" (ECC medium, version
    1-5; 29 x 29 for ALTURA-xxxx) drawn at x 340, y 108 with 4 px modules and a
    2-module white quiet zone, from the module bitmap in an
    LV_EVENT_DRAW_MAIN_END callback (one rectangle per run of dark modules, no
    canvas buffer), shown only while the hotspot is on. Value column 320 ->
    185 px; BUTTON row "off (hotspot on)" / "on" / "not paired".
    Checked on the PC: the encoded matrix decodes with OpenCV QRCodeDetector
    to exactly WIFI:T:WPA;S:ALTURA-4529;P:alturarally;;
    Master firmware unchanged apart from the version string.
    Scope: includes, WI-FI screen block; altqr.c/.h (new).
    Revert: restore the v1.0.51-M9N-35 .ino (the _gpx_logger folder's copy of
      v1.0.51 is in altura_backups/m9n35_v1051_variant.ino.bak) and delete
      altqr.*.
```

## v1.0.51-M9N-35

```text
  GPX-logger variant: bugs found by an end-to-end test of the page, 2026-11-28.
  A synthetic 10-minute drive (25 Hz, 2 km loop, 20-100 km/h, a 30 s stop, a
  7 s GPS gap) run through gpx_decide + gpx_format, and the phone page loaded
  in jsdom against a mock server serving that file.
  BUG FIX 1 — gpx_decide.c: a GPS gap followed by fixes within 5 m of the last
    point lost its segment break (the break was decided on the first fix after
    the gap; that fix was skipped by the 5 m rule).
    WAS — newseg from the gap of the current fix only.
    NOW — seg_pending set by the gap, cleared by the next point written.
  BUG FIX 2 — gpx_decide.c: a stop after braking wrote no points at all; the
    one-point-per-10-s rule needed the last written point to be slow too.
    WAS — still rule when this fix AND the last point were < 3 km/h.
    NOW — still rule whenever this fix is < 3 km/h.
    tests/test_gpx.c: +10 checks (68), test_stop_after_braking,
    test_gap_then_close.
  BUG FIX 3 — web/index.html RUNS table: "max" column shown twice (column
    range off by one); last column headed "note".
    Page test results: status rows, REC tag and DEL disabled on the file being
    recorded, viewer 5.75 mi / 10:00 elapsed / 9:23 moving / 62 mph max /
    37 mph avg moving / 2 segments — all as simulated; best run times marked,
    aborted run excluded.
    Master firmware unchanged apart from the version string.
    Scope: gpx_decide.c/.h, tests/test_gpx.c, web/index.html, web_index.h.
    Revert: altura_backups/m9n35_v1050_gpx_decide.*.bak, and v1.0.50 web files.
```

## v1.0.50-M9N-35

```text
  GPX-logger variant, phases 5-7: phone page, manual firmware update,
  restart log (PLAN.md), 2026-11-28 (unattended night session).
  CHANGE 1 — (variant only)
    web/index.html (source) -> web_index.h (gzip, PROGMEM, made by
      tools/make_web.py; 16.3 kB -> 6.7 kB). Tabs STATUS (logger, file, points,
      card free, drops / errors, phones, uptime, RAM, units; restart log),
      RIDES (GPX files newest first: VIEW, download, DEL; NEW FILE; the viewer
      draws the track as SVG with start / end, scale bar and a speed profile,
      distance / elapsed / moving / max / avg moving / climb in the GENERAL
      units; MAP loads Leaflet + OpenStreetMap only if the phone also has
      internet), RUNS (runs_mph.csv / runs_kmh.csv as tables, best times
      marked, download), FIRMWARE (running version and slot, .bin upload with
      progress).
    gpx_logger.cpp endpoints: GET / (page), /api/status, /api/files (chunked),
      /dl?f=NAME[&a=1] (2 kB chunks, card mutex per chunk so logging goes on;
      the file being recorded is sent up to the last flushed point plus the
      closing tags, so it is always valid), POST /api/del?f=NAME (not the file
      being recorded), POST /api/newfile, GET /api/log, POST /update.
      Names: letters, digits, _ - . only, .gpx or .csv, inside /ALTURA.
    Firmware update: Update library into the other 3 MB slot; the new image
      boots PENDING_VERIFY (verifyRollbackLater() returns true) and is
      confirmed after 15 s of running; a crash before that and the bootloader
      goes back to the previous image. No GitHub, no TLS (decision 2026-11-27).
    Restart log: reset reason, odometer source, crash count and the last crash
      record (with its breadcrumbs), snapshot at boot from NVS.
  CHANGE 2 — RAM with the hotspot up (variant only). v1.0.49 measured: BLE
    off +35.7 KB, Wi-Fi driver -55 KB, web server -6.5 KB -> 14.3 KB free; and
    switching the hotspot off returned only 37 KB, so after one off/on cycle
    with BLE back 15.9 KB were free instead of 40.4 KB at boot.
    NOW — burst flush instead of the DMA flush (ALTURA_DMA_FLUSH not defined
      in the variant; ~11 KB; full-screen frame 139 ms instead of 122 ms by the
      unit's own benchmark), GPX pending buffers 2 x 1.5 KB (were 2 x 3 KB),
      download chunk 1 KB. Hotspot OFF (WI-FI screen or serial H0) saves the
      setting off and restarts the unit (TRIP / TOTAL kept by the RTC / NVS
      backup; the GPX file is closed first and a new one starts after the
      restart), so the Bluetooth button always comes back on a clean boot.
      A failed hotspot start (RAM guard or softAP) also saves off and restarts,
      so a saved ON cannot boot-loop. gpxWifiSettingSave() in the sketch.
    Master firmware unchanged apart from the version string.
    Scope: setup() after gpxLoggerBegin, ALTURA_DMA_FLUSH define, WI-FI
      screen toggle and note; gpx_logger.h/.cpp, web/index.html,
      web_index.h, tools/make_web.py (new).
    Revert: restore v1.0.49-M9N-35 (altura_backups/m9n35_v1049.*.bak) and
      delete web/, web_index.h, tools/.
```

## v1.0.49-M9N-35

```text
  GPX-logger variant, phases 3 and 4: acceleration timer, TIMER and WI-FI
  screens (PLAN.md), 2026-11-28 (unattended night session).
  CHANGE 1 — acceleration timer (variant only).
    accel_timer.c/.h (plain C): standing-start timer. Arms after 1 s below
      2 km/h, starts at 3 km/h; start time from a least-squares line through
      the moving samples of the first 400 ms extended back to 0 km/h, bounded
      by the last sample truly at rest (< 0.5 km/h); speed crossings
      interpolated, distance by trapezoid with the crossing solved for linear
      speed in the step; ends when all targets are reached, 5 km/h below the
      max, below 2 km/h, after 60 s, or aborted on a gap / bad fix; grade by
      least squares of altitude against distance. Clock = NAV-PVT iTOW.
      Targets: mph set 0-30, 0-60, 0-100, 60-100 mph, 1/8 mile, 1/4 mile;
      km/h set 0-50, 0-100, 0-200, 100-200 km/h, 100 m, 1/4 mile — chosen by
      the GENERAL speed unit. CSV header / line helpers.
    tests/test_accel.c: 63 PC checks incl. exact constant-acceleration runs
      at 25 Hz and 1 Hz, Doppler noise +-0.3 km/h (20 runs: 0-60 worst 0.031 s,
      mean +0.002 s), lift, grade +5 % / -2 %, gap / bad-fix abort, arming,
      iTOW week rollover, CSV columns.
    gpx_logger.cpp: gpxAccelFeed() from gpsTask every epoch; best times per
      set in NVS namespace "acc" (m0..m5 / k0..k5), only from runs that are
      not aborted or low-rate; each run appended by the writer task to
      /ALTURA/runs_mph.csv or runs_kmh.csv; "[ACC] run ..." on Serial.
      Writer task now created without a card too (best times still save).
      GPX file opened "r+" / closed per flush instead of held open, so the one
      SD file slot is free between flushes (web downloads, runs CSV).
  CHANGE 2 — TIMER and WI-FI screens, MENU tiles (variant only).
    MENU becomes 4 x 2 tiles of 102 px: GENERAL GPS CLOCK TIMER / DISPLAY
      BUTTON WI-FI F RST/RBT. The master keeps its 3 x 2 MENU.
    TIMER: status line (NO GPS FIX / STAND STILL TO ARM / READY - GO /
      RUNNING t s v / DONE max v grade), six rows label | LAST | BEST
      (distance rows also show the speed at the line), CLEAR BEST (danger
      style) with a CANCEL / CONFIRM pop-up like the BUTTON screen's.
    WI-FI: HOTSPOT OFF / ON toggles (saved, NVS "wifi_on", default OFF),
      NAME, PASSWORD, ADDRESS, PHONES, BUTTON rows, a note. Hotspot on shuts
      BLE down (bleWanted() does nothing while it is up); off brings it back.
    Serial test commands: H1 / H0 hotspot on / off (not saved), A timer state.
  CHANGE 3 — bench test hook (variant only): serial M1 / M0 mutes / unmutes
    the driver-display link sentences ($ASPD $ADST $AHDG $ABTN) until power-off
    (flag in RTC memory, survives the R restart); R restarts. The four link
    senders write through LINK_WRITE(), which in the master is the same
    Serial.write() as before.
    Master firmware unchanged apart from the version string.
    Scope: link senders (LINK_WRITE), gpsTask epoch block, ubx globals, bleWanted, confirm_general_cb,
      setup() after gpxLoggerBegin, buildMenuUI, applyTheme, forgetChild,
      ui_update, new TIMER / WI-FI block before buildGpsUI's forward
      declaration; gpx_logger.h/.cpp, accel_timer.c/.h, tests/test_accel.c.
    Revert: restore v1.0.48-M9N-35 (altura_backups/m9n35_v1048.*.bak) and
      delete accel_timer.* and tests/test_accel.c.
```

## v1.0.48-M9N-35

```text
  GPX-logger variant, phase 2: the logger itself (PLAN.md), 2026-11-27.
  CHANGE 1 — (all of it compiled out without ALTURA_GPX_LOGGER)
    gpx_decide.c/.h (plain C): which fixes become points — HDOP <= 4, >= 4 sats,
      5 m spacing while moving, one point per 10 s while stopped (< 3 km/h),
      jump rejection (implied speed > 2 x speed + 15 km/h), new <trkseg> after
      a 5 s hole in the fixes.
    gpx_format.c/.h (plain C): GPX 1.1 header / point / tail text, lat/lon
      printed from the 1e-7 integers, ms UTC time, altura: extensions
      spd_kmh, hdg, sat, hdop, trip_km, total_km; pending-buffer helpers.
    tests/test_gpx.c: 58 PC checks (gcc + ASan/UBSan), all passing; the IDE
      does not compile the tests folder.
    gpx_logger.cpp: gpxLoggerFix() from gpsTask (core 0) decides + formats +
      queues (2 x 3 KB buffers, swapped under a mutex); GPXWR writer task
      (core 0, prio 1, 4 KB) flushes every 2 s or at 60 % full: seek to the
      tail position, write points, write the tail again — the file is valid
      at every moment. Files /ALTURA/YYYYMMDD_HHMMSS.gpx (UTC of the first
      point, _n suffix if it exists), one SD file slot. New file on TOTAL
      reset (clearOdo_cb) and factory reset (confirm_freset_cb). Write error
      -> "SD ERR", logging stops until the next TOTAL reset. Card mutex for
      the web server later. Serial: L lists the files, S prints the status
      line now; a status line every 10 s ("[GPX] REC 123 | file ... ").
    GPS screen: field 19 (row 9 right, previously blank) is "LOG:" with
      NO CARD / WAIT FIX / REC n / SD ERR.
    gpxLoggerBegin(creator) takes the GPX creator string.
    ubxNano / ubxItow (NAV-PVT nano, iTOW) published by ubxFillFix(); point
      times through gpx_utc_from_pvt(): a negative nano (u-blox rounds the
      second) borrows into the previous second/minute/hour/day/month/year.
    WAS — v1.0.47: SD mounted, nothing logged.
    Scope: gpsTask accepted-fix block, clearOdo_cb, confirm_freset_cb,
      GPS_ROW_LOG / GPS_NUM_FIELDS / GPS_HEADERS / buildGpsUI / ui_update GPS
      rows, loop(), setup() gpxLoggerBegin call; gpx_logger.h/.cpp,
      gpx_decide.c/.h, gpx_format.c/.h, tests/test_gpx.c (new).
    Master firmware unchanged apart from the version string.
    Revert: restore v1.0.47-M9N-35 (altura_backups/m9n35_v1047.*.bak) and
      delete gpx_decide.*, gpx_format.*, tests/.
```

## v1.0.47-M9N-35

```text
  GPX-logger variant: second measurement (PLAN.md phase 1), 2026-11-27.
  v1.0.46 trace: single draw buffer 155.7 KB free after lv_init (was 124.0);
  UI+BLE+GPS 67.5; SD mount -28.5 -> 39.0; BLE off +35.6 -> 74.6; hotspot
  AP -55.3 -> 19.3; web server + task -9.8 -> 9.5 KB. Not usable yet.
  The NimBLE observer-only build flags saved nothing (36 KB either way) and
  are removed from the variant's build_opt.h.
  CHANGE 1 — gpx_logger.cpp: heap lines after the SD SPI bus init and after
    WiFi.mode() (splits the SD and AP costs); SD.begin max_files 5 -> 1 and
    mount point "/sd"; softAP channel 1, max 2 stations; web task stack
    8192 -> 5120; SSID from esp_read_mac(ESP_MAC_WIFI_SOFTAP) (WiFi.macAddress()
    returned zeros before Wi-Fi init -> "ALTURA-0000").
    Master firmware unchanged apart from the version string.
    Scope: gpx_logger.cpp, variant build_opt.h.
    Revert: restore v1.0.46-M9N-35 (altura_backups/m9n35_v1046_gpx_logger.cpp.bak).
```

## v1.0.46-M9N-35

```text
  GPX-logger variant: RAM design after the v1.0.45 trace (PLAN.md phase 1), 2026-11-27.
  Trace: boot 189.7 KB free -> lv_init + draw buffers 124.0 -> display/touch
  108.4 -> main 91.0 -> menu 82.1 -> splash 81.2 -> BLE 45.1 -> GPS task 35.9
  -> SD mount 7.2 KB. Hotspot needs ~45-50 KB. Decision (Jason, 2026-11-27):
  hotspot and BLE are mutually exclusive.
  CHANGE 1 — (variant only) one LVGL draw buffer (30,720 B) instead of two.
    WAS — two buffers. NOW — draw_buf2 = nullptr under ALTURA_GPX_LOGGER; the
      fallback and failure checks test draw_buf1 only there.
  CHANGE 2 — (variant only) gpxBleOff() / gpxBleOn() in the sketch: full
    NimBLE deinit (host + controller memory freed) and bleWanted() restart.
    gpx_logger.cpp: gpxHotspotSet(on) — on: BLE off, heap guard, AP-only
    hotspot, web server task (created once); off: AP down, Wi-Fi off, BLE
    back. The measurement build turns the hotspot on at boot; phase 4 moves
    that to the WI-FI screen toggle. build_opt.h of the variant adds NimBLE
    observer-only flags (CENTRAL / PERIPHERAL / BROADCASTER disabled,
    MAX_CONNECTIONS 1).
  NOTE — production finding: the 1/5-screen draw-buffer pair (v4.9.11) has
    never been allocated on the 3.5" M9N; the largest free block is ~110 KB,
    the second 61,440 B request fails and every boot takes the 1/10 fallback
    (2 x 30,720 B). Comment added at the allocation; behaviour unchanged.
    Master firmware unchanged apart from the version string.
    Scope: draw-buffer allocation in setup(), gpxBleOff/gpxBleOn after
      bleWanted(), gpx_logger.h, gpx_logger.cpp, variant build_opt.h.
    Revert: restore v1.0.45-M9N-35 (altura_backups/m9n35_v1045.*.bak).
```

## v1.0.45-M9N-35

```text
  GPX-logger variant: setup() heap trace (PLAN.md phase 1, step 4), 2026-11-27.
  Result of v1.0.44: 1/10-screen draw buffers changed nothing (35,604 B free
  after the UI vs 35,620), so the draw buffers are not where the RAM goes.
  CHANGE 1 — GPX_TRACE(tag) at nine points of setup() (start, before lv_init,
    draw buffers, display+touch, main screen, menu screen, splash, BLE, GPS
    task) printing one "[GPX]" heap line each via gpxHeapTrace() in
    gpx_logger.cpp. Compiles to nothing without ALTURA_GPX_LOGGER.
    WAS — one heap line after the whole UI.
    NOW — as above. Master firmware unchanged apart from the version string.
    Scope: GPX_TRACE define after the gpx_logger.h include, setup(),
      gpx_logger.h, gpx_logger.cpp.
    Revert: restore v1.0.44-M9N-35 (altura_backups/m9n35_v1044.ino.bak).
```

## v1.0.44-M9N-35

```text
  GPX-logger variant: first measurement with the full UI (PLAN.md phase 1, step 4), 2026-11-27.
  Result of v1.0.43: the production UI leaves 35.6 KB internal RAM free; the SD
  mount took 28 KB of it; Wi-Fi could not allocate its event loop and the IDF
  driver abort()ed -> boot loop.
  CHANGE 1 — (variant only, #ifdef ALTURA_GPX_LOGGER) LVGL draw buffers at
    1/10 screen (2 x 30,720 B) instead of 1/5 (2 x 61,440 B): frees 61 KB.
    gpx_logger.cpp starts the hotspot only with >= 60,000 B free
    (GPX_WIFI_MIN_FREE), otherwise prints why and runs without it; softAP()
    failure is reported instead of assumed.
    WAS — DRAW_BUF_SIZE 1/5 for every build; hotspot started unconditionally.
    NOW — as above. Master firmware unchanged apart from the version string.
    Scope: DRAW_BUF_SIZE define, gpx_logger.cpp.
    Revert: restore v1.0.43-M9N-35 (altura_backups/m9n35_v1043.ino.bak and
      m9n35_v1043_gpx_logger.cpp.bak in the Arduino folder).
```

## v1.0.43-M9N-35

```text
  GPX-logger variant scaffolding (phase 1 of PLAN.md in the _gpx_logger folder), requested 2026-11-27.
  CHANGE 1 — hooks for the generated altura_rally_ubx_crowpanel_M9N_35_gpx_logger variant.
    The switch is -DALTURA_GPX_LOGGER in that folder's build_opt.h; this master's
    build_opt.h has no -D, so the master firmware is unchanged apart from the
    version string.
    WAS — no logger code; setup() called esp_wifi_stop() unconditionally.
    NOW — gpx_logger.h / gpx_logger.cpp in the sketch folder (empty without the
      flag). With the flag: FIRMWARE_VERSION gets "-GPX", the MENU version text
      ends in "EXPERIMENTAL", esp_wifi_stop() is skipped, and setup() ends with
      gpxLoggerBegin(): SD mount on VSPI (18/19/23/5), AP-only hotspot
      ALTURA-xxxx / alturarally, WebServer task on core 0 ("/" = JSON status),
      one "[GPX]" heap line on Serial after each step. Nothing is logged yet.
    Scope: includes, FIRMWARE_VERSION / MENU_VERSION_TEXT, setup() (two sites),
      gpx_logger.h, gpx_logger.cpp (new). Variant-only files live in the
      _gpx_logger folder: build_opt.h, partitions.csv (8 MB, two 3 MB app
      slots, nvs at the production offset), PLAN.md.
    Revert: restore v1.0.42-M9N-35 (altura_backups/m9n35_v1042.ino.bak in the
      Arduino folder) and delete gpx_logger.h / gpx_logger.cpp.
```

## v1.0.42-M9N-35

```text
  Splash image data moved out of the sketch, requested 2026-11-26.
  CHANGE 1 — loon_argb8888 (the 109x37 splash loon, 16132 bytes) is in
    loon_argb8888.h in this sketch folder, 16 bytes per line; the sketch
    includes it where the array was.
    WAS — the array in the .ino, one byte per line (16134 lines).
    NOW — #include "loon_argb8888.h"; the same bytes, the same declaration
      (static const, PROGMEM, 16132).
    Firmware: unchanged apart from the version string.
    Scope: splash section of the .ino, loon_argb8888.h (new), FIRMWARE_VERSION_BASE.
    Revert: restore v1.0.41-M9N-35 (altura_backups/m9n35_v1041.ino.bak in the Arduino folder) and
      delete loon_argb8888.h.
```

## v1.0.41-M9N-35

```text
  Change history moved to CHANGELOG.md, requested 2026-11-26.
  CHANGE 1 — every version block of the change history is now in CHANGELOG.md
    in this sketch folder, newest first, text unchanged.
    WAS — the blocks were the comment header of the .ino (5097 lines,
      v1.0.40-M9N-35 down to v1.0.10-NeoGPS).
    NOW — the .ino header keeps the file name, the version and a pointer to
      CHANGELOG.md; each new change gets its block there. The version-keyed
      comments at the change sites stay in the code.
    Firmware: unchanged apart from the version string.
    Scope: .ino header, FIRMWARE_VERSION_BASE, CHANGELOG.md (new).
    Revert: restore v1.0.40-M9N-35 (altura_backups/m9n35_v1040.ino.bak in the Arduino folder) and
      delete CHANGELOG.md.
```

## v1.0.40-M9N-35

```text
  Bluetooth hand button: mode switch, requested 2026-11-24.
  CHANGE 1 — PRESS RESETS: DRIVER / CO-DRIVER on the BUTTON screen, applied
    on tap, saved in NVS "btn_mode" (0 DRIVER, default; 1 CO-DRIVER),
    back to DRIVER on factory reset.
    DRIVER — as before: a press advances the count in $ABTN, on which the
      4.3" pauses and clears. Nothing happens on this display.
    CO-DRIVER — a press runs clrIntPress_cb(), the routine behind the
      touchscreen TRIP reset and the wired red button: red fill, TRIP
      cleared, TRIP HOLD honoured (the button must stay held; an early
      release cancels). The count in $ABTN does not advance, so the 4.3"
      ignores the press. $ABTN and every other link line are still sent
      every cycle.
    WAS — $ABTN carried btnPressCount (every press).
    NOW — $ABTN carries btnLinkCount (presses made in DRIVER mode);
      btnPressCount still counts every press for the PRESSES row.
    Release: a "not pressed" advertisement, or BTN_TRIP_SILENCE_MS (600)
      without one; the fill shows for at least BTN_TRIP_FLASH_MS (300).
    The wired controls and the 4.3" firmware are unchanged. Changing the
    mode sends nothing to either display.
  CHANGE 2 — BUTTON rows: 6 of 23 px from y 110 (were 8 from y 63) below
    the mode row. Order STATUS, BEACON, BATTERY, SIGNAL, HEARD, PRESSES.
    RANGE is on the SIGNAL row ("-41 dBm GOOD  -83 to -28") and LAST PRESS
    on the PRESSES row ("91 last  12 s ago").
    Scope: BUTTON globals, btnLinkSend(), btnProcessAdv(), bleTick_cb(),
      new btnTripRelease() / btn_mode_cb(), btnStyleRefresh(),
      btnRowsRefresh(), btnPairNow(), buildButtonUI(), applyTheme() BUTTON
      block, factory reset, setup() NVS load, header, FIRMWARE_VERSION_BASE.
    Revert: restore v1.0.39-M9N-35 (altura_backups/m9n35_v1039.ino.bak in the Arduino folder).
```

## v1.0.39-M9N-35

```text
  Revises v1.0.38-M9N-35 (outlined RE-PAIR / FORGET, right-aligned numbers, pop-up
  "FORGET", diagnostic on). State of the BUTTON screen as of this version:
  BUTTON screen (hand button), after the 2026-11-24 test on the unit.
  BUG FIX 1 — applyDangerStyle() had no visible effect by itself.
    ROOT CAUSE — it attached the red with lv_obj_add_style(); makeBtn()
      sets a local background colour and a local style wins. The two
      F RESET confirm buttons were red only because applyTheme() sets the
      same reds locally afterwards; FORGET and the BUTTON pop-up confirm
      had no such lines and showed grey 0x8A8A8A.
    NOW — applyDangerStyle() sets 0x8B0000 / pressed 0x5A0000 as local
      styles (the two lv_style_t objects are still initialised, unused).
  BUG FIX 2 — SIGNAL / LAST PRESS text moved sideways when a digit changed.
    ROOT CAUSE — one label per value; Montserrat digits differ in width,
      so the unit after the number shifted.
    NOW — number and unit are separate labels. Every value starts at
      x 212 like the text rows; the unit sits after a space as wide as
      the number would be with every digit a '0', so it moves only when
      the digit count changes. Labels are rewritten only on change.
  CHANGE 1 — state colours. STATUS row tint: NOT PAIRED grey, PAIRING
    amber, PAIRED green while heard in the last 5 s, "PAIRED - NO SIGNAL"
    amber after that, BLE FAILED red. Buttons are filled: PAIR in the theme
    button colour ("RE-PAIR" with the Bluetooth symbol once paired, 36 px
    so it fits 225 px); FORGET dark red with the trash symbol once paired,
    grey while nothing is paired. Pop-up: CANCEL theme colour, CONFIRM
    dark red.
  CHANGE 2 — 8 rows of 23 px (were 6 of 28 px): SIGNAL with GOOD (>= -70) /
    FAIR (-71..-85) / WEAK, RANGE weakest-to-strongest dBm since boot or
    pairing, HEARD "N s ago" and advertisements per second.
  CHANGE 3 — ALTURA_BTN_DIAG (one Serial line per advertisement of the
    paired beacon, "[BTN] PRESS n" per counted press) is in the source,
    commented out. Result of the 2026-11-24 runs: the beacon's 500 ms
    advertising interval lost 12 of 20 quick taps; at the 80 ms setting
    20 of 20 were counted. No firmware change was needed for that.
    Scope: applyDangerStyle(), btnTextW(), btnRowMode(), btnRowSet(),
      btnRowNum(), btnStyleRefresh(), buildButtonUI(), ALTURA_BTN_DIAG,
      header, FIRMWARE_VERSION_BASE.
    Revert: restore v1.0.38-M9N-35 (altura_backups/m9n35_v1038.ino.bak in the Arduino folder).
```

## v1.0.38-M9N-35

```text
  BUTTON screen (hand button), requested 2026-11-24. This build only; the
  RICHO / ARGONAUT folders and the M8N stay on their versions for now.
  BUG FIX 1 — FORGET and the pop-up CONFIRM were never red.
    ROOT CAUSE — makeBtn() sets a local background colour, and a local
      style wins over a style added with lv_obj_add_style(), so
      applyDangerStyle() had no effect on them (grey 0x8A8A8A showed).
    WAS — applyDangerStyle(btnForget) / applyDangerStyle(btnPopConfirm).
    NOW — colours set as local styles (CHANGE 1).
  BUG FIX 2 — SIGNAL and LAST PRESS text moved sideways when a digit
    changed (video 2026-11-24).
    ROOT CAUSE — one left-aligned Montserrat label per value; its digits
      have different widths, so the unit after the number shifted.
    NOW — each numeric row is a number right-aligned in a fixed 56 px box
      (x 212) and a separate unit label at a fixed x (272); text is only
      rewritten when it changes.
  CHANGE 1 — state colours.
    STATUS row tint: NOT PAIRED grey, PAIRING amber, PAIRED green while
      the beacon was heard in the last 5 s, "PAIRED - NO SIGNAL" amber
      after that, BLE FAILED red (was: amber for NOT PAIRED, none for
      PAIRED).
    PAIR: theme button colour while nothing is paired; with a beacon
      paired it is "RE-PAIR", outlined in the theme text colour.
    FORGET: grey while nothing is paired; with a beacon paired a red
      (0xC62828) outline with red text. Pop-up: CANCEL theme colour, the
      confirm button solid red, labelled "FORGET" (was "CONFIRM").
  CHANGE 2 — two new rows (8 rows of 23 px, were 6 of 28 px) and a quality
    word: SIGNAL "-64 dBm GOOD" (GOOD >= -70, FAIR -71..-85, WEAK below),
    RANGE "weakest to strongest dBm" since boot or pairing, HEARD "N s ago"
    and advertisements per second. All from the advertisements already
    received.
  CHANGE 3 — temporary diagnostic, ALTURA_BTN_DIAG: one Serial line per
    advertisement of the paired beacon, "[BTN] t=<ms> dt=<ms since the
    last one> rssi=<dBm> pressed=<0|1> data=<hex>", and "[BTN] PRESS n"
    when a press is counted. Comment the define out when done.
    Scope: BUTTON globals, new btnStyleRefresh() / btnRowNum() /
      btnRowMode(), btnRowSet(), btnRowsRefresh(), btnProcessAdv(),
      btnPairNow(), btnForgetNow(), open_button_cb(), buildButtonUI(),
      applyTheme() BUTTON block, header, FIRMWARE_VERSION_BASE.
    Revert: restore v1.0.37-M9N-35 (altura_backups/m9n35_v1037.ino.bak in the Arduino folder).
```

## v1.0.37-M9N-35

```text
  BUG FIX 1 — a reset from the USB cable or an upload was saved as a crash
    (found on the bench 2026-11-18: "[CRASH] 2 recorded, last:
    v1.0.36-M9N-35 OTHER WDT, no breadcrumbs" after one upload and one
    logger reset).
    ROOT CAUSE — an RTS (cable / upload) reset restarts the ESP32 twice:
      POWERON, then about 0.36 s later RTCWDT_RTC_RESET (rst:0x10) in the
      boot ROM, before the sketch runs. esp_reset_reason() reports the
      second as ESP_RST_WDT, which v1.0.36-M9N-35 counted as a crash (and as a
      warm reset for the RTC odometer restore). The sketch's own watchdog
      resets are ESP_RST_TASK_WDT / ESP_RST_INT_WDT, which stay.
    WAS — altResetAbnormal(): PANIC, INT_WDT, TASK_WDT, WDT, BROWNOUT.
    NOW — PANIC, INT_WDT, TASK_WDT, BROWNOUT (so the RTC odometer restore
      also skips ESP_RST_WDT and uses NVS, as for a power-on). The name
      printed for ESP_RST_WDT is "RTC WDT". altCrashBoot() deletes a saved
      record that contains " OTHER WDT" (only v1.0.36-M9N-35 wrote those) and
      the count with it.
    Scope: altResetAbnormal(), altResetName(), altCrashBoot(), header,
      FIRMWARE_VERSION_BASE.
    Revert: restore v1.0.36-M9N-35 (altura_backups/m9n35_v1036.ino.bak in the Arduino folder).
```

## v1.0.36-M9N-35

```text
  CHANGE 1 — RTC odometer backup (requested 2026-11-18).
    WAS — TOTAL, TRIP, AVG and MAX were saved to NVS every 0.1 mi
      (ODO_SAVE_INTERVAL_MI), so a crash, watchdog or brown-out reset
      mid-stage lost up to 0.1 mi (about 160 m) of TOTAL and TRIP.
    NOW — altRtcOdo, a block in RTC memory kept across resets but not
      power loss (RTC_NOINIT_ATTR): TOTAL, TRIP, AVG, MAX, AVG base and
      moving time, a layout number and an FNV-1a hash. ui_update() writes
      it every 40 ms from the values it already copies under dataMutex.
      CLR TOTAL, CLR TRIP, the ADJUST CONFIRM, odoFold() and F RESET mark
      it invalid first, so a value just cleared or corrected can never
      come back from RTC (NVS already holds the new value; the next
      ui_update() tick writes RTC again).
      At boot, after the NVS restore, the RTC values replace the NVS ones
      only when all of these hold: the reset was a software reset, crash
      (panic), watchdog or brown-out (esp_reset_reason(); power-on, the EN
      button and flashing keep the NVS values, as before), the magic,
      layout and hash match, and every value passes the NVS range checks.
      The restored values are then written to NVS. Power loss is still
      covered by NVS only (every 0.1 mi). Deep sleep (battery backstop)
      saves to NVS first and is not restored from RTC.
  CHANGE 2 — Crash breadcrumbs on Serial (requested 2026-11-18: Serial
    only, nothing on screen).
    WAS — the cause of a reset was not recorded.
    NOW — altRtcCrumbs, a second RTC block: uptime, lowest free heap and
      the active screen (ui_update(), every 40 ms), and the last 12
      events: screen changes, touch presses (x, y) and CLR TOTAL, CLR
      TRIP, ADJUST / THEME / FONT / GENERAL CONFIRM, F RESET, each with
      its uptime and screen.
      At boot, after a crash (panic), interrupt / task / other watchdog or
      brown-out reset, a one-line record (firmware, reason, uptime,
      screen, lowest free heap, events oldest first with seconds before
      the reset) is saved to NVS ("crash_rec", count "crash_n"; F RESET
      clears both with prefs.clear()). When Serial is on (ALTURA_SPEED_LINK,
      ALTURA_GPS_DIAG or ALTURA_FLUSH_DIAG) every boot prints
      "[CRASH] reset <reason>, odometer from RTC|NVS" and the count and
      last record, or "[CRASH] none recorded". Nothing is shown on screen.
    Scope: new RTC section after the screen pointers (altRtcOdo,
      altRtcCrumbs, altFnv(), rtcOdoStore() / rtcOdoInvalidate() /
      rtcOdoValid(), altScrId(), crumbPush(), crumbTick(),
      altResetName() / altResetAbnormal() / altResetWarm(),
      altCrashBoot(), altCrashPrint()), touch_read(), odoFold(),
      confirm_adjust_cb(), clearOdo_cb(), clearInt_cb(),
      confirm_general_cb(), confirm_theme_cb(), confirm_font_cb(),
      confirm_freset_cb(), ui_update(), setup() (after the NVS restore and
      before touch.begin()), header, FIRMWARE_VERSION_BASE.
    Revert: restore v1.0.35-M9N-35 (altura_backups/m9n35_v1035.ino.bak in the Arduino folder).
```

## v1.0.35-M9N-35

```text
  CHANGE 1 — LVGL display refresh period 33 → 16 ms (requested
    2026-11-14, as on the 4.3" in v1.0.33-DD43 / v1.0.25-DD43-M9N).
    WAS — LVGL's default LV_DEF_REFR_PERIOD, 33 ms: a tap, a page turn
      or the RESET hold bar reached the screen up to 33 ms after it
      happened. (GPS readouts were already drawn as soon as a new fix
      arrived, by lv_refr_now() in loop().)
    NOW — lv_timer_set_period(lv_display_get_refr_timer(disp), 16) right
      after the display is set up: LVGL looks for changes every 16 ms.
      With the DMA flush (v1.0.34-M9N-35) a digit-sized redraw takes about
      6 ms, so this fits; a full-screen change still takes about 100 ms
      (the 40 MHz link to the panel). When nothing changes, nothing is
      drawn. Set in the sketch, not in lv_conf.h, because lv_conf.h is
      shared with the 4.3" builds.
    Scope: setup() after lv_display_set_rotation(), header, FIRMWARE_VERSION_BASE.
    Revert: delete the lv_display_get_refr_timer() line, or restore
      v1.0.34-M9N-35 (altura_backups/m9n35_v1034.ino.bak in the Arduino folder).
```

## v1.0.34-M9N-35

```text
  CHANGE 1 — DMA flush: the pixels for the screen go out by DMA while
    LVGL draws the next band (requested 2026-11-14; pending since the
    v1.2.2-NeoGPS-35 review: "roughly halve the time for full-screen
    redraws").
    WAS — alturaFlushCb() (v1.3.3-NeoGPS-35) converted each band from
      RGB565 to the ILI9488's RGB666 in 512-pixel pieces and sent them
      with spi.writeBytes(): 64-byte FIFO bursts with the CPU waiting on
      each one. LVGL could not draw while a band was being sent, so a
      full-screen change took draw time + send time (about 150-240 ms;
      sending 153,600 px at 40 MHz is about 115 ms of that).
      TFT_eSPI's own DMA functions cannot be used: they are compiled out
      for 18-bit panels (SPI_18BIT_DRIVER, TFT_eSPI_ESP32.h).
    NOW — (a) alturaDmaInit(), after touchscreenSPI.begin(): an ESP-IDF
      spi_master device on the same HSPI bus (SPI2_HOST, the TFT pins,
      40 MHz, mode 0, CS still driven by TFT_eSPI, 2-deep queue, DMA
      channel auto), two 3,072-byte DMA buffers (1,024 px each, +6 KB
      internal RAM) and a "FLUSH" task on Core 1 at priority 2 (above the
      LVGL loop, priority 1).
      (b) alturaFlushCb() only hands the band to that task and returns.
      The task takes the bus with alturaTft->startWrite() (the SPI HAL
      mutex, so a touch read waits for the band to finish, at most about
      20 ms), sets the window, then converts 1,024 px into one buffer
      while the other is being sent by DMA, ping-pong, so the bus never
      waits for the CPU. When the band is out it calls endWrite() and
      lv_display_flush_ready(). LVGL meanwhile draws the next band into
      its second draw buffer (already allocated, 2 x 61,440 B), so drawing
      and sending overlap.
      (c) batPanelSleep() waits for any band in flight before it sends
      the panel-off commands.
      (d) Diagnostics: the boot line now times all three paths, for the
      sending and for the whole frame:
      "[FLUSH] full screen N px: send old A | burst B | DMA C ms; frame
      old D | burst E | DMA F ms". In the 5 s line "send" is the time the
      bus was busy and "draw" is the rest of the frame time; with DMA the
      two overlap, so "draw" is the part of the frame with the bus idle.
      Frames with DMA are timed from the start of the refresh to the end
      of the last band. Counters are copied under a spinlock because the
      flush task updates them.
      ALTURA_DMA_FLUSH switches it: comment the define out to get the
      v1.0.33-M9N-35 flush back unchanged. If alturaDmaInit() fails at boot the
      burst path is used and "[FLUSH] DMA FAILED" is printed.
    Scope: display driver section (ALTURA_DMA_FLUSH, AlturaFlushJob, DMA
      state, alturaDmaWaitIdle(), alturaFlushCb(), alturaRefrCb(), new
      alturaFlushTask() / alturaDmaInit(), alturaFlushBenchmark()),
      batPanelSleep(), setup() after touch.begin(), loop() [FLUSH] report,
      header, FIRMWARE_VERSION_BASE.
    Revert: comment out ALTURA_DMA_FLUSH, or restore v1.0.33-M9N-35
      (altura_backups/m9n35_v1033.ino.bak in the Arduino folder).
```

## v1.0.33-M9N-35

```text
  BUG FIX 1 — the line under the title / CONFIRM / BACK header was missing
    on every menu screen (reported 2026-11-14 with a photo of FONT: no
    line under the header).
    ROOT CAUSE — each header divider is a 480 x 2 lv_obj at y 61 with a
      background colour (applyTheme() sets the theme's text colour) but
      no background opacity. With LVGL's default theme off
      (LV_USE_THEME_DEFAULT 0 in lv_conf.h) a plain lv_obj has a fully
      transparent background, so the colour was never drawn.
    WAS — divMenu, divDisplay, divGeneral, divAdjust, divButton, divGps,
      divClock, divTheme, divFontScr and divFreset: size, position, colour,
      border 0 and padding 0 only.
    NOW — each also gets lv_obj_set_style_bg_opa(..., LV_OPA_COVER, 0),
      so the 2 px line shows in the theme's text colour, as on the 4.3".
      Size, position and colour are unchanged. The splash divider (20 %
      on purpose) and the main screen are not touched.
    Scope: buildMenuUI(), buildDisplayUI(), buildGeneralUI(),
      buildAdjustUI(), buildButtonUI(), buildGpsUI(), buildClockUI(),
      buildThemeUI(), buildFontUI(), buildFResetUI() (one line each),
      header, FIRMWARE_VERSION_BASE.
    Revert: delete the ten "v1.0.33-M9N-35 BUG FIX 1" bg_opa lines, or restore
      v1.0.32-M9N-35 (altura_backups/m9n35_v1032.ino.bak in the Arduino folder).
```

## v1.0.32-M9N-35

```text
  CHANGE 1 — Compiler optimisation for speed, -O2 (requested 2026-11-14,
    from the LVGL "tips and tricks for Espressif chips" page: up to ~30 %
    faster drawing; measure with the [FLUSH] line before and after).
    WAS — the ESP32 core default, -Os (optimise for size), for the sketch,
      LVGL, TFT_eSPI, NeoGPS and the other libraries compiled with it.
    NOW — build_opt.h in this sketch folder holds "-O2". The core adds
      "@build_opt.h" after its own -Os on every C and C++ compile line,
      so -O2 wins for everything compiled from source in this build (the
      precompiled ESP-IDF libraries are not affected). The firmware gets
      bigger: check the IDE size line stays inside Huge APP (3 MB).
      Speeds up drawing only; sending pixels to the ILI9488 (40 MHz SPI)
      is unchanged.
    Scope: build_opt.h (new file), header, FIRMWARE_VERSION. No code
      change.
    Revert: delete build_opt.h from the sketch folder and restore
      v1.0.31-M9N-35 (altura_backups/m9n35_v1031.ino.bak in the Arduino folder).
```

## v1.0.31-M9N-35

```text
  CHANGE 1 — Frame timing in the 5 s [FLUSH] report (requested 2026-11-14:
    measure drawing vs sending before choosing a display speed-up).
    WAS — "[FLUSH] 5 s: N flushes, P px, busy B ms (Q %)": only the time
      spent sending pixels (alturaFlushCb()).
    NOW — the same line, then "| frames F: draw D ms + send S ms, avg A ms,
      longest L ms (X px)". A frame is one LVGL refresh that sent pixels
      (LV_EVENT_REFR_START to LV_EVENT_REFR_READY on the display); draw =
      frame time minus the send time inside it (layout, rendering and
      waiting); avg / longest are whole frames (draw + send); X = pixels
      sent in the longest frame. Only built with ALTURA_FLUSH_DIAG (on).
    Scope: alturaRefrCb() (new), alturaDisplayCreate(), loop() report.
    Revert: restore v1.0.30-M9N-35 (v1030.ino.bak in the outputs folder).
```

## v1.0.30-M9N-35

```text
  BUG FIX 1 — FONT tiles showed no names except the picked one, which had
    the THEME outline (reported 2026-11-14 with a photo of the unit).
    SYMPTOM — after THEME was opened and closed, FONT tiles lost their
      names; the picked tile was outlined instead of inverted.
    WAS — picker_highlight_row() treated a list as THEME tiles when it
      equalled themeList. Leaving THEME deletes that screen but kept the
      old themeList address; the FONT list built later could get the same
      address, so its tiles were styled as THEME tiles and every last child
      (the name label) except the picked one was hidden.
    NOW — a list is THEME tiles only while the THEME screen exists
      (scr_theme && list == themeList).
    Scope: picker_highlight_row().
    Revert: restore v1.0.29-M9N-35 (v1029.ino.bak in the outputs folder).
```

## v1.0.29-M9N-35

```text
  CHANGE 1 — THEME, FONT and GENERAL in pages instead of scrolling lists
    (requested 2026-11-14: the vertical scroll was slow to respond; the
    4.3" THEME / FONT get the same pages).
    WAS — THEME: one row per theme (5 swatches + name) in a scrolling
      list. FONT: one row per font ("NAME 420 69") in a scrolling list.
      GENERAL: 8 rows in a scrolling list.
    NOW — THEME: 3 x 3 tiles a page, each in the theme's own background
      with its name in its own text colour and chips for its button, tile
      and GPS colours; the picked one has an outline and a check mark.
      Page bar at the bottom: < (110 x 40), "n / N", > (110 x 40); the
      arrow at an end is dimmed. 2 pages (3 on ARGONAUT); the screen opens
      on the page of the current theme.
      FONT: 2 x 4 tiles on one page, "420" in the font and its name; the
      picked one is inverted (text colour background). Tile names as on
      the 4.3" ("Share Tech Mono").
      GENERAL: page 1 SHOW SPEED, SPEED UNITS, DISTANCE UNITS, RECCE
      UNITS; page 2 TOTAL HOLD, TRIP HOLD, MIN SPEED, LOST FIX; same page
      bar; opens on page 1; CONFIRM saves both pages. Nothing scrolls.
    Scope: buildThemeUI(), buildFontUI(), buildGeneralUI(),
      picker_highlight_row(), new pagerSet() / makePager() /
      themeShowPage() / genShowPage() and the page-bar callbacks,
      open_theme_cb(), applyTheme().
    Revert: restore v1.0.28-M9N-35 (v1028.ino.bak in the outputs folder).
```

## v1.0.28-M9N-35

```text
  CHANGE 1 — RECCE UNITS setting, separate from DISTANCE UNITS (requested
    2026-11-14).
    WAS — RECCE / RECCE10 (and ADJ RECCE) in yards with DISTANCE UNITS MI,
      metres with KM (RECCE_FAC() and the "yd" / "m" text used cfgDistUnit).
    NOW — cfgRecUnit (0 YD, 1 M; NVS "rec_unit"). GENERAL row RECCE UNITS
      (YD / M) right after DISTANCE UNITS; the list is 8 rows. TOTAL / TRIP
      still follow DISTANCE UNITS. With no "rec_unit" saved (first start
      after the update) and after F RESET it matches DISTANCE UNITS (MI ->
      YD, KM -> M), so nothing changes until it is set. The 4.3" keeps its
      own RECCE UNIT.
    Scope: RECCE_FAC(), cfgRecUnit / pendRecUnit, adjFmt(), intHdrRefresh(),
      GENERAL (buildGeneralUI, genRefresh, gen_tog_cb, generalDirty,
      open / confirm_general_cb), applyTheme(), setup(), factory reset.
    Revert: restore v1.0.27-M9N-35 (v1027.ino.bak in the outputs folder).
```

## v1.0.27-M9N-35

```text
  CHANGE 1 — MIN SPEED setting (requested 2026-11-13, RaliTripp-S "Minimum
    GPS Speed").
    WAS — trips counted only above GPS_MIN_SPEED_MPH (1.864 mph = 3 km/h),
      fixed.
    NOW — cfgMinSpdMph (NVS "min_spd", float mph, default 1.864). GENERAL
      row "MIN SPEED MPH" / "MIN SPEED KM/H" follows the staged speed unit;
      - / + step 0.1 of that unit (0.5-5.0 mph, 0.8-8.0 km/h, hold
      repeats). Used only by the trip gate; heading validity and the
      $AHDG gate keep GPS_MIN_SPEED_MPH.
    Scope: cfgMinSpdMph / pendMinSpdMph, GENERAL, gpsTask() trip gate,
      setup(), factory reset.
  CHANGE 2 — LOST FIX setting: FREEZE (default, as before) or CATCH-UP
    (requested 2026-11-13; RaliTripp "last speed / adjust" not offered).
    FREEZE — trips stop while the fix is lost and restart from the next
      fix (unchanged).
    CATCH-UP — at the loss (no-location fix or data stall, with a good
      anchor) the last anchor, its time and speed are kept. The first
      accepted fix after it is the regain point; once CATCHUP_CONFIRM_FIXES
      (5) more fixes pass the sanity gate with HDOP under the trip limit,
      the straight-line distance anchor -> regain is added to TOTAL,
      TRIP and the 4.3" Recce distance (moving time += gap) if the gap
      is at most CATCHUP_MAX_GAP_MS (5 min) and the distance is at most
      1.5 x the higher of the speeds at loss / regain / MIN SPEED x gap
      + 0.03 mi. Otherwise nothing is added (freeze). A new loss before
      the confirmation waits for the next regain from the same anchor; a
      sanity rejection during it, CLR TOTAL / TRIP, ADJUST, F RESET or a
      switch to FREEZE cancels it.
    Scope: cfgLostFix / pendLostFix (NVS "lost_fix"), cuCancelReq,
      gpsTask(), clearOdo_cb(), clearInt_cb(), confirm_adjust_cb(),
      confirm_freset_cb(), GENERAL, setup().
  CHANGE 3 — GENERAL rows in a scrolling list (7 rows; same 48 px rows,
    40 px controls and 22 px text). WAS — five rows placed on the screen.
    Scope: buildGeneralUI(), genList, applyTheme(), genRefresh(),
      gen_tog_cb(), generalDirty(), open / confirm_general_cb().
    Revert: restore v1.0.26-M9N-35 (v1026.ino.bak in the outputs folder).
```

## v1.0.26-M9N-35

```text
  BUG FIX 1 — KM display: TOTAL / TRIP rolled over at 1000 MILES (audit,
    fix requested 2026-11-13).
    SYMPTOM — in KM: TRIP showed 1000.00 ... 1609.33 then jumped to 0.00;
      TOTAL (screen-only wrap at 1000 km) showed 0.00 ... 609.33 then
      jumped to 0.00 at 1609.34 km, 609.34 km short from then on.
    ROOT CAUSE — both are kept in miles and rolled over at ODO_ROLLOVER_MI
      (1000 mi) whatever the unit shown.
    WAS — rollover / ADJUST / save-threshold wrap at ODO_ROLLOVER_MI.
    NOW — at ODO_ROLL() = 1000 of the unit shown (1000 mi, or 1000 km =
      621.371 mi), so both read 999.99 -> 0.00 in KM as in MI. odoFold()
      folds TOTAL / TRIP above that limit (AVG base moved with TOTAL,
      NVS updated) at start-up after the unit is read and when GENERAL
      is confirmed (e.g. MI -> KM at 700 mi gives 126.54 km, not a wipe).
      The start-up sanity check still uses 1000 mi.
    Scope: ODO_ROLL(), odoFold(), gpsTask() rollover, confirm_adjust_cb(),
      ui_update() save threshold, confirm_general_cb(), setup().
    Revert: restore v1.0.25-M9N-35 (v1025.ino.bak in the outputs folder).
```

## v1.0.25-M9N-35

```text
  CHANGE 1 — touch calibrated on this panel (2026-11-13, 5 crosses on the
    3.5" M9N unit with the TOUCHCAL build).
    WAS — map(p.y, 3800, 240, 0, 319) / map(p.x, 200, 3700, 0, 479): the
      2.8" CYD end-points, never measured on the 3.5" panel.
    NOW — map(p.y, 3900, 157, 0, 319) / map(p.x, 241, 3938, 0, 479).
    Scope: touch_read().
  BUG FIX 1 — touch point could fall outside the screen (2026-11-12 audit).
    SYMPTOM — map() extrapolates past the end-points: a press at the very
      edge gave x < 0 or > 319 / y < 0 or > 479; LVGL only logs a warning.
    WAS — no limit.  NOW — clamped to 0..319 / 0..479, as on the 4.3".
    Scope: touch_read().
  CHANGE 2 — touch: one missed reading no longer ends a press.
    SYMPTOM (possible) — resistive touch can read "not pressed" for one poll
      in the middle of a hold; the press ended there (a hold restarted, the 2 s TOTAL hold started over).
    WAS — released on the first poll without a touch.
    NOW — released only after TOUCH_RELEASE_READS (2) polls in a row without
      a touch; in between the last point is reported as still pressed. A
      release registers one poll (20 ms) later.
    Scope: TOUCH_RELEASE_READS, touch_read().
  CHANGE 3 — touch: first reading of each press dropped.
    SYMPTOM (possible) — the first sample of a resistive press is the least
      settled and can jump a few px (a tap read as the start of a drag).
    WAS — every reading used.  NOW — TOUCH_SETTLE_READS (1) readings at the
      start of a press are not passed on; a press registers one poll (20 ms)
      later. Not applied when a press resumes after a single missed reading.
    Scope: TOUCH_SETTLE_READS, touch_read().
    Revert: restore v1.0.24-M9N-35 (v1024.ino.bak in the outputs folder).
```

## v1.0.24-M9N-35

```text
  BUG FIX 1 — GPS screen RF / JAM row always showed "?" before the number
    (reported 2026-11-13).
    SYMPTOM — RF / JAM read "? <n>", never OK / WARN / CRIT.
    ROOT CAUSE — the "?" is MON-RF jammingState 0 = unknown / monitor
      disabled. The M9N interference monitor (CFG-ITFM-ENABLE) is off by
      default and the firmware turned on the MON-RF message but never the
      monitor. The number (jamInd 0-255) is reported either way.
    WAS — no CFG-ITFM key sent.
    NOW — setup() sends CFG-ITFM-ENABLE = 1 (key 0x1041000D, RAM layer)
      in its own VALSET after the navigation VALSET, up to 3 attempts
      while there is no reply. Kept separate so a NAK cannot cost the
      navigation settings. Not counted in gpsCfgFails (CFG row): if the
      module refuses it, RF / JAM simply stays "?" as before. Result
      printed in ALTURA_GPS_DIAG builds. Thresholds left at defaults.
    Scope: K_ITFM_ENABLE, setup() GPS configuration.
    Revert: restore v1.0.23-M9N-35 (v1023.ino.bak in the outputs folder).
```

## v1.0.23-M9N-35

```text
  BUG FIX 1 — wired reset button inputs could float (found by reading,
    2026-11-12; no phantom reset has been reported).
    SYMPTOM (possible) — with no button box on the header, DUAL_BTN_A_PIN /
      DUAL_BTN_B_PIN are not driven. A floating pin reading low for 20 ms
      counts as a press: TRIP resets at once (TRIP HOLD default OFF);
      TOTAL needs the pin low for its whole hold time.
    WAS — pinMode(..., INPUT): no pull-up in the firmware.
    NOW — pinMode(..., INPUT_PULLUP): the pins idle high. A fitted button
      box (active low, with its own pull-ups) works as before.
    Scope: setup() (two pinMode calls).
    Revert: restore v1.0.22-M9N-35 (v1022.ino.bak in the outputs folder).
```

## v1.0.22-M9N-35

```text
  CHANGE 1 — battery estimate: power switch LED ring added (requested
    2026-11-12; a latching power switch with a 3-6 V LED ring is being
    fitted in the battery line, lit whenever the unit is on).
    WAS — current model = base + backlight (+ BLE scan).
    NOW — + BAT_I_RING_MA 20 mA (the figure given for the ring), always
      on. The hours shown and the used-capacity count both include it.
      Units without the switch read about 20 mA pessimistic.
    Scope: BAT_I_RING_MA, batCurrentMa().
    Revert: restore v1.0.21-M9N-35 (v1021.ino.bak in the outputs folder).
```

## v1.0.21-M9N-35

```text
  BUG FIX 1 — CONFIRM label unreadable while the button is green (found
    in the 2026-11-12 UI audit).
    SYMPTOM — with unsaved changes CONFIRM turns green (0x66CC33) but its
      label stayed light grey (0xD9D9D9): contrast about 1.5 : 1.
    WAS — updateConfirmBtnDirty() set the background only.
    NOW — it also sets the label: 0x101010 on the green (about 9 : 1),
      0xD9D9D9 otherwise (as before).
    Scope: updateConfirmBtnDirty().
  BUG FIX 2 — selected row of the THEME / FONT lists hard to read on dark
    themes (same audit).
    SYMPTOM — the selected row was a fixed pale blue (0xB0B8D8) with the
      theme's text colour on it: under 3 : 1 in 12 of the 19 themes,
      about 1 : 1 in Stealth, Cobalt and Ember.
    NOW — the selected row is inverted: background = the applied theme's
      text colour, row text = its background colour, so the contrast is
      the theme's own (3.2 : 1 at worst, Ice Rally). Other rows are
      unchanged. PICKER_ROW_SELECTED is removed.
      The colour swatches on the selected THEME row are outlined in the
      background colour so none of them disappears into the row.
    Scope: applyTheme() (theme and font list loops),
      picker_highlight_row().
    Revert: restore v1.0.20-M9N-35 (v1020.ino.bak in the outputs folder).
```

## v1.0.20-M9N-35

```text
  BUG FIX 1 — speed sanity gate: re-seed after a run of rejections
    (approved 2026-11-12; closes the case the re-seed two versions ago
    left open).
    SYMPTOM (by reading, not seen on a unit) — if the first fix after
      boot / a blackout / a stall carried a wrong speed, it became the
      reference and every good fix after it was rejected: TOTAL / TRIP
      frozen, speed 0, until the speed happened to come within the
      threshold of that wrong value.
    WAS — a rejected fix only counted rally.sanityRejections; the
      reference speed could stay wrong indefinitely.
    NOW — sanityRejRun counts rejections in a row (an accepted fix or a
      re-seed clears it). At GPS_SANITY_RESEED_RUN (5 fixes, 0.2 s at 25 Hz)
      the reference is dropped (speedRefValid = false) and lastLocOK is
      cleared, so the next fix sets the reference and re-anchors the
      position without adding distance. One or two bad fixes in a row
      are still rejected as before; five that agree with each other mean
      the reference is the wrong one. Distance stays protected by
      GPS_MAX_STEP_MI. The rejections are still counted (REJ SAN).
    Scope: GPS_SANITY_RESEED_RUN, gpsTask() (sanityRejRun, the re-seed
      block, the rejection branch).
    Revert: restore v1.0.19-M9N-35 (v1019.ino.bak in the outputs folder).
```

## v1.0.19-M9N-35

```text
  BUG FIX 1 — battery touch area covered the top of the TOTAL reset
    button (found in the 2026-11-12 code audit).
    SYMPTOM — LAYOUT = ROWS with SHOW SPEED = NO: a press on the top 8 px
      of the TOTAL reset button did nothing.
    WAS — batBox (the battery readout's long-press area) 126 x 46 at
      (352, 80), y 80-125. It is created after the reset buttons, so it
      lies on top of them; in that layout the TOTAL button starts at
      y 118.
    NOW — batBox 126 x 36, y 80-115: 2 px clear of the button. The icon
      and text (at y 85, 16 px font) are not moved; the long-press area
      is 10 px shorter in every layout.
    Scope: batBuildUI() (batBox height).
    Revert: restore v1.0.18-M9N-35 (v1018.ino.bak in the outputs folder).
```

## v1.0.18-M9N-35

```text
  BUG FIX 1 — speed sanity gate could lock out after a reboot or a GPS
    dropout at speed (found in the 2026-11-12 code audit, not seen on a
    unit).
    SYMPTOM — TOTAL / TRIP frozen, speed 0 and no fix shown although the
      receiver had one, until the car's speed came back within 25 mph of
      the speed last accepted before the reboot / dropout. The distance
      driven meanwhile was lost.
    WAS — every fix was tested against prevSpeedMph, the speed of the
      last accepted fix (0 at boot). A rejected fix never updates it and
      nothing else reset it, so after a boot above the threshold, or a
      blackout / data stall during which the speed changed by the
      threshold or more, every following fix was rejected.
    NOW — speedRefValid: false at boot, on a fix without a location and
      when the GPS data stalls. The first fix with a location and a speed
      after that sets prevSpeedMph to its own speed, so it passes the
      gate and later fixes are judged against it. That first fix adds no
      distance (anchor only, as before: !gpsHasFix / lastLocOK false).
      The gate itself and its threshold are not changed.
    Scope: gpsTask() (speedRefValid, the no-location branch, the stall
      block, the line before the gate).
  CHANGE 2 — dead code removed: clrOdoGrace_cb() and clrOdoGraceTimer
    (dormant since v1.0.87-NeoGPS; never scheduled, never called). No
    change in behaviour.
    Scope: the two definitions and their comments.
    Revert: restore v1.0.17-M9N-35 (v1017.ino.bak in the outputs folder).
```

## v1.0.17-M9N-35

```text
  CHANGE 1 — DISPLAY: LAYOUT tile, main screen ROWS or COLUMNS (requested
    and approved from a render 2026-11-12).
    WAS — one main screen layout: TOTAL / TRIP in full-width rows.
    NOW — DISPLAY has a fourth tile, LAYOUT (second row, left; list icon,
      caption LAYOUT, value Rows / Columns). A tap switches the layout,
      saves it (NVS "layout", 0 ROWS / 1 COLUMNS) and re-lays the main
      screen. Default and F RESET: ROWS.
      ROWS — unchanged (rows, 60 / 76 px digits, 28 px headers, square
        reset buttons).
      COLUMNS — the layout before the rows: SHOW SPEED = YES: TOTAL and
        TRIP side by side in 240 px columns, header Montserrat 22, 56 pt
        number, reset button 225 x 67 under each. SHOW SPEED = NO: a
        centred 280 px stack, header Montserrat 18, 50 px number, reset
        button 280 x 40. One number font per layout (no size tiers);
        the hold-to-reset fill grows from the left of the wide button.
        New in COLUMNS: the buttons show the arrow-rotate-left icon in
        place of the word RESET (48 px; 32 px in the 40 px buttons,
        new file fa_undo_32.c).
      SHOW SPEED (GENERAL) works in both layouts as before.
    New file: fa_undo_32.c.
    Scope: font declaration, cfgLayout, tile objects, applyTheme()
      (LAYOUT tile colours), distPlace(), applyFont() (distance fonts),
      clrFillStep(), layoutMain(), layout_toggle_cb() (new),
      buildDisplayUI(), factory reset, setup() (NVS load).
    Revert: restore v1.0.16-M9N-35 (v1016.ino.bak in the outputs folder).
```

## v1.0.16-M9N-35

```text
  CHANGE 1 — main screen: TOTAL / TRIP headers 28 px (requested
    2026-11-12 after seeing the row layout on the unit).
    SYMPTOM — the headers (TOTAL, TRIP, RECCE ...) were small beside the
      60 / 76 px numbers.
    WAS — Montserrat 18 (capitals about 13 px), header box 230 x 22 at
      the top of its row; a number's font was chosen by width only.
    NOW — hdr28_montserrat (Montserrat Medium 28 px, capitals 20 px; new
      file hdr28_montserrat.c, lv_conf.h is not changed). The header box
      is raised so the capitals start on the top line of the row (rows,
      numbers and buttons do not move).
      Capitals end 3 px above the largest digits, so TOTAL, TRIP and
        "RECCE m" / "RECCE10 m" never change the number's size.
      A header with a descender ("RECCE yd", "RECCE10 yd") reaches
        lower: a number that would run under it with less than 3 px
        between them, and is not at least 8 px to its right, drops to
        the next size down (76 -> 60 -> 50, or 60 -> 50), as a too-wide
        number already did. The smallest size always clears the header.
      The number is re-fitted when the header text changes (TRIP /
        RECCE / RECCE10, distance unit).
      SHOW SPEED = NO: the TOTAL header now starts 4 px higher (y 104,
        was about 108), closer to the SAT row.
    New file: hdr28_montserrat.c.
    Scope: font declaration, hdrInk() (new), distFit(), distPlace(),
      layoutMain() (header position / size / font), intHdrRefresh().
    Revert: restore v1.0.15-M9N-35 (v1015.ino.bak in the outputs folder).
```

## v1.0.15-M9N-35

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
    Revert: restore v1.0.14-M9N-35 (v1014.ino.bak in the outputs folder).
```

## v1.0.14-M9N-35

```text
  CHANGE 1 — main screen: TOTAL / TRIP in full-width rows, larger digits,
    square reset buttons with an icon (approved from renders 2026-11-12).
    WAS — SHOW SPEED = YES: TOTAL and TRIP side by side in 240 px columns,
      header (Montserrat 22) above a 56 pt number ('8' about 40 px), a
      225 x 67 "RESET" button under each. SHOW SPEED = NO: a centred
      280 px stack, numbers with a 50 px '8', "RESET" 280 x 40.
    NOW — one row each in both layouts: header (Montserrat 18) at the top
      left of its row, number right-aligned in x 4-390, reset button at
      the right showing the arrow-rotate-left icon (Font Awesome U+F0E2,
      48 px; the two-arrow refresh symbol stays for REBOOT only).
      SHOW SPEED = YES: rows at y 142 / 231, digits 60 px (odo60_*.c),
        button 76 x 76 at x 398. The speed area (unit above the digits)
        is not changed.
      SHOW SPEED = NO: rows at y 104 / 212, digits 76 px (odo76_*.c;
        LCD14 69 px, the largest whose 888.88 fits), button 80 x 84 at
        x 394.
      A value too wide for its font (1000.00 and up, six-digit Recce)
        drops to the next size down (76 -> 60 -> 50, or 60 -> 50) and
        stands on the same line; the choice uses the widest digit, so
        it changes only with the number of characters.
      Hold-to-reset is unchanged in function; the fill now rises from
        the bottom of the square button (it grew from the left).
      TRIP header tap (Recce modes), number tap / long press: unchanged.
    New files: odo60_*.c and odo76_*.c (8 families each, digits . -),
      fa_undo_48.c.
    Scope: font declarations, clrFillStep(), new dist*() functions,
      applyFont() (distance fonts), layoutMain(), buildMainUI() (span
      alignment, reset button labels), toggleRecceMode / factory reset
      (button label text), ui_update() (two distPlace calls).
    Revert: restore v1.0.13-M9N-35 (v1013.ino.bak in the outputs folder).

v1.0.13-M9N-35 — BLE hand button: press detection (not yet tested with a button).
  CHANGE 1 — a press is the Holyiot "type 6, value 1" byte pair.
    Source: ble_monitor holyiot.py — the 0x5242 service data ends in a
      measurement type byte followed by its value; type 6 = button,
      value 1 = pressed (type 4 = vibration, 1 = temperature, ...). The
      pair is at bytes 10 / 11 of the 13-byte payload and would be at
      8 / 9 of the 10-byte payload in the Holyiot 21011 manual.
    WAS — PAIR took the single byte that left its first value most often
      (3 times); a press was any change of that byte to a non-idle value.
      A beacon with a sensor could pair on, and count, sensor readings.
    NOW — PAIR counts, for every byte position, the times the pair at
      that position becomes 06 01; 3 at one position of one beacon pairs.
      A press is the paired position becoming 06 01 (rising edge, one per
      300 ms as before). NVS: "btn_idx" is now the type-byte position and
      "btn_fmt" = 2 marks it; a pairing saved by an older version has no
      "btn_fmt" and is not used (pair again). "btn_val" is still written
      (0) and no longer read for detection.
    Scope: BTN_TYPE_BUTTON, BTN_VAL_PRESSED, btnPairAt(), btnProcessAdv(),
      btnLearnEval(), btnPairNow(), btnForgetNow(), setup() pairing load.
    Revert: restore v1.0.12-M9N-35 (v1012.ino.bak in the outputs folder).

v1.0.12-M9N-35 — BLE hand button: review fixes (not yet tested with a button).
  CHANGE 1 — active scan.
    WAS — passive scan (listen only). An iBeacon advertisement has no room
      for the 0x5242 service data, so the button data may be sent only in
      the scan response, which a passive scan never asks for (PAIR would
      end in NO BUTTON FOUND with 0 beacons heard).
    NOW — active scan: scan responses are requested; NimBLE reports the
      advertisement and its scan response together, and an advertisement
      that cannot be scanned at once. Still no connection.
    Scope: bleSetScan() setActiveScan(true).
  CHANGE 2 — scan watchdog.
    WAS — bleScanning stayed true if the BLE host reset and the scan
      ended on its own; scanning was not started again until a reboot.
    NOW — bleWant holds the wanted state; once a second bleTick_cb starts
      the scan again when it is wanted and NimBLE reports it stopped
      (also retries a failed start).
    Scope: bleWant, bleSetScan(), bleTick_cb().
  CHANGE 3 — battery estimate counts BLE scanning.
    WAS — batCurrentMa() = base + backlight.
    NOW — + BAT_I_BLE_MA (50 mA, estimate) while the scan is running.
    Scope: BAT_I_BLE_MA, batCurrentMa().
  Revert (all): restore v1.0.11-M9N-35 (v1011.ino.bak in the outputs folder).

v1.0.11-M9N-35 — menu rework, units, stacked layout, hold-to-reset, clock,
  odometer adjust, BLE hand button (request 2026-11-11, review page v9).
  CHANGE 1 — menu hierarchy and DISPLAY screen.
    WAS — scr_menu: BRIGHT GPS CLOCK / THEME FONT F RST/RBT; brightness
      cycled 25 / 50 / 75 / 100 % (duty 64 / 128 / 192 / 255 in NVS).
    NOW — scr_menu: GENERAL GPS CLOCK / DISPLAY BUTTON F RST/RBT. New
      scr_display holds BRIGHT THEME FONT in the row-1 positions; THEME and
      FONT BACK / CONFIRM return to scr_display. BRIGHT: 10-100 % in 10 %
      steps, tap +10 (wraps to 10 after 100), hold repeats; NVS "brightness"
      now holds the percent (old duty values > 100 are migrated at boot).
      Glyphs: fa_sliders_48 (GENERAL, FA sliders-h U+F1DE), fa_desktop_48
      (DISPLAY, FA desktop U+F108), LV_SYMBOL_BLUETOOTH (BUTTON).
    Scope: BL_PCT_*, blPct, applyBrightness, blStep, buildMenuUI,
      buildDisplayUI, applyTheme, setup() restore, confirm_freset_cb.
  CHANGE 2 — GENERAL screen (scr_general).
    Rows (y 70 / 118 / 166 / 214 / 262): SHOW SPEED YES | NO, SPEED UNITS
      MPH | KM/H, DISTANCE UNITS MI | KM (two-state toggles 86 x 40 at
      x 280 / 374, selected = tile colour), TOTAL HOLD and TRIP HOLD
      [-] / [+] 56 x 40 at x 280 / 404 (OFF, 1-5 s, hold repeats). CONFIRM
      (green when staged) commits to NVS show_spd / spd_unit / dist_unit /
      hold_tot / hold_trip; BACK discards. Defaults YES MPH MI 2 s OFF
      (RICHO build: KM/H, KM). Factory reset restores the defaults.
  CHANGE 3 — units on the main screen and the link.
    Speed, AVG and MAX x 1.609344 with labels "mph" / "km/h", "avg mph" /
      "avg km/h", "max mph" / "max km/h"; TOTAL and TRIP x 1.609344 in KM
      (display rolls at 999.99); interval header TRIP, "RECCE yd" /
      "RECCE10 yd" (mi x 1760) or "RECCE m" / "RECCE10 m" (mi x 1609.344),
      RECCE10 rounded to 10. The odometer stays in miles internally.
      Link: $ASPD,<spd>,<fix>,<M|K>*HH — speed in the selected unit with a
      unit letter (the 4.3" is updated separately to read it).
    Scope: ui_update, intHdrRefresh, speedLinkSend. The ALTURA_RICHO
      readout blocks (km/h, km, ivToM) are removed: RICHO is now the
      default-settings build.
  CHANGE 4 — stacked layout when SHOW SPEED = NO (layoutMain()).
    Speed container hidden; TOTAL caption (Montserrat 18) at y 86, number
      in odo50_<family> (50 px digits) at y 106-156, RESET 280 x 40 at
      (100, 160); TRIP caption y 204, number y 224-274, RESET (100, 278);
      everything centred x 100-380 so 999.99 never reaches the GPS / SAT /
      HDOP / battery readouts (widest family LCD14: 5 x 45 + '.' < 280).
      RESET label Montserrat 24 (28 is not enabled in lv_conf.h). Lamps,
      battery, HOLD, clock and MENU do not move.
  CHANGE 5 — hold-to-reset.
    With TOTAL HOLD / TRIP HOLD set, RESET fills amber then red over the
      hold time (50 ms ticks), fires once when full, release cancels. OFF
      keeps today's reset-on-press. The Dual Button unit follows (loop()
      calls the same press / release handlers).
  CHANGE 6 — CLOCK rework.
    Three ▲ (110 x 52 at x 45 / 185 / 325, y 70) over the live time
      (y 128-206, selected 56 px font), three ▼ at y 212, footer y 280
      "GPS UTC hh:mm:ss • offset ±h:mm:ss"; hours / minutes / seconds step
      the offset, hold repeats. SET (180 x 48) green when staged, disabled
      without GPS time. One NVS value clk_off (seconds, -43200..43199,
      default -18000) replaces utc_offset (hours) + rt_adj (seconds);
      migrated at boot, old keys deleted.
  CHANGE 7 — odometer adjust (scr_adjust).
    2 s hold on the TOTAL or TRIP number opens ADJ TOTAL / ADJ TRIP /
      ADJ RECCE: value with the staged change (y 68-144), footer
      "live x • change ±y <unit>", STEP toggles 100 x 44 at x 120 / 230 /
      340 (0.01 / 0.10 / 1.00 mi|km, or 1 / 10 / 100 yd|m in RECCE;
      default the middle one), - / + 210 x 76 at (20, 232) / (250, 232)
      with hold-to-repeat (400 ms, then 150 ms). CONFIRM applies the delta
      to the stored miles (never below 0; TOTAL also saved to NVS and the
      AVG baseline moved with it); BACK discards. The TRIP tap-to-cycle
      moved to LV_EVENT_SHORT_CLICKED so a hold never also cycles the mode.
  CHANGE 8 — BLE hand button (ALTURA_BLE_BUTTON, Holyiot 21011, stock
    firmware; NimBLE-Arduino 2.5.2 by h2zero (Library Manager), passive
    scan 100 ms). NimBLE rather than the core's Bluedroid BLE library:
      linking Bluedroid left ~26 KB of heap mid-way through the UI build
      and the unit hung on a blank screen (LVGL malloc assert); NimBLE has
      a fraction of the statics and of the heap at start-up. The sketch
      includes esp32-hal-alloc-ble-mem.h so the core keeps the controller's
      BLE memory (NimBLE does not set that flag itself). Classic-BT memory
      is released at boot; the stack starts only when a button is paired
      or the BUTTON screen is open. Advertisements
      with 16-bit service data UUID 0x5242 are queued by the scan callback
      and read by a 20 ms LVGL timer. PAIR: 20 s learning — the beacon
      whose service-data byte leaves its idle value 3 times is stored (NVS
      btn_mac / btn_idx / btn_val = idle value); two beacons qualifying or
      none → "NO BUTTON FOUND". A press is that byte changing to any
      non-idle value (300 ms lockout). BUTTON screen rows STATUS / BEACON /
      SIGNAL / BATTERY / LAST PRESS / PRESSES at 1 Hz; PAIR / FORGET
      225 x 67 at (8, 248) / (248, 248), FORGET dark red and confirmed in a
      pop-up. Link: $ABTN,<count>*HH every epoch. Factory reset forgets the
      pairing. Recommended beacon interval 100 ms (Holyiot app).
  CHANGE 9 — screens built on demand (heap).
    WHY — measured on the bench (heap trace): with every screen built at
      boot the UI took ~126 KB (THEME picker 34 KB, MAIN 20 KB, GENERAL
      13 KB, BUTTON 12 KB ...). v1.0.10 already ended setup with ~15 KB
      free; the new screens ran the heap out mid-way through setup()
      (LVGL malloc assert = silent spin, blank backlit screen), and BLE
      had no room at all.
    NOW — only MAIN and MENU are built at boot. GPS, CLOCK, DISPLAY, THEME,
      FONT, F RST, GENERAL, ADJUST and BUTTON are built when opened
      (childReady: build, then applyTheme / applyFont) and freed when left
      going back up (goBack: load the parent, then delete the child after
      the touch event finishes; DISPLAY stays while THEME / FONT are open
      beneath it). Everything that reaches a child's objects from outside
      (applyTheme, applyFont, factory reset, GENERAL / ADJUST / BUTTON
      refreshers, BLE pop-ups) checks that the screen exists. GPS table and
      clock footer caches restart on each build (build generation count).
    Scope: childReady, freeChild, goBack, every open / back / confirm
      callback, applyTheme (per-screen guards), applyFont, setup() (child
      builds removed), ui_update cache resets.
  CHANGE 10 — bench fixes (2026-11-11): ADJ title Montserrat 18 at (12, 18)
    (the L of "ADJ TOTAL" ran under CONFIRM); stacked TOTAL / TRIP number
    boxes 54 px tall, was 50 (bottoms of the zeros were clipped); GPS LIVE
    DATA table has no scrollbar and does not scroll (all rows fit); the
    CLOCK header button reads CONFIRM (was SET), green when staged.
    Revert (all changes): restore v1.0.10-M9N-35 (v1010.ino.bak in the
      outputs folder); the new font .c files can stay.
```

## v1.0.10-M9N-35

```text
  CHANGE 1 — GPS LIVE DATA screen: two columns, extended field set
    (request 2026-11-10, organiser feedback).
    WAS — one scrolling list of 10 label / value rows (Montserrat 18, 240 +
      204 px columns); FIX QUALITY graded HDOP; no fix type, accuracy,
      heading, date, per-constellation or RF information on screen.
    NOW — a 4-column lv_table (label, value, label, value, 120 px each),
      10 rows at Montserrat 16 with 3 px top / bottom padding (25 px rows,
      250 of the 254 px table: nothing scrolls). 19 fields:
        left   LAT, LONG, ALT, FIX (3D / 2D / NONE), HDOP, H ACC (m),
               S ACC (mph), HEADING (deg), SATS USD, RF / JAM
        right  UTC TIME, UTC DATE (DD/MM/YY), POLL RATE, GPS / GAL,
               BDS / GLO (satellites used per system), CFG (OK / FAIL n),
               LLF, REJ STP, REJ SAN; row 9 right is blank.
      FIX QUALITY (HDOP graded as EXCL / GOOD / POOR) is dropped: HDOP and
      H ACC say it better.
    SOURCES — NAV-PVT (already received): fixType (20), validDate /
      validTime (11), year / month / day (4-7), hAcc (40, mm), sAcc (68,
      mm/s), headMot (64, already ubxHeadDeg). NAV-SAT (0x01 0x35, new,
      CFG-MSGOUT rate 25 = once a second at the 40 ms epoch): satellites
      with svUsed (flags bit 3) counted per gnssId 0 GPS / 2 Galileo /
      3 BeiDou / 6 GLONASS. MON-RF (0x0A 0x38, new, rate 25): block 0
      jammingState (flags bits 0-1: 1 OK, 2 WARN, 3 CRIT) and jamInd
      (0-255). CFG: gpsCfgFails counts the boot VALSETs (output, nav,
      signal if sent, rate) that were not ACKed. ubxPay grows 96 -> 608
      bytes so a full NAV-SAT (8 + 12 x 48 = 584) fits; frames longer than
      the buffer are dropped as before.
    TINTS — existing amber 0xCC8800 @30 % / red 0xCC2200 @40 % mechanism,
      now per cell pair (draw callback keys on row and column): HDOP and
      REJ rows as before; FIX amber 2D, red NONE; H ACC amber > 5 m, red
      > 15 m; S ACC amber > 2 mph, red > 5 mph; CFG amber on FAIL; RF amber
      on WARN or jamInd >= 128, red on CRIT. 8 bands x 2 bits in user_data.
    Scope: GPS_ROW_* / GPS_NUM_FIELDS, GPS_UD_* packing, gps_table_draw_cb,
      buildGpsUI (4 columns, font, padding, headers), gpsCellCache /
      gpsCellSet (field -> row, column), ui_update scr_gps block, RallyData
      (fixType, hAccM, sAccMph, accValid, headingDeg, headingValid,
      gpsDay / gpsMonth / gpsYear / dateValid, satGps / satGal / satBds /
      satGlo / satCountValid, rfJamState / rfJamInd / rfValid), ubxPoll
      (NAV-SAT, MON-RF), ubxFillFix (fixType, hAcc, sAcc), gpsTask (both
      paths + stall), setup() VALSET (two MSGOUT keys, gpsCfgFails).
      No change to the main screen, odometer, link or power.
  CHANGE 2 — accumulation gates rescaled to the 25 Hz epoch.
    WHY — GPS_SPEED_SANITY_MPH 124 and GPS_MAX_STEP_MI 1.0 were sized for
      1 Hz NMEA (200 km/h per second; 1 mi per second = 3600 mph). At 40 ms
      per fix they are 25x too loose: a 124 mph change or a 1 mi step in
      40 ms never happens, so REJ SAN / REJ STP never fired and single-fix
      speed spikes and tunnel-exit position jumps passed straight through.
    NOW — GPS_SPEED_SANITY_MPH 25 (a car cannot change speed 25 mph in
      40 ms; a 10-20 mph single-fix spike is rejected) and GPS_MAX_STEP_MI
      0.05 (80 m per fix = 4 500 mph; a 100 m re-acquisition jump is
      rejected, the anchor still advances). Both counters now mean
      something on the GPS screen.
    Scope: the two defines only.
    Revert (both changes): restore v1.0.9-M9N-35 (v109.ino.bak in the outputs folder).
```

## v1.0.9-M9N-35

```text
  CHANGE 1 — $AHDG heading sentence on the link (request 2026-11-05, Richo
    recce build; sent by every build).
    WHY — The 4.3" recce screen for Richo shows the angle turned since his
      button press and the average radius. Both come from the GPS heading
      of motion, which the link did not carry.
    FIX — After $ASPD and $ADST, every fix: $AHDG,<ddd.dd>,<v>*HH, heading
      of motion in degrees (NAV-PVT headMot, offset 64, I4, 1e-5 deg; the
      same NAV-PVT layout this file already reads at 24 / 28 / 36 / 60 /
      78), v = 1 only with a valid location and speed above the
      GPS_MIN_SPEED_MPH gate (heading is noise when stopped). The
      no-location path sends $AHDG,000.00,0. 18 bytes, fits the UART FIFO
      with the other two lines at 25 Hz (54 bytes per 40 ms at 115200 =
      4.7 ms). Earlier 4.3" builds ignore unknown sentences.
    Scope: ubxHeadDeg (ubxFillFix()), headLinkSend(), both link call
      sites in gpsTask(). No change to the readouts or the odometer.
  CHANGE 2 — ALTURA_RICHO build switch: Richo / Michelle recce build.
    Off (commented out) in this folder; the generated
    altura_rally_ubx_crowpanel_M9N_35_RICHO folder is this file with the
    line switched on. With it on: FIRMWARE_VERSION gets "-RICHO"; the
    main screen is metric (speed and avg / max in km/h, unit label "km/h",
    TOTAL in km, interval starts in RECCE mode = exact metres; the tap
    cycle TRIP / RECCE / RECCE10 is unchanged). Nothing else differs.
    Scope: ALTURA_RICHO define, FIRMWARE_VERSION, intDisplayMode initial
      value, ui_update() snapshot (km/h, km), lblSpeedUnit text.
    Revert: restore v1.0.8-M9N-35 (v108.ino.bak in the outputs folder).
```

## v1.0.8-M9N-35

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
      Shown in the scrolling theme list (MENU > THEME), with its five colour swatches.
      No theme-specific code: every screen, pop-up and pill takes its
      colours from THEMES[] like the other light themes (Day Stage, Mono).
    Scope: THEMES[] (entry 17), THEME_NAMES[] ("Sun"), NUM_THEMES.
    Revert: restore v1.0.7-M9N-35 (v107.ino.bak in the outputs folder).
```

## v1.0.7-M9N-35

```text
  CHANGE 1 — Low-battery backstop (request 2026-11-04). Stop-gap until a
    battery power switch is fitted; stays in after that.
    SYMPTOM — Left on, a unit runs its 706090 cell flat. The CrowPanel has
      no power path (board runs off the cell, linear charger), so a dead
      cell plus the board load never recovers on USB: the case has to be
      opened to unplug the cell.
    ROOT CAUSE — Nothing stops the board load before the cell is empty.
    FIX — On battery (never in USB mode), with the estimate known and at
      or below BAT_SHUTDOWN_PCT (5 %), when stationary (speed below
      BAT_MOVING_MPH 0.5) and untouched for BAT_IDLE_MS (60 s): a
      "LOW BATTERY" pop-up on the top layer (any screen) counts down
      BAT_WARN_SEC (30 s). CANCEL: no shutdown for BAT_POSTPONE_MS
      (15 min). USB: USB mode (as the POWER pop-up). Moving cancels the
      countdown. At 0: odometers (odo / trip / avg_spd / max_spd) and the
      battery state saved, NVS bat_bs set, backlight off and held low,
      panel display-off + sleep-in, GPS put into backup
      (UBX-RXM-PMREQ, wake on UART RX), GPS RX line held high, then deep
      sleep with no wake source.
      Wake: reset only (Serial Monitor / upload opening the port, or
      unplugging and replugging the cell). The boot sequence wakes the
      GPS (its first UART bytes).
      After that boot: bat_bs cleared, the POWER pop-up opens on the main
      screen, and no shutdown for BAT_BOOT_GUARD_MS (10 min).
      Deep-sleep draw is an estimate (5-10 mA board), so the 5 % left
      (250 mAh) lasts roughly 1-2 days.
    Scope: esp_sleep.h + driver/gpio.h includes, BAT_SHUTDOWN_PCT / BAT_MOVING_MPH / BAT_IDLE_MS / BAT_WARN_SEC /
      BAT_POSTPONE_MS / BAT_BOOT_GUARD_MS, batLastTouchMs (touch_read()),
      backstop state, batRestore() (bat_bs), batTick_cb() (batBackstop()),
      new batWarnShow / batWarnHide / batBackstop / batShutdown /
      batPanelSleep, batBuildUI() (pop-up on lv_layer_top()), setup()
      (pin holds released first). No change to the estimate, the POWER
      pop-up, the GPS pipeline or the link.
    Revert: restore v1.0.6-M9N-35 (v106.ino.bak in the outputs folder).
```

## v1.0.6-M9N-35

```text
  CHANGE 1 — USB power mode for the battery readout (request 2026-11-04).
    SYMPTOM — Running hardwired on USB, the readout still showed a battery
      and counted down, which is confusing (the unit cannot detect USB).
    FIX — The 2 s hold on the battery opens a "POWER" pop-up with three
      buttons (136 x 55, Montserrat 22): CANCEL / USB (on battery) or
      BATTERY (in USB mode) / CHARGED.
      - USB: USB mode. Readout shows LV_SYMBOL_USB in the LED column and
        "USB", both theme colour. Nothing is counted (no mAh, no on-time):
        the battery is charging, not draining. Saved (NVS bat_usb), so a
        hardwired unit stays in USB mode across power cycles.
      - BATTERY: back to battery; the estimate resumes where it stopped
        (the USB period is not counted).
      - CHARGED: estimate set to full, on-time zeroed, battery mode.
      Pop-up text says what each button does, plus "On since last reset"
        (battery on-time only, for calibration).
    Scope: batUsb, batSave() / batRestore() (bat_usb), batTick_cb(),
      batRefresh(), batShowPopup(), batBuildUI() pop-up buttons; new
      batPopMid / batPopMidLbl, batSetUsb_cb.
    Revert: restore v1.0.5-M9N-35 (v105.ino.bak in the outputs folder).
```

## v1.0.5-M9N-35

```text
  CHANGE 1 — Battery readout layout: hours left, icon in the LED column
    (request 2026-11-04).
    SYMPTOM — The battery row read icon-then-hours, unlike the GPS: / SAT: /
      HDOP: rows, which read text-then-indicator with the indicators in one
      column (LEDs at x 57 and x 418).
    FIX — hours text at screen (356, 85), left-aligned with "HDOP:", theme
      colour (red at or below 15 %); battery symbol centred on the HDOP LED
      column (centre x 427: a 30 px centred label at screen x 412). The "~"
      prefix is dropped: "11h" from 2 h up, then "1h45" / "45m"; unknown
      stays "--". Touch box, long-press reset and pop-up unchanged.
    Scope: batRefresh() text format, batBuildUI() batIcon / batTxt
      positions.
    Revert: restore v1.0.4-M9N-35 (v104.ino.bak in the outputs folder).
```

## v1.0.4-M9N-35

```text
  Battery estimate (option C) and a narrower speed touch area (request
  2026-11-04).

  CHANGE 1 — Battery estimate under HDOP (no battery sense line).
    SYMPTOM — No way to see how much battery is left. The CrowPanel's BAT
      connector has no voltage-sense line to any ESP32 pin, and the
      USB-presence test (M8N v1.3.14) showed charging cannot be detected.
    ROOT CAUSE — Hardware: nothing measurable in firmware.
    FIX — Software power model (Android power-profile method): every
      second, used mAh += (BAT_I_BASE_MA + BAT_I_BL_MA x backlight duty /
      255) x dt. Capacity BAT_CAPACITY_MAH 5000 (706090 cell); this build
      BAT_I_BASE_MA 140.0 mA, BAT_I_BL_MA 130 mA: about 18.5 h at full brightness (270 mA), longer
      when dimmer. Datasheet estimates until a measured run-down replaces
      them.
      Display (mockup option C), in a 126 x 46 touch box at (352, 80):
        battery symbol (LV_SYMBOL_BATTERY_FULL/3/2/1/EMPTY by remaining
        %, Montserrat 16) at (356, 85), green 0x228B22; hours remaining at
        (382, 85) in the theme colour: "~11h" (whole hours) from 2 h up,
        then 15-minute steps ("~1h45", "~45m"). At or below BAT_LOW_PCT
        (15 %) icon and text turn red 0xCC2200. Unknown (never reset since
        first boot or F RESET): grey empty battery and "--". "~" stands for
        "approximately" (the built-in fonts have no "≈").
      Reset: hold the battery for BAT_LONGPRESS_MS (2 s) -> pop-up
        "BATTERY CHARGED?" with the powered-on time since the last reset
        ("On since last reset: 14h 35m"; after a full run-down that is the
        real runtime) -> CONFIRM sets the estimate to full; CANCEL closes.
      Saved to NVS (namespace "rally": bat_used float mAh, bat_sec powered
        seconds since reset, bat_known) every 5 min, every 1 min at or
        below 15 %, and on reset. Up to one interval is lost at power-off.
      Limits: charging without the reset leaves the estimate counting down;
        running on USB counts down as if on battery.
    Scope: BAT_* defines, battery state, batCurrentMa(), batSave(),
      batRestore(), batRefresh(), batTick_cb(), batBox_cb(),
      batShowPopup(), batBuildUI() (called at the end of buildMainUI()),
      setup() (batRestore() after the theme restore, 1 s battery timer
      after the UI timer). Display only: no change to GPS, distance or the
      speed link.

  CHANGE 2 — Speed readout touch area narrowed.
    SYMPTOM — Tapping the blank area right of the GPS / SAT LEDs, or under
      HDOP (the battery slot), cycled mph / avg / max.
    ROOT CAUSE — The tap target is speedCont, a 300 px wide transparent
      button (x 90-390, y 48-141), much wider than the digits (widest
      3-digit number, Montserrat: 173 px).
    FIX — SPD35_CONT_X 90 -> 140 and SPD35_CONT_W 300 -> 200 (x 140-340),
      still centred on SPD35_CENTER_X 240. The digits and the unit label
      are placed relative to the container from SPD35_CENTER_X, so they do
      not move; only the touch area (and its pressed flash) shrinks.
    Scope: SPD35_CONT_X, SPD35_CONT_W.

  Revert: restore v1.0.3-M9N-35 (v103.ino.bak in the outputs folder).
```

## v1.0.3-M9N-35

```text
  Three bug fixes from the 2026-11-03 code review (request 2026-11-03).
  BUG FIX 1 and 2 are the same fixes as the M8 build's v1.3.13-NeoGPS-35
  BUG FIX 1 and 2. (The M8's HDOP wrap and missing-speed fixes do not
  apply here: NAV-DOP hDOP is read as a double and NAV-PVT always carries
  gSpeed.)

  BUG FIX 1 — Speed readout frozen during a GPS blackout.
    SYMPTOM — Entering a tunnel at 60 mph the 3.5" kept showing 60 for the
      whole blackout while the 4.3" (which gets $ASPD,000.0,0) showed 0.
    ROOT CAUSE — the no-location path updated hdop / sats / alt / time /
      locValid but never rally.currentSpeed; only the first-fix and
      gate-fail paths (both need a valid location) zero it.
    FIX — rally.currentSpeed = 0.0 in the no-location path, under the
      mutex, matching what the link already sends.
    Scope: gpsTask() no-location path.

  BUG FIX 2 — Nothing cleared when GPS data stopped entirely.
    SYMPTOM — With the GPS module unplugged / reset / cable fault at 50 mph,
      the readout kept 50, the three LEDs kept their last state, the GPS
      screen kept the last position and the clock stopped, all until a
      reboot. More likely on this build than the M8: the configuration is
      written to the RAM layer only, so a module reset or supply dip puts
      the M9N back on 38400 baud NMEA and ubxPoll() never completes an
      epoch again.
    ROOT CAUSE — gpsTask only acts on epochs it receives; nothing timed out
      when none arrived.
    FIX — gpsTask records lastSetMs on every epoch. If none has arrived for
      GPS_STALL_MS (1000 ms) after at least one was seen, once per stall:
      under the mutex currentSpeed = 0, locValid = false, satellites = 0,
      hdop = GPS_HDOP_NO_FIX_VALUE, timeValid = false, and the blackout
      bookkeeping runs (lastLocFalse++ once, lastLocOK = false so the next
      fix re-anchors without accumulating, max-speed triple broken);
      gpsNew is set so the screen redraws at once. Nothing is sent on the
      link: the 4.3" has its own 1 s NO SIGNAL timeout, which is the right
      cue for "the 3.5" has no GPS". Data resuming clears the stall on the
      next epoch. (Re-configuring the module after a reset is not part of
      this fix.)
    Scope: GPS_STALL_MS, GPS_HDOP_NO_FIX_VALUE, gpsTask() (lastSetMs,
      gpsSeen, gpsStalled, stall block after the drain loop).

  BUG FIX 3 — Output and navigation VALSETs sent once, with no retry.
    SYMPTOM — If the output VALSET (UBX only, PVT/DOP/EOE) was lost or
      unanswered at boot, the module kept sending NMEA with no NAV-PVT and
      the unit never got a fix until rebooted; a lost nav VALSET silently
      left the portable dynamic model and default static hold in place.
      Only the rate VALSET had the 3-attempt loop.
    ROOT CAUSE — ackOut / ackNav were only printed; nothing reacted to -1.
    FIX — the output and nav VALSETs use the same loop as the rate VALSET:
      up to 3 attempts while the result is -1 (no reply within 1 s). A NAK
      (0) is not retried (a repeat would get the same answer). The diag
      lines now show the attempt count.
    Scope: setup() M9N configuration (outTries, navTries).

  Revert: restore v1.0.2-M9N-35 (v102.ino.bak in the outputs folder).
```

## v1.0.2-M9N-35

```text
  CHANGE 1 — Update on arrival (request 2026-11-02).
    SYMPTOM — Display latency: a new 25 Hz epoch waited for the next 40 ms
      ui_update() tick (0-40 ms, ~20 ms average) and then for LVGL's own
      refresh timer (LV_DEF_REFR_PERIOD, 33 ms default) before it was drawn.
    ROOT CAUSE — the screen was driven only by timers, not by the arrival
      of new data.
    FIX — gpsTask sets gpsNew after each epoch (both fixCount++ sites:
      no-location and valid-location paths); loop() then calls ui_update()
      at once and lv_refr_now() so the change is rendered and flushed in
      the same pass. The 0.3 mph dead band (v1.0.1) is unchanged, and the
      40 ms timer stays as the fallback (no GPS, clock, touch-driven
      changes). lv_refr_now only flushes invalidated areas, so nothing is
      drawn when nothing changed.
    Scope: gpsNew, gpsTask() (two set sites), loop().
    Revert: restore v1.0.1-M9N-35 (v101.ino.bak in the outputs folder).
```

## v1.0.1-M9N-35

```text
  CHANGE 1 — Speed readout dead band (request 2026-11-02).
    SYMPTOM — At 25 Hz the whole-mph readout flips between two numbers
      many times a second when the speed sits near a rounding point
      (e.g. 42.5 mph), which is hard to read.
    FIX — speedDeadband(): the shown number changes only when the speed is
      more than 0.5 + SPEED_DEADBAND_MPH (0.3) from it — from 42 the
      display goes to 43 at 42.8 mph and back to 42 at 42.2 mph (a
      +/-0.3 mph hysteresis band around each rounding point, about three
      times the M9N's 0.05 m/s = 0.11 mph speed accuracy). A move of
      more than one step goes straight to the rounded value. Zero
      override: from 0 or to 0 (speed gate) is shown at once.
      Background: display hysteresis as described in the PICList thread
      "digital readout flicker" (1999); zero override after US 5,003,257
      (expired). No averaging, no persistence count (no added delay).
    Scope: display only — main speed view (mph). The avg / max views,
      distance, max/avg bookkeeping, the gates and the $ASPD speed sent to
      the 4.3" use the raw speed. New SPEED_DEADBAND_MPH,
      speedDeadband(), ui_update() s_int for view 0.
    Revert: restore v1.0.0-M9N-35 (v100.ino.bak).
```

## v1.0.0-M9N-35

```text
  NEO-M9N build of the 3.5" co-driver unit (request 2026-11-02). Separate
  sketch folder; starts as a 1:1 copy of altura_rally_neogps_crowpanel_M8_35
  v1.3.11-NeoGPS-35. Everything that is not the GPS layer is byte-for-byte
  v1.3.11: UI, themes, fonts, odometer bookkeeping, NVS keys, HOLD / RESET /
  REBOOT, the 4.3" link ($ASPD / $ADST). The M8 sketch is untouched.

  Sources: NEO-M9N-00B data sheet UBX-19014285 R08, NEO-M9N integration
  manual UBX-19014286 R10, u-blox M9 SPG 4.04 interface description
  UBX-21022436 R02, SPG 4.04 release note UBX-20036165 R02. Every key ID,
  message layout and default below was checked against those documents.

  CHANGE 1 — UBX binary input instead of NMEA (gpsTask()).
    The module is configured to send three UBX messages per navigation
    epoch on UART1 and no NMEA: UBX-NAV-PVT (0x01 0x07, 92 bytes),
    UBX-NAV-DOP (0x01 0x04, 18 bytes) and UBX-NAV-EOE (0x01 0x61, 4 bytes,
    "end of epoch" — sent after all other NAV messages of the epoch).
    ubxPoll() is a byte-wise UBX frame parser (sync, class, id, length,
    payload, Fletcher-8 checksum) that keeps the latest PVT / DOP of the
    epoch and returns true on EOE. ubxFillFix() then fills the NeoGPS
    gps_fix struct "fix" from the epoch, so the rally logic that follows
    (sanity gate, first fix, speed gate, DistanceMiles(), spike cap, avg /
    max, blackout counting, 4.3" link) is the v1.3.11 code unchanged:
      fix.valid.location = fixType 2 or 3 AND flags.gnssFixOK AND NOT
        flags3.invalidLlh (integration manual 3.1.7.3: "Fixes not marked
        valid should not be used");
      fix.location = lat / lon (1e-7 deg — the NeoGPS Location_t scale);
      speed = gSpeed (mm/s) -> knots x 1000 (NeoGPS spd), so speed_mph()
        is unchanged; altitude = hMSL (mm -> 0.01 m);
      satellites = numSV (NMEA GGA caps this at 12; NAV-PVT does not);
      time = hour / min / sec when valid.validTime; date when validDate;
      HDOP = NAV-DOP hDOP x 0.01 -> ubxHdop (double). rally.hdop is
        written from ubxHdop instead of fix.hdop (uint16 x 1000 cannot
        hold the 99.99 no-fix value); valid when the epoch had a NAV-DOP.
    NeoGPS stays in the build for Location_t / DistanceMiles() and the
    gps_fix struct; the NMEAGPS parser object is removed.
    GPS_CONFIGURED_HZ 25u; observedHz counts epochs (EOE) as before.
    Max speed: a speed must be held across THREE consecutive accepted
      fixes (was two on the M8 at 10 Hz; three at 25 Hz keeps the same
      80-120 ms glitch protection): candidate = min(this, prev, prev2).
    Distance: position-to-position DistanceMiles() every accepted fix,
      exactly as the M8 (user decision 2026-11-02: no wobble mitigation in
      this build).

  CHANGE 2 — Module configuration with UBX-CFG-VALSET (setup()).
    The M9 configuration interface replaces the legacy CFG-PRT / CFG-RATE /
    CFG-NAV5 / CFG-GNSS / CFG-MSG messages (deprecated on M9). All items are
    written to the RAM layer only and re-sent every boot, as on the M8.
    Boot: the module is at 38400 after a power-up (SPG 4.04 EXT default;
      9600 if it ever runs the ROM image), or at 115200 after an ESP32-only
      reset. gpsProbe() listens at 38400, 115200 and 9600 for NMEA ('$')
      or UBX (B5 62) traffic; CFG-UART1-BAUDRATE 115200 is sent at the
      rate found (and at all three if nothing was heard), then the ESP32
      UART moves to 115200. RX buffer 4096 bytes (25 Hz x 114 bytes =
      ~2.9 kB/s plus NMEA until it is switched off).
    Items (key, value):
      CFG-UART1-BAUDRATE      0x40520001 U4  115200
      CFG-UART1OUTPROT-NMEA   0x10740002 L   0   (NMEA off)
      CFG-UART1OUTPROT-UBX    0x10740001 L   1
      CFG-MSGOUT-UBX_NAV_PVT_UART1 0x20910007 U1 1 (every epoch)
      CFG-MSGOUT-UBX_NAV_DOP_UART1 0x20910039 U1 1
      CFG-MSGOUT-UBX_NAV_EOE_UART1 0x20910160 U1 1
      CFG-RATE-MEAS           0x30210001 U2  40  (ms -> 25 Hz; min 25)
      CFG-RATE-NAV            0x30210002 U2  1
      CFG-RATE-TIMEREF        0x20210003 E1  0   (UTC, as the M8 timeRef 1
                                                  = UTC on CFG-RATE)
      CFG-NAVSPG-DYNMODEL     0x20110021 E1  4   (AUTOMOT)
      CFG-NAVSPG-INFIL_MINELEV 0x201100a4 I1 10  (deg; M8 UBX FIX D)
      CFG-NAVSPG-OUTFIL_TACC  0x301100b4 U2  300 (m; M8 tAcc 300)
      CFG-MOT-GNSSSPEED_THRS  0x20250038 U1  40  (0.01 m/s -> 0.40 m/s;
                                                  M8 static hold 40 cm/s)
    M8 NAV5 values that are already M9 defaults and are not sent: fixMode
      AUTO, pDOP 25.0, pAcc 100 m, DGNSS timeout 60 s, static hold max
      distance 0.
    Constellations: GPS, SBAS, Galileo, BeiDou, QZSS, GLONASS are all ON
      by default (interface description Table 93). Writing CFG-SIGNAL-*
      resets the GNSS subsystem (and may be acknowledged but not applied
      if sent during start-up — release note 6.2), so the eight
      CFG-SIGNAL-*_ENA / signal keys are read back with UBX-CFG-VALGET
      and the enable VALSET is sent only if one of them is off (then
      ACK + 0.5 s wait as the interface description asks).
    Each VALSET waits for UBX-ACK-ACK / NAK (1 s); results on Serial.
    Note: the antenna in use (Waveshare "GPS External Antenna D") lists
      GPS L1 / Galileo E1 / BeiDou B1I but no GLONASS band, so few or no
      GLONASS satellites are expected. GLONASS is still enabled.

  CHANGE 3 — Boot diagnostics (ALTURA_GPS_DIAG): the baud probe, each
    VALSET result, UBX-MON-VER (sw / hw / extensions — expect
    "EXT CORE 4.04", "FWVER=SPG 4.04", "PROTVER=32.01"), and a VALGET
    readback of CFG-RATE-MEAS, CFG-NAVSPG-DYNMODEL, CFG-MOT-GNSSSPEED_THRS
    and the six constellation enables.

  CHANGE 4 — UI tick 40 ms (was 100 ms): ui_update() copies rally.* to
    the screen 25 times a second, to be measured against the flush
    diagnostic ("[FLUSH] 5 s: ... busy B ms (Q %)"). Walk back to 100 if
    the display cannot keep up (user decision 2026-11-02).

  Hardware: NEO-M9N module at 3.3 V on the GPIO_D header, module TX ->
    IO25, module RX -> IO32 (as the M8N). Backup battery on V_BCKP keeps
    orbit data (hot start ~2 s) but not this RAM-layer configuration.

  Scope: header, FIRMWARE_VERSION, GPS_CONFIGURED_HZ, includes / objects
    (NMEAGPS gps removed, UBX epoch state added), gpsTask() epoch loop
    head, the two rally.hdop lines, max-speed rule, ubxPoll() /
    ubxFillFix(), gpsProbe() (replaces gpsDiagProbe()), ubxSend() /
    ubxValSet*() / ubxValGet*() helpers, setup() GPS block (replaces the
    CFG-PRT / RATE / MSG / SBAS / NAV5 / GNSS block), setGPSBaud57600()
    removed, UI timer period.
  Revert: n/a — new sketch; the M8 sketch is the reference.

---- history inherited from altura_rally_neogps_crowpanel_M8_35 ----
```

## v1.3.11-NeoGPS-35

```text
  CHANGE 1 — Distance on the speed link, for the 4.3" Recce mode (4.3"
    v1.0.10-DD43; request 2026-10-31).
    After every $ASPD line the 3.5" also sends
      $ADST,<metres>*<XOR checksum hex>\r\n
    <metres> = linkDistMi x 1609.344, rounded, unsigned decimal (no padding).
    linkDistMi is a running distance in miles that gets exactly the
      increments TRIP gets (same speed / HDOP gates and spike cap, same
      DistanceMiles() step) but is never cleared or rolled over: it starts
      at 0 at power-up and the RESET buttons / factory reset do not touch
      it. The 4.3" keeps its own zero (its IO37 button) and copes with this
      count restarting when the 3.5" restarts.
    It is a separate sentence so a 4.3" without v1.0.10 keeps working (its
      parser ignores lines that do not start with "$ASPD,").
    Sent from gpsTask, which is the only writer and reader of linkDistMi
      (no mutex). Both the location and no-location paths send it, so the
      4.3" keeps receiving it during GPS blackouts. Line length <= 21 bytes;
      with $ASPD about 40 bytes per fix, ~400 bytes/s at 10 Hz on the
      115200 link (and on the USB Serial Monitor, which shares UART0).
    Scope: linkDistMi, distLinkSend(), gpsTask() accumulation and the two
      send sites (all under ALTURA_SPEED_LINK except the accumulation).
    Revert: restore v1.3.10 (v1310.ino.bak).
```

## v1.3.10-NeoGPS-35

```text
  CHANGE 1 — Sub-screen buttons standardised on Montserrat 24 (icon and
    text), like HOLD / MENU in v1.3.8 (request 2026-10-31). The icons are
    glyphs of the same font, so they grow with the text.
    - BACK on MENU, GPS LIVE DATA, CLOCK, THEME and FONT: 18 -> 24 px,
      "<return arrow> BACK" 76 -> 101 px wide in the unchanged 150 x 48
      button; arrow 19 x 12 -> 25 x 16 px.
    - CONFIRM on CLOCK, THEME and FONT: 16 -> 24 px, "<check> CONFIRM"
      100 -> 151 px wide; button 153 x 48 at x 162 -> 180 x 48 at x 135
      (right edge 315 unchanged, 6 px gap to BACK as before; screen titles
      end at about x 90).
    - RESET / REBOOT screen: CANCEL becomes "<return arrow> BACK" in the
      usual top-right place (321, 5, 150 x 48), same action
      (cancel_freset_cb: back to the menu). REBOOT and F RESET take the
      bottom row as 215 x 59 buttons at x 15 and x 250, y 224 (were
      140 x 59 at x 170 / 325; CANCEL was at x 15), 24 px: "<refresh>
      REBOOT" 137 px, "<warning> F RESET" 134 px.
    - Confirmation pop-up: panel 400 x 210 at x 40 -> 440 x 210 at x 20;
      title / message width 396 -> 436; CANCEL / CONFIRM 170 x 55 at
      x 18 / 208 -> 200 x 55 at x 12 / 224, 24 px ("<close> CANCEL"
      125 px, "<warning> CONFIRM" 154 px, "<refresh> CONFIRM" 151 px).
    Not changed: CLOCK +/- (48 px symbols), menu tiles, main-screen
      buttons, list rows, titles and texts.
    Scope: buildMenuUI(), buildGpsUI(), buildClockUI(), buildThemeUI(),
      buildFontUI(), buildFResetUI() button sizes / positions / label fonts.
    Revert: restore v1.3.9 (v139.ino.bak).
```

## v1.3.9-NeoGPS-35

```text
  CHANGE 1 — Confirmation pop-up for F RESET and REBOOT (request 2026-10-31).
    SYMPTOM — Since v1.3.6 the RESET / REBOOT screen acted on one tap: F RESET
      erased everything and REBOOT started its countdown straight away. The
      v1.3.5 FACTORY RESET screen had been the "are you sure" step.
    FIX — Both buttons now open a pop-up over the RESET / REBOOT screen:
      a dimmed full-screen backdrop (black, 50 %; it takes every tap, so
      nothing behind it can be pressed) holding a 400 x 210 panel (theme
      background, 2 px theme-colour border) with a title, a message and
      two 170 x 55 buttons:
      - F RESET -> title "F RESET", "All saved data will be erased.\nThis
        cannot be undone.", CANCEL / <warning> CONFIRM (dark red). CONFIRM
        closes the pop-up and runs the factory reset as before
        (confirm_freset_cb: RESET COMPLETE, then the main screen).
      - REBOOT -> title "REBOOT", "Restart the unit now?", CANCEL /
        <refresh> CONFIRM (theme colours). CONFIRM starts the 5 s countdown
        inside the pop-up: the message becomes "REBOOTING IN 5" (Montserrat
        22), then 4, 3, 2, 1, and the unit restarts (ESP.restart(), nothing
        saved first, as in v1.3.7). The CONFIRM button is hidden while
        counting; CANCEL stays.
      CANCEL closes the pop-up (and stops a running countdown) and leaves
      you on the RESET / REBOOT screen. Leaving the screen by any route
      stops the countdown and closes the pop-up (freset_unload_cb).
    The countdown text moved from lblFresetStatus (v1.3.7) to the pop-up;
      lblFresetStatus still shows RESET COMPLETE.
    Scope: new frPop* objects, POP_* modes, showFresetPopup(),
      hideFresetPopup(), ask_freset_cb(), pop_cancel_cb(),
      pop_reboot_confirm_cb(); reboot_freset_cb() opens the pop-up (was:
      started the countdown); reboot_tick_cb() / stopRebootCountdown()
      use the pop-up message; confirm_freset_cb() closes the pop-up first;
      freset_unload_cb() also closes it; btnFresetConfirm calls
      ask_freset_cb (was confirm_freset_cb); buildFResetUI() builds the
      pop-up; applyTheme() colours it.
    Revert: restore v1.3.8 (v138.ino.bak).
```

## v1.3.8-NeoGPS-35

```text
  Main-screen readability (request 2026-10-31).

  CHANGE 1 — Unit label above the speed digits; larger speed digits.
    SYMPTOM — The digits and "mph" / "avg" / "max" were centred as one
      flex row, so the unit slid sideways with every speed change in the
      variable-width fonts (Montserrat, DIN 1451, DSEG14) and whenever the
      digit count changed.
    FIX (unit) — lblSpeedUnit ("mph" / "avg" / "max", same three texts)
      Montserrat 18 -> 16 (same as GPS: / SAT: / HDOP:), centred at x 240,
      fixed: label box y 53 (ink of "mph" about y 56-71, just under the
      clock pill, which ends at y 53). pad_bottom 8 removed (it only
      aligned the unit to the digit baseline in the old flex row).
    FIX (digits) — 8 new digit-only speed fonts spd35_<family>.c (space,
      '-', 0-9; lv_font_conv --bpp 2 --no-compress, same TTFs as the 64 px
      fonts), sized so the '8' is 62-63 px tall in every family:
        Montserrat 86 px (was 47 px digits at 64), B612 81 (50),
        DIN 1451 86 (46), DSEG14 63 (64), DSEG7 63 (62), LCD14 79 (51),
        Segment7 81 (50), Share Tech Mono 90 (45).
      applyFont() uses them for lblSpeed (was FONT_*_64 / montserrat_64;
      those fonts and macros are kept but no longer used for the speed).
      placeSpeed35() puts the top of the '8' at y 75 for every font
      (4 px under the unit text); the digits end at about y 137-138.
      centreSpeed35() centres a box of digit count x widest digit on
      x 240 with the digits right-aligned in it (same rule as the 4.3"):
      the number moves only when the digit count changes. Called after
      every speed text change and from placeSpeed35().
      Widest case, 3 digits in Montserrat: 173 px (x ~154-326), clear of
      the GPS / SAT lights (x <= 75) and HDOP (x >= 356).
    speedCont (tap: mph -> avg -> max) — flex row removed; 300 x 80 at
      y 48 -> 300 x 93 at y 48 (bottom y 141, so it never covers the
      TRIP header, which toggles RECCE); not scrollable. Children are
      placed by absolute positions relative to it.
    Unchanged: TOTAL / TRIP, lights, clock pill, HOLD behaviour, the
      AVG / MAX values and the tap cycle.
    Scope: new spd35_*.c fonts and LV_FONT_DECLAREs, SPD35_* constants,
      placeSpeed35(), centreSpeed35(), applyFont() speed font,
      buildMainUI() speedCont / lblSpeedUnit, ui_update() re-centre.
    Revert: restore v1.3.7 (v137.ino.bak); the spd35_*.c files can stay.

  CHANGE 2 — HOLD and MENU labels Montserrat 18 -> 24 (icon and text grow
    together; the icons are glyphs of the same font). Widths in the
    unchanged 150 x 48 buttons: "<pause> HOLD" 101 px, "<play> RES" 76 px,
    "<settings> MENU" 108 px; icons 21-24 px wide, 22-26 px tall.
    Scope: buildMainUI() lblHold / lblMenu font.
    Revert: &lv_font_montserrat_18 on both.

  CHANGE 3 — RESET button labels Montserrat 24 -> 40: "RESET" 131 px wide
    (was 78), line height 44 px, in the unchanged 225 x 67 buttons. The
    press-and-hold fill is unaffected.
    Scope: buildMainUI() lblCO / lblClearInt font.
    Revert: &lv_font_montserrat_24 on both.
```

## v1.3.7-NeoGPS-35

```text
  CHANGE 1 — REBOOT counts down before restarting (request 2026-10-31).
    Tap REBOOT -> the status line under the text shows "REBOOTING IN 5",
      then 4, 3, 2, 1 at one-second steps; 5 s after the tap the unit
      restarts (ESP.restart(), as in v1.3.6). REBOOT_COUNTDOWN_S = 5.
    CANCEL during the countdown stops it and returns to the menu. Leaving
      scr_freset by any route stops it (LV_EVENT_SCREEN_UNLOAD_START on
      scr_freset), so a restart never happens from another screen.
      F RESET during the countdown stops it first, then factory-resets as
      before. A second REBOOT tap while counting is ignored.
    Nothing is saved before the restart (unchanged from v1.3.6).
    Scope: new REBOOT_COUNTDOWN_S, rebootTimer, rebootCountdown,
      stopRebootCountdown(), reboot_tick_cb(), freset_unload_cb();
      reboot_freset_cb() starts the countdown instead of restarting;
      confirm_freset_cb() stops it first; buildFResetUI() registers
      freset_unload_cb and its header comment.
    Revert: restore v1.3.6 reboot_freset_cb() (ESP.restart() on the tap)
      and remove the items above.

  CHANGE 2 — Menu tile caption "F RESET" -> "F RST/RBT" (factory reset /
    reboot), one line. Montserrat 16 width 84 px; the tile's text area is
    about 90 px (132 px tile minus the default theme's 21 px side padding
    at LV_DPI_DEF 166). "F RESET / REBOOT" would be 152 px.
    Scope: buildMenuUI() capFreset text.
    Revert: capFreset text "F RESET".
```

## v1.3.6-NeoGPS-35

```text
  CHANGE 1 — The F RESET screen offers REBOOT as well as factory reset.
    REQUEST (2026-10-31) — One screen, three options: CANCEL, REBOOT and
      F RESET. REBOOT should act like pressing the board's reset button.
    UI — scr_freset:
      - title "FACTORY RESET" -> "RESET / REBOOT";
      - text "All saved data will be erased.\nThis cannot be undone." ->
        "REBOOT restarts the unit (like RST).\nF RESET erases all saved
        data.\nThis cannot be undone.";
      - three 140x59 buttons at y 224: CANCEL x 15 (was 180 wide at x 30),
        REBOOT x 170 (new; theme button colours, like CANCEL), F RESET
        x 325 (was "RESET", 180 wide at x 270; still dark red, same
        factory reset as before).
      The menu tile caption "F RESET" is unchanged.
    REBOOT — reboot_freset_cb() calls ESP.restart() on the tap, with no
      confirm step (each button acts on one tap). The whole boot runs again
      (setup(), GPS configuration, splash), as after the RST button.
      Like the RST button, nothing is saved first: TOTAL / TRIP / AVG / MAX
      come back as last saved to NVS (every 0.1 mi), and the GPS module
      stays powered. ESP.restart() is a software restart; the RST button
      is a hardware reset of the chip.
    Scope: lblFresetTitle and lblFresetWarning text, btnFresetCancel and
      btnFresetConfirm size / position / label, new btnFresetReboot,
      new reboot_freset_cb(), applyTheme() REBOOT button colours,
      buildFResetUI() header comment.
    Revert: restore v1.3.5 (v135.ino.bak).
```

## v1.3.5-NeoGPS-35

```text
  CHANGE 1 — ANTENNA row removed from the GPS LIVE DATA screen (reverts
    v1.3.2 CHANGE 3).
    SYMPTOM — The row read "OK, power on" with the antenna plugged in and
      with it unplugged, and kept switching between that and "---"
      (2026-10-31).
    ROOT CAUSE — (1) The NEO-M8N cannot sense its antenna. Its only antenna
      pin is ANT_ON (antenna power control; NEO-M8 data sheet, pin 14);
      there is no detect input, and open-circuit detection is off in this
      module's CFG-ANT (boot diagnostics: flags 0x001B, "open detect off").
      MON-HW aStatus only mirrored the supply setting.
      (2) "---" is shown when no MON-HW frame has arrived for 5 s, so the
      frames came less often than every 5 s, not every 1 s as intended.
      Most likely the CFG-MSG rate of 10 counted against a once-per-second
      event (one frame per 10 s); not confirmed in u-blox documentation.
    FIX — Removed everything listed in the v1.3.2 CHANGE 3 revert note:
      - setup(): the CFG-MSG that enabled MON-HW output (B5 62 06 01 03 00
        0A 09 0A 27 79) and its ACK wait;
      - gpsTask(): GnssSniffStream and ubxSniff(); NeoGPS reads GNSS
        directly again (gps.available(GNSS), as in v1.3.1);
      - monHw* state, antStatusName(), antPowerName();
      - GPS_ROW_ANT, the "ANTENNA:" header and the ui_update() antenna
        cell; GPS_NUM_ROWS 11u -> 10u;
      - ALTURA_GPS_DIAG: the MON-HW ACK lines, the CFG-ANT flags poll and
        the one-off MON-HW reading.
    NOTE — v1.3.2-v1.3.4 set MON-HW output in the GPS module's RAM only (no
      CFG-CFG save). The module can keep sending it until it is next
      powered off; an ESP32 reset or upload does not power-cycle it. NeoGPS
      skips the binary frames (see the v1.3.2 CHANGE 3 note on '$' bytes).
    Scope: as listed above. Rows LAT .. REJ SAN unchanged.
    Revert: restore v1.3.4 (v134.ino.bak).
```

## v1.3.4-NeoGPS-35

```text
  BUG FIX 1 — 80 MHz SPI scrambled the 3.5" display.
    SYMPTOM — With v1.3.3 the whole screen showed garbled horizontal
      streaks; only fragments of the UI were recognisable (photo
      2026-10-30).
    ROOT CAUSE — The ILI9488 / board wiring does not take an 80 MHz SPI
      clock (v1.3.3 CHANGE 1). 40 MHz is the next rate the ESP32 can make.
    FIX — Arduino/libraries/TFT_eSPI/User_Setup.h, ALTURA_PANEL_35 block:
      SPI_FREQUENCY 80000000 -> 40000000 (the rate v1.2.2-v1.3.2 actually
      ran at; their 55000000 setting rounded down to 40 MHz).
      No sketch code change; the v1.3.3 burst pixel writes (CHANGE 2),
      flush diagnostics (CHANGE 3) and LED glow off (CHANGE 4) are kept.
      The burst path sends the same bytes the old TFT_eSPI path sent.
    Revert: n/a (80 MHz does not work on this board).
```

## v1.3.3-NeoGPS-35

```text
  Display responsiveness (2026-10-30 review).

  CHANGE 1 — SPI clock 80 MHz (library file, not this sketch).
    FINDING — The ESP32 SPI clock is 80 MHz or 80 / n (40, 26.7, 20 ... MHz);
      for any lower request the Arduino core picks the nearest rate at or
      below it (esp32-hal-spi.c _spiFrequencyToClockDivWithSource). The
      v1.2.2 SPI_FREQUENCY 55000000 therefore ran the display at 40 MHz.
    FIX — Arduino/libraries/TFT_eSPI/User_Setup.h, ALTURA_PANEL_35 block:
      SPI_FREQUENCY 55000000 -> 80000000 (the only rate above 40 MHz).
      Backup: User_Setup.h.pre80.bak in the same folder. The 2.8" block is
      unchanged. The ILI9488 is already run far above its datasheet write
      clock at 40 MHz; watch for colour noise / garbled pixels.
    Revert: SPI_FREQUENCY 40000000 (what v1.2.2-v1.3.2 actually ran at).

  CHANGE 2 — Burst pixel writes (own display driver instead of lv_tft_espi).
    FINDING — TFT_eSPI's 18-bit (ILI9488) path converts and sends every
      pixel as three separate one-byte spi.transfer() calls, each a full
      start-and-wait SPI transaction (TFT_eSPI_ESP32.h, SPI_18BIT_DRIVER
      tft_Write_16): ~460 000 transactions for one full 480x320 screen,
      with the bus idle between them.
    FIX — alturaDisplayCreate() replaces lv_tft_espi_create() (same TFT_eSPI
      init: new TFT_eSPI(320, 480), begin(), setRotation(0); same rotation
      handling on LV_EVENT_RESOLUTION_CHANGED). Its flush, alturaFlushCb(),
      converts each block of up to 512 pixels to RGB666 bytes in a 4-byte
      aligned 1536-byte buffer — the same bytes tft_Write_16() sends — and
      writes them with SPIClass::writeBytes(), which the core sends in
      64-byte bursts. Pixels on screen are unchanged; only the transfer is
      different. The old TFT_eSPI path is kept behind alturaFastFlush
      (false = pushColors(), as lv_tft_espi did).
    Revert: lv_tft_espi_create(SCREEN_WIDTH, SCREEN_HEIGHT, draw_buf1,
      drawBufBytes) in setup(); remove the ALTURA display-driver block.

  CHANGE 3 — Flush timing diagnostics (ALTURA_FLUSH_DIAG, on).
    - Boot A/B: the splash screen is drawn twice in full, first with the
      old TFT_eSPI path, then with the burst path, and both times are
      printed: "[FLUSH] full screen ... old path X ms | burst path Y ms".
    - Every 5 s: "[FLUSH] 5 s: N flushes, P px, busy B ms (Q %)" — time the
      UI core spent sending pixels.
    Serial.begin() now also runs when only ALTURA_FLUSH_DIAG is defined.
    The 4.3" ignores these lines (it only accepts $ASPD).
    Revert: comment out #define ALTURA_FLUSH_DIAG.

  CHANGE 4 — LED glow off on the GPS, SAT and HDOP indicators.
    The LVGL default theme gives lv_led a white glow (shadow width
    LV_DPX(15), spread LV_DPX(5)), redrawn in software on every blink.
    shadow_width and shadow_spread set to 0 on ledGps, ledSats, ledHdop:
    flat coloured dots, smaller redraw area per blink.
    Revert: remove the two shadow lines after each LED's radius line.
```

## v1.3.2-NeoGPS-35

```text
  Three features from the RaliTripp-S comparison (2026-10-30).

  CHANGE 1 — Rally-time adjustment on the CLOCK screen.
    PURPOSE — Match the 3.5" clock to the official rally clock to the
      second (RaliTripp-S "Rally Time"), on top of the whole-hour UTC offset.
    UI — scr_clock re-laid out as two rows under the big clock:
      row 1 "UTC-5"  [-] [+]  (UTC offset, unchanged behaviour)
      row 2 "RALLY +0 s"  [-] [+]  (new, 1 s steps, hold to repeat,
      range -RALLY_ADJ_MAX_S..+RALLY_ADJ_MAX_S = -59..+59 s).
      Big clock y 91 -> 70; UTC label / buttons moved into row 1
      (buttons 120x59 at y 240 -> 110x60 at y 160).
      Both rows are staged like the UTC offset: the big clock previews the
      pending values, CONFIRM commits both (NVS "utc_offset", "rt_adj"),
      BACK discards both. CONFIRM shows dirty when either differs.
    The adjustment applies to every displayed time (main-screen clock pill
      and CLOCK screen): time of day = GPS UTC + offset h + adjust s, wrapped
      over midnight. GPS / odometer logic is not affected.
    Factory reset sets it to 0 (prefs.clear() removes "rt_adj").
    Scope: rallyAdjSec / pendingRallyAdjSec, lblRallyAdj, btnAdjMinus,
      btnAdjPlus, setRallyAdjLabel(), clockDirty(), adj_minus_cb(),
      adj_plus_cb(), open/confirm/back_clock_cb(), utc_minus/plus_cb() dirty
      check, confirm_freset_cb(), buildClockUI(), applyTheme(), ui_update()
      time string, setup() NVS restore.
    Revert: restore v1.3.1 (v131.ino.bak).

  CHANGE 2 — Power-loss behaviour and odometer rollover.
    (a) NVS save every 0.1 mi instead of every 1 mi (ODO_SAVE_INTERVAL_MI
        1.0 -> 0.1): a power cut now loses at most ~0.1 mi (528 ft) of
        TOTAL / TRIP. odo, trip, avg_spd and max_spd are still saved
        together (the v1.2.3 avg rebuild relies on that).
        Flash wear — 4 doubles per save (NVS skips unchanged values); the
        20 kB NVS partition is wear-levelled across its pages; at 10 saves
        per mile each 4 kB sector is erased roughly every few miles, so
        100 000-cycle flash lasts on the order of several hundred thousand
        miles (estimate).
        NOTE — the GPS UART interrupt is not IRAM-resident in this core
        (CONFIG_UART_ISR_IN_IRAM not set), so a flash sector erase (~45 ms)
        may drop part of one NMEA sentence. Distance is point-to-point
        between accepted fixes, so a dropped fix loses no distance; the
        4.3" link misses one line. This already happened every ~1 mi save
        cycle before; it is now ~10x as frequent.
    (b) Odometer rollover at 1000.00 mi (ODO_ROLLOVER_MI), RaliTripp-S
        style: TOTAL and TRIP run to 999.99 and continue from 0.00.
        Was: no runtime cap, and any stored value > 999.0 was wiped to 0
        at the next boot (review finding, 2026-10-29). The boot bounds
        check now accepts [0, 1000). On a TOTAL rollover avgDistBase is
        shifted by the same 1000 mi so AVG is continuous; after a reboot
        the v1.2.3 rebuild works from the rolled-over TOTAL (AVG value
        kept, earlier history weighted less). The NVS save trigger is
        wrap-aware (distance since last save + 1000 when TOTAL rolled).
    (c) Running-timer recovery — not applicable: this firmware has no
        stopwatch / stage timer yet. To be done with the timer feature.
    Scope: ODO_SAVE_INTERVAL_MI, new ODO_ROLLOVER_MI, gpsTask()
      accumulation, ui_update() save trigger, setup() bounds checks.
    Revert: ODO_SAVE_INTERVAL_MI (1.0); remove the rollover lines and the
      wrap-aware save trigger; restore the > 999.0 boot checks.

  CHANGE 3 — Antenna status on the GPS LIVE DATA screen (new last row
    "ANTENNA:", scroll down).
    - setup(): UBX-CFG-MSG enables UBX-MON-HW output every 10 navigation
      solutions (1 s at 10 Hz): B5 62 06 01 03 00 0A 09 0A, CK 0x27 0x79.
      Sent after the verified CFG-RATE; ACK printed with ALTURA_GPS_DIAG.
    - gpsTask(): NeoGPS now reads GNSS through GnssSniffStream, which
      passes every byte on unchanged and also feeds ubxSniff(). ubxSniff()
      checks UBX framing + Fletcher checksum and keeps MON-HW aStatus
      (payload byte 20) and aPower (byte 21). NMEA never contains 0xB5, so
      NMEA bytes cannot start a UBX frame. A '$' inside the UBX payload can
      start a false NMEA sentence in NeoGPS; it fails its checksum and the
      next real '$' restarts the parser.
    - Shown as "<status>, power <on/off/?>": status OK / SHORT / OPEN /
      UNKNOWN / INIT; "---" if no MON-HW has arrived for 5 s.
    - ALTURA_GPS_DIAG also prints the CFG-ANT supervisor flags (supply
      control / short detect / open detect) and a one-off MON-HW reading.
    NOTE — Short and open detection need the antenna supervisor circuit on
      the module board, and u-blox ships open-circuit detection disabled.
      Many inexpensive M8N boards report UNKNOWN or a constant OK. The boot
      diagnostics show which detections this module has enabled.
    Scope: GPS_ROW_ANT / GPS_NUM_ROWS, GPS_HEADERS, monHw* state,
      antStatusName(), antPowerName(), ubxSniff(), GnssSniffStream,
      gpsTask() read loop, ui_update() GPS table, setup() GNSS config.
    Revert: remove the CFG-MSG MON-HW send, GnssSniffStream / ubxSniff()
      (gps.available(GNSS)), the ANTENNA row and its diag lines.
```

## v1.3.1-NeoGPS-35

```text
  BUG FIX 1 — GPS stuck at 1 Hz instead of 10 Hz.
    SYMPTOM — After power cycles and resets the 3.5" processed one
      sentence-set per second ($ASPD at 1 line/s on the 4.3" link, also
      after an RST-only reset). Boot diagnostics showed CFG-GNSS accepted,
      so commands were reaching the module.
    ROOT CAUSE (most likely) — The boot diagnostics captured
      "$GPTXT,01,01,01,More than 100 frame errors, UART RX was disabled".
      The M8 turns its UART input off for the rest of a one-second window
      after more than 100 framing errors in that window; anything sent
      then is lost. Sources of framing errors on the module RX (IO32):
      HardwareSerial::end() (Arduino core 3.3.x) hands IO32 back to plain
      GPIO output (most likely held low — a continuous break), and before
      the GPS UART is opened IO32 is not driven at all. The 100 ms
      GNSS.end() / GNSS.begin(57600) gap in the 9600 -> 57600 switch comes
      300 ms before CFG-RATE, so the 10 Hz command was the most exposed;
      CFG-GNSS ~1.3 s later still landed. CFG-RATE was never ACK-checked,
      so the loss was silent.
    FIX —
      (a) IO32 (GPS_TX_PIN) driven high (UART idle level) at the very start
          of setup() and after every GNSS.end() in the diagnostic probe —
          new helper gpsTxIdleHigh().
      (b) The 9600 -> 57600 switch uses GNSS.updateBaudRate(57600) instead
          of GNSS.end() + GNSS.begin(57600): the TX pin stays attached.
      (c) After all GPS configuration: wait 1.1 s (outlasts any RX shut-off
          window), then re-send CFG-RATE 10 Hz and wait for ACK-ACK, up to
          3 attempts (1 s timeout each; a NAK stops the retries). Runs on
          every boot; adds ~1.2 s to boot when the first attempt is ACKed.
          The first CFG-RATE (right after the baud switch) is kept.
      ubxReadFrame() / ubxWaitAck() are now compiled in all builds (were
      ALTURA_GPS_DIAG only); gpsDiagProbe() stays diagnostics-only.
    NOT COVERED — IO32 is still undriven during the ESP32 ROM boot (before
      setup() runs); (c) re-sends anything lost then.
    Scope: setup() GPS block; gpsDiagProbe(); new gpsTxIdleHigh(); the
      ALTURA_GPS_DIAG #ifdef boundary around the UBX helpers.
    Revert: restore v1.3.0 (v130.ino.bak).

  CHANGE 1 — Boot diagnostics (ALTURA_GPS_DIAG): CFG-RATE result
    ("ACCEPTED (ACK) on attempt n" / "REJECTED (NAK)" / "no reply after n
    attempts") and a CFG-RATE readback (poll B5 62 06 08 00 00 0E 30 ->
    measRate, navRate, timeRef and the resulting Hz). "[GPS DIAG] done"
    now prints after these lines.
    Revert: remove the CFG-RATE diag block; restore "[GPS DIAG] done"
      after the CFG-GNSS readback.
```

## v1.3.0-NeoGPS-35

```text
  CHANGE 1 — Speed link to the 4.3" driver display (ALTURA_SPEED_LINK, on).
    PURPOSE — Feed current speed to a separate CrowPanel 4.3" (ESP32-S3)
      speedometer over a GX12 4-pin cable. One-way, always transmitting:
      the 3.5" behaves identically with or without the 4.3" connected
      (user decision, 2026-10-29). Detection / handshake is not possible on
      this board: the CH340 drives RXD0 (IO3) through R72 22R at all times.
    WIRING — 3.5" UART0 header J10 (GND, 3V3, TXD0/IO1, RXD0/IO3) →
      GX12: GND ↔ 4.3" GND; 3.5" TXD0 (IO1) → 4.3" UART1 J10 pin 1
      IO18_RXD1. 4.3" TX not connected (would contend with the CH340 on IO3).
      3V3 pins NOT joined — the 4.3" runs on its own USB-C or battery.
    PROTOCOL — UART0 (Serial), 115200 8N1, NMEA-style ASCII line:
        $ASPD,<mph>,<fix>*<CS>\r\n
      <mph>  current speed, 000.0–999.9, one decimal, zero-padded
             (rally.currentSpeed — same value as the 3.5" main readout,
             0.0 below the GPS_MIN_SPEED_MPH gate)
      <fix>  1 = valid location this fix, 0 = no location (mph sent as 000.0)
      <CS>   two uppercase hex digits, XOR of every character between
             '$' and '*' (NMEA rule)
      Examples: $ASPD,065.4,1*1E   $ASPD,000.0,0*18
      Rate: one line per GPS sentence-set (10 Hz at the configured rate).
      No line for ~1 s → receiver should show NO SIGNAL (GPS silent).
      The same UART also carries ROM boot text, ALTURA_GPS_DIAG output and
      ESP-IDF log lines; the receiver must accept only lines that start with
      "$ASPD," and pass the checksum.
    Scope: new ALTURA_SPEED_LINK switch + #error guard against
      ALTURA_GPS_UART0; speedLinkSend(); two calls in gpsTask() (no-location
      and valid-location paths); Serial.begin(115200) moved out of the
      ALTURA_GPS_DIAG block so it runs when either switch is defined.
      gpsTask reads rally.currentSpeed / rally.locValid without the mutex —
      gpsTask is their only writer.
    Revert: comment out #define ALTURA_SPEED_LINK (no frames sent; Serial is
      still started while ALTURA_GPS_DIAG is defined).
```

## v1.2.7-NeoGPS-35

```text
  CHANGE 1 — SBAS (WAAS) enable test via a second CFG-GNSS.
    ROOT CAUSE — v1.2.6 CFG-GNSS readback on hardware: SBAS block
      "off res 1 max 3 sig 0x01". CFG-SBAS (mode enabled, sent every boot)
      does not enable the SBAS GNSS block, so WAAS corrections are not in
      use. MON-VER does not list SBAS for this module, so support is unknown.
    FIX — After the accepted v1.2.5 4-block CFG-GNSS (GPS + QZSS,
      GLONASS/BeiDou off), a 5-block CFG-GNSS repeats those four blocks
      and adds SBAS ON (1/3 ch, L1C/A). Sent as a separate message so that
      a NAK refuses only the SBAS attempt: the GPS + QZSS set from the first
      message stays in force. Payload 44 bytes; Fletcher-8 CK_A 0x22,
      CK_B 0xBD. 100 ms gap before it when diagnostics are off.
      ALTURA_GPS_DIAG prints its ACK/NAK; the v1.2.6 readback shows the
      resulting SBAS state.
    Scope: setup() GNSS configuration; new diag helper ubxWaitAck().
    Revert: delete the ubxCfgGnssGpsQzssSbas[] block and its diag block,
      and ubxWaitAck().
```

## v1.2.6-NeoGPS-35

```text
  CHANGE 1 — CFG-GNSS readback in the boot diagnostics (ALTURA_GPS_DIAG).
    PURPOSE — v1.2.5 showed ACK-ACK for the GPS + QZSS CFG-GNSS. An ACK
      confirms the message was accepted, not which systems are active.
      After MON-VER, the firmware polls UBX-CFG-GNSS (B5 62 06 3E 00 00,
      CK_A 0x44, CK_B 0xD2) and prints the header (HW channels, channels
      in use, block count) and each block: system, ON/off, resTrkCh,
      maxTrkCh, sigCfgMask.
    Scope: setup() diagnostic block only; nothing runs when
      ALTURA_GPS_DIAG is not defined. No runtime behaviour change.
    Revert: delete the CFG-GNSS readback block before "[GPS DIAG] done".
```

## v1.2.5-NeoGPS-35

```text
  CHANGE 1 — CFG-GNSS replaced: GPS + QZSS, GLONASS and BeiDou off.
    ROOT CAUSE — v1.2.4 boot diagnostics on hardware: MON-VER reports
      ROM CORE 3.01 (107888), FWVER=SPG 3.01, PROTVER=18.00, supported
      major GNSS "GPS;GLO;BDS" + "QZSS" — no GAL (and no SBAS/IMES entry).
      The v1.2.4 GPS+Galileo+SBAS+QZSS CFG-GNSS was answered ACK-NAK.
      Galileo is not available on this module; GLONASS (~1598–1606 MHz)
      and BeiDou B1I (1561.098 MHz) are outside the antenna passband
      (1575.42 MHz ±5 MHz).
    FIX — 4-block CFG-GNSS using only gnssIds the module lists:
      GPS on (8/16 ch), BeiDou off, QZSS on (0/3), GLONASS off.
      Galileo, IMES and SBAS blocks are omitted (not in the module's list);
      SBAS stays under the existing CFG-SBAS message (user decision,
      2026-10-29). Payload 36 bytes; Fletcher-8 CK_A 0x11, CK_B 0x04.
      Also a test of whether this clone accepts any constellation change;
      the ALTURA_GPS_DIAG ACK/NAK line reports it. If NAK, the module keeps
      its previous GNSS set and GPS is unaffected.
    Scope: setup() CFG-GNSS block and its two diagnostic result strings.
    Revert: restore the v1.2.4 7-block ubxCfgGnssGpsGal[] (CK 0x55 0x4F)
      and its result strings, or delete the CFG-GNSS block entirely.
  ALTURA_GPS_DIAG (firmware check) left enabled — user decision.
```

## v1.2.4-NeoGPS-35

```text
  CHANGE 1 — GNSS constellation set for the GPS-L1-only antenna.
    ROOT CAUSE — The NEO-M8N runs its default GPS + GLONASS (+SBAS/QZSS).
      The antenna (Bingfu, 1575.42 MHz ±5 MHz) does not pass GLONASS L1
      (~1598–1606 MHz), so the GLONASS channels add nothing. Galileo E1
      shares 1575.42 MHz with GPS L1 C/A.
    FIX — UBX-CFG-GNSS sent every boot after CFG-NAV5 (RAM only, not saved):
      GPS on (8/16 ch), SBAS on (1/3), Galileo on (4/8), BeiDou off,
      IMES off, QZSS on (0/3), GLONASS off. Two major GNSS, so the M8 10 Hz
      limit for two concurrent GNSS still holds. Frame layout follows the
      Betaflight ubloxGalileoInit frame (version 0, 32/32 channels,
      7 blocks); Fletcher-8 recomputed: CK_A 0x55, CK_B 0x4F (the
      routine reproduces Betaflight's own 0x55 0x47 for its variant).
      Galileo needs u-blox firmware 3.01+. Firmware that cannot do it
      replies UBX-ACK-NAK and keeps its previous GNSS set, so GPS keeps
      working.
    Scope: setup() only (new ubxCfgGnssGpsGal[] write after CFG-NAV5).
    Revert: delete the CFG-GNSS block in setup().

  CHANGE 2 — Boot-time GPS link diagnostics (ALTURA_GPS_DIAG, on by
    default in this build; prints to the Serial Monitor at 115200).
    PURPOSE — The module is not being heard on the 3.5" (GPIO_D header:
      module TX → IO25, module RX ← IO32). Reports, before the normal
      9600 → 57600 handshake: bytes/'$'/printable at 9600, 57600, 38400
      and 115200 (stops at the first clean NMEA rate) with a text sample;
      after configuration: bytes received at 57600, the CFG-GNSS ACK/NAK,
      and the UBX-MON-VER firmware/hardware/extension strings.
      Diagnostics only — no runtime behaviour depends on the results.
      Adds up to ~11 s of blank screen at boot while it runs (3 s
      Serial Monitor reattach wait + probes + ACK/MON-VER waits).
    Scope: setup() GPS block; new helpers gpsDiagProbe(), ubxReadFrame().
      Serial.begin(115200) only when ALTURA_GPS_DIAG is defined.
    Revert: comment out #define ALTURA_GPS_DIAG (production path is then
      identical to v1.2.3 plus CHANGE 1).
```

## v1.2.3-NeoGPS-35

```text
  GPS / odometer sweep fixes (items 1, 8 and 10 of the 2026-10-29 sweep).

  BUG FIX 1 — Average speed spike after every reboot.
    SYMPTOM — After a restart, AVG reads an absurd value (e.g. 50 mi on
      TOTAL → ~1.8 million mph on the first moving fix) and takes hours of
      driving to converge. The bad value can be saved to NVS ("avg_spd").
    ROOT CAUSE — v1.0.86-NeoGPS restores "odo" and "avg_spd" from NVS but
      not rally.movingTimeMs, the avg-speed denominator. After boot
      avgSpeed = totalTrip / movingTimeMs, with movingTimeMs starting at one
      100 ms fix interval.
    FIX — setup() rebuilds movingTimeMs from the restored values:
      movingTimeMs = totalTrip / avgSpeed (h) × 3 600 000. No new NVS key.
      If avg_spd is unusable (0, bounds-reset, or a rebuild that would not
      fit uint32_t) while totalTrip > 0, rally.avgDistBase = totalTrip and
      the average restarts from this boot's driving:
      avgSpeed = (totalTrip − avgDistBase) / movingHours. avgDistBase is
      RAM-only and cleared by clearOdo_cb() and confirm_freset_cb().
    Scope: RallyData (avgDistBase), setup() NVS restore, gpsTask() avg
      formula, clearOdo_cb(), confirm_freset_cb().
    Revert: remove the movingTimeMs rebuild block in setup(), the
      avgDistBase field and its two resets, and restore
      rally.avgSpeed = rally.totalTrip / movingHours.

  BUG FIX 2 — Max speed recorded single-fix glitches.
    ROOT CAUSE — rally.maxSpeed took any single gate-passing fix.
    FIX — maxSpeed only rises to a speed held across two consecutive
      accepted fixes: candidate = min(this fix, previous fix). The pair is
      broken (maxCandPrevMph = -1) by a blackout tick, the first-fix block,
      a speed-gate fail and a sanity-gate rejection.
    Scope: gpsTask() only (task-local maxCandPrevMph).
    Revert: restore the single-fix compare
      if (currentSpeedMph > rally.maxSpeed) rally.maxSpeed = currentSpeedMph;
      and remove maxCandPrevMph and its four resets.

  BUG FIX 3 — LLF counted invalid ticks, not blackout events.
    ROOT CAUSE — rally.lastLocFalse++ ran on every no-location fix, so one
      3 s loss at 10 Hz added 30.
    FIX — counted once on the valid → invalid transition (task-local
      inBlackout flag, cleared on the next valid-location fix). The
      pre-first-fix acquisition period counts as one event.
    Scope: gpsTask() only. NVS untouched (LLF is not persisted).
    Revert: restore the unconditional rally.lastLocFalse++ and remove
      inBlackout.
```

## v1.2.2-NeoGPS-35

```text
  Display / touch optimisation pass (items 1-3 and 5 of the 2026-10-29 review).

  CHANGE 1 — RESET buttons: style_clip_corner removed from makeClrBtn();
    makeClrFill() radius 0 → 8 (makeBtn radius). clip_corner forced every
    RESET repaint through an ARGB8888 layer plus lv_draw_mask_rect — the
    same path that exhausted the 64 kB LVGL pool in v1.0.0-NeoGPS-35. The
    fill always snaps to full width on press, so a radiused fill gives the
    identical rounded face without the layer.
    Revert: restore lv_obj_set_style_clip_corner(btn, true, 0) and fill radius 0.

  CHANGE 2 — Touch read period 33 ms → 20 ms via
    lv_timer_set_period(lv_indev_get_read_timer(indev), 20) in setup().
    Revert: remove that line.

  CHANGE 3 — lblClockBig written only while scr_clock is active;
    open_clock_cb() clears uiCacheSecond / uiCacheTimeStr so the big clock
    is current on the first tick after the screen opens.
    Revert: restore the unconditional lv_label_set_text(lblClockBig, ...) and
    remove the two cache resets from open_clock_cb().

  CHANGE 4 (TFT_eSPI User_Setup.h, ALTURA_PANEL_35 block only) —
    SPI_FREQUENCY 40 MHz → 55 MHz. Test value: if the panel shows colour
    noise, streaks or tearing, set it back to 40000000.
```

## v1.2.1-NeoGPS-35

```text
  CHANGE 1 — scr_gps scrolling responsiveness + scrollbar size.
    SYMPTOM — GPS LIVE DATA table slow to respond to touch-scroll; scrollbar
      barely visible.
    ROOT CAUSE — ui_update() rewrote all ten value cells and called
      lv_obj_invalidate(gpsTable) every 100 ms whether or not anything
      changed. lv_table_set_cell_value() also invalidates, so the full
      480x254 table (~70 ms per redraw over 18-bit SPI) was redrawn
      continuously, leaving few frames for the scroll. Harmless on the
      2.8" (1/4 the bytes per redraw), visible on the 3.5".
    FIX — gpsCellSet()/gpsCellFmt() write a cell only when its text
      changes (per-row cache); band user_data and the invalidate run only
      when the packed band word changes. lv_indev_set_scroll_limit 10 → 6 px.
      Shared scrollbar style (scr_gps, theme and font lists) width 4 → 10,
      pad_right 2 → 3, pad_top/bottom 4 → 5, radius 2 → 5.
    Revert: restore the direct lv_table_set_cell_value(_fmt) calls and the
      unconditional set_user_data + invalidate; remove the two helpers and
      caches; remove lv_indev_set_scroll_limit; restore scrollbar 4/2/4/4/2.

  CHANGE 2 — ALTURA_TOUCH_DIAG disabled (touch confirmed on v1.1.1). LLF row
    shows the blackout count again; clock pill no longer shows raw touch.
    Revert: uncomment #define ALTURA_TOUCH_DIAG.
```

## v1.2.0-NeoGPS-35

```text
  TYPOGRAPHY (port plan Phase 4) + CPU clock + instant transitions.

  CHANGE 1 — Font tiers _24/_42/_48 → _32/_56/_64 for all seven custom
    families; Montserrat chrome one step up (12→16, 14→18, 16→22, 18→24,
    36→48, splash version 8→12, font-picker Montserrat row 24→32); speed
    Montserrat default 48 → custom montserrat_64; distance/clock-big
    default → custom montserrat_56; splash wordmark 48 → montserrat_64;
    FA tile icons 36 → 48. fontPtr24() → fontPtr32(). Vestigial _12 tier
    and f12 removed (never applied to any widget). Clock pill pinned to
    Segment7 32 whose ':' glyph is sourced from DSEG7 (lv_font_conv
    multi-font range: Segment7 0x20-0x39,0x3B-0x7E + DSEG7 0x3A) — the
    two-dot colon the v1.0.67 hand edit provided at 24 px; "00:00:00" =
    6×18.75 + 2×6.4 = 125 px in the 156 px pill; pad_top 14 → 10
    ((48-28)/2, line_height 28).
    New files (26): b612/din1451/dseg14/dseg7/lcd14/segment7/sharetechmono
    _32/_56/_64, montserrat_56/_64, fa_clock_48, fa_circle_half_48,
    fa_font_48 — lv_font_conv 1.5.3, --bpp 2 --no-compress, range 0x20-0x7F,
    from the TTFs in "Altura Fonts" + LVGL's Montserrat-Medium.ttf and
    FontAwesome5 (v9.2.2 tag). Largest glyph index 42,175 < 65,535, so
    LV_FONT_FMT_TXT_LARGE stays 0. Old _24/_42/_48 and fa_*_36 files moved
    to the sketch's _unused_28_fonts/ (not compiled).
    lv_conf.h: LV_FONT_MONTSERRAT_22 and _32 → 1; sentinels
    LV_FONT_{B612,DIN1451,DSEG14,DSEG7}_{32,56,64} → 1; LV_DPI_DEF 130 → 166.
    Revert: restore the _24/_42/_48 blocks, applyFont f48/f42, fontPtr24,
    the Montserrat literals and the lv_conf.h lines; move the old .c files back.

  CHANGE 2 — setCpuFrequencyMhz(160) → 240. On the 3.5" the RGB565→RGB666
    conversion TFT_eSPI performs per pixel for the ILI9488, plus 2x the
    pixels, is CPU-bound; 240 MHz costs ~5-17 mA against a ~90 mA backlight.
    APB stays 80 MHz (SPI/UART/LEDC unchanged). Revert: 160.

  CHANGE 3 — Instant screen transitions (ALTURA_INSTANT_TRANSITIONS, default
    on): all 17 lv_screen_load_anim() sites now use ALTURA_ANIM_LEFT/RIGHT/
    FADE and ALTURA_ANIM_SLIDE_MS/FADE_MS macros, which resolve to
    LV_SCR_LOAD_ANIM_NONE / 0 on the 3.5" (a 480x320 frame takes ~90 ms over
    18-bit SPI, so the 150 ms slide drew 1-2 torn frames). Comment the define
    out to restore the 2.8" MOVE_LEFT/MOVE_RIGHT/FADE_IN behaviour.
```

## v1.1.1-NeoGPS-35

```text
  CHANGE 1 — touch_read(): both axes inverted (180° rotation of the touch
    panel relative to the 2.8"). Observed on v1.1.0: pressing the bottom-
    right corner of the glass activated the top-left HOLD button, i.e. the
    XPT2046 is read correctly (V2.2 pins CS=12 / DOUT=33 confirmed) but the
    panel's X and Y both run the opposite way. map() input limits swapped:
      x: map(p.y, 240, 3800, 0, 319) → map(p.y, 3800, 240, 0, 319)
      y: map(p.x, 3700, 200, 0, 479) → map(p.x, 200, 3700, 0, 479)
    The end-point values remain the 2.8"/CYD placeholders; fine-tune from
    corner readings (ALTURA_TOUCH_DIAG pill) in a follow-up if edges are off.
    Revert: restore the two previous map() lines.
```

## v1.1.0-NeoGPS-35

```text
  LAYOUT SCALE PASS (port plan Phase 3). Geometry only — fonts unchanged
  (Phase 4). Rule: x and widths x1.5 (320→480), y and heights x1.333
  (240→320), rounded to whole pixels; full-width elements become 480;
  list/table viewports become 480x254 at y=66.

  CHANGE 1 — Every lv_obj_set_pos / lv_obj_set_size / makeBtn / makeTile /
    makeClrBtn / makeClrFill / column-width / tile-constant call in
    buildMainUI, buildMenuUI, buildGpsUI, buildClockUI, buildThemeUI,
    buildFontUI, buildFResetUI and buildSplashUI, plus CLR_BTN_W 150→225
    (the two loop() Dual Button mirrors use the macro), button radius
    6→8, tile radius 10→14, clock pill radius 11→15 and pad_top 8→14
    ((48-20)/2 for Segment7 24), HDOP group re-centred under MENU
    (centre 396). Splash loon drawn from the same PROGMEM bitmap with
    lv_image_set_scale(384) (1.5x) about a top-left pivot — no new asset.
    Each changed line carries a "v1.1.0-NeoGPS-35 CHANGE 1" tag; the full
    before/after table is in the port plan, section E.
    Revert: restore every tagged line to its v1.0.88 value.

  CHANGE 2 — ALTURA_TOUCH_DIAG extended: while pressed, the main-screen
    clock pill shows the raw XPT2046 "x y" (touch_read() clears the raw
    values on release). Lets the map() limits be measured at the four
    corners before any touch target works. Removed in v1.1.1 with the
    calibrated constants.
```

## v1.0.0-NeoGPS-35

```text
  HARDWARE PORT — Phase 1 bring-up. Forked byte-for-byte from
  altura_rally_neogps_crowpanel_M8.ino v1.0.88-NeoGPS (CrowPanel 2.8",
  DIS04028H) to the Elecrow CrowPanel ESP32 3.5" HMI (DIS05035H, board
  V2.2, ESP32-WROVER-B, QD354801 panel, ILI9488 320x480 native, XPT2046).
  The 2.8" sketch folder is NOT modified. The 320x240 UI layout is carried
  over unscaled (renders in the top-left of the 480x320 canvas) so that
  driver, rotation, touch bus, backlight, GPS UART and heap are proven
  before any geometry or font changes (Phase 3/4 of the port plan).

  Sources for every pin below: CrowPanel ESP32 Display-3.5-V2.2-20240704
  schematic (Elecrow), QD354801 LCD module spec v1.1, board silkscreen.

  CHANGE 1 — SCREEN_WIDTH/SCREEN_HEIGHT 240/320 → 320/480.
    QD354801 is 320(H) x 480(V) portrait-native (ILI9488). As on the 2.8",
    portrait dims are passed to lv_tft_espi_create() and
    lv_display_set_rotation(LV_DISPLAY_ROTATION_90) yields a 480x320 UI;
    the installed LVGL lv_tft_espi driver maps that to TFT_eSPI
    setRotation(1) (hardware MADCTL rotation, no software rotate).
    DRAW_BUF_SIZE formula unchanged → 320*480/5*2 = 61,440 B per buffer.
    Revert: restore 240 / 320.

  CHANGE 2 — GPS UART pins selectable: ALTURA_GPS_UART0 → 3 / 1, else 25 / 32.
    GPIO16/17 are not routed on the 3.5" board (ESP32-WROVER-B pins 27/28
    carry no net; on a WROVER they are consumed by PSRAM). The header the
    2.8" firmware used for UART2 is, on the 3.5" V2.2, the silkscreen
    "UART0" header: IO3_RXD / IO1_TXD / 3V3 / GND. HardwareSerial GNSS(2)
    is kept — the ESP32 GPIO matrix routes U2RXD/U2TXD to any pin, so no
    peripheral change and no clash with the Arduino Serial object (this
    sketch never opens Serial). HARDWARE NOTE — the CH340C USB bridge TXD
    drives the same IO3 net through R72 22 Ω; unplug the GPS to flash over
    USB, and once GNSS.begin() claims GPIO1 the ESP32 panic handler's
    UART0 output no longer reaches the USB bridge (observed during Phase 1:
    only "rst:0xc (SW_CPU_RESET)" and UBX bytes were visible).
    The alternative GPIO_D header (IO25 RX / IO32 TX, 1 kΩ series) keeps
    UART0 on USB for the Serial Monitor and backtraces; the Dual Button
    unit then moves to the I2C header (DUAL_BTN_A/B_PIN 21/22). Default in
    this version: GPIO_D (ALTURA_GPS_UART0 commented out) for bring-up
    diagnostics. Revert: restore GPS_RX_PIN 16 / GPS_TX_PIN 17 and the
    unconditional DUAL_BTN_A_PIN 25 / DUAL_BTN_B_PIN 32.

  CHANGE 3 — TOUCH_CS 33 → 12, TOUCH_MISO 12 → 33.
    V2.2 schematic: XPT2046 CS = IO12_TP_CS, DOUT = IO33_TFT_SDO/TP_OUT.
    (V2.0 boards keep the 2.8" assignment, CS=33 / DOUT=12.) TOUCH_MOSI 13
    and TOUCH_CLK 14 unchanged. The LCD's own SDO is unrouted on this
    board, so TFT_MISO in User_Setup.h is set to 33 only so the shared
    HSPI bus has one MISO line; TFT reads are unsupported and unused.
    Revert: restore 33 / 12.

  CHANGE 4 — touch_read(): map() output ranges 0..239 / 0..319 →
    0..319 / 0..479 (portrait-native extents of the new panel). Raw ADC
    input ranges (240..3800, 3700..200) are the 2.8"/CYD values and are
    PLACEHOLDERS until Phase 2 calibration; axis swap/mirror likewise.
    Revert: restore 239 / 319.

  CHANGE 5 — Touch calibration diagnostic (Phase 1/2 only).
    #define ALTURA_TOUCH_DIAG (default ON in this version) stores the last
    raw XPT2046 reading in touchDiagRawX/Y inside touch_read() and, while
    scr_gps is active, writes "raw X,Y" into the LLF row value cell
    instead of the LLF count. Every other screen and field is unaffected.
    This block is removed in v1.0.1-NeoGPS-35 once the map() constants are
    measured. Revert: delete the #define, the two statics, the two
    assignments in touch_read(), and the #ifdef block in ui_update().

  CHANGE 6 — Draw buffer allocation fallback.
    setup() previously called esp_restart() if either DMA buffer failed to
    allocate. With 2 x 61,440 B now requested, a failure falls back to
    1/10-screen buffers (2 x 30,720 B, the 2.8" size) and only restarts if
    that also fails. New static drawBufBytes carries the actual size to
    lv_tft_espi_create() / lv_display_set_buffers().
    Revert: remove the fallback branch and drawBufBytes; restore the
    DRAW_BUF_SIZE literals at both call sites.

  CHANGE 7 — FIRMWARE_VERSION "v1.0.88-NeoGPS" → "v1.0.0-NeoGPS-35";
    file header renamed. Version string suffix "-35" identifies the panel.

  NOT CHANGED — TFT_BL 27 and
    the active-high 2N7002 backlight switch are identical. All layout
    coordinates, fonts, GPS pipeline, UBX init, NVS keys, themes and
    behaviour are byte-for-byte v1.0.88-NeoGPS.

  CHANGE 8 — lv_conf.h (shared, Arduino/libraries/lv_conf.h):
    LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN → LV_STDLIB_CLIB.
    SYMPTOM — Boot loop: splash renders, main screen begins to fade in,
    then "Guru Meditation Error: Core 1 panic'ed (StoreProhibited)",
    EXCVADDR 0x00000000, rst:0xc (SW_CPU_RESET), every ~5 s.
    BACKTRACE (symbolized from the .map) — lv_timer_handler →
    lv_display_refr_timer → lv_obj_redraw → lv_draw_mask_rect →
    lv_draw_dispatch → lv_draw_sw_blend_image_to_rgb888 →
    lv_draw_sw_mask_rect → lv_memset(NULL). lv_draw_sw_mask_rect() does
    mask_buf = lv_malloc(area_w) (≈150 B) and memsets it unchecked; the
    NULL means LVGL's allocator pool was empty.
    ROOT CAUSE — The Arduino LVGL library is now 9.6.0 (Library Manager
    replaced 9.2.2 on 2026-10-29; PlatformIO still pins 9.2.2). 9.6
    renders clip_corner objects (btnClearOdo / btnClearInt, v1.0.57) via
    ARGB8888 layers taken from lv_malloc(); together with all eight
    screens' widget memory the fixed 64 kB LV_MEM_SIZE pool is exhausted
    the first time scr_main is drawn. Not panel-specific: the 2.8" sketch
    will do the same when rebuilt on 9.6.
    FIX — LVGL allocations go to the ESP32 system heap (malloc), freeing
    the 64 kB static pool and letting layer buffers use the ~290 kB heap.
    Standard LVGL configuration for ESP32; LV_MEM_SIZE becomes unused.
    Previous lv_conf.h saved as lv_conf.h.pre35.bak.
    Revert: restore LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN in lv_conf.h.

  BUILD — Arduino IDE: TFT_eSPI User_Setup.h must have ALTURA_PANEL_35
    defined (ILI9488_DRIVER, 320x480, TFT_MISO 33, TOUCH_CS 12). Board:
    ESP32 Wrover Module (or ESP32 Dev Module), partition Huge APP (3MB
    No OTA). lv_conf.h: CHANGE 8 above (LV_USE_STDLIB_MALLOC CLIB).
    Arduino LVGL 9.6.0; fonts generated for 9.2 still compile (the
    static_bitmap field is simply left zero).

------------------------------------------------------------
Inherited changelog from altura_rally_neogps_crowpanel_M8.ino follows.
------------------------------------------------------------
altura_rally_neogps.ino — Altura Rally Computer  v1.0.88-NeoGPS
```

## v1.0.88-NeoGPS

```text
  CHANGE 1 — Dual Button unit GPIO pins corrected: 21/22 → 25/32.

    SYMPTOM — Physical blue/red button presses produced no RESET button
    color change and no clear action. Touchscreen RESET behavior normal.

    ROOT CAUSE — v1.0.87 CHANGE 2 carried the M9V pin assignments
    (GPIO21/22) over unmodified. On this CrowPanel the Dual Button unit
    is wired to the GPIO_D connector, which exposes GPIO25 and GPIO32
    (confirmed by hardware inspection). The polling block therefore read
    unconnected GPIO21/22 and never saw a press edge.

    FIX — DUAL_BTN_A_PIN 21 → 25 (blue, TOTAL); DUAL_BTN_B_PIN 22 → 32
    (red, TRIP). Both pins are unused elsewhere in this firmware and are
    ordinary input-capable GPIOs (25 = DAC1, 32 = ADC1; neither is
    input-only or a strapping pin). No logic changes — debounce, edge
    detection, and press/release actions are untouched.

    NOTE — The A↔25 / B↔32 mapping assumes the blue button's signal line
    lands on GPIO25. If testing shows blue clears TRIP instead of TOTAL,
    swap the two pin numbers — no other change needed.

    CHANGED LOCATIONS —
      • #define DUAL_BTN_A_PIN / DUAL_BTN_B_PIN
      • #define FIRMWARE_VERSION

    REVERT — Restore DUAL_BTN_A_PIN 21 and DUAL_BTN_B_PIN 22; restore
    FIRMWARE_VERSION "v1.0.87-NeoGPS".
```

## v1.0.87-NeoGPS

```text
  Four change groups bringing the M8 to full behavioral parity with the
  M9V branch (v2.1.6-M9V fonts, v2.1.7-M9V labels, v2.1.8-M9V dual button,
  plus immediate-clear TOTAL semantics).

  CHANGE 1 — CLR TOTAL: immediate clear on press (M9V parity).

    SUMMARY — TOTAL previously required a 1-second hold: press started
    clrOdoFillTimer, the fill animated 0xCC8800 → 0xCC2200 over 20 × 50 ms
    ticks, clearOdo_cb fired at completion, and release scheduled a 100 ms
    grace timer (v1.0.82 CHANGE 3 / L-4) for XPT2046 glitch resilience.
    TOTAL now clears immediately on press, identical to TRIP and identical
    to the M9V branch: press snaps the fill to full width at 0xCC2200,
    shows it, and calls clearOdo_cb(e); release collapses and hides it.

    RETAINED DORMANT (byte-for-byte M9V parity) — clrOdoGrace_cb,
    clrOdoGraceTimer, clrOdoFill_timer_cb, clrIntFill_timer_cb, and both
    lv_timer_create calls in buildMainUI (created paused, never resumed).
    clrOdoGrace_cb becomes a defined-but-never-called static function;
    this mirrors the M9V's current state exactly and is harmless.

    CHANGED LOCATIONS —
      • clrOdoPress_cb — body replaced (snap-to-full + immediate clear);
        signature (lv_event_t *) → (lv_event_t *e)
      • clrOdoRelease_cb — body replaced (pause, zero tick, collapse, hide;
        grace timer no longer scheduled)

    REVERT — Restore the v1.0.86 clrOdoPress_cb body (grace-timer resume
    branch + fresh-press reset/start with lv_timer_reset/lv_timer_resume)
    and clrOdoRelease_cb body (pause + one-shot clrOdoGraceTimer create
    via lv_timer_create(clrOdoGrace_cb, 100, NULL) with repeat_count 1).

  CHANGE 2 — M5Stack Dual Button unit support (ported from M9V v2.1.8).

    SUMMARY — Physical blue button (A/GPIO21) clears TOTAL; physical red
    button (B/GPIO22) clears TRIP. Each mirrors its on-screen RESET
    button's press/release behavior exactly.

    HARDWARE — The unit's HY-2.0 connector exposes two output lines with
    on-board resistor networks (10 kΩ to VCC, 20 kΩ to GND per button).
    Pressing a button pulls its line LOW (active-low). No I2C; plain GPIO.
    Pin conflict check (CrowPanel M8 build): backlight = GPIO27 (TFT_BL),
    GPS UART2 = GPIO16/17, touch HSPI = GPIO12/13/14/33. GPIO21 and
    GPIO22 are unused — free for the Dual Button unit.

    DEBOUNCE — 20 ms software debounce per button. Edge detection on the
    stable state: falling edge (HIGH→LOW) triggers press action; rising
    edge (LOW→HIGH) triggers release action.

    PRESS ACTION (mirrors clrOdoPress_cb / clrIntPress_cb exactly):
      • Snaps fill overlay to full width (CLR_BTN_W) at red 0xCC2200.
      • Shows fill (clears LV_OBJ_FLAG_HIDDEN).
      • Sets clrOdoFillTick / clrIntFillTick to CLR_FILL_TICKS.
      • Calls clearOdo_cb(nullptr) / clearInt_cb(nullptr).

    RELEASE ACTION (mirrors clrOdoRelease_cb / clrIntRelease_cb exactly):
      • Pauses fill timer if running.
      • Resets fill tick to 0.
      • Collapses fill width to 0 and hides it.

    CHANGED LOCATIONS —
      • #define DUAL_BTN_A_PIN / DUAL_BTN_B_PIN (after TOUCH_CLK)
      • setup() — two pinMode calls before lv_refr_now(NULL)
      • loop() — dual-button polling block after esp_task_wdt_reset()
      • Stale "GPIO 21" backlight comment corrected to GPIO 27 (TFT_BL);
        comment-only, no code change

    REVERT — Remove DUAL_BTN_A_PIN / DUAL_BTN_B_PIN defines; remove the
    two pinMode calls from setup(); remove the button polling block from
    loop(); restore the backlight comment.

  CHANGE 3 — TOTAL/TRIP clear button labels unified to "RESET"
    (M9V v2.1.7 parity).

    SUMMARY — "CLR TOTAL", "CLR TRIP", "CLR RECCE", and "CLR RECCE10"
    all become "RESET" so the buttons read identically in every interval
    display mode and match the M9V branch.

    CHANGED LOCATIONS (six lv_label_set_text sites) —
      • buildMainUI() — lblCO "CLR TOTAL" → "RESET"
      • buildMainUI() — lblClearInt "CLR TRIP" → "RESET"
      • toggleRecceMode_cb() — three branches → "RESET"
      • confirm_freset_cb() factory-reset path — "CLR TRIP" → "RESET"

    REVERT — Restore the six original strings.

  CHANGE 4 — Font tier migration _40 → _42 for distance readouts and
    lblClockBig (M9V v2.1.6 parity).

    SUMMARY — The "medium" readout size (TOTAL/TRIP distance spans and
    the large clock on scr_clock) moves from the 40 pt custom font set to
    the 42 pt set. All seven _42 .c files verified present, LVGL v9.2
    converter output (no .static_bitmap), bpp 2, ASCII coverage.

    DETAIL —
      1. Guarded families (B612, DIN1451, DSEG14, DSEG7): #ifdef sentinel
         LV_FONT_XXX_40 → LV_FONT_XXX_42; externs and FONT_XXX_40 macros
         → _42. The #else fallback for the 42 slot maps to
         &lv_font_montserrat_48 (M9V behavior).
      2. Unguarded families (LCD14, Segment7, ShareTechMono): externs and
         macros _40 → _42.
      3. applyFont(): f40 → f42 throughout; Montserrat default case maps
         f42 = &lv_font_montserrat_48 (M9V parity — Montserrat has no
         42 slot in use; the montserrat_42 lv_conf sentinel is vestigial).
      4. buildMainUI(): spanOdoNum / spanIntNum build-time fonts
         &lv_font_montserrat_40 → &lv_font_montserrat_48 (M9V parity).
    lv_conf.h requires NO changes — LV_FONT_XXX_42 sentinels already
    defined (v2.1.6-M9V entry). The _40 .c files become unreferenced and
    are stripped by the linker; they may remain in src/.

    CHANGED LOCATIONS —
      • Custom font extern/macro section (Fonts 1–7)
      • applyFont() — f40 variable, seven case assignments, default case,
        two span style sets, lblClockBig
      • buildMainUI() — two lv_style_set_text_font build-time fonts

    REVERT — Restore _40 sentinels/externs/macros; applyFont f42 → f40
    with default &lv_font_montserrat_40; buildMainUI span fonts back to
    &lv_font_montserrat_40. The _42 .c files may remain in src/.

  REVERT (whole version) — Apply all four per-change reverts above and
  restore FIRMWARE_VERSION "v1.0.86-NeoGPS".
```

## v1.0.86-NeoGPS

```text
  CHANGE 1 — avgSpeed and maxSpeed persisted to NVS.

    SYMPTOM — On hard power loss, avgSpeed and maxSpeed zeroed out.
    Both existed in RAM only; no NVS save or restore path existed.

    ROOT CAUSE — prefs.putDouble("avg_spd" / "max_spd") was absent
    from the periodic ODO save block and from clearOdo_cb().
    prefs.getDouble() for both was absent from setup().

    FIX —
      1. ui_update(): avgSpeed and maxSpeed read under the existing
         ODO_SAVE_INTERVAL_MI mutex and written to NVS alongside
         totalTrip and intervalTrip.
      2. clearOdo_cb(): prefs.putDouble("avg_spd", 0.0) and
         prefs.putDouble("max_spd", 0.0) added after the existing
         prefs.putDouble("odo", 0.0) — CLR TOTAL is the only manual
         clear path; CLR TRIP does not touch these values.
      3. setup(): rally.avgSpeed and rally.maxSpeed restored from NVS
         with bounds check [0, 300] mph immediately after intervalTrip
         restore.

    NVS KEYS — "avg_spd", "max_spd".

    CHANGED LOCATIONS —
      • #define FIRMWARE_VERSION
      • setup() — avgSpeed / maxSpeed NVS restore + bounds check
      • ui_update() — ODO_SAVE_INTERVAL_MI block
      • clearOdo_cb() — NVS zero writes for avg_spd / max_spd

    REVERT — Remove prefs.putDouble("avg_spd"/"max_spd") from
    ui_update() and clearOdo_cb(); remove avgSpeed/maxSpeed restore
    and bounds checks from setup(). Restore FIRMWARE_VERSION to
    "v1.0.85-NeoGPS".
```

## v1.0.85-NeoGPS

```text
  CHANGE 1 — Three-state interval display mode: TRIP → RECCE → RECCE10 → TRIP.

    SUMMARY — The existing two-state TRIP/RECCE toggle (v1.0.74 CHANGE 10)
    is extended to a three-state cycle.  A third mode, RECCE10, displays
    intervalTrip in meters rounded to the nearest 10 m (e.g. 33 m → 30,
    35 m → 40, 36 m → 40).  Tapping lblIntHdr or spanInt advances the
    cycle: TRIP (0) → RECCE (1) → RECCE10 (2) → TRIP (0).

    ROUNDING — round(meters / 10.0) * 10, using standard round() which
    rounds half-up: 35 m → 40, 34 m → 30.

    STATE VARIABLE CHANGES —
      recceModeActive (bool)   → intDisplayMode (uint8_t), values 0/1/2.
      uiCacheRecceMode (bool)  → uiCacheIntMode (uint8_t).
      INT_MODE_TRIP    = 0
      INT_MODE_RECCE   = 1
      INT_MODE_RECCE10 = 2

    LABEL CHANGES —
      intDisplayMode 0: lblIntHdr = "TRIP",     lblClearInt = "CLR TRIP"
      intDisplayMode 1: lblIntHdr = "RECCE",    lblClearInt = "CLR RECCE"
      intDisplayMode 2: lblIntHdr = "RECCE10",  lblClearInt = "CLR RECCE10"

    CHANGED LOCATIONS —
      • #define FIRMWARE_VERSION
      • State variable declarations — recceModeActive/uiCacheRecceMode replaced
      • toggleRecceMode_cb() — cycle logic and label updates
      • ui_update() — iBuf format block: RECCE10 branch added
      • ui_update() — uiCacheIntMode comparison replaces uiCacheRecceMode
      • confirm_freset_cb() — intDisplayMode/uiCacheIntMode reset

    REVERT — Restore recceModeActive (bool) and uiCacheRecceMode (bool)
    declarations; restore toggleRecceMode_cb() to two-state toggle; remove
    RECCE10 branch from iBuf block; restore uiCacheRecceMode comparisons;
    restore confirm_freset_cb() reset lines. Restore FIRMWARE_VERSION to
    "v1.0.84-NeoGPS".
```

## v1.0.84-NeoGPS

```text
  CHANGE 1 — intervalTrip (TRIP odometer) persisted to NVS.

    SYMPTOM — On hard power loss, the TRIP odometer always restarted at
    0.00 miles regardless of accumulated distance.  The TOTAL odometer
    survived because it was saved periodically via the ODO_SAVE_INTERVAL_MI
    threshold loop and restored in setup().  intervalTrip had no equivalent
    NVS save path — it existed only in RAM.

    ROOT CAUSE — rally.intervalTrip was never written to NVS anywhere in
    the firmware.  prefs.putDouble("trip", ...) was absent from:
      • ui_update() periodic save block
      • clearInt_cb()
    prefs.getDouble("trip", 0.0) was absent from setup().

    FIX —
      1. ui_update(): added prefs.putDouble("trip", intervalToSave) in the
         ODO_SAVE_INTERVAL_MI block, reading rally.intervalTrip under the
         same mutex acquire already taken for totalTrip.
      2. clearInt_cb(): added prefs.putDouble("trip", 0.0) after zeroing
         rally.intervalTrip, so a manual CLR TRIP is immediately durable.
      3. setup(): added rally.intervalTrip = prefs.getDouble("trip", 0.0)
         with bounds check [0, 999] immediately after the totalTrip restore.

    NOTE — confirm_freset_cb() calls prefs.clear() which removes all NVS
    keys, so no explicit prefs.putDouble("trip", 0.0) is required there.
    clearOdo_cb() (CLR TOTAL) intentionally does not clear intervalTrip —
    the two odometers are independent — so no NVS write for "trip" is
    added there either.

    CHANGED LOCATIONS —
      • #define FIRMWARE_VERSION (file header + macro)
      • setup() — intervalTrip NVS restore + bounds check
      • ui_update() — ODO_SAVE_INTERVAL_MI block
      • clearInt_cb() — post-zero NVS write

    REVERT — Remove prefs.putDouble("trip", intervalToSave) from
    ui_update(); remove prefs.putDouble("trip", 0.0) from clearInt_cb();
    remove rally.intervalTrip restore and bounds check from setup().
    Restore FIRMWARE_VERSION to "v1.0.83-NeoGPS".
```

## v1.0.83-NeoGPS

```text
  CHANGE 1 — REVERT v1.0.82 CHANGE 2 (L-1).

    SUMMARY — The "L-1 fix" applied in v1.0.82 added lastFixMs = millis()
    in the sanity-fail else branch of gpsTask(). Pass 3 audit showed the
    change was a regression, not an improvement. This revert restores the
    v1.0.81 behavior in that branch.

    PASS 1 REASONING (now retracted) — claimed that without the update,
    movingTimeMs would absorb the sanity-rejected gap on the next
    gate-passing fix. This was wrong: distance is also computed against
    gpsLastLoc (which is NOT advanced on sanity-fail), so distance and
    time both span the same elapsed interval — they stay consistent.

    PASS 3 ANALYSIS —
      Setup: tick N passes (lastFixMs = N, gpsLastLoc = coord_N).
             ticks N+1..N+5 sanity-fail.
             tick N+6 passes.
      Pre-L-1 (correct):
        dtMs at N+6 = millis() - lastFixMs(N) = 600 ms.
        distance d  = haversine(coord_N+6, coord_N) ≈ 600 ms-of-motion.
        movingTimeMs += 600 ms; totalTrip += 600 ms-distance.
        avgSpeed contribution: consistent.
      Post-L-1 (regression):
        lastFixMs updated at each of N+1..N+5 (= N+5 by tick N+6).
        dtMs at N+6 = millis() - lastFixMs(N+5) = 100 ms.
        distance d  = haversine(coord_N+6, coord_N) ≈ 600 ms-of-motion (unchanged).
        movingTimeMs += 100 ms; totalTrip += 600 ms-distance.
        avgSpeed = totalTrip / movingTimeMs biased high.

    PRACTICAL IMPACT — sanity rejections are extremely rare in service
    (124 mph speed-change threshold per fix). The bias would be on the
    order of 0.002 mph per rejection per hour at 60 mph. Negligible. But
    the change made the code less correct, not more, so it is reverted.

    REVERT — In gpsTask() sanity-fail else branch, removed:
      /* v1.0.82-NeoGPS CHANGE 2 (L-1) — update lastFixMs ... */
      lastFixMs = millis();
    Replaced with an explanatory comment block recording why the line
    must NOT be added. The dataMutex section that increments
    rally.sanityRejections is unchanged.

    NO CHANGES OUTSIDE gpsTask. The other v1.0.82 fixes (H-1 firmware
    version, L-4 CLR TOTAL grace timer, L-5 holdStartMs removal, L-6
    unused makeClrBtn cb parameter) are retained — those were correct.

    Revert: re-add lastFixMs = millis() in the sanity-fail else branch
    and remove the explanatory comment. Restore file header to
    v1.0.82-NeoGPS and remove this changelog block.
```

## v1.0.82-NeoGPS

```text
  Production-readiness audit closeout: fixes H-1, L-1, L-4, L-5, L-6.

  CHANGE 1 (H-1) — FIRMWARE_VERSION macro updated v1.0.76-NeoGPS →
    v1.0.82-NeoGPS. Visible on splash screen (lbl_ver) and menu screen
    (lblMenuVersion). Macro had been stale since v1.0.76 — every release
    between then and now displayed the wrong version.
    Revert: restore "v1.0.76-NeoGPS" string at the FIRMWARE_VERSION
    #define site.

  CHANGE 2 (L-1) — Sanity-gate rejection now updates lastFixMs.
    Previously, when GPS_SPEED_SANITY_MPH rejected a fix, the entire
    mutex section was bypassed, leaving lastFixMs stale. The next
    gate-passing fix would compute dtMs spanning the rejected interval,
    inflating movingTimeMs and skewing avgSpeed downward.
    Fix: lastFixMs = millis() added inside the sanity-fail else branch
    in gpsTask(), under the dataMutex section that increments
    rally.sanityRejections. dtMs now always spans one valid inter-fix
    interval regardless of sanity outcome.
    Practical impact before fix: trivial (sanity threshold is 124 mph
    speed change per fix, extremely rare). Fix is for completeness.
    Revert: remove the lastFixMs = millis() line from the sanity-fail
    branch and its associated comment.

  CHANGE 3 (L-4) — CLR TOTAL fill survives 100 ms touch glitches.
    Previously, LV_EVENT_RELEASED and LV_EVENT_PRESS_LOST both fully
    reset clrOdoFillTick to 0 immediately. XPT2046 controllers can report
    transient release on a vibrating dashboard, causing CLR TOTAL hold to
    restart from 0 mid-press and never complete in the field.
    Fix: clrOdoRelease_cb defers the fill reset by 100 ms via a one-shot
    graceTimer. If clrOdoPress_cb fires within that window, it cancels
    the graceTimer and resumes from the current clrOdoFillTick (no reset).
    If 100 ms elapses without a new press, graceTimer fires its callback
    which performs the original reset (tick=0, width=0, hidden).
    CLR TRIP path unchanged — it already clears immediately on press
    (no hold required) so glitch resilience is moot there.
    Revert: remove clrOdoGraceTimer and clrOdoGrace_cb declarations.
    Restore clrOdoRelease_cb to perform reset immediately. Restore
    clrOdoPress_cb to unconditionally reset clrOdoFillTick = 0.

  CHANGE 4 (L-5) — holdStartMs dead code removed.
    The auto-timeout block in ui_update() that read holdStartMs was
    removed in v1.0.74 CHANGE 5. holdStartMs has been written but never
    read since. Removed: the static declaration and its assignment in
    hold_cb. No functional change.
    Revert: restore static uint32_t holdStartMs = 0; declaration and
    the holdStartMs = millis(); line in hold_cb.

  CHANGE 5 (L-6) — makeClrBtn unused cb parameter removed.
    Per v1.0.69 CHANGE 2, the cb argument to makeClrBtn was removed
    inside the function (passed as NULL to makeBtn) but the parameter
    itself remained in the signature. Both call sites still passed
    clearOdo_cb/clearInt_cb misleadingly. Parameter removed; call sites
    updated. No functional change.
    Revert: restore lv_event_cb_t cb parameter to makeClrBtn signature
    and restore clearOdo_cb / clearInt_cb arguments at the two
    buildMainUI() call sites.
```

## v1.0.81-NeoGPS

```text
  BUG FIX 1 — avgSpeed denominator includes stationary time, pulling
    average down during pre-stage waiting and service park stops.

    ROOT CAUSE — avgSpeedStartMs anchored to the first fix; elapsedMs
    was wall-clock time from that anchor regardless of motion. The
    comment at the call site explicitly noted "including stationary time"
    as matching a reference implementation. At rally speeds this is
    incorrect: a 5-minute stationary pre-stage wait produces the same
    denominator growth as 5 minutes of driving.

    FIX — Replace wall-clock elapsed time with accumulated moving time.
    New RallyData field uint32_t movingTimeMs replaces avgSpeedStartMs
    and avgSpeedTimerStarted (both removed). New gpsTask() static local
    uint32_t lastFixMs tracks the millis() timestamp of the previous
    valid-location fix. On each tick where the speed gate passes,
    dtMs = millis() - lastFixMs is added to rally.movingTimeMs before
    avgSpeed is computed. lastFixMs is updated on every valid-location
    tick (both gate-pass and gate-fail paths) so the delta is always
    one inter-fix interval. avgSpeed = totalTrip / (movingTimeMs /
    3600000.0). movingTimeMs reset alongside avgSpeed in clearOdo_cb()
    and confirm_freset_cb().

    The first-fix block no longer arms a timer; lastFixMs is seeded to
    millis() there so the first accumulation tick has a correct delta.

    Revert: remove movingTimeMs from RallyData; restore avgSpeedStartMs
      and avgSpeedTimerStarted. In gpsTask(), remove lastFixMs static
      local and its seeding in the first-fix block; remove dtMs
      computation and rally.movingTimeMs += dtMs; restore
      if (!rally.avgSpeedTimerStarted) arm block in first-fix path;
      restore if (rally.avgSpeedTimerStarted) { elapsedMs ... }
      avg speed block in accumulation path; restore lastFixMs update
      site comment. In clearOdo_cb() and confirm_freset_cb(), remove
      rally.movingTimeMs = 0 and restore avgSpeedStartMs = 0 and
      avgSpeedTimerStarted = false. Restore file header to
      v1.0.80-NeoGPS and remove this block.
```

## v1.0.80-NeoGPS

```text
  BUG FIX 1 — NEO-M8N baud-switch handshake delays insufficient; module
    receives CFG-PRT but UART teardown races its RX processing, causing
    all subsequent UBX packets (including ubxCfgRate10Hz) to be sent at
    57600 while the module is still running at 9600. Module receives
    garbage, ignores the rate packet, and stays at its power-on default
    of 1 Hz.

    ROOT CAUSE — The NEO-M8N outputs more NMEA sentences at boot than the
    NEO-6M (multi-GNSS constellations), filling the UART TX path faster.
    The 100 ms post-setGPSBaud57600() delay and 50 ms post-GNSS.end()
    delay that were adequate for the NEO-6M are too short for the NEO-M8N
    to fully process CFG-PRT before the UART is torn down and reopened.

    FIX — Four delay values in the baud-switch handshake block updated:
      Pre-setGPSBaud57600() stabilisation delay:  100 ms → 100 ms (unchanged)
      Post-setGPSBaud57600() processing delay:    100 ms → 500 ms
      Post-GNSS.end() inter-open gap:              50 ms → 100 ms
      Post-GNSS.begin(57600) settle delay:        100 ms → 200 ms
    Comments updated at each changed site.

    Revert: restore delay(100) after setGPSBaud57600(), delay(50) after
      GNSS.end(), and delay(100) after GNSS.begin(57600,...).
      Restore file header to v1.0.79-NeoGPS and remove this block.
```

## v1.0.79-NeoGPS

```text
  CHANGE 1 — Auto-return to scr_main on inactivity removed.
    The 30-second inactivity guard in ui_update() that loaded scr_main
    via FADE_IN when lv_display_get_inactive_time(NULL) > 30000UL has
    been removed. Menu and sub-screens now remain active indefinitely
    without reverting to scr_main due to inactivity.
    Revert: restore the comment and if-block at the end of ui_update():
      /* Auto-return to scr_main on 30 s inactivity. */
      if (lv_display_get_inactive_time(NULL) > 30000UL) {
        lv_obj_t *active = lv_screen_active();
        if (active != scr_main && active != scr_splash) {
          lv_screen_load_anim(scr_main, ALTURA_ANIM_FADE, ALTURA_ANIM_FADE_MS, 0, false);
        }
      }
    Restore file header to v1.0.78-NeoGPS and remove this block.
```

## v1.0.78-NeoGPS

```text
  CHANGE 1 — scr_gps POLL RATE row: display observed Hz only, no cfg rate, no "obs" suffix.
    Format changed from "%u Hz cfg / %lu Hz obs" → "%lu Hz".
    GPS_CONFIGURED_HZ define and observedHz field are unchanged.
    Revert: restore format string "%u Hz cfg / %lu Hz obs" and both arguments
      (unsigned)GPS_CONFIGURED_HZ, (unsigned long)hzSnap. Restore comment.
      Restore file header to v1.0.77-NeoGPS and remove this block.
```

## v1.0.77-NeoGPS

```text
  CHANGE 1 — scr_gps: POLL RATE row added above LLF.
    Displays configured poll rate (GPS_CONFIGURED_HZ, 10 Hz) alongside the
    observed fix rate measured inside gpsTask() over a rolling 1-second window.
    Format: "10 Hz cfg / N Hz obs" where N is updated each second.

    New #define GPS_CONFIGURED_HZ 10u — compile-time configured rate (Hz).
      Placed with the GPS quality-gate constants.

    New RallyData field uint32_t observedHz — fix count snapshotted each second
      by gpsTask(). Initialised to 0. Written under dataMutex.

    New GPS_ROW_HZ = 6u — inserted above GPS_ROW_LLF.
      GPS_ROW_LLF shifted 6u → 7u.
      GPS_ROW_REJSTP shifted 7u → 8u.
      GPS_ROW_REJSAN shifted 8u → 9u.
      GPS_NUM_ROWS 9u → 10u.

    GPS_HEADERS[] in buildGpsUI(): "POLL RATE:" inserted at index 6.
      All subsequent header strings shift one position (order unchanged).

    gpsTask(): fix counter (fixCount, uint32_t) and 1-second window timer
      (hzWindowStart, uint32_t) added as local statics. On each valid
      gps.available() iteration, fixCount is incremented after the mutex
      is released. When millis() - hzWindowStart >= 1000, rally.observedHz
      is written under mutex, fixCount reset to 0, hzWindowStart advanced.
      Counter increments on every complete sentence-set regardless of whether
      the location path or no-location path was taken — both represent
      delivered fixes from the module.

    ui_update(): hzSnap (uint32_t) added to the mutex snapshot block.
      scr_gps block: GPS_ROW_HZ cell written as "N Hz cfg / N Hz obs".

    Revert: remove GPS_CONFIGURED_HZ define. Remove observedHz from RallyData.
      Restore GPS_ROW_LLF=6u, GPS_ROW_REJSTP=7u, GPS_ROW_REJSAN=8u,
      GPS_NUM_ROWS=9u. Remove "POLL RATE:" entry from GPS_HEADERS[].
      Remove fixCount, hzWindowStart locals and their update block from gpsTask().
      Remove hzSnap from ui_update() snapshot. Remove GPS_ROW_HZ cell write
      from ui_update(). Restore file header to v1.0.76-NeoGPS.
```

## v1.0.76-NeoGPS

```text
  MODULE CHANGE — Target GPS module changed from u-blox NEO-6M to NEO-M8.
  The NEO-M8 supports a 10 Hz navigation update rate vs. 5 Hz on the NEO-6M.

  CHANGE 1 — UBX-CFG-RATE: 5 Hz → 10 Hz.
    Root cause: ubxCfgRate5Hz used measRate = 200 ms (0x00C8 LE). The NEO-M8
    supports a minimum measRate of 100 ms (10 Hz). Updated to 100 ms (0x0064 LE).
    timeRef kept at 0x01 0x00 (UTC) — unchanged from the 5 Hz packet.
    Checksum updated: Fletcher-8 over bytes [2]..[13] of the new payload
    yields CK_A=0x7A, CK_B=0x12 (was 0xDE, 0x6A at 5 Hz).
    Array renamed ubxCfgRate5Hz → ubxCfgRate10Hz for clarity.
    Write call updated: GNSS.write(ubxCfgRate5Hz, ...) → GNSS.write(ubxCfgRate10Hz, ...).
    All other UBX init packets (CFG-PRT baud, CFG-MSG NMEA filter, CFG-SBAS,
    CFG-NAV5) are unchanged — they are compatible with the NEO-M8.
    Revert: restore measRate bytes 0xC8 0x00, checksum 0xDE 0x6A, and array
      name ubxCfgRate5Hz; restore GNSS.write call-site name to match.

  CHANGE 2 — Comment hygiene: "NEO-6M" references in non-version-specific
    contexts updated to "GPS module" to remove module-specific coupling.
    Affected lines:
      setGPSBaud57600() function header comment.
      setup() baud-switch comment and inline /* start at ... */ comment.
      GPS_HDOP_NO_FIX constant comment.
    No logic changes. Version-history comments (which reference the NEO-6M
    in their original historical context) are intentionally preserved as-is.
    Revert: restore original "NEO-6M" strings at the four affected sites.
```

## v1.0.75-NeoGPS

```text
  CHANGE 1 — platformio.ini: board_build.f_flash = 80000000L added.
    Increases flash read clock from 40 MHz (default) to 80 MHz for faster
    code fetch from flash. Matches the setting carried in the TinyGPS branch.
    Revert: remove board_build.f_flash line from platformio.ini.

  CHANGE 2 — platformio.ini: board_build.flash_mode = qio added.
    Enables Quad I/O flash mode (4-bit data bus) for improved flash
    throughput. Matches the setting carried in the TinyGPS branch.
    NOTE: if the board's flash chip does not support 80 MHz QIO it will
    fail to boot — revert both flags if that occurs.
    Revert: remove board_build.flash_mode line from platformio.ini.

  CHANGE 3 — platformio.ini: -O2 compiler optimisation flag added.
    Enables GCC -O2 speed optimisation. Matches the setting carried in
    the TinyGPS branch.
    Revert: remove -O2 from build_flags in platformio.ini.
```

## v1.0.74-NeoGPS

```text
  Consolidated UX and naming changes ported from altura_rally_neogps_crowpanel_imu.ino.

  CHANGE 1 — GPS/SAT/HDOP LED locked-state green color updated 0x228B22 → 0x66CC33.
    ledGps (locked), ledSats (3D), ledHdop (green band) now use 0x66CC33 in ui_update().
    Revert: restore 0x228B22 at the three lv_led_set_color call sites in ui_update().

  CHANGE 2 — Confirm button dirty color updated 0x2E7D32 → 0x66CC33 in
    updateConfirmBtnDirty(). Revert: restore 0x2E7D32u.

  CHANGE 3 — GPS/SAT/HDOP static labels now use theme fg color.
    lblGpsStatic, lblSatsStatic, lblHdopStatic recolored in applyTheme() to t.fg.
    buildMainUI() boot color (0x555577) retained as initial value.
    Revert: remove the three lv_obj_set_style_text_color lines from applyTheme().

  CHANGE 4 — FRZ renamed HOLD throughout.
    All identifiers and UI text updated: btnHold→btnHold, lblHold→lblHold,
    holdDisplay→holdDisplay, holdStartMs→holdStartMs, hold_cb→hold_cb,
    holdBlinkTimer→holdBlinkTimer, holdBlinkState→holdBlinkState,
    hold_blink_cb→hold_blink_cb, stopHoldBlink→stopHoldBlink.
    Label text " FRZ" → " HOLD" and "RES" branch updated.
    Revert: restore all frz/freeze/FRZ identifiers and label strings.

  CHANGE 5 — HOLD 60-second auto-timeout removed.
    ui_update() block: if (holdDisplay && (millis() - holdStartMs >= 60000UL))
    removed. HOLD now persists until manually toggled off. holdStartMs retained
    (assigned in hold_cb, harmless). Revert: restore the 3-line timeout block.

  CHANGE 6 — lblClock (scr_main) frozen while HOLD is active.
    ui_update() clock update block gated with if (!holdDisplay) for lblClock only.
    lblClockBig (scr_clock) always updates for live UTC-offset preview.
    Cache variables always update so unfreezing causes immediate refresh.
    Revert: remove !holdDisplay guard; restore unconditional lv_label_set_text(lblClock).

  CHANGE 7 — All 0xD9D9D9 replaced with 0xD9D9D9 across the codebase.
    Affects: makeBtnLabel(), buildMenuUI() tile icon/caption/text labels,
    applyTheme() tile icon/caption and F RESET tile text colors.
    Revert: restore 0xD9D9D9 at all affected sites.

  CHANGE 8 — scr_gps title renamed "GPS DETAILS" → "GPS LIVE DATA".
    Revert: restore "GPS DETAILS" in buildGpsUI().

  CHANGE 9 — scr_gps FIX row header "FIX:" → "FIX QUALITY:".
    LLF row moved above REJ STP/SAN (GPS_ROW_LLF=6, GPS_ROW_REJSTP=7, GPS_ROW_REJSAN=8).
    Column widths: col-0 100→160, col-1 196→136 to accommodate longer header.
    GPS_ROW_* constants updated to reflect new row order.
    Revert: restore "FIX:", GPS_ROW_LLF=8u/GPS_ROW_REJSTP=6u/GPS_ROW_REJSAN=7u,
      col-0 100, col-1 196. Restore GPS_HEADERS[] order.

  CHANGE 10 — TRIP / RECCE mode toggle added.
    recceModeActive (bool), lblClearInt (lv_obj_t*), uiCacheRecceMode (bool) added.
    toggleRecceMode_cb() taps lblIntHdr or spanInt to toggle mode.
    RECCE: displays intervalTrip as whole-number meters (no unit label).
    TRIP: displays intervalTrip as miles with 2 dp (unchanged).
    lblIntHdr and spanInt made LV_OBJ_FLAG_CLICKABLE with toggleRecceMode_cb.
    lblClearInt promoted to file scope; text updates to "CLR RECCE"/"CLR TRIP".
    confirm_freset_cb() resets recceModeActive=false and restores labels.
    Revert: remove recceModeActive, lblClearInt, uiCacheRecceMode declarations.
      Remove toggleRecceMode_cb(). Remove LV_OBJ_FLAG_CLICKABLE and event_cb
      from lblIntHdr and spanInt in buildMainUI(). Restore local lblCI variable
      for btnClearInt label. Remove iBuf branch in ui_update(). Remove
      recceModeActive reset and label restores from confirm_freset_cb().
```

## v1.0.73-NeoGPS

```text
  BUG FIX 1 — CLR TOTAL red fill disappears before the user lifts their
    finger; fill does not remain visible at full width after hold completes.

    SYMPTOM — After holding CLR TOTAL for the full 1-second fill, the red
    fill vanishes instantly at the moment the clear fires, before the user
    has released the button. The fill never appears fully red at rest.

    ROOT CAUSE — clrOdoFill_timer_cb reset and hid fillOdo (set width 0,
    added LV_OBJ_FLAG_HIDDEN) in the same completion block that called
    clearOdo_cb. The LVGL render loop picked up the zeroed/hidden fill
    immediately on the next frame, collapsing the fill before release.
    clrOdoRelease_cb already unconditionally resets and hides the fill
    on any release or press-lost event — the reset/hide in the timer
    callback was redundant and is the direct cause of the visual glitch.

    FIX — Removed clrOdoFillTick = 0, lv_obj_set_width(fillOdo, 0), and
    lv_obj_add_flag(fillOdo, LV_OBJ_FLAG_HIDDEN) from the
    clrOdoFillTick == CLR_FILL_TICKS completion block in
    clrOdoFill_timer_cb. The timer still self-pauses at completion.
    Fill reset and hide are now handled exclusively by clrOdoRelease_cb
    (and clrOdoPress_cb on the next press), which already fire on finger
    lift. The red fill remains fully visible until the user releases.

    REVERT — In clrOdoFill_timer_cb, restore:
      clrOdoFillTick = 0;
      lv_obj_set_width(fillOdo, 0);
      lv_obj_add_flag(fillOdo, LV_OBJ_FLAG_HIDDEN);
    inside the if (clrOdoFillTick == CLR_FILL_TICKS) block, after
    lv_timer_pause(tmr). Update inline comment tag back to CHANGE 1.
    Restore file header to v1.0.72-NeoGPS and remove this block.
```

## v1.0.72-NeoGPS

```text
  CHANGE 1 — CLR TOTAL: clear fires at end of 1-second fill, not on
    release.

    PREVIOUS BEHAVIOUR — clearOdo_cb fired in clrOdoRelease_cb after
    confirming clrOdoFillTick >= CLR_FILL_TICKS. The user had to hold
    for the full fill AND then release to trigger the clear.

    NEW BEHAVIOUR — clearOdo_cb fires inside clrOdoFill_timer_cb the
    moment clrOdoFillTick reaches CLR_FILL_TICKS (tick 20 = 1000 ms).
    The timer self-pauses and the fill resets/hides immediately. The
    user does not need to release — clear fires automatically at fill
    completion. Releasing early still aborts (fill resets, no clear).

    IMPLEMENTATION —
      clrOdoFill_timer_cb(): on clrOdoFillTick == CLR_FILL_TICKS, call
        clearOdo_cb(nullptr), pause timer, reset tick, set fill width 0,
        add LV_OBJ_FLAG_HIDDEN. Return after this block.
      clrOdoRelease_cb(): CLR_FILL_TICKS completion check and
        clearOdo_cb call removed. Now unconditionally pauses timer,
        resets tick, resets/hides fill (pure abort handler).

    REVERT — In clrOdoFill_timer_cb, remove the
      if (clrOdoFillTick == CLR_FILL_TICKS) { ... } block.
      In clrOdoRelease_cb, restore:
        if (clrOdoFillTick >= CLR_FILL_TICKS) { clearOdo_cb(e); }
      and restore parameter name e.
      Restore file header to v1.0.71-NeoGPS and remove this block.
```

## v1.0.71-NeoGPS

```text
  CHANGE 1 — buildMainUI(): speedCont y=32 → y=36.

    SYMPTOM — With DSEG7 or DSEG14 48pt selected, the large '0' digit
    in the speed container appears to visually collide with the clock
    pill above it. Font metric analysis confirmed no literal pixel
    overlap (glyph top renders at y=44, pill bottom at y=28, 16px gap),
    but the proximity reads as a collision at rally glance distances.

    FIX — speedCont y=32→36. h=60 unchanged. Bottom edge: 92→96.
    Glyph top (DSEG7/DSEG14, box_h=48, ofs_y=0, base_line=0):
    96−0−0−48 = y=52 — 24px below pill bottom. lblOdoHdr at y=106:
    10px clearance (was 14px). No other elements in the affected band.

    REVERT — restore lv_obj_set_pos(speedCont, 60, 32) and update
    comment. Restore file header to v1.0.70-NeoGPS and remove this
    changelog block.
```

## v1.0.70-NeoGPS

```text
  BUG FIX 1 — CLR TOTAL fill no longer reaches red at hold completion.

    SYMPTOM — Holding CLR TOTAL for the full 1-second fill duration
    shows amber throughout; the fill never transitions to red even at
    100% fill as it did prior to v1.0.69-NeoGPS.

    ROOT CAUSE — clrOdoFill_timer_cb compared clrOdoFillTick >= 30 to
    select the red colour. This threshold was correct for the original
    40-tick design (75% of 40 = 30). When CLR_FILL_TICKS was reduced to
    20 in v1.0.69-NeoGPS CHANGE 2, the threshold was not updated.
    clrOdoFillTick caps at CLR_FILL_TICKS (20) and never reaches 30,
    so the fill remained amber for the entire hold. The same stale
    threshold also existed in clrIntFill_timer_cb (CLR TRIP), which was
    not yet observable due to CHANGE 2 below replacing CLR TRIP logic.

    FIX — Threshold updated from the literal 30 to (CLR_FILL_TICKS * 3 / 4)
    (= 15 at CLR_FILL_TICKS 20) in clrOdoFill_timer_cb. The proportional
    expression keeps the 75% breakpoint correct if CLR_FILL_TICKS ever
    changes again. Comment block updated to reflect current tick counts.

  CHANGE 2 — CLR TRIP: immediate clear on press, red fill on press.

    PREVIOUS BEHAVIOUR — CLR TRIP used the same 1-second fill hold as
    CLR TOTAL: amber fill animates over 1000 ms; clear fires on release
    after full fill.

    NEW BEHAVIOUR — On press, CLR TRIP immediately shows a full-width red
    fill and fires clearInt_cb. The timer is not started. On release, the
    fill is reset and hidden. If press is lost, fill is reset and hidden.
    No hold duration required.

    IMPLEMENTATION —
      clrIntPress_cb(): parameter renamed e (was unnamed). Timer start
        removed. Fill set to CLR_BTN_W width, color 0xCC2200 (red), shown
        immediately. clearInt_cb(e) called.
      clrIntRelease_cb(): CLR_FILL_TICKS completion check and clearInt_cb
        call removed. lv_timer_pause guard retained (harmless — timer never
        started on press). Fill reset and hidden as before.

  REVERT —
    BUG FIX 1: restore clrOdoFill_timer_cb condition to (clrOdoFillTick >= 30).
      Restore comment block line "Fill colour shifts from amber (ticks 0–29)
      to red (ticks 30–40) at 75%."
    CHANGE 2: in clrIntPress_cb, restore unnamed parameter, remove clearInt_cb(e)
      call, restore fill reset to 0-width and amber, restore timer reset/resume.
      In clrIntRelease_cb, restore CLR_FILL_TICKS completion check and
      clearInt_cb(e) call before fill reset.
    Restore file header from v1.0.70-NeoGPS to v1.0.69-NeoGPS and remove
    this changelog block.
```

## v1.0.69-NeoGPS

```text
  BUG FIX 1 — lblSpeed missing LV_LABEL_LONG_CLIP causes rectangle when
    DSEG7 font is selected.

    SYMPTOM — With fontIdx=4 (DSEG7), scr_main speed zone displays an
    empty rectangle outline instead of the speed digit. Montserrat does
    not trigger this because its narrower advance fits within the flex
    cell without engaging scroll mode.

    ROOT CAUSE — lblSpeed had no long-mode set. In LVGL 9 the default
    long mode for lv_label is LV_LABEL_LONG_SCROLL_CIRCULAR. When DSEG7
    48pt's wider glyph advance causes the label's intrinsic text width
    to exceed the flex cell width assigned by the container, LVGL
    collapses to scroll mode and the text runs off-screen, leaving only
    the label bounding rectangle. lblClock received the identical fix in
    v1.0.36-NeoGPS (BUG FIX 1) but lblSpeed was never updated.

    FIX — lv_label_set_long_mode(lblSpeed, LV_LABEL_LONG_CLIP) added in
    buildMainUI() immediately after lv_label_set_text(lblSpeed, "0").
    One line added.

  BUG FIX 2 — lblClock pad_top incorrect for Segment7 24 line_height.

    SYMPTOM — Clock digits appear top-biased within the pill; the digit
    run sits closer to the top edge than the bottom, producing visible
    optical miscentring.

    ROOT CAUSE — pad_top=4 was set in v1.0.64-NeoGPS for B612 24 with
    line_height=28: (36-28)/2=4. Segment7 24 has line_height=20. The
    correct value for symmetric vertical centring in the 36px pill is
    (36-20)/2=8. The v1.0.67-NeoGPS changelog noted pad_top=4 was
    unchanged when switching to Segment7 but evaluated it only for
    colon fit (content area 36-4=32 > colon box_h=24) rather than
    optical centring.

    FIX — pad_top 4→8 in buildMainUI(). Comment updated to reflect
    Segment7 24 metrics. One line changed.

  CHANGE 1 — dseg7_48.c regenerated with full 0x20–0x7F range and
    corrected for LVGL 9.2.

    Previously generated with --range 46,48 (codepoints '.' and '0'
    only; v1.0.68 patched cmap_num to 4 but the bitmap data still only
    covered those two glyphs). Regenerated with --range 32-127
    (0x20–0x7F) matching the project-wide font standard. All digits
    0–9, A–Z, a–z, and punctuation now present.

    The new file includes static_bitmap=0 in the lv_font_t struct,
    required by LVGL 9.2.2. The LVGL 8 glyph cache block remains
    present but is correctly guarded by #if LVGL_VERSION_MAJOR == 8
    and is a no-op under LVGL 9. line_height updated 48→49 per
    converter output. cmap_num = 4 preserved from v1.0.68 fix.

    speedCont geometry (200×60 at y=32) is adequate: line_height=49
    fits in h=60 with 11px headroom. No geometry change needed.

  CHANGE 2 — CLR TOTAL / CLR TRIP: trigger on release, fill time
    reduced from ~2000 ms to ~1000 ms.

    PREVIOUS BEHAVIOUR — Clear fired on LV_EVENT_LONG_PRESSED (at the
    2000 ms threshold), i.e. during the hold before the fill completed,
    not when the user released. LV_EVENT_LONG_PRESSED_REPEAT also fired
    the clear callback repeatedly for as long as the button remained
    held after the threshold.

    NEW BEHAVIOUR — The clear fires only when the user releases after
    the fill has completed (clrOdoFillTick/clrIntFillTick >=
    CLR_FILL_TICKS). If the user releases before the fill completes, the
    fill resets and no clear occurs — accidental releases abort the
    action. Fill duration: CLR_FILL_TICKS 40→20 (20×50ms = 1000ms).

    IMPLEMENTATION —
      CLR_FILL_TICKS: 40→20.
      makeClrBtn(): makeBtn call changed from (cb, LV_EVENT_LONG_PRESSED)
        to (NULL, LV_EVENT_CLICKED). NULL cb produces no-op registration.
        LV_EVENT_LONG_PRESSED_REPEAT line removed entirely.
      clrOdoRelease_cb(): completion check added — if
        clrOdoFillTick >= CLR_FILL_TICKS, call clearOdo_cb(e) before
        resetting fill state.
      clrIntRelease_cb(): same with clearInt_cb(e).
      Forward declarations of clearOdo_cb and clearInt_cb added to the
        existing forward-declaration block (required because release
        callbacks precede their definitions in the translation unit).

  REVERT —
    BUG FIX 1: remove lv_label_set_long_mode(lblSpeed, LV_LABEL_LONG_CLIP)
      from buildMainUI().
    BUG FIX 2: restore lv_obj_set_style_pad_top(lblClock, 4, 0) and
      revert comment to "v1.0.64-NeoGPS — 9→4 re-centres B612's 28-px
      line height in 36-px pill ((36-28)/2=4)".
    CHANGE 1: restore previous dseg7_48.c (--range 46,48, line_height=48,
      cmap_num=4 per v1.0.68 fix, no static_bitmap field).
    CHANGE 2: restore CLR_FILL_TICKS 40; in makeClrBtn restore
      makeBtn(parent,x,y,w,h,cb,LV_EVENT_LONG_PRESSED) and restore
      lv_obj_add_event_cb(btn,cb,LV_EVENT_LONG_PRESSED_REPEAT,NULL);
      remove completion checks from clrOdoRelease_cb and clrIntRelease_cb;
      remove clearOdo_cb/clearInt_cb forward declarations.
    Restore file header from v1.0.69-NeoGPS to v1.0.68-NeoGPS and
    remove this changelog block.
```

## v1.0.68-NeoGPS

```text
  BUG FIX 1 — dseg7_48.c: cmap_num = 1 → 4.
    Root cause: font_dsc declared cmap_num = 1 despite four cmap ranges
    being defined in cmaps[]. LVGL iterates only cmap_num entries, so
    only the first cmap (SPARSE_TINY, U+0020/U+002D/U+002E) was searched.
    Digits 0–9, A–Z, and a–z fell through to the placeholder glyph,
    rendered as a rectangle outline on screen.
    Fix: cmap_num = 4 in font_dsc. No other changes to dseg7_48.c.
    Revert: restore cmap_num = 1 in dseg7_48.c font_dsc.

  BUG FIX 2 — speedCont geometry: h=52→60, y=40→32.
    Root cause: speedCont h=52 was sized for Montserrat 48 (~40px tallest
    glyph). DSEG7 48pt digits have box_h=48, ofs_y=0 — full line_height.
    With LV_FLEX_ALIGN_END, lblSpeed had only 4px top clearance, causing
    clipping artefacts when DSEG7 is active.
    Fix: h=52→60, y=40→32 (bottom unchanged at y=92; top moves 8px into
    transparent clock pill zone; button touch zones unaffected).
    Revert: restore lv_obj_set_size(speedCont, 200, 52) and
      lv_obj_set_pos(speedCont, 60, 40).
```

## v1.0.67-NeoGPS

```text
  CHANGE — lblClock on scr_main returned to Segment7 24 with a
    corrected colon glyph.

  BACKGROUND — v1.0.62 used Segment7 24 but the ':' glyph was a
    10×3 horizontal bar (same shape as '-'), so the time display
    read as "00-00-00" instead of "00:00:00". Subsequent versions
    iterated through LCD14, B612, and a Montserrat fixed-advance
    clone before the user modified src/segment7_24.c to replace the
    colon glyph with a proper two-dot vertical column.

  MODIFIED FONT — src/segment7_24.c colon glyph verified:
      ':' adv_w=120 (7.50 px), box=8×24, ofs=(4,0)
    Previous: adv_w=225, box=10×3 (horizontal bar = looked like '-')
    New glyph is a full-height narrow column, visually unambiguous as
    a colon. Dash '-' is unchanged at adv_w=225 (14.06 px), box=10×3
    — colon and dash are now dimensionally and visually distinct.

  JITTER-FREE — Digit adv_w = 225 (all 0-9 equal, monospaced).
    Colon adv_w = 120 (narrower). Every valid clock string contains
    exactly 6 digit slots + 2 colons, so every string from "00:00:00"
    through "23:59:59" renders at 6×14.0625 + 2×7.5 = 99.375 px —
    identical width on every tick. Pixel-stationary display confirmed.

  FIT — At ls=0 the 8-character clock string is 99.4 px, fitting the
    104-px pill with 4.6 px margin and no letter-space compression.
    letter_space is set to 0 — natural Segment7 spacing.

  VERTICAL CENTRING — The modified colon glyph is box_h=24 (taller
    than the 20-px line_height; extends upward from the baseline).
    pad_top is set to 4 (was 8 for the old Segment7 in v1.0.62):
      pill height 36 − pad_top 4 = 32 px content area;
      colon box_h 24 < 32 — fits with 8 px slack.
    The digit glyphs (box_h=19, ofs_y=0) are centred within the
    20-px line_height, and with pad_top=4 the optical centre of the
    digit run sits at approximately y=14 within the 36-px pill —
    visually centred.

  MONO FONT REMOVAL — The montserrat_24_mono infrastructure introduced
    in v1.0.65 (montserrat_24_mono struct, mono24_fixed_adv state,
    mono24_get_glyph_dsc callback, initMono24Font() function, and the
    setup() call) is removed in this version. The approach was found
    to produce left-aligned text because LVGL 9's text-width
    measurement path (lv_txt_get_width / lv_font_get_glyph_width)
    reads adv_w directly from the fmt_txt dsc table, bypassing the
    get_glyph_dsc callback. The callback only intercepted the render
    path, not the layout/measurement path, so LVGL computed centering
    offsets using the original proportional advances while rendering
    with fixed advances — producing systematic left-shift.

  CHANGES IN buildMainUI() — Three parameters in the lblClock block:
      font         &montserrat_24_mono → FONT_SEGMENT7_24
      letter_space -4                  → 0 (natural spacing fits)
      pad_top       4 (unchanged — same value is correct for Segment7)
    Unchanged: position (108, 4), size (104, 36), long-mode CLIP,
    initial text "--:--:--", text colour, bg colour, bg opacity,
    text alignment centre, border width 0, pill radius 11,
    pad_bottom/left/right 0.

  CHANGE IN applyFont() — lblClock pinned font updated from
    &montserrat_24_mono to FONT_SEGMENT7_24.

  SCOPE — buildMainUI() and applyFont() edits as above. Mono font
    block removed from file scope. initMono24Font() call removed from
    setup(). No edits to applyTheme(), ui_update(), or buildClockUI().

  REVERT — In buildMainUI(), restore:
    lv_obj_set_style_text_font(lblClock, &montserrat_24_mono, 0);
    lv_obj_set_style_text_letter_space(lblClock, -4, 0);
    In applyFont(), restore:
    lv_obj_set_style_text_font(lblClock, &montserrat_24_mono, 0);
    Re-add the MONO CLOCK FONT block and initMono24Font() call.
    Revert the file header from v1.0.67-NeoGPS to v1.0.66-NeoGPS
    and remove this changelog block.
```

## v1.0.66-NeoGPS

```text
  BUG FIX — montserrat_24_mono clock overran the pill onto the HOLD button.

  SYMPTOM — lblClock text extended past the left edge of the 104-px pill,
    visually bleeding onto the HOLD button at the right-hand edge of that
    button.

  ROOT CAUSE — letter_space = -3 was calculated against an estimated
    Montserrat 24 digit advance of ~252 sub-px units (15.75 px), which
    gives 8 × 15.75 + 7 × (-3) = 105 px — 1 px over the 104-px pill.
    The actual device advance is >= 252 (likely 256 or 260), making the
    overrun larger than 1 px on hardware. Analysis across all plausible
    advance values (240–260 sub-px = 15.0–16.25 px):
        adv_w=252 at ls=-3: 105 px (overruns)  at ls=-4: 98 px (fits)
        adv_w=256 at ls=-3: 107 px (overruns)  at ls=-4: 100 px (fits)
        adv_w=260 at ls=-3: 109 px (overruns)  at ls=-4: 102 px (fits)
    letter_space = -4 fits the pill for every plausible advance width
    in the Montserrat 24 design space with at least 2 px margin.

  FIX — letter_space changed from -3 to -4 in buildMainUI().
    One line changed. No other edits.

  REVERT — Restore lv_obj_set_style_text_letter_space(lblClock, -3, 0).
    Revert file header from v1.0.66-NeoGPS to v1.0.65-NeoGPS and
    remove this changelog block.
```

## v1.0.65-NeoGPS

```text
  CHANGE 1 — lblHold font bumped from montserrat_12 to montserrat_14 to
    match lblMenu (already montserrat_14 since the top-bar layout was
    established in v1.0.26-NeoGPS). Both btnHold and btnMenu are 100×36;
    the HOLD label was left at 12pt when the button was repositioned and
    resized, producing a size mismatch. One line changed in buildMainUI().
    Revert: restore lv_obj_set_style_text_font(lblHold, &lv_font_montserrat_12, 0).

  CHANGE 2 — lblClock on scr_main switched from B612 24 to a fixed-
    advance clone of Montserrat 24 (montserrat_24_mono), giving the
    Montserrat visual appearance with pixel-stationary clock rendering.

  MOTIVATION — User preferred the visual appearance of Montserrat 24
    (used in v1.0.59) over all custom fonts evaluated in v1.0.60-64.
    The original problem (per-tick horizontal jitter as digits change)
    was caused by Montserrat's proportional digit widths: the label's
    centred text run shifts left/right by 1–3 px each second as digit
    widths vary. B612 (v1.0.64) solved this by being digit-monospaced,
    but the aesthetic was not preferred. This change restores Montserrat
    24 while eliminating the jitter entirely via an LVGL-native technique.

  TECHNIQUE — LVGL 9 exposes a get_glyph_dsc callback on lv_font_t.
    By shallow-copying lv_font_montserrat_24 into a static lv_font_t
    and replacing only its get_glyph_dsc pointer, we can intercept each
    glyph descriptor lookup and override adv_w for digits and colons to
    a fixed value — all other font properties (bitmaps, line_height,
    base_line, kerning) are unchanged, so the glyphs look identical to
    normal Montserrat 24. The fixed advance is determined at runtime on
    the first glyph lookup by scanning digits 0-9 and taking the maximum
    adv_w, then caching it. This is self-calibrating across any build
    of lv_font_montserrat_24 without hardcoded constants.
    Reference: LVGL 9 Label documentation lv_example_label_6, which
    demonstrates the same fixed-width override pattern.

  GLYPH CENTERING — When a narrow glyph (e.g. '1') is given a wider
    fixed advance, its bitmap would normally left-align in the new cell.
    The callback adjusts ofs_x to (fixed_adv/16 - box_w) / 2, centring
    the bitmap within the fixed cell. This matches the standard tabular
    figures convention (left-pad / right-pad equally).

  FIT — Montserrat 24 widest digit advance is typically ~252 sub-px
    units (15.75 px). With all 8 chars at fixed_adv, the string renders
    at 8 × 15.75 = 126 px at ls=0. letter_space is set to -3, giving
    126 - (7 × 3) = 105 px — approximately 1 px over the 104-px pill.
    If the measured fixed_adv on the target hardware gives a slightly
    smaller value (e.g. 248 sub-px = 15.5 px → 124 px → 103 px at
    ls=-3), it fits cleanly. If it slightly overruns at ls=-3, change
    letter_space to -4 (98 px — comfortable 6 px margin). Both values
    are noted in the revert block below for easy adjustment.

  NEW ENTITIES — Three new file-scope items added above applyFont():
      static lv_font_t montserrat_24_mono   — cloned font struct
      static uint16_t  mono24_fixed_adv     — cached widest digit adv_w
      static bool      mono24_get_glyph_dsc(...) — override callback
    montserrat_24_mono is initialised in initMono24Font(), which is
    called once from setup() after LVGL is initialised so that the
    lv_font_montserrat_24 struct is available to be copied.

  CHANGES IN buildMainUI() — Three lines in the lblClock block:
      font         FONT_B612_24 → &montserrat_24_mono
      letter_space -1           → -3
      pad_top      4            → 4  (unchanged — Montserrat 24 and
                                      B612 24 have the same line_height)
    One line in the lblHold block:
      font         montserrat_12 → montserrat_14

  CHANGE IN applyFont() — lblClock pinned font FONT_B612_24 →
    &montserrat_24_mono. The lock behaviour (immune to UI-font selection
    on scr_font) is unchanged from v1.0.27-NeoGPS.

  CHANGE IN setup() — single call to initMono24Font() added after the
    lv_init() / display / indev setup block, before buildMainUI() and
    applyFont(). This ensures montserrat_24_mono is ready before the
    first frame is rendered.

  REVERT — Remove initMono24Font(), montserrat_24_mono, mono24_fixed_adv,
    mono24_get_glyph_dsc from file scope. Remove initMono24Font() call
    from setup(). In buildMainUI(), restore:
      lv_obj_set_style_text_font(lblClock, FONT_B612_24, 0);
      lv_obj_set_style_text_letter_space(lblClock, -1, 0);
      lv_obj_set_style_text_font(lblHold, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
    In applyFont(), restore:
      lv_obj_set_style_text_font(lblClock, FONT_B612_24, 0);
    Revert the file header version string from v1.0.65-NeoGPS to
    v1.0.64-NeoGPS and remove this changelog block.
    If letter_space = -3 was adjusted to -4 on device, revert
    that single value too.
```

## v1.0.64-NeoGPS

```text
  UX CHANGE — lblClock on scr_main font changed from LCD14 24 to B612 24.

  MOTIVATION — B612 (Airbus cockpit readability font, SIL OFL) was
    identified through systematic evaluation of all six 24-pt fonts
    compiled in the build as the best overall fit for the clock display:

      DSEG7 24:    19.56 px/glyph → 156.5 px at ls=0, overruns badly
      LCD14 24:    17.25 px digit / 6.19 px colon → 115.9 px at ls=0
      Segment7 24: 14.06 px/glyph, but colon ≡ dash (broken display)
      B612 24:     15.62 px digit / 7.19 px colon → 108.1 px at ls=0  ←
      DIN1451 24:  non-monospaced digits → per-tick jitter returns
      ShareTechMono 24: monospaced, no colon issue — original v1.0.60 choice

    B612 at ls = -1 renders "HH:MM:SS" at 101.1 px — 3 px inside the
    104-px pill — using only -1 letter-space (near-natural spacing).
    Digits are monospaced (all adv_w = 250, 15.62 px), so every valid
    clock string from "00:00:00" through "23:59:59" renders at the same
    width and the display is pixel-stationary across every tick.
    The ':' glyph is 5x10 (two-dot vertical structure), visually and
    dimensionally distinct from '-' (7x2 horizontal bar). Colon and
    dash will not be confused.

  VISUAL CHARACTER — B612 was designed for Airbus cockpit instrument
    panels to optimise legibility under stress and at glance. It has a
    clean, slightly rounded, humanist character that reads naturally as
    a digital instrument display — complementing the rally-computer
    application well.

  MEASURED FIT (from src/b612_24.c glyph_dsc table, verified):
      digit adv_w = 250 (15.625 px), monospaced across 0-9
      colon adv_w = 115 (7.1875 px), distinct from dash (173 = 10.8125 px)
    "HH:MM:SS" = 6×15.625 + 2×7.1875 + ls×7:
      ls =  0: 108.125 px (overruns 104 px pill)
      ls = -1: 101.125 px (fits, 2.875 px margin)  ← selected
      ls = -2:  94.125 px (fits, 9.875 px margin)
    ls = -1 selected: near-natural spacing, cleanest visual appearance.

  JITTER-FREE — All digit glyphs share adv_w = 250 (monospaced).
    Every valid clock string contains exactly 6 digit slots + 2 colons
    → identical rendered width across all times → pixel-stationary.

  VERTICAL CENTRING — B612 24 has line_height = 28 (same as Montserrat
    24 which was used in v1.0.59). pad_top is restored to 4:
      (36 - 28) / 2 = 4 — symmetric centring in the 36-px pill.
    Previous value was 9 (set for LCD14's 19-px line height in v1.0.63).

  PLACEHOLDER — "--:--:--" placeholder (established in v1.0.61) is
    preserved unchanged. B612 renders the colon as a proper two-dot
    vertical glyph and the dash as a horizontal mid-bar — the placeholder
    reads unambiguously as dashes-and-colons rather than all-dashes.

  CHANGES IN buildMainUI() — Three parameters in the lblClock block:
      font         FONT_LCD_24 → FONT_B612_24
      letter_space -2          → -1
      pad_top       9          → 4
    Other parameters unchanged: position (108, 4), size (104, 36),
    long-mode CLIP, initial text "--:--:--", text colour, bg colour,
    bg opacity, text alignment centre, border width 0, pill radius 11,
    pad_bottom/left/right 0.

  CHANGE IN applyFont() — The pinned-font override for lblClock is
    updated from FONT_LCD_24 to FONT_B612_24. lblClock continues to
    ignore the user's UI-font selection on scr_font and is locked to
    B612 regardless of theme or font selection. The lock pattern is
    unchanged from v1.0.27-NeoGPS — only the pinned identity moves.

  SCOPE — Three lines modified in buildMainUI(), one line modified in
    applyFont(). No edits to applyTheme(). No edits to ui_update() —
    placeholder "--:--:--" and format string "%02d:%02d:%02d" unchanged.
    No edits to buildClockUI() (lblClockBig uses user-selected 40pt
    font via applyFont(), unaffected by this change).

  REVERT — In buildMainUI(), restore:
    lv_obj_set_style_text_font(lblClock, FONT_LCD_24, 0);
    lv_obj_set_style_text_letter_space(lblClock, -2, 0);
    lv_obj_set_style_pad_top(lblClock, 9, 0);
    In applyFont(), restore:
    lv_obj_set_style_text_font(lblClock, FONT_LCD_24, 0);
    Revert the file header version string from v1.0.64-NeoGPS to
    v1.0.63-NeoGPS and remove this changelog block.
```

## v1.0.63-NeoGPS

```text
  UX FIX — lblClock on scr_main font changed from Segment7 24 to LCD14 24
    to restore distinct colon glyph rendering.

  SYMPTOM — With Segment7 24 (v1.0.62), the clock displayed as "00-00-00"
    rather than "00:00:00" — the colon glyph visually read as a dash /
    minus sign and was indistinguishable from the literal dash character
    used in the "--:--:--" placeholder.

  ROOT CAUSE — Segment7 is a "strict" 7-segment font: it faithfully
    emulates the visual limitation of a 7-segment LED cell, which cannot
    produce two vertically-stacked dots. Inspection of src/segment7_24.c
    confirmed the ':' glyph (bitmap_index 1117) is drawn as a 10x3
    horizontal bar at ofs_y=9 — identical dimensions and position to
    the '-' glyph (bitmap_index 530). Both render as mid-height
    horizontal bars that look like minus signs at display size. This
    is correct behaviour for the Segment7 font design but produces the
    reported UX problem for a time display.

  FIX — Switch to LCD14 24. LCD14 is a 14-segment LCD font, not a 7-seg,
    so its ':' glyph is drawn as a proper two-dot vertical column
    (4x17 bitmap at ofs_y=1, measured from src/lcd14_24.c). The '-'
    glyph is a separate 13x2 horizontal bar at ofs_y=9 — visually
    distinct from the colon. Clock strings therefore read unambiguously
    as "HH:MM:SS" with proper colon separators, and the "--:--:--"
    placeholder reads unambiguously as dashes.

  MEASURED FIT — LCD14 24 is near-monospaced for the clock format:
      digit advance:  17.25 px (adv_w = 276)
      colon advance:   6.19 px (adv_w =  99, narrower than digits)
    "HH:MM:SS" = 6 digits + 2 colons + letter_space * 7 gaps:
      at letter_space =  0: 6*17.25 + 2*6.19 + 0    = 115.88 px (overruns 104 px pill)
      at letter_space = -1: as above - 7            = 108.88 px (overruns)
      at letter_space = -2: as above - 14           = 101.88 px (fits 104, 2 px margin)
      at letter_space = -3: as above - 21           =  94.88 px (fits, 9 px margin)
    letter_space = -2 is selected to balance fit margin with natural
    inter-glyph spacing. All valid clock strings from "00:00:00"
    through "23:59:59" and the "--:--:--" placeholder render at
    identical width (each contains exactly 6 digit-slots and 2 of
    either colons or dashes — the colon advance and dash advance
    together determine width), preserving the pixel-stationary
    property that motivated the original font swap in v1.0.60.

  JITTER NOTE — Technically, the dash advance (276) differs from the
    colon advance (99) in LCD14, so a literal "--:--:--" placeholder
    renders at a different width than "00:00:00" — the placeholder is
    wider. However, the placeholder is only shown before GPS time-
    valid (boot state) and is replaced atomically by a clock string
    on first fix. The clock never transitions between placeholder
    and time except once, at GPS acquisition, so no per-tick jitter
    is introduced. Once time-valid, every subsequent string has
    identical width because all time strings contain exactly 6 digits
    and 2 colons.

  VERTICAL CENTRING — LCD14 24 has line_height 19 (one pixel less than
    Segment7's 20). pad_top is bumped from 8 to 9 so the shorter glyph
    run remains optically centred in the 36-px pill:
      (36 - 19) / 2 = 8.5, rounded to 9.
    Bottom pad stays at 0 (unchanged).

  CHANGES IN buildMainUI() — Two parameters in the lblClock block:
      font     FONT_SEGMENT7_24 → FONT_LCD_24
      pad_top  8                → 9
    Other parameters unchanged: position (108, 4), size (104, 36),
    letter_space (-2), long-mode (CLIP), initial text ("--:--:--"),
    text colour, bg colour, bg opacity, text alignment (centre),
    border width (0), pad_bottom/left/right (0), pill radius (11).

  CHANGE IN applyFont() — The pinned-font override for lblClock is
    updated from FONT_SEGMENT7_24 to FONT_LCD_24. lblClock continues
    to ignore the user's UI-font selection on scr_font and is now
    locked to LCD14 instead of Segment7. The lock pattern is unchanged
    from v1.0.27-NeoGPS — only the pinned identity moves.

  SCOPE — Three lines modified. No edits to applyTheme(). No edits to
    ui_update() — placeholder and format string unchanged from v1.0.61.
    No edits to buildClockUI() (lblClockBig on scr_clock still uses
    the user-selected 40pt font via applyFont(), unaffected by this
    change).

  REVERT — In buildMainUI(), restore:
    lv_obj_set_style_text_font(lblClock, FONT_SEGMENT7_24, 0);
    lv_obj_set_style_pad_top(lblClock, 8, 0);
    In applyFont(), restore:
    lv_obj_set_style_text_font(lblClock,    FONT_SEGMENT7_24, 0);
    Revert the file header version string from v1.0.63-NeoGPS to
    v1.0.62-NeoGPS and remove this changelog block.
```

## v1.0.62-NeoGPS

```text
  UX FIX — lblClock on scr_main font changed from DSEG7 24 to Segment7 24.

  MOTIVATION — v1.0.61 established DSEG7 24 as the clock font for its
    7-segment LED aesthetic, but bench verification revealed horizontal
    overrun: DSEG7 Classic at 24pt has a monospaced advance width of
    19.56 px (313/16 sub-px units per glyph, measured directly from
    src/dseg7_24.c). An 8-character clock string "HH:MM:SS" at ls=0
    renders to 156.5 px — 52.5 px over the 104-px pill. Even at
    letter_space = -7 the string is still 107.5 px (3.5 px over), and
    -7 spacing causes adjacent segments to visibly overlap, destroying
    legibility. DSEG7 24 is therefore not viable in this container.

  ALTERNATIVE ANALYSIS — Three 24-pt 7-segment-style fonts are already
    compiled in the build (src/*_24.c):
      DSEG7 24:    advance 19.56 px, line_height 25 — too wide
      LCD14 24:    advance 17.25 px, line_height 19 — fits ls=-2 (101.9 px)
      Segment7 24: advance 14.06 px, line_height 20 — fits ls=-2 (98.5 px)
    Segment7 24 is selected: strictly monospaced (preserves the pixel-
    stationary "no jitter" property that was the original reason for
    leaving Montserrat), natural width comfortably inside the pill,
    visually clean at letter_space = -2 with 5.5 px horizontal margin,
    and carries a similar 7-segment/digital-dashboard character as
    DSEG7 Classic.

  FIX — Two changes in buildMainUI() lblClock block plus one matching
    change in applyFont():
      font:       FONT_DSEG7_24 → FONT_SEGMENT7_24
      pad_top:    4 → 8 (re-centres the shorter Segment7 line height
                         of 20 px within the 36-px pill; pad_top ≈
                         (36 − 20) / 2 = 8 for optical centre).
    letter_space = -2 is preserved unchanged from v1.0.60/61. This
    spacing yields 98.5 px rendered width for "HH:MM:SS" — 5.5 px
    margin against the 104-px pill. Verified via direct parse of
    src/segment7_24.c glyph_dsc table (all adv_w fields = 225, i.e.
    14.06 px per glyph).

  CHANGE IN applyFont() — The pinned-font override for lblClock is
    updated from FONT_DSEG7_24 to FONT_SEGMENT7_24. lblClock continues
    to ignore the user's UI-font selection on scr_font and is now
    locked to Segment7 instead of DSEG7. The lock pattern is
    unchanged from v1.0.27-NeoGPS — only the pinned identity moves.

  JITTER-FREE PROPERTY PRESERVED — Segment7 24 is strictly monospaced
    (every glyph in the parsed glyph_dsc table has adv_w = 225). Every
    8-character clock string from "00:00:00" through "23:59:59",
    plus the "--:--:--" placeholder, renders at identical pixel
    width. The centred text remains pixel-stationary across every
    tick, as was achieved in v1.0.60 (ShareTechMono) and v1.0.61
    (DSEG7, within its container).

  PLACEHOLDER UNCHANGED — The v1.0.61 "HH:MM:SS" → "--:--:--"
    placeholder migration is preserved. Segment7 24 contains the full
    ASCII range 32-127 (verified in the font header comment) so
    "HH:MM:SS" would also render cleanly, but the dash placeholder
    is retained for consistency and as a standard "no signal"
    convention.

  CHANGES IN buildMainUI() — Two parameters in the lblClock block:
      font     FONT_DSEG7_24 → FONT_SEGMENT7_24
      pad_top  4             → 8
    Other parameters unchanged: position (108, 4), size (104, 36),
    letter_space (-2), long-mode (CLIP), initial text ("--:--:--"),
    text colour, bg colour, bg opacity, text alignment (centre),
    border width (0), pad_bottom / left / right (0), pill radius (11).

  SCOPE — Three lines modified across the file. No edits to
    applyTheme(). No edits to ui_update() — the placeholder string
    and timeBuf format are unchanged from v1.0.61. No edits to
    buildClockUI() (lblClockBig still uses the user-selected 40pt
    font via applyFont(), unaffected by this change).

  REVERT — In buildMainUI(), restore:
    lv_obj_set_style_text_font(lblClock, FONT_DSEG7_24, 0);
    lv_obj_set_style_pad_top(lblClock, 4, 0);
    In applyFont(), restore:
    lv_obj_set_style_text_font(lblClock,    FONT_DSEG7_24, 0);
    Revert the file header version string from v1.0.62-NeoGPS to
    v1.0.61-NeoGPS and remove this changelog block.
```

## v1.0.61-NeoGPS

```text
  UX CHANGE — lblClock on scr_main font changed from ShareTechMono 24 to
    DSEG7 24 (7-segment LCD style), per user preference for a digital-
    dashboard aesthetic.

  MOTIVATION — ShareTechMono 24 (v1.0.60) solved the per-tick jitter
    problem but rendered the clock in a plain monospaced style. User
    requested DSEG7 Classic — the 7-segment LED font — which is equally
    monospaced (so the jitter fix is preserved) and visually matches the
    rally-dashboard/odometer aesthetic of the rest of the UI.

  JITTER-FREE PROPERTY PRESERVED — DSEG7 is also strictly monospaced
    (all glyphs share one advance width), so every 8-character clock
    string from "00:00:00" through "23:59:59" renders at identical pixel
    width. The centred text remains pixel-stationary across every tick.

  PLACEHOLDER CHANGE — "HH:MM:SS" → "--:--:--"
    DSEG7 is designed for 7-segment LCD reproduction. Letters H, M, S
    do not all map cleanly to a 7-segment glyph layout (H is renderable,
    S resembles 5, M cannot be faithfully rendered on 7 segments). To
    avoid a broken placeholder before GPS time-valid, the pre-fix
    placeholder is changed to "--:--:--" (three dash pairs separated
    by colons). This is a standard "no signal" convention on digital
    clocks and renders cleanly as the middle segment on every DSEG7
    character slot. The placeholder change is also applied to
    lblClockBig on scr_clock so the big clock preview is consistent,
    and so any user-selected 40pt font (which also includes DSEG7 as
    an option) gets the same safe placeholder.

  GUARDED LINKAGE — The DSEG7 font family in this codebase is guarded
    in the .ino by #ifdef LV_FONT_DSEG7_40, with the #else branch
    aliasing FONT_DSEG7_* macros to &lv_font_montserrat_*. lv_conf.h
    defines LV_FONT_DSEG7_40 = 1 (line 175), so the guarded path
    resolves to &dseg7_24 correctly. If that sentinel is ever unset,
    the macro falls back to Montserrat silently and the jitter returns
    — but the build still links cleanly. Using FONT_DSEG7_24 (the
    macro) instead of &dseg7_24 (the direct symbol) preserves link-
    time safety across lv_conf.h changes.

  LETTER SPACING — letter_space = -2 preserved unchanged. DSEG7's
    7-segment glyphs are typically narrower than ShareTechMono's
    sans-serif glyphs (segments leave whitespace around each digit),
    so -2 is likely conservative and may be relaxable to 0 after
    bench verification if desired. Tighter spacing does not harm
    legibility for DSEG7 because each digit occupies a bounded
    segment cell with built-in whitespace.

  CHANGES IN buildMainUI() — Two lines:
      font &sharetechmono_24 → FONT_DSEG7_24
      initial lblClock text "HH:MM:SS" → "--:--:--"
    letter_space -2, size 104x36, pos (108, 4), pad_top 4, pill radius
    11, text colour, bg colour, bg opacity, text alignment centre,
    border width 0, pad_bottom/left/right 0, long-mode CLIP all
    preserved unchanged.

  CHANGE IN applyFont() — The pinned-font override for lblClock is
    updated from &sharetechmono_24 to FONT_DSEG7_24. lblClock remains
    locked to a dedicated clock font regardless of the user's UI-font
    selection on scr_font.

  CHANGE IN ui_update() — timeBuf placeholder in the no-fix branch
    ("HH:MM:SS") changed to "--:--:--". This is the string rendered
    by lblClock and lblClockBig during any period when the GPS time-
    valid flag is false (boot, indoor loss of fix, etc.).

  CHANGE IN buildClockUI() — lblClockBig initial text updated from
    "HH:MM:SS" to "--:--:--" for consistency with the runtime
    placeholder and safe rendering under any selected font.

  SCOPE — Four lines modified. No edits to applyTheme(). No edits to
    handlers. No edits to NVS, geometry, or the timeBuf format string
    ("%02d:%02d:%02d" unchanged — only the no-fix placeholder changes).

  REVERT — In buildMainUI():
    lv_obj_set_style_text_font(lblClock, &sharetechmono_24, 0);
    lv_label_set_text(lblClock, "HH:MM:SS");
    In applyFont():
    lv_obj_set_style_text_font(lblClock,    &sharetechmono_24, 0);
    In ui_update(), restore:
    snprintf(timeBuf, sizeof(timeBuf), "HH:MM:SS");
    In buildClockUI():
    lv_label_set_text(lblClockBig, "HH:MM:SS");
    Revert the file header version string from v1.0.61-NeoGPS to
    v1.0.60-NeoGPS and remove this changelog block.
```

## v1.0.60-NeoGPS

```text
  UX FIX — lblClock on scr_main no longer appears to "shift" as seconds tick.

  SYMPTOM — With Montserrat 24 and LV_TEXT_ALIGN_CENTER, the clock's
    visible position drifted 1–3 px left and right each second as the
    displayed digits changed. The eye read this as a distracting
    horizontal jitter locked to the clock update cadence.

  ROOT CAUSE — Montserrat is a proportional font. Digit glyphs have
    slightly different advance widths (e.g. "1" is visibly narrower
    than "0"/"2"/"3"/"8"). Under LV_TEXT_ALIGN_CENTER, LVGL recentres
    the rendered glyph run inside the label rectangle on every text
    change, so the run's left and right edges move by the per-tick
    width delta even though the label's bounding box is fixed.

  FIX — Switch the clock font from Montserrat 24 (proportional) to
    ShareTechMono 24 (monospaced). In ShareTechMono every glyph —
    digits 0-9, colons, letters — has identical advance width, so
    every 8-character clock string from "00:00:00" through "23:59:59"
    (and the "HH:MM:SS" placeholder shown before GPS time valid)
    renders at the exact same pixel width. The centred text is
    therefore pixel-stationary across every tick.

  LETTER SPACING — A slight negative letter_space of -2 is applied so
    the 8-glyph run fits inside the 104-px pill width. ShareTechMono
    at 24pt has a wider natural advance than Montserrat's average
    digit width, and the 104-px container was previously sized around
    Montserrat's metrics. Setting letter_space = -2 compresses the
    inter-glyph spacing by 2 px per gap (7 gaps across 8 glyphs) to
    recover 14 px of horizontal budget without distorting any glyph
    shape. The value is small enough to preserve full legibility.

  NO ENUMERATION ISSUE — Because ShareTechMono is strictly monospaced,
    every digit combination ("00:00:00", "11:11:11", "23:59:59",
    "HH:MM:SS", …) renders at identical width and is therefore
    centred at identical pixel coordinates. Pixel-stationary clock
    is guaranteed for every valid time value.

  VERTICAL METRICS — ShareTechMono 24's line height is expected to be
    similar to Montserrat 24's (~27 px). If a small vertical optical
    adjustment is needed after bench verification, tune pad_top
    (currently 4) up or down by 1–2 px. This is a one-line tweak and
    does not require changing any other geometry.

  CHANGES IN buildMainUI() — Two parameters in the lblClock block:
      font montserrat_24 → sharetechmono_24
      letter_space       → added, set to -2 (was not previously set)
    No other changes: position (108, 4), size (104, 36), pill radius
    (11), text colour (theme fg via applyTheme), bg colour and opacity
    (theme fg at LV_OPA_10), text alignment (centre), border width (0),
    pad_top (4), pad_bottom/left/right (0), long-mode CLIP are all
    unchanged from v1.0.59.

  CHANGE IN applyFont() — The font-lock override for lblClock is
    updated from montserrat_24 to sharetechmono_24. lblClock continues
    to ignore the user's UI-font selection on scr_font — it is now
    locked to ShareTechMono instead of Montserrat. This lock behaviour
    is unchanged from v1.0.27-NeoGPS / v1.0.59-NeoGPS; only the pinned
    font identity has moved.

  SCOPE — Three lines modified (one in applyFont, two in buildMainUI
    — the font line and one new letter_space line). No edits to
    ui_update() text-write path, no edits to handlers, no edits to
    applyTheme(), no edits to the timeBuf format string. Text format
    "%02d:%02d:%02d" and placeholder "HH:MM:SS" are unchanged.

  REVERT — In buildMainUI(), restore:
    lv_obj_set_style_text_font(lblClock, &lv_font_montserrat_24, 0);
    and remove the lv_obj_set_style_text_letter_space line.
    In applyFont(), restore:
    lv_obj_set_style_text_font(lblClock, &lv_font_montserrat_24, 0);
    Revert the file header version string from v1.0.60-NeoGPS to
    v1.0.59-NeoGPS and remove this changelog block.
```

## v1.0.59-NeoGPS

```text
  READABILITY — lblClock on scr_main enlarged for legibility at a glance.

  MOTIVATION — User report: the clock display on scr_main was hard to see
    at montserrat_14 in a 104×22 pill (centred between btnHold and btnMenu
    in the top bar). Primary requirement was a meaningfully larger font
    without clipping, without moving the container horizontally, and
    without relocating the clock from its current position in the top-bar
    gap.

  DECISION — Option C selected: pill dimensions scaled up vertically to
    match the surrounding top-bar buttons exactly (btnHold and btnMenu
    are at y=4, h=36). The pill now occupies the same vertical band as
    its neighbours, producing a unified three-element top bar. The pill's
    horizontal position and width are unchanged (x=108, w=104), so the
    container does not move horizontally. Font upgraded from montserrat_14
    (~20 px line height) to montserrat_24 (~28 px line height) — a ~71%
    glyph-size increase.

  GEOMETRY — At montserrat_24, "HH:MM:SS" (6 digits + 2 colons) renders
    to approximately 88 px wide, well inside the 104 px pill width with
    ~8 px margin each side. The 36 px pill height accommodates the 28 px
    line height with 4 px clearance above and below. Vertical padding
    set to pad_top=4, pad_bottom=0 for optical centring of the digit
    baseline (matches the offset-padding pattern already used in this
    block — ascenders in Montserrat tend to sit slightly high, so zero
    bottom pad compensates).

  CHANGES IN buildMainUI() — Four parameters in the lblClock block:
      lv_obj_set_size(lblClock, 104, 22)   →  lv_obj_set_size(lblClock, 104, 36)
      lv_obj_set_pos (lblClock, 108, 9)    →  lv_obj_set_pos (lblClock, 108, 4)
      font montserrat_14                    →  font montserrat_24
      pad_top 3                             →  pad_top 4
    lv_obj_set_style_radius remains at 11 — still produces a pill
    because the new height (36) is > 2 × radius (22), so the corners
    render as semicircles of radius 11 and the pill retains its
    rounded-capsule appearance.

  CHANGE IN applyFont() — The font-lock override for lblClock is
    updated to reference montserrat_24 instead of montserrat_14, so
    that selecting a different UI font on scr_font does not revert
    the clock to the old size. lblClock remains locked to Montserrat
    regardless of the user's display-font selection — this locking
    behaviour is unchanged from v1.0.27-NeoGPS, only the pinned size
    has moved from 14 to 24.

  UNCHANGED — Horizontal position (x=108), width (104), pill radius
    (11), text colour (theme fg via applyTheme), bg colour and opacity
    (theme fg at LV_OPA_10), text alignment (centre), border width (0),
    pad_bottom/left/right (all 0), long-mode clip setting. applyTheme()
    is not modified. No neighbours shift — btnHold stays at (6,4,100,36),
    btnMenu stays at (214,4,100,36). The new pill sits between them
    with the same 2 px gap on each side that existed previously.

  NO CLIPPING — Verified:
    - Horizontal: 88 px glyph run < 104 px container width (8 px margin).
    - Vertical: 28 px line height < 36 px container height (8 px margin
      via pad_top=4 and 4 px below the descender line).
    - Lateral: pill x-range 108→212 clears btnHold (ends x=106) and
      btnMenu (starts x=214) by 2 px on each side — unchanged.

  REVERT — In buildMainUI(), restore the four original values:
    lv_obj_set_size(lblClock, 104, 22);
    lv_obj_set_pos(lblClock, 108, 9);
    lv_obj_set_style_text_font(lblClock, &lv_font_montserrat_18, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
    lv_obj_set_style_pad_top(lblClock, 3, 0);
    In applyFont(), restore the line:
    lv_obj_set_style_text_font(lblClock, &lv_font_montserrat_18, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
    Revert the file header version string from v1.0.59-NeoGPS to
    v1.0.58-NeoGPS and remove this changelog block.
```

## v1.0.58-NeoGPS

```text
  UX ENHANCEMENT — Dirty-state indicator on confirm buttons.

  MOTIVATION — On scr_clock, scr_theme, and scr_font, the CONFIRM button
    (btnClockConfirm / btnThemeConfirm / btnFontConfirm) previously showed
    the active theme's btn colour at all times, giving no visual signal
    that the user had staged an uncommitted change. Per common UX
    convention (macOS System Settings Apply button, GitHub commit-changes
    button, Figma apply buttons), the primary action should visually
    elevate when a dirty edit exists, so the user can tell at a glance
    whether a CONFIRM tap will produce any effect.

  BEHAVIOUR — On each of the three screens, the CONFIRM button now
    transitions between two colours:
      CLEAN  (pending == committed) → theme btn colour (THEMES[themeIdx].btn)
      DIRTY  (pending != committed) → fixed green 0x2E7D32
    The pressed-state darken is left untouched — taps still show the
    theme's pressed-state override regardless of dirty/clean state.
    Green was selected as a universal "commit / proceed" colour with
    strong contrast against white button labels.

  NET-ZERO EDITS — If the user stages an edit and then reverts to the
    committed value (e.g. + then - on the UTC offset, or tapping a
    different theme row then the original), the button correctly returns
    to the CLEAN theme colour. Dirty state is derived, not stored.

  IMPLEMENTATION — New file-scope helper updateConfirmBtnDirty(btn, isDirty)
    placed immediately after applyTheme(). Called from seven sites:
      - open_clock_cb        → CLEAN (seeds pending = committed)
      - open_theme_cb        → CLEAN
      - open_font_cb         → CLEAN
      - utc_minus_cb         → DIRTY if pendingUtcOffset != utcOffset
      - utc_plus_cb          → DIRTY if pendingUtcOffset != utcOffset
      - scr_theme row lambda → DIRTY if pendingThemeIdx != themeIdx
      - scr_font  row lambda → DIRTY if pendingFontIdx  != fontIdx
    Each call is a single line at the end of the existing handler body.
    No logic reorganisation, no new state variables, no NVS writes.

  applyTheme INTERACTION — Left untouched by design. applyTheme() fires
    only from three sites: confirm_theme_cb (navigates away immediately
    after), confirm_freset_cb (also navigates away), and boot. In all
    three cases the three confirm screens are not visible in a dirty
    state at the moment applyTheme() writes btnClockConfirm /
    btnThemeConfirm / btnFontConfirm colours, so the theme-colour
    override does not overwrite a dirty-green indicator in practice.

  SCOPE — One helper function added (~6 lines including doc comment).
    Seven one-line call additions in existing handlers. Zero edits to
    applyTheme(), zero edits to confirm_*_cb(), zero edits to back_*_cb()
    (back handlers navigate away, dirty state moot after navigation).

  REVERT — Delete updateConfirmBtnDirty() definition. Delete the seven
    call-site lines (all grep'able as "updateConfirmBtnDirty("). Revert
    the file header version string from v1.0.58-NeoGPS to v1.0.57-NeoGPS
    and remove this changelog block.
```

## v1.0.57-NeoGPS

```text
  BUG FIX — CLR TOTAL / CLR TRIP buttons appeared to become square-cornered
    while held, as the progress fill covered the button's rounded edges.

  SYMPTOM — While long-pressing btnClearOdo or btnClearInt, the amber/red
    progress fill grew left-to-right across the button face and visually
    "squared off" the button's 6 px rounded corners on the filled side,
    producing a rectangular, filled appearance during hold. On release
    the button snapped back to its rounded resting shape.

  ROOT CAUSE — makeClrFill() creates the fill overlay with
    lv_obj_set_style_radius(fill, 0, 0) — a square-cornered rectangle.
    The parent button (from makeBtn) has radius=6. The existing comment
    in makeClrFill() asserted that "LVGL clips all children to the
    parent's own bounds automatically, so the fill never escapes the
    button's rounded corners" — this is incorrect. By default LVGL clips
    children only to the parent's RECTANGULAR bounding box, not to its
    rounded border-radius outline. Corner-aware clipping must be enabled
    explicitly via the clip_corner style property (off by default —
    corner masking incurs an extra render pass). Without it the
    square-cornered fill rendered up to the button's rectangular bounds,
    overwriting the rounded corners on the filled side and producing the
    reported square-rectangle appearance.

  FIX — Enable the clip_corner style property on the button in
    makeClrBtn() via lv_obj_set_style_clip_corner(btn, true, 0). LVGL
    then masks every child of the button against the 6 px rounded outline,
    so the fill — still radius=0 internally — is visually clipped to the
    button's rounded shape at the left/top/bottom corners as it grows.
    The fill's leading (rightward) edge stays square during growth, which
    is the correct progress-bar appearance. No change to fill geometry,
    no change to timer callbacks, no change to press/release logic, no
    change to applyTheme() (clip_corner is applied in selector 0 / default
    state and is unaffected by theme colour updates).

  API NOTE — clip_corner in LVGL 9.x is a STYLE PROPERTY accessed via
    lv_obj_set_style_clip_corner(obj, bool, selector). It is NOT an
    LV_OBJ_FLAG — an earlier draft of this fix attempted to use a
    nonexistent LV_OBJ_FLAG_CLIP_CORNER symbol and failed to compile
    ("'LV_OBJ_FLAG_CLIP_CORNER' was not declared in this scope"). The
    correct identifier is lv_obj_set_style_clip_corner, confirmed
    against LVGL 9.2.2 headers.

  PERFORMANCE NOTE — Corner clipping adds one masked render pass per
    frame for each button that has it enabled. CLR buttons are visible
    continuously but the mask is a constant cost tied to frame rendering,
    not to the press state. Two buttons × ~30 FPS is negligible on the
    ESP32 / CrowPanel render pipeline — no measurable frame-time impact.

  SCOPE — One line added in makeClrBtn(). makeClrBtn() is called only
    twice (btnClearOdo at line 3072, btnClearInt at line 3084). makeBtn
    (used by every other button) is NOT modified — no global button
    behaviour change. The incorrect comment block in makeClrFill() is
    left in place in this version; flagged for separate documentation
    cleanup if desired.

  REVERT — Remove the single line:
    lv_obj_set_style_clip_corner(btn, true, 0);
    from makeClrBtn(). Revert the file header version string from
    v1.0.57-NeoGPS to v1.0.56-NeoGPS and remove this changelog block.
```

## v1.0.56-NeoGPS

```text
  BUG FIX — scr_main speedCont tap target overlapped btnHold and btnMenu.

  SYMPTOM — Taps on the bottom-right ~46×12 px of the HOLD button and the
    bottom-left ~46×12 px of the MENU button cycled the speed view
    (spd/avg/max) instead of toggling freeze or opening the menu.

  ROOT CAUSE — speedCont was sized 200×64 at (60, 28), giving a y-range
    of 28→92. btnHold (6, 4, 100×36) ends at y=40 with its right edge at
    x=106. btnMenu (214, 4, 100×36) ends at y=40 with its left edge at
    x=214. speedCont's x-range (60→260) and y-range (28→92) therefore
    overlapped the bottom 12 px of each button in the horizontal bands
    x=60→106 (HOLD) and x=214→260 (MENU). speedCont is an lv_btn_create
    with a LV_EVENT_CLICKED handler and is created after btnHold/btnMenu
    in buildMainUI(), so it sits on top in z-order. Although visually
    invisible (LV_OPA_TRANSP), its hit-test rectangle is the full
    200×64 and stole taps in the overlap bands.

  FIX — Option B: shrink speedCont height and push its top down so it
    no longer overlaps the top-bar buttons, while preserving the bottom
    edge and therefore lblSpeedUnit's baseline.
    speedCont y: 28 → 40  (top edge now flush with bottom of HOLD/MENU
                            at y=40 — zero overlap)
    speedCont h: 64 → 52  (bottom stays at y=40+52=92, unchanged)
    lblSpeed (montserrat_48, 48 px tall) fits in the 52 px height.
    lblSpeedUnit bottom remains at y=84 (flex LV_FLEX_ALIGN_END with
    pad_bottom=8: 92−8=84, identical to prior behaviour).
    No downstream elements shift: lblOdoHdr remains at y=106.

  SCOPE — Two parameters changed in buildMainUI():
    lv_obj_set_size(speedCont, 200, 64)  →  lv_obj_set_size(speedCont, 200, 52)
    lv_obj_set_pos (speedCont, 60, 28)   →  lv_obj_set_pos (speedCont, 60, 40)
    No other edits. No logic changes. No handler changes. No theme
    changes. The pre-existing intersection between lblHdopStatic
    (x=233, y=46) and speedCont's x-range (60→260) is unrelated to
    this fix and is not addressed here — flagged for separate review.

  REVERT — Restore:
    lv_obj_set_size(speedCont, 200, 64);
    lv_obj_set_pos (speedCont, 60, 28);
    Revert the file header version string from v1.0.56-NeoGPS to
    v1.0.55-NeoGPS and remove this changelog block.
```

## v1.0.55-NeoGPS

```text
  REMOVAL — Touch calibration subsystem removed in full.

  MOTIVATION — The 3-point affine calibration commit on CrowPanel hardware
    consistently produced an X-axis mirror after ACCEPT (see v1.0.54
    changelog for symptom/root-cause analysis). The v1.0.54 `239 -` fix
    addressed that mirror but the calibration pipeline remained complex
    and device-specific. On this CrowPanel build the hardcoded map()
    constants used pre-calibration are already correct for the installed
    panel/touch pair, matching the CYD reference firmware
    (altura_rally_neogps.cpp) byte-for-byte: map(p.y, 240, 3800, 0, 239)
    for X and map(p.x, 3700, 200, 0, 319) for Y. Removing the calibration
    path eliminates ~500 lines of code, one full screen (scr_cal), one
    confirmation screen (scr_cal_confirm), one menu header button
    (btnCalTouch), seven NVS keys, and the affine solver — all without
    functional regression.

  REMOVED — TouchCalCoeff struct; tcal state; calValid flag; calPending;
    scr_cal / scr_cal_confirm; btnCalTouch and its crosshair icon widget;
    CAL_TGT_X[]/CAL_TGT_Y[]; CAL_MAX_SAMPLES; calRawX[]/calRawY[];
    calSampleCount; calAvgRawX[]/calAvgRawY[]; calSampleTimer;
    calPtIdx/calVerifying/calInPause; calCrosshair/calInstruction/
    calProgress/calBtnAccept/calBtnRedo/calCursor; calSolve();
    calFilteredMean(); calShowTarget(); calResetUI(); calSample_timer_cb();
    calAccept_cb(); calRedo_cb(); calConfirmYes_cb(); calConfirmCancel_cb();
    open_cal_cb(); buildCalUI(); buildCalConfirmUI(); all forward
    declarations of the above; buildCalUI() and buildCalConfirmUI() calls
    from setup(); the `if (prefs.getBool("cal_valid"))` NVS restore block
    in setup(); the `if (!calValid)` branch in splash_timer_cb (which now
    unconditionally loads scr_main); the calValid/tcal/calResetUI() reset
    in confirm_freset_cb(); and the scr_cal post-F-RESET navigation
    (replaced with scr_main). The scr_cal and scr_cal_confirm lines in
    applyTheme() are also removed.

  RETAINED — The touch_read() function is simplified to use the map()
    constants directly (previously the uncalibrated fallback branch).
    No `239 -` X mirror adjustment is applied because the map() path
    was confirmed working correctly pre-calibration on CrowPanel
    hardware.

  NVS MIGRATION — setup() now calls prefs.remove() unconditionally for
    each of the seven former calibration keys (cal_valid, cal_ax, cal_bx,
    cal_dx, cal_ay, cal_by, cal_dy) on every boot. Removing a nonexistent
    key is a no-op under the ESP32 Preferences library, so this is safe
    to leave permanently. Devices that were calibrated under v1.0.43+
    will have their stale cal_* keys cleaned on first v1.0.55 boot.

  MENU HEADER GAP — Removing btnCalTouch at (116, 4) leaves a visible
    88-px gap in the menu header between the title (left) and BACK button
    (right). This is intentional per user direction — no other header
    widget is shifted to fill the gap.

  REVERT — Restore v1.0.54-NeoGPS in full. Every removal is a deletion
    of a named contiguous block; reverting means re-pasting each block
    back into its former position and restoring the modified bodies of
    splash_timer_cb, confirm_freset_cb, touch_read, applyTheme, and
    setup(). See v1.0.43 through v1.0.54 changelog entries below for
    the original implementations.
```

## v1.0.54-NeoGPS

```text
  BUG FIX — Touch X-axis mirror after calibration commit.

  SYMPTOM — After completing 3-point calibration and tapping ACCEPT, the
    returned main UI registered taps with the X axis horizontally flipped:
    tapping the bottom-right of the glass fired the bottom-left button;
    tapping the top-right fired the top-left button. Y axis was correct.
    The verify step itself tracked the finger correctly, and the ACCEPT
    button (positioned at screen X=20, left side) fired when the user
    tapped the right side of the glass — evidence that the mirror was
    already active during verification but visually self-consistent
    because cursor placement passed through the same rotation transform.

  ROOT CAUSE — LVGL is configured for LV_DISPLAY_ROTATION_90 (see setup()
    at line ~6363). Under rotation 90°, LVGL applies an internal transform
    to indev-reported coordinates to map them from native panel space
    (240x320 portrait) into rotated logical space (320x240 landscape).
    The affine transform produced by calSolve() already outputs screen-X
    in landscape space (because CAL_TGT_X uses landscape 0..319 targets),
    so LVGL's subsequent rotation re-flips the X axis a second time.
    Y is unaffected because the Y transform and LVGL's rotation compose
    to identity for the 90° case on this panel/touch orientation.
    The verify step's cursor placement (lv_obj_set_pos on calCursor)
    also passes through the same rotation, so the cursor lands visually
    correct under the finger — hiding the bug until the calibrated
    coefficients are used for real LVGL hit-testing post-ACCEPT.

  FIX — In touch_read(), invert the X result via `239 - X` before writing
    data->point.x. Single-line empirical fix per user direction; does not
    touch the solver, the verify step, the calValid fallback branch, or
    the NVS save/restore path.

  SCOPE — One line modified: touch_read() calValid branch, data->point.x
    assignment. Constrain range unchanged (0, 239). All other code
    untouched. Verify step (calSample_timer_cb line ~5305) intentionally
    left alone since it visually tracks correctly already.

  REVERT — Remove `239 -` prefix from the data->point.x assignment in
    touch_read(), restoring:
      data->point.x = (int16_t)constrain(
          (int32_t)(tcal.ax * (float)p.y + tcal.bx * (float)p.x + tcal.dx),
          0, 239);
```

## v1.0.46-NeoGPS

```text
  HARDWARE PORT — Target changed from CYD (ESP32-2432S028R) to
  Elecrow CrowPanel HMI DIS04028H (ESP32 2.8" V2.1).
  Display controller is the same ILI9341 at the same SPI pins;
  only the backlight pin, GPS UART pins, and touch SPI assignment differ.

  CHANGE 1 — GPS_RX_PIN: 22 → 16.
    CrowPanel "UART1" header exposes ESP32 UART2 RXD on GPIO16 (IO16_RXD2).
    The sketch continues to use HardwareSerial GNSS(2) — no UART peripheral
    change. Only the physical GPIO changes.
    Revert: restore GPS_RX_PIN 22.

  CHANGE 2 — GPS_TX_PIN: 27 → 17.
    CrowPanel "UART1" header exposes ESP32 UART2 TXD on GPIO17 (IO17_TXD2).
    Revert: restore GPS_TX_PIN 27.

  CHANGE 3 — TFT_BL build flag: 21 → 27.
    CrowPanel backlight control is IO27_LCD_BLK_CTR (GPIO27).
    CYD used GPIO21. LEDC PWM channel, frequency, and resolution unchanged.
    Revert: restore -DTFT_BL=21 in platformio.ini build_flags.

  CHANGE 4 — TOUCH_MOSI: 32 → 13; TOUCH_MISO: 39 → 12; TOUCH_CLK: 25 → 14.
    CrowPanel routes XPT2046 touch SPI signals over the same HSPI bus as the
    TFT (IO13/IO12/IO14), identical to the schematic net labels
    IO13_TFT_SDI/TP_DIN, IO12_TFT_SDO/TP_OUT, IO14_TFT_CLK/TP_CLK.
    CYD used a dedicated VSPI instance on GPIO32/39/25 for touch.
    TOUCH_CS (GPIO33) and IRQ (GPIO36, unused) are unchanged.
    Revert: restore TOUCH_MOSI 32, TOUCH_MISO 39, TOUCH_CLK 25.

  CHANGE 5 — SPIClass touchscreenSPI: VSPI → HSPI.
    Touch now shares the HSPI bus with the TFT display.
    TFT_eSPI is also configured for HSPI via -DUSE_HSPI_PORT (unchanged).
    XPT2046_Touchscreen holds its CS low only during a transaction;
    bus sharing is safe because touch reads occur exclusively on Core 1
    between LVGL render cycles, not during a TFT DMA transfer.
    Revert: restore SPIClass touchscreenSPI(VSPI).
```

## v1.0.45-NeoGPS

```text
  BUG FIX 1 — btnCalTouch label "TCH CAL" → "T-CAL".
    "TCH CAL" at montserrat_14 clipped the trailing L inside the 88px
    button width. "T-CAL" renders within the available content area.
    One lv_label_set_text call site in buildMenuUI() only.
    Revert: restore lv_label_set_text(lblCalTouch, "TCH CAL").
```

## v1.0.44-NeoGPS

```text
```

## v1.0.44-NeoGPS

```text
  CHANGE 1 — btnCalTouch: mini crosshair widget + "TCH CAL" label.
    Replaces the single lv_label text approach (LV_SYMBOL_EDIT + "CAL TOUCH")
    which clipped inside the 88px button width.
    Mini crosshair: transparent 16×16 lv_obj container, child of btnCalTouch,
    positioned at x=10, y=10 (centred vertically in 36px button).
    Four 1px-thick arm rects (5px long, 3px gap around centre) + 10×10 circle
    ring (radius=5, 1px border) — all white (0xD9D9D9), matching tile icons.
    "TCH CAL" lv_label child, x=30, y=0, h=36, text-aligned centre-left,
    montserrat_14, white. Button width and x unchanged (88px, x=116) so
    btnCalTouch remains column-aligned over the GPS tile below it.
    Revert: remove mini crosshair container creation block and "TCH CAL"
      lv_label block from buildMenuUI(); restore single makeBtnLabel() call
      with lv_label_set_text(lbl, LV_SYMBOL_EDIT " CAL TOUCH") and
      lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0).

  CHANGE 2 — scr_cal_confirm: new touch recalibration confirmation screen.
    static lv_obj_t *scr_cal_confirm declared at file scope after scr_cal.
    buildCalConfirmUI() builds the screen:
      Background 0xDDDDE8 (matches scr_menu / scr_cal).
      "MENU" title label top-left (montserrat_16, navy 0x1A2A6C, x=10 y=12).
      Full-width navy divider at y=28 (2px, matching scr_cal divider style).
      Full-size red crosshair (40×40) centred horizontally at y=55, reusing
        identical arm/ring geometry and colours as scr_cal calCrosshair.
      "Recalibrate touch?" prompt: montserrat_14, navy, centred, y=104.
      "This will clear saved calibration data." sub-label: montserrat_12,
        0x333355, centred, y=122.
      Green YES button (120×44, x=30 y=158): bg 0x1A6C2A / pressed 0x0F4A1C,
        label LV_SYMBOL_OK " YES", montserrat_14. Matches calBtnAccept colours.
      Grey CANCEL button (120×44, x=170 y=158): bg 0x8A8A8A / pressed 0x6E6E6E,
        label LV_SYMBOL_CLOSE " CANCEL", montserrat_14. Matches calBtnRedo.
      Version label bottom-centre (montserrat_12, navy, y=224).
    calConfirmYes_cb: calls calResetUI(), loads scr_cal with MOVE_LEFT.
    calConfirmCancel_cb: loads scr_menu with MOVE_RIGHT.
    Forward declarations added for buildCalConfirmUI(), calConfirmYes_cb,
      calConfirmCancel_cb.
    Revert: remove scr_cal_confirm declaration; remove buildCalConfirmUI(),
      calConfirmYes_cb, calConfirmCancel_cb; remove forward declarations;
      remove buildCalConfirmUI() call from setup(); remove scr_cal_confirm
      from applyTheme() screen backgrounds block.

  CHANGE 3 — open_cal_cb: redirected to scr_cal_confirm.
    Was: calResetUI() then load scr_cal with MOVE_LEFT.
    Now: load scr_cal_confirm with MOVE_LEFT. calResetUI() moved to
      calConfirmYes_cb so it only runs on confirmed intent.
    Revert: restore calResetUI() call + scr_cal load in open_cal_cb;
      remove scr_cal_confirm load.

  CHANGE 4 — applyTheme(): scr_cal_confirm background added.
    lv_obj_set_style_bg_color(scr_cal_confirm, lv_color_hex(t.bg), 0)
    added immediately after the scr_cal line in the screen backgrounds block.
    Revert: remove scr_cal_confirm applyTheme() line.

  CHANGE 5 — setup(): buildCalConfirmUI() call added.
    Called after buildCalUI(), before applyTheme().
    Revert: remove buildCalConfirmUI() call from setup().
```

## v1.0.43-NeoGPS

```text
```

## v1.0.43-NeoGPS

```text
  FEATURE — Touch calibration (first-boot and on-demand).

  CHANGE 1 — TouchCalCoeff struct + calValid flag + tcal instance.
    New file-scope struct TouchCalCoeff { float ax, bx, dx, ay, by, dy }
    encodes the 3-point affine transform coefficients:
      screen_x = ax*raw_y + bx*raw_x + dx
      screen_y = ay*raw_y + by*raw_x + dy
    (raw_y → screen X, raw_x → screen Y preserves the existing landscape
    axis swap from the map() calls it replaces.)
    static TouchCalCoeff tcal — zero-initialised at file scope.
    static bool calValid = false — set true only after successful cal save.
    Revert: remove TouchCalCoeff struct, tcal, calValid declarations.

  CHANGE 2 — touch_read(): affine transform replaces hardcoded map() calls.
    When calValid is true, screen coords are computed via the affine
    coefficients and constrained to [0,319] / [0,239].
    When calValid is false (first boot, uncalibrated), the original map()
    constants are used as a fallback so the device is touch-functional
    before calibration.
    Revert: restore map(p.y, 240, 3800, 0, 319) and map(p.x, 3700, 200, 0, 239);
      remove if/else calValid block.

  CHANGE 3 — NVS: cal_valid + 6 float coefficients saved/restored.
    Keys added to "rally" namespace: "cal_valid" (bool), "cal_ax" "cal_bx"
    "cal_dx" "cal_ay" "cal_by" "cal_dy" (float).
    setup(): reads cal_valid after all other NVS restores; if true, reads
    all 6 floats into tcal and sets calValid = true.
    Revert: remove prefs.getBool("cal_valid") and 6 prefs.getFloat() calls
      from setup(); remove calValid = true assignment.

  CHANGE 4 — scr_cal: new calibration screen (buildCalUI / buildCalUI forward decl).
    Three-point affine calibration sequence:
      Point targets at landscape screen coords (48,36), (272,120), (160,204).
      Each point: collect raw XPT2046 samples while touch.touched(), discard
      outliers outside mean ± 1 sigma, average remainder.
      Raw samples use p.x / p.y directly (pre-swap ADC values).
    After 3 points: solve 3×3 analytic system (TI SLYT277 / Fang & Chang)
    for ax,bx,dx,ay,by,dy.
    Verification step: tap anywhere, crosshair cursor tracks touch using new
    coefficients so the user can assess accuracy before accepting.
    ACCEPT: saves 7 NVS keys, sets calValid = true, navigates to scr_main.
    REDO: resets to point 0, restarts sequence.
    Screen uses landscape 320×240 layout; bg matches scr_menu (0xDDDDE8).
    lv_timer_t* calSampleTimer drives the per-point sample collection loop
    at 50 ms intervals.
    Revert: remove scr_cal declaration, buildCalUI(), calSampleTimer,
      calAccept_cb, calRedo_cb, open_cal_cb; remove buildCalUI() call from
      setup(); remove scr_cal from splash_timer_cb branch.

  CHANGE 5 — splash_timer_cb(): branches on calValid.
    If calValid is false → load scr_cal (FADE_IN).
    If calValid is true  → load scr_main (FADE_IN) as before.
    Revert: restore unconditional lv_screen_load_anim(scr_main, ...).

  CHANGE 6 — buildMenuUI(): btnCalTouch added to header bar.
    Amber button (0xCC8800 normal / 0xAA6600 pressed), centred in header
    row, width 88px (matches GPS tile width), height 36px, y=4.
    Label: LV_SYMBOL_EDIT " CAL TOUCH", montserrat_14.
    Callback: open_cal_cb — loads scr_cal with MOVE_LEFT animation.
    static lv_obj_t *btnCalTouch declared at file scope.
    Revert: remove btnCalTouch declaration; remove btnCalTouch creation
      block from buildMenuUI(); remove open_cal_cb.

  CHANGE 7 — confirm_freset_cb(): calibration state reset + redirect to scr_cal.
    Replaces placeholder comment "100aw: calibration state variables removed".
    calValid = false; tcal = {} added after existing runtime resets.
    Post-reset timer now navigates to scr_cal (FADE_IN) instead of scr_main.
    On next boot calValid is false (NVS cleared by prefs.clear()), so
    splash_timer_cb will also route to scr_cal.
    Revert: remove calValid = false; tcal = {}; restore scr_main target
      in post-reset timer lambda; restore "100aw" comment.

  CHANGE 8 — applyTheme(): scr_cal background added.
    lv_obj_set_style_bg_color(scr_cal, lv_color_hex(t.bg), 0) added to
    the screen backgrounds block. btnCalTouch uses fixed amber — no theme
    recolour needed.
    Revert: remove scr_cal applyTheme() line.
```

## v1.0.42-NeoGPS

```text
  CHANGE 1 — CLR button hold-progress: arc overlay replaced by left-to-right fill.
    Root cause of prior arc bug: lv_arc inscribes its sweep in the minimum
    dimension of its bounding box. The CLR buttons are 150×50px; the arc bounding
    box was 158×40px, constraining the circle radius to 20px and anchoring it at
    the upper-left corner — rendering as a small circle on the left edge of each
    button rather than a progress ring around it.
    Fix approach: remove lv_arc entirely. Replace with a plain lv_obj child
    (fillOdo / fillInt) sized 0×50 at boot, clipped to the button's own bounds.
    Each 50ms timer tick widens the fill by btn_width/40, cycling amber→red at
    tick 30 (75%). On release the fill is reset to width=0 and hidden.
    The fill is the first child of each button so LVGL draws it beneath the
    button label, keeping the "CLR TOTAL" / "CLR TRIP" text legible throughout.
    LV_OBJ_FLAG_OVERFLOW_VISIBLE is NOT set on the button — LVGL clips the fill
    child to the button's own rounded-rect boundary automatically.

    Removed: arcClearOdo, arcClearInt (lv_obj_t* file-scope declarations).
    Removed: clrOdoArcTimer, clrIntArcTimer (lv_timer_t* file-scope declarations).
    Removed: clrOdoArcTick, clrIntArcTick (uint8_t file-scope declarations).
    Removed: clrOdoArc_timer_cb, clrIntArc_timer_cb, makeClrArc functions.
    Removed: makeClrArc forward declaration.
    Removed: makeClrArc call sites in buildMainUI().
    Removed: arc-specific press/release logic in clrOdoPress_cb, clrOdoRelease_cb,
      clrIntPress_cb, clrIntRelease_cb (angle resets, arc show/hide).
    Added: fillOdo, fillInt (lv_obj_t* file-scope declarations).
    Added: clrOdoFillTimer, clrIntFillTimer (lv_timer_t* file-scope declarations).
    Added: clrOdoFillTick, clrIntFillTick (uint8_t file-scope declarations).
    Added: clrOdoFill_timer_cb, clrIntFill_timer_cb (replace arc timer callbacks).
    Added: makeClrFill helper (replaces makeClrArc); called from buildMainUI().
    Changed: clrOdoPress_cb / clrOdoRelease_cb — reset/show/hide fill, not arc.
    Changed: clrIntPress_cb / clrIntRelease_cb — reset/show/hide fill, not arc.
    Changed: buildMainUI() — makeClrFill() calls replace makeClrArc() calls;
      timer creates reference new callbacks.
    No applyTheme() changes required — fill uses fixed semantic colours
      (amber/red) independent of theme, identical to prior arc behaviour.
    Revert: restore arcClearOdo/arcClearInt/clrOdoArcTimer/clrIntArcTimer/
      clrOdoArcTick/clrIntArcTick declarations; restore clrOdoArc_timer_cb,
      clrIntArc_timer_cb, makeClrArc; restore makeClrArc forward declaration;
      restore makeClrArc calls in buildMainUI(); restore arc angle logic in
      press/release callbacks; remove fillOdo/fillInt/clrOdoFillTimer/
      clrIntFillTimer/clrOdoFillTick/clrIntFillTick and associated functions.

  BUG FIX 1 — makeClrBtn(): lv_btn default padding offsets fill child.
    Root cause: lv_btn_create in LVGL 9 has a non-zero default pad_all (8px).
    This insets the content area, shifting child objects 8px from all edges.
    The fill child is positioned at (0,0) and sized to the full button height,
    so without zeroing padding the fill starts 8px from the left edge and clips
    8px short on height — never covering the full button face.
    Fix: lv_obj_set_style_pad_all(btn, 0, 0) added in makeClrBtn() after
    makeBtn() returns, making the content area equal the visual area.
    Revert: remove lv_obj_set_style_pad_all(btn, 0, 0) from makeClrBtn().

  BUG FIX 2 — clrOdoPress_cb / clrIntPress_cb: premature HIDDEN clear removed.
    Root cause: press callbacks called lv_obj_clear_flag(fill, LV_OBJ_FLAG_HIDDEN)
    immediately after setting width=0. Showing a zero-width object risks a 1px
    render artifact on some LVGL versions. The show is redundant — the timer
    callback already calls lv_obj_clear_flag on its first tick (50 ms) when the
    fill has a non-zero width.
    Fix: lv_obj_clear_flag(fillOdo/fillInt, LV_OBJ_FLAG_HIDDEN) removed from
    both press callbacks. Timer callback is the sole show site.
    Revert: restore lv_obj_clear_flag HIDDEN lines in both press callbacks.
```

## v1.0.41-NeoGPS

```text
  CHANGE 1 — lblSpeedUnit font montserrat_16 → montserrat_14.
    Reduces visual weight of the "mph"/"avg"/"max" unit label so it
    reads clearly as subordinate to the 48pt speed number without
    competing with it. 14pt is consistent with UI chrome (buttons,
    clock pill) throughout the rest of scr_main.
    Revert: restore &lv_font_montserrat_16 on lblSpeedUnit.
```

## v1.0.40-NeoGPS

```text
  CHANGE 1 — scr_main odo zone: Option C vertical redistribution.
    Increases gap between speedCont bottom (y=92) and odo headers
    from 4px to 14px, creating visual separation between the speed
    zone and odometer zone for reduced cognitive load.
    lblOdoHdr / lblIntHdr: y=96 → 106.
    spanOdo / spanInt: y=118 → 128, h=66 → 56.
    Bottom edge of both spangroups unchanged at y=184.
    Revert: restore lblOdoHdr/lblIntHdr y=96; restore spanOdo/spanInt
      y=118, h=66.
```

## v1.0.39-NeoGPS

```text
  BUG FIX 1 — Linker errors: undefined reference to Xxx_36 symbols.
    Root cause: v1.0.38 retained FONT_Xxx_36 alias macros inside the
    #ifdef LV_FONT_Xxx_40 branches, expanding to &b612_36 etc. The
    preprocessor emitted these symbol references into the translation
    unit even though no code path called the _36 macros at runtime.
    The linker then demanded the symbols, which no longer exist since
    the _36.c files were removed from src/.
    Fix: all FONT_Xxx_36 alias #define lines removed from every font
    block (both #ifdef and #else branches) for all 7 custom fonts.
    No runtime behaviour change — applyFont() uses only FONT_Xxx_40.
    Revert: restore FONT_Xxx_36 alias lines (or simply do not remove
    the _36.c files from src/ if aliases are desired).
```

## v1.0.38-NeoGPS

```text
  CHANGE 1 — Custom font blocks updated: _36 → _40 throughout.
    #ifdef guards for fonts 1–4 (B612, DIN1451, DSEG14, DSEG7) changed
    from LV_FONT_Xxx_36 → LV_FONT_Xxx_40, matching the new lv_conf.h
    defines. extern declarations updated from Xxx_36 → Xxx_40. Fonts 5–7
    (LCD14, Segment7, ShareTechMono) unconditional extern updated likewise.
    FONT_Xxx_40 macros now point to the real 40pt symbols; FONT_Xxx_36
    aliases retained pointing to the 40pt symbol (no caller uses _36 at
    runtime; alias prevents orphan-macro warnings if any stale reference
    exists). lv_conf.h: LV_FONT_Xxx_36 defines replaced by LV_FONT_Xxx_40.
    src/: Xxx_36.c files replaced by Xxx_40.c files (generated locally via
    lv_font_conv --bpp 2 --size 40 ... identical opts otherwise).
    Revert: restore #ifdef LV_FONT_Xxx_36 guards; restore extern Xxx_36;
      restore FONT_Xxx_40 fallback comments; restore lv_conf.h _36 defines;
      restore _36.c files in src/.
```

## v1.0.37-NeoGPS

```text
  BUG FIX 1 — lblClock text vertically high in pill container.
    Root cause: v1.0.34 CHANGE 2 applied lv_obj_set_style_pad_all(0)
    to remove LVGL's default internal padding for a clean pill shape.
    This also zeroed the top padding that provides vertical breathing
    room, causing the text to anchor to the top of the 22px container.
    Fix: pad_all(0) replaced with explicit pad_top(3), pad_bottom(0),
    pad_left(0), pad_right(0). The 3px top pad drops montserrat_14
    (~16px line height) to the optical centre of the 22px pill.
    Revert: restore lv_obj_set_style_pad_all(lblClock, 0, 0); remove
    the four explicit pad lines.
```

## v1.0.36-NeoGPS

```text
  BUG FIX 1 — lblClock text not centred in pill container.
    Root cause: lv_label defaults to LV_LABEL_LONG_SCROLL_CIRCULAR in
    LVGL 9, which collapses the rendered width to the text content width.
    lv_obj_set_style_text_align CENTER then has nothing to centre against
    — the label effectively behaves as if width = text width.
    Fix: lv_label_set_long_mode(lblClock, LV_LABEL_LONG_CLIP) added
    immediately after lv_label_set_text in buildMainUI(). This locks
    the label to its declared 104px width and forces LVGL to render
    the text centred within the full pill.
    Revert: remove lv_label_set_long_mode(lblClock, LV_LABEL_LONG_CLIP).
```

## v1.0.35-NeoGPS

```text
  CHANGE 1 — TOTAL/TRIP odometer readouts: 36pt → 40pt, "mi" unit removed.
    spanOdoUnit and spanIntUnit (the inline "mi" spans) removed from both
    spangroups. Each spangroup now contains only the number span.
    Number font bumped from f36 → f40 in applyFont(). All font #define blocks
    gain a FONT_Xxx_40 macro; custom fonts without a 40pt C file fall back to
    their _36 size (no regression — DSEG14/LCD14 already clipped at 36pt).
    Montserrat uses the LVGL built-in lv_font_montserrat_40.
    Header labels (TOTAL/TRIP) shifted up: y=110→96, h=22→20 to reclaim the
    space freed by divMain removal (v1.0.34 CHANGE 1).
    spanOdo/spanInt: y=134→118, h=50→66 (same bottom=184, same CLR clearance).
    applyTheme(): spanOdoUnit/spanIntUnit colour lines removed.
    applyFont(): f36 variable renamed f40; switch cases use FONT_Xxx_40.
    File-scope: spanOdoUnit and spanIntUnit declarations removed.
    Revert: restore spanOdoUnit/spanIntUnit declarations; restore their
      creation blocks in buildMainUI(); restore colour lines in applyTheme();
      rename f40→f36 and restore FONT_Xxx_36 in applyFont(); restore FONT_Xxx_40
      macros (or remove them — they are otherwise harmless); restore hdr y=110
      h=22, span y=134 h=50.
```

## v1.0.34-NeoGPS

```text
  CHANGE 1 — divMain removed from scr_main.
    The horizontal divider between the speed zone and odometer zone
    was purely decorative — the TOTAL/TRIP headers provide sufficient
    visual separation. Removing it eliminates the only object that
    required a full-width 2px bg-coloured rect and its applyTheme()
    recolour call.
    Removed: static lv_obj_t *divMain declaration.
    Removed: 6-line divMain creation block in buildMainUI().
    Removed: lv_obj_set_style_bg_color(divMain, ...) in applyTheme().
    Revert: restore static lv_obj_t *divMain; restore creation block
      (lv_obj_create, set_size 320×2, set_pos 0 84, bg_color t.fg,
      border_width 0, pad_all 0); restore applyTheme() colour line.

  CHANGE 2 — lblClock tinted pill container.
    Clock label on scr_main promoted from bare text to a pill-shaped
    container: bg_color = theme fg at LV_OPA_15, radius = 11.
    Height 16→22px; y=12→9 to vertically centre the taller pill in
    the 36px top-bar row (y=4+(36-22)/2=11; y=9 retained — optical).
    bg_color tracks applyTheme() — one new line per theme change.
    All other lblClock properties (font, text colour, align) unchanged.
    Revert: restore h=16, y=12; remove the five v1.0.34 style lines
      (bg_color, bg_opa, radius, border_width, pad_all) from buildMainUI();
      remove lv_obj_set_style_bg_color(lblClock, ...) from applyTheme().
```

## v1.0.33-NeoGPS

```text
  BUG FIX 1 — splash_timer_cb(): scr_menu → scr_main (regression of v1.0.23 BUG FIX 1).
    Root cause: splash_timer_cb navigated to scr_menu instead of scr_main.
    Every cold boot landed on the SETTINGS menu, one extra tap from the odometer.
    Fix: change lv_screen_load_anim target from scr_menu to scr_main.
    Revert: restore scr_menu in splash_timer_cb.

  BUG FIX 2 — clrOdoArc_timer_cb / clrIntArc_timer_cb: arc sweep wraps backward.
    Root cause: arc range was (0, 360). With start_angle=270 and end_angle advancing
    to 270+tick*9°, values past 360 were incorrectly wrapped by subtracting 360,
    causing the indicator to jump backward to near 0° at tick 11 (endAngle=369→9).
    Fix: lv_arc_set_range changed to (0, 630) in makeClrArc() so the widget
    accepts raw end angles up to 630° (= 270+360 full sweep). The broken
    conditional subtraction (endAngle > 360 ? endAngle - 360 : endAngle) removed
    from both timer callbacks; raw clamped endAngle passed directly.
    Same fix applied to press callbacks: start/end reset stays at 270 (valid in
    [0, 630] range). Release callbacks unchanged.
    Revert: restore lv_arc_set_range(arc, 0, 360) in makeClrArc(); restore the
      conditional wrap in both timer callbacks.

  BUG FIX 3 — CLR button pressed-state colour stale after theme change.
    Root cause: applyTheme() updated btnClearOdo/Int base colour but did not
    re-init clrBtnPressedStyle or re-attach it. The LV_STATE_PRESSED style
    attached in makeClrBtn() retained the boot-time grey (0x8A8A8A) regardless
    of the active theme, making the pressed colour mismatch the button colour.
    Fix: initClrBtnStyle(t.btn, t.btn) called in applyTheme() after the base
    colour set, followed by remove+re-add of clrBtnPressedStyle on both buttons.
    Revert: remove the three new lines in applyTheme() CLR button block.

  CHANGE 4 — NVS odometer bounds check comment corrected.
    Comment previously cited 800,000 miles as the upper bound; actual code uses
    999.0. Comment updated to match code. No logic change.
```

## v1.0.32-NeoGPS

```text
  CHANGE 1 — CLR TOTAL / CLR TRIP hold-progress arc (Option B).
    Two lv_arc widgets (arcClearOdo, arcClearInt) are created as siblings
    of their respective buttons on scr_main, positioned 4px outside the
    button perimeter (x−4, y−4, w+8, h+8). Arc sweeps 270°→270°+360°
    (12 o'clock CW) over 2000 ms — matching lv_indev long_press_time.
    An lv_timer fires every 50 ms during press (40 ticks × 9° = 360°).
    Color: amber (0xCC8800) from 0–74%, red (0xCC2200) from 75–100%.
    Arc resets to 0° and hides on LV_EVENT_RELEASED / LV_EVENT_PRESS_LOST.
    The existing clrBtnPressedStyle BG transition is removed — the arc
    is the sole progress signal. Button BG remains flat during hold.
    lv_conf.h: LV_USE_ARC already 1 — no config changes required.

    New file-scope declarations: arcClearOdo, arcClearInt (lv_obj_t*),
      clrOdoArcTimer, clrIntArcTimer (lv_timer_t*),
      clrOdoArcTick, clrIntArcTick (uint8_t tick counters).
    New functions: clrOdoArc_timer_cb, clrIntArc_timer_cb,
      clrOdoPress_cb, clrIntPress_cb, clrOdoRelease_cb, clrIntRelease_cb,
      makeClrArc (helper).
    Changed: initClrBtnStyle() — transition removed; pressed colour = btn
      colour (no darkening). makeClrBtn() — press/release event callbacks
      added alongside existing LONG_PRESSED / LONG_PRESSED_REPEAT.
    Changed: applyTheme() — clrBtnPressedStyle re-init removed; only
      base colour and style re-attach remain.
    Changed: buildMainUI() — makeClrArc() called for each CLR button
      after button creation.

    Revert: remove arcClearOdo/arcClearInt/clrOdoArcTimer/clrIntArcTimer/
      clrOdoArcTick/clrIntArcTick declarations; remove clrOdoArc_timer_cb,
      clrIntArc_timer_cb, clrOdoPress_cb, clrIntPress_cb, clrOdoRelease_cb,
      clrIntRelease_cb, makeClrArc; restore initClrBtnStyle transition and
      darkened pressed colour; remove press/release event registrations from
      makeClrBtn; remove makeClrArc calls from buildMainUI; restore
      clrBtnPressedStyle re-init in applyTheme().
```

## v1.0.31-NeoGPS

```text
  CHANGE 1 — FA symbol icons on scr_menu BRIGHT and FONT tiles.
    iconBright: LV_SYMBOL_CHARGE → FA_CIRCLE_HALF_SYMBOL (U+F042, fa_circle_half_36).
    iconFont:   LV_SYMBOL_LIST   → FA_FONT_SYMBOL        (U+F031, fa_font_36).
    extern lv_font_t and #define added after fa_clock_36 block.
    fa_circle_half_36.c and fa_font_36.c must be present in src/.
    Revert: remove the two new extern/define pairs; restore LV_SYMBOL_CHARGE +
      &lv_font_montserrat_36 on iconBright and LV_SYMBOL_LIST +
      &lv_font_montserrat_36 on iconFont in buildMenuUI().
```

## v1.0.30-NeoGPS

```text
  CHANGE 1 — FA clock symbol on scr_menu CLOCK tile.
    iconClk was using LV_SYMBOL_EDIT (built-in LVGL pencil glyph).
    Replaced with FontAwesome clock outline (U+F017, FA classic regular)
    rendered via a dedicated single-glyph font fa_clock_36 (36pt, 2bpp).
    fa_clock_36.c must be present in src/ alongside other custom font files.
    extern lv_font_t fa_clock_36 and #define FA_CLOCK_SYMBOL added after
    the ShareTechMono font block.
    buildMenuUI(): iconClk text → FA_CLOCK_SYMBOL; font → &fa_clock_36.
    Revert: remove extern and #define; restore LV_SYMBOL_EDIT text and
      &lv_font_montserrat_36 font on iconClk in buildMenuUI().

  CHANGE 2 — CLR button labels renamed.
    "CLR ODO" → "CLR TOTAL"; "CLR INT" → "CLR TRIP".
    Two lv_label_set_text call sites in buildMainUI() only.
    Revert: restore "CLR ODO" and "CLR INT" strings.

  CHANGE 3 — CLR button label font bumped montserrat_14 → montserrat_18.
    Both CLR buttons are 150×50px. "CLR TOTAL" at montserrat_18 renders
    well within the 150px width; no clip risk.
    Two lv_obj_set_style_text_font call sites in buildMainUI() only.
    Revert: restore &lv_font_montserrat_14 on both CLR button labels.
```

## v1.0.29-NeoGPS

```text
  BUG FIX 1 — lastTick = 0 at file scope caused spurious LVGL tick
    injection on first loop() frame.
    Root cause: setup() takes ~1.5–2 s (GPS baud handshake, delay()
    calls, LVGL init, screen builds). On the first loop() call,
    lv_tick_inc(millis() - 0) injected the full boot duration in one
    step, firing every LVGL timer immediately. If boot exceeded
    SPLASH_DURATION_MS (3500 ms) the splash timer would also fire on
    the first frame, skipping splash display entirely.
    Fix: lastTick = millis() added at the end of setup(), after
    lv_refr_now(), anchoring the tick baseline to boot-completion.
    Revert: remove lastTick = millis() at end of setup().

  BUG FIX 2 — confirm_freset_cb(): gpsHasFix not reset; avgSpeedStartMs
    never re-anchored after factory reset.
    Root cause: gpsHasFix remaining true caused gpsTask to skip the
    !gpsHasFix first-fix block on every subsequent valid fix. The
    avgSpeedStartMs re-arm guard (if (!rally.avgSpeedTimerStarted))
    lives inside that block — though avgSpeedTimerStarted was correctly
    reset to false, the block was never entered, so avgSpeedStartMs
    retained the pre-reset timestamp. Elapsed time in the avg speed
    denominator was computed from the original first-fix epoch, making
    avg speed read artificially low for the rest of the session.
    Fix: gpsHasFix = false added inside the mutex block in
    confirm_freset_cb, after rally.avgSpeedTimerStarted = false.
    Revert: remove gpsHasFix = false line in confirm_freset_cb.

  BUG FIX 3 — clearOdo_cb(): same gpsHasFix / avgSpeedStartMs
    re-anchor failure as BUG FIX 2.
    Root cause: identical mechanism — clearOdo_cb reset
    avgSpeedTimerStarted = false but left gpsHasFix = true, so the
    re-arm path inside !gpsHasFix was never reached. The code comment
    at line ~4558 ("CLR ODO clears the flag so it re-arms cleanly on
    the next valid fix") described the intended behaviour but the
    condition that gates it (gpsHasFix == false) was never satisfied.
    After CLR ODO mid-session, avg speed accumulated distance from zero
    but with elapsed time from the original first-fix epoch, reading
    artificially low for the remainder of the session.
    Fix: gpsHasFix = false added inside the mutex block in clearOdo_cb,
    after rally.avgSpeedTimerStarted = false. Unlike confirm_freset_cb,
    gpsLastLoc is intentionally NOT reset here — the GPS anchor is
    preserved to avoid a spurious accumulation pulse on the very next
    tick. gpsTask will enter the first-fix path, set gpsLastLoc to the
    current position, and re-arm avgSpeedStartMs cleanly.
    Revert: remove gpsHasFix = false line in clearOdo_cb.
```

## v1.0.28-NeoGPS

```text
  speedCont on scr_main nudged down 4px to increase visual separation
  from lblClock above.

  CHANGE 1 — buildMainUI(): speedCont y=24 → y=28.
    speedCont bottom: 88 → 92. lblSpeedUnit bottom (pad_bottom=8):
    80 → 84 — exactly kissing the divider top (y=84) with zero overlap.
    lblClock bottom edge is y=28; speedCont top is now y=28, giving a
    clean boundary between the two elements.
    Revert: restore lv_obj_set_pos(speedCont, 60, 24).
```

## v1.0.27-NeoGPS

```text
  lblClock on scr_main bumped from montserrat_12 to montserrat_14.
  Font locked to montserrat regardless of selected display font.
  Height reduced 20 → 16px to tighten bottom edge (y=28) and minimise
  vertical overlap with speedCont (y=24).

  CHANGE 1 — buildMainUI(): lblClock height 20→16; font montserrat_12→14.
    Comment updated: y=12 now centres the 16px label (4+(36-16)/2=14 optical
    centre; y=12 retained — label sits slightly high, clear of speedCont).
    Revert: restore h=20, &lv_font_montserrat_12.

  CHANGE 2 — applyFont(): lblClock font override changed from f12 to
    &lv_font_montserrat_14 (hardcoded). lblClock is now immune to the
    selected display font — montserrat_14 always, across all font themes.
    Revert: restore lv_obj_set_style_text_font(lblClock, f12, 0).
```

## v1.0.26-NeoGPS

```text
  scr_main layout — HOLD button repositioned to top bar; GPS/SAT
  indicators relocated beneath HOLD; lblClock recentred in gap;
  "SATS:" label shortened to "SAT:".

  CHANGE 1 — buildMainUI(): btnHold repositioned to top bar.
    Old: x=4, y=46, w=60, h=28. New: x=6, y=4, w=100, h=36.
    Now matches btnMenu dimensions (100×36) and sits flush with
    the top-bar row alongside lblClock and btnMenu.
    Revert: restore x=4, y=46, w=60, h=28.

  CHANGE 2 — buildMainUI(): lblClock recentred in HOLD/MENU gap.
    Old: x=80, y=4, w=160. New: x=108, y=12, w=104.
    Gap between HOLD right edge (x=106) and MENU left edge (x=214)
    is 108px. Label width 104px with 2px margin each side centres
    "HH:MM:SS" (montserrat_12, ~75px) within the gap.
    y=12 vertically centres the 20px label within the 36px button row
    (4 + (36-20)/2 = 12). No clip risk confirmed: 104px > 75px render.
    Revert: restore x=80, y=4, w=160.

  CHANGE 3 — buildMainUI(): GPS and SAT indicators shifted down
    to sit beneath the new HOLD button.
    lblGpsStatic: y=8 → y=44.
    ledGps / spinnerGps: y=9 → y=45.
    lblSatsStatic: y=26 → y=62. Text "SATS:" → "SAT:".
    ledSats: y=27 → y=63. x=44 → x=38 (aligns LED column with ledGps).
    HDOP group (lblHdopStatic/ledHdop/spinnerHdop) unchanged —
    positioned relative to MENU button, unaffected by this change.
    Revert: restore original y values, x=44 for ledSats, "SATS:" text.
```

## v1.0.25-NeoGPS

```text
  BUG FIX — HDOP LED stuck grey on boot.
    Root cause: hdopBlinkPeriod initialises to 0. The no-fix branch
    (h >= 99.0) also assigned reqPeriod = 0, so reqPeriod != hdopBlinkPeriod
    was false on the very first ui_update() tick. The hide-ledHdop /
    show-spinnerHdop block never fired; ledHdop remained visible at its
    boot colour 0x888899.
    Fix: no-fix sentinel changed from 0 to 0xFFFFFFFEu — distinct from
    boot value (0), green-steady (0xFFFFFFFFu), amber (800), and red (250).
    hdopBlinkPeriod inside the no-fix branch updated to match.
    The GPS LED block does not share this bug — it is gated by uiCacheSigSat
    (initialised -1) rather than a period sentinel.
    Revert: restore reqPeriod = 0 and hdopBlinkPeriod = 0 in the no-fix branch.
```

## v1.0.24-NeoGPS

```text
  LED indicator overhaul for scr_main: no-fix states replaced with animated
  red spinners; acquiring/NA states recoloured for clearer signal hierarchy.

  CHANGE 1 — File-scope declarations.
    spinnerGps (lv_obj_t*) added alongside ledGps — shown only in no-fix state.
    spinnerHdop (lv_obj_t*) added alongside ledHdop — shown only in h >= 99.0 state.
    satsBlinkCol (uint32_t) added to carry the semantic colour for sats_blink_cb,
    mirroring the existing hdopBlinkCol pattern (required because sat < 3 now
    also blinks, sharing sats_blink_cb with the 2D-amber state).
    Revert: remove spinnerGps, spinnerHdop, satsBlinkCol declarations.

  CHANGE 2 — buildMainUI(): spinnerGps created at same pos/size as ledGps (38,9 14×14).
    spinnerHdop created at same pos/size as ledHdop (281,45 14×14).
    Both hidden at boot (LV_OBJ_FLAG_HIDDEN). Arc colour 0xCC2200, bg arc transparent,
    arc width 3, anim 1000 ms / 60 deg sweep.
    lv_conf.h: LV_USE_SPINNER must be 1.
    Revert: remove spinnerGps and spinnerHdop creation blocks.

  CHANGE 3 — sats_blink_cb(): on-tick colour now reads satsBlinkCol instead of
    hardcoded 0xCC8800, enabling the NA-red blink to share the same callback.
    Revert: restore hardcoded lv_color_hex(0xCC8800) on-tick.

  CHANGE 4 — gps_blink_cb(): acquiring blink period 500 ms → 800 ms;
    on-tick colour 0x228B22 (green) → 0xCC8800 (amber).
    Revert: restore 0x228B22 on-tick; restore 500 ms period in ui_update().

  CHANGE 5 — ui_update() GPS fix LED block.
    No-fix branch: hide ledGps, show spinnerGps (replaces grey LED).
    Acquiring branch: show ledGps, hide spinnerGps; colour 0x228B22 → 0xCC8800;
      timer period 500 → 800; gpsBlinkPeriod sentinel 500u → 800u.
    Locked branch: show ledGps, hide spinnerGps (no colour change — still green).
    Revert: remove lv_obj_add/clear_flag HIDDEN calls; restore 0x228B22 and 500u.

  CHANGE 6 — ui_update() SATS LED block.
    NA branch (sat < 3): colour 0x888899 → 0xCC2200; reqSatsPeriod 0 → 250u;
      satsBlinkCol set to 0xCC2200 before starting timer.
    2D branch (sat == 3): satsBlinkCol set to 0xCC8800 before starting timer.
    Revert: restore 0x888899 colour and reqSatsPeriod = 0 for sat < 3;
      remove satsBlinkCol assignments; restore hardcoded 0xCC8800 in sats_blink_cb.

  CHANGE 7 — ui_update() HDOP LED block.
    No-fix branch (h >= 99.0): hide ledHdop, show spinnerHdop (replaces grey LED).
    All other branches (green/amber/red): show ledHdop, hide spinnerHdop.
    Revert: remove lv_obj_add/clear_flag HIDDEN calls on ledHdop/spinnerHdop.

  LED behaviour summary (v1.0.24):
    GPS:  red spinner — no fix; amber blink 800 ms — acquiring; green steady — locked.
    SATS: red blink 250 ms — < 3 sats; amber blink 800 ms — 2D; green steady — 3D.
    HDOP: red spinner — h >= 99.0; green steady — h <= 2.5; amber blink 800 ms —
          2.5 < h <= 3.5; red blink 250 ms — h > 3.5.

v1.0.23-NeoGPS — POST-AUDIT BUG FIXES (no version increment)

  BUG FIX 1 — splash_timer_cb(): scr_clock → scr_main.
    Root cause: splash_timer_cb navigated to scr_clock instead of
    scr_main. Comment at the call site correctly stated scr_main;
    the code was wrong. Every cold boot landed on the UTC clock
    screen, leaving the driver one extra tap from the odometer.
    Fix: change lv_screen_load_anim target from scr_clock to scr_main.
    Revert: restore scr_clock in splash_timer_cb.

  BUG FIX 2 — setup(): UTC NVS restore bounds check widened -12 → -14.
    Root cause: restore guard was `utcOffset < -12` but utc_minus_cb
    permits pendingUtcOffset down to -14. Offsets of -13 and -14 could
    be set and saved via the UI, then silently reset to UTC_OFFSET_DEFAULT
    on the next power cycle. Fix: change lower bound from -12 to -14.
    Revert: restore `utcOffset < -12`.

  BUG FIX 3 — back_clock_cb(): immediate lblUtcOffset correction.
    Root cause: back_clock_cb invalidated uiCacheUtcOff (0x7F) to force
    a future ui_update() write, but ui_update() guards the lblUtcOffset
    write with !onClockScreen. During the 150 ms slide-out animation
    scr_clock is still the active screen, so ui_update() would not fire
    the correction until after the transition completed — leaving the
    stale pending value briefly visible.
    Fix: write committed utcOffset directly to lblUtcOffset in
    back_clock_cb and set uiCacheUtcOff = utcOffset (no redundant write).
    Revert: restore uiCacheUtcOff = 0x7F; remove direct label write.

  BUG FIX 4 — confirm_clock_cb(): lblClock forced refresh on commit.
    Root cause: confirm_clock_cb invalidated uiCacheUtcOff but not the
    time-string cache (uiCacheSecond / uiCacheTimeStr). After CONFIRM,
    utcOffset changed but lblClock on scr_main would not update until
    the next GPS second tick — up to 1 second of stale displayed time.
    Fix: add uiCacheSecond = 0xFF and uiCacheTimeStr[0] = '\0' in
    confirm_clock_cb to guarantee lblClock refresh on the next tick.
    Revert: remove the two cache invalidation lines.

  BUG FIX 5 — applyTheme(): theme and font picker row labels recolored
    to t.fg.
    Root cause: theme name labels (child index 5 of each themeList row)
    and font preview labels (child index 0 of each fontList row) were
    hardcoded to 0x1A2A6C (deep navy) in buildThemeUI()/buildFontUI().
    applyTheme() recolored row backgrounds to t.bg but did not update
    the label text color. On dark themes (Night Stage, Stealth, Cobalt,
    Ember, etc.) navy text on a dark/black background is illegible.
    Fix: in the existing applyTheme() row-recolor loops, additionally
    set each row's name/preview label text color to t.fg via
    lv_obj_get_child(child, 5) for themeList and lv_obj_get_child(child,
    0) for fontList.
    Revert: remove the lv_obj_get_child / lv_obj_set_style_text_color
    lines added to both loops.
```

## v1.0.23-NeoGPS

```text
  scr_clock UTC offset now uses a pending value pattern matching
  scr_theme and scr_font. ± buttons stage pendingUtcOffset; CONFIRM
  commits to utcOffset and writes NVS; BACK discards the pending value.
  The live clock on scr_main always reflects the last committed utcOffset.

  CHANGE 1 — File-scope declaration.
    pendingUtcOffset (int8_t) added alongside utcOffset.
    btnClockConfirm (lv_obj_t*) added alongside btnClockBack.
    Revert: remove pendingUtcOffset and btnClockConfirm declarations.

  CHANGE 2 — open_clock_cb().
    Seeds pendingUtcOffset = utcOffset on every open so the screen always
    opens showing the current committed value.
    Revert: remove the pendingUtcOffset seed line.

  CHANGE 3 — utc_minus_cb() / utc_plus_cb().
    Now adjust pendingUtcOffset only (no utcOffset write, no NVS write).
    lblUtcOffset updated immediately from pendingUtcOffset; uiCacheUtcOff
    invalidated so ui_update() does not overwrite the pending display.
    Revert: restore utcOffset-- / utcOffset++ and prefs.putChar calls;
      remove pendingUtcOffset adjustments and lblUtcOffset direct writes.

  CHANGE 4 — confirm_clock_cb().
    Commits pendingUtcOffset → utcOffset, writes NVS, invalidates
    uiCacheUtcOff so ui_update() refreshes lblClock on next tick,
    then navigates back to scr_menu via MOVE_RIGHT slide.
    Revert: restore direct lv_screen_load_anim; remove commit/NVS lines.

  CHANGE 5 — back_clock_cb() added.
    Discards pendingUtcOffset (resets to utcOffset) and navigates back
    to scr_menu. btnClockBack now routes to back_clock_cb instead of
    back_to_menu_cb.
    Revert: remove back_clock_cb; restore btnClockBack → back_to_menu_cb.

  CHANGE 6 — buildClockUI().
    btnClockConfirm added at (108, 4, 102×36).
    btnClockBack wired to back_clock_cb instead of back_to_menu_cb.
    Revert: remove btnClockConfirm block; restore back_to_menu_cb.

  CHANGE 7 — applyTheme() clock section.
    btnClockConfirm normal and pressed-state colours added.
    Revert: remove the two lv_obj_set_style_bg_color lines for btnClockConfirm.

  CHANGE 8 — confirm_freset_cb().
    pendingUtcOffset reset to UTC_OFFSET_DEFAULT alongside utcOffset.
    Revert: remove the pendingUtcOffset reset line.
```

## v1.0.22-NeoGPS

```text
  GPS table horizontal scroll eliminated.

  Root cause: lv_table_set_column_width() sets the cell *content* width.
  LVGL adds pad_left (8) + pad_right (4) = 12px overhead per column on top.
  Prior widths (110 + 198 = 308px content) rendered as (122 + 210 = 332px) —
  12px wider than the 320px container, triggering lv_table's default
  horizontal scroll.

  CHANGE 1 — Column widths corrected to absorb cell padding.
    col-0: 110 → 100px content (+ 12px overhead = 112px rendered).
    col-1: 198 → 196px content (+ 12px overhead = 208px rendered).
    Total rendered: 320px — no horizontal overflow.
    Revert: restore col-0 110, col-1 198.

  CHANGE 2 — lv_obj_set_scroll_dir(gpsTable, LV_DIR_VER) added.
    Explicitly restricts scroll to vertical only, preventing any future
    padding or theme change from re-introducing horizontal scroll.
    Revert: remove the lv_obj_set_scroll_dir call.
```

## v1.0.21-NeoGPS

```text
  REJ STP and REJ SAN rows on scr_gps colour-coded via the existing
  gps_table_draw_cb draw event. user_data encoding extended from a 2-bit
  HDOP band to a 6-bit packed word carrying three independent band fields.

  CHANGE 1 — user_data packing.
    GPS_UD_HDOP_SHIFT  = 0, GPS_UD_REJ_SHIFT = 2, GPS_UD_SAN_SHIFT = 4.
    GPS_UD_BAND_MASK   = 0x3u (2 bits per field).
    GPS_UD_PACK / GPS_UD_GET helper macros added above gps_table_draw_cb.
    Boot seed: lv_obj_set_user_data(gpsTable, 0) unchanged — all fields 0.
    Revert: restore 2-bit hdopBand-only encoding in ui_update() and
      GPS_ROW_HDOP-only check in gps_table_draw_cb; remove macros.

  CHANGE 2 — gps_table_draw_cb extended.
    Switch on row: GPS_ROW_HDOP reads hdop_band from bits 0-1;
    GPS_ROW_REJSTP reads rej_band from bits 2-3;
    GPS_ROW_REJSAN reads san_band from bits 4-5.
    Band 1 (amber): 0xCC8800 LV_OPA_30.
    Band 2 (red):   0xCC2200 LV_OPA_40.
    Band 0 (none): early return, no fill override.
    Revert: restore GPS_ROW_HDOP-only check.

  CHANGE 3 — ui_update() rejection counter band computation.
    After writing REJ STP / REJ SAN cell values, computes rej_band and
    san_band (0=0 rejections, 1=amber ≥1, 2=red ≥5) and packs all three
    bands into user_data via GPS_UD_PACK.
    Revert: restore hdopBand-only user_data write.

  REJ thresholds: amber ≥ 1 (any rejection is noteworthy);
    red ≥ 5 (pattern of repeated corruption events).
    LLF intentionally not colour-coded — non-zero counts are expected
    in canopy-heavy stages and would produce false alarms.
```

## v1.0.20-NeoGPS

```text
  GPS diagnostics screen (scr_gps) refactored from manual lv_label pairs
  to a single lv_table widget (gpsTable).

  CHANGE 1 — File-scope declarations.
    Removed: lblGpsSats, lblGpsFix, lblGpsHdop, lblGpsAlt, lblGpsLat,
      lblGpsLon, lblGpsRejStp, lblGpsRejSan, lblGpsLlf (9× lv_obj_t*),
      gpsScrollList (lv_obj_t*), lblGpsHdr[9] (array).
    Added: gpsTable (lv_obj_t*), GPS_ROW_* constants (0-8), GPS_NUM_ROWS.
    Revert: restore 9 value-label pointers, gpsScrollList, lblGpsHdr[9];
      remove gpsTable and GPS_ROW_* constants.

  CHANGE 2 — buildGpsUI().
    gpsScrollList flex-container + 9 row-containers + 18 lv_label children
    replaced with lv_table_create, column width config, cell value init,
    user_data HDOP band seed, and gps_table_draw_cb event registration.
    applyScrollbarStyle() attached to gpsTable directly.
    Revert: restore gpsScrollList and 9-row label loop; remove gpsTable block.

  CHANGE 3 — applyTheme() GPS section.
    9 lblGpsHdr[] recolours + 9 value-label recolours + gpsScrollList bg
    replaced with LV_PART_MAIN bg and LV_PART_ITEMS text/bg colour calls
    on gpsTable, plus lv_obj_invalidate to re-trigger the draw callback.
    Revert: restore individual label recolour loop and gpsScrollList bg line.

  CHANGE 4 — ui_update() GPS block.
    lv_label_set_text / lv_label_set_text_fmt calls replaced with
    lv_table_set_cell_value / lv_table_set_cell_value_fmt on gpsTable.
    HDOP band index (0-3) written to gpsTable user_data each active tick
    followed by lv_obj_invalidate to trigger the draw callback.
    Revert: restore lv_label_set_text calls; remove band/user_data/invalidate.

  NEW — gps_table_draw_cb().
    LV_EVENT_DRAW_TASK_ADDED callback on gpsTable. Intercepts the HDOP row
    fill draw task and overrides colour based on band index in user_data:
      band 2 (amber): 0xCC8800 at LV_OPA_30
      band 3 (red):   0xCC2200 at LV_OPA_40
      bands 0/1:      no override (transparent / green = no highlight)
    Revert: remove gps_table_draw_cb function and event registration.

  lv_conf.h: LV_USE_TABLE must be 1.
```

## v1.0.19-NeoGPS

```text
  LVGL button pattern improvements across all screens.

  CHANGE 1 — btnHold: LV_OBJ_FLAG_CHECKABLE + LV_EVENT_VALUE_CHANGED.
    lv_obj_add_flag(btnHold, LV_OBJ_FLAG_CHECKABLE) added in buildMainUI().
    Event registration changed from LV_EVENT_CLICKED to LV_EVENT_VALUE_CHANGED
    so LVGL tracks checked/unchecked state natively.
    hold_cb logic unchanged; blink timer retained for animated-red behavior.
    Revert: remove LV_OBJ_FLAG_CHECKABLE line; restore LV_EVENT_CLICKED in
    makeBtn call for btnHold.

  CHANGE 2 — btnClearOdo / btnClearInt: press-transition replaces custom timer.
    Custom 200 ms repeating timers (clrOdoPress_timer_cb, clrIntPress_timer_cb),
    darkenStep(), stopClrOdoTimer(), stopClrIntTimer(), file-scope vars
    clrOdoTimer, clrIntTimer, clrOdoStep, clrIntStep, and the per-button
    LV_EVENT_PRESSED / LV_EVENT_RELEASED lambdas removed.
    Replaced with static lv_style_t clrBtnPressedStyle (file-scope, init-once)
    carrying a 1800 ms ease-in background-colour transition from the
    theme button colour to its 20%-darkened equivalent on LV_STATE_PRESSED.
    makeClrBtn() helper (replaces two makeBtn + lambda blocks) creates a CLR
    button with the transition style already attached.
    applyTheme() updated: clr btn pressed-state overrides removed; transition
    style is re-attached after colour update so the transition start colour
    tracks the active theme.
    Revert: restore clrOdoTimer, clrIntTimer, clrOdoStep, clrIntStep vars,
    darkenStep(), clrOdoPress_timer_cb(), clrIntPress_timer_cb(),
    stopClrOdoTimer(), stopClrIntTimer(), and the two LV_EVENT_PRESSED /
    LV_EVENT_RELEASED lambda event registrations; remove clrBtnPressedStyle
    and makeClrBtn().
    lv_conf.h: LV_USE_ANIMATION must be 1 (already required by LVGL core).

  CHANGE 3 — speedCont: lv_obj_create → lv_btn_create with press feedback.
    speedCont promoted from transparent lv_obj_create to lv_btn_create so
    the tap target gives visible press feedback (translucent bg flash on
    LV_STATE_PRESSED). bg_opa LV_OPA_TRANSP in default state preserves the
    invisible look; LV_OPA_20 pressed state gives brief tactile confirmation.
    Click handler logic (speedViewIdx cycle) unchanged.
    applyTheme() gains pressed-state colour for speedCont (theme bg at OPA_20).
    Revert: restore lv_obj_create; remove pressed-state style and applyTheme
    speedCont block.

  CHANGE 4 — btnFresetConfirm: static lv_style_t danger style.
    Two file-scope static styles (dangerBtnStyle, dangerBtnPressedStyle) replace
    the inline lv_obj_set_style_bg_color calls in buildFResetUI().
    applyTheme() override block for btnFresetConfirm removed (danger style
    attached once and never re-applied by theme).
    Revert: remove dangerBtnStyle/dangerBtnPressedStyle declarations and
    applyDangerStyle() call; restore two lv_obj_set_style_bg_color lines in
    buildFResetUI() and restore applyTheme() override block.

  CHANGE 5 — btnUtcMinus / btnUtcPlus: LV_EVENT_LONG_PRESSED_REPEAT added.
    lv_obj_add_event_cb(btn, cb, LV_EVENT_LONG_PRESSED_REPEAT, NULL) added
    for both UTC buttons in buildClockUI(). Enables hold-to-repeat for fast
    UTC offset adjustment across the -14..+14 range.
    Revert: remove the two lv_obj_add_event_cb LONG_PRESSED_REPEAT lines.

  AUDIT FINDING — buttonmatrix for font/theme picker rows NOT implemented.
    The proposed lv_buttonmatrix replacement for font picker rows is
    incompatible with the per-row custom font preview rendering (each row
    renders its font name in its own 24pt typeface). lv_buttonmatrix applies
    a single shared text style to all cells, making per-cell font assignment
    impossible. Theme picker rows retain individual lv_btn_create because
    the 5-colour swatch column cannot be hosted inside a buttonmatrix cell.
    Both pickers retain their existing individual-row architecture unchanged.
```

## v1.0.18-NeoGPS

```text
  Compile fix for lv_span_t incomplete type errors.
  &span->style is not accessible in LVGL 9 because lv_span_t is
  forward-declared opaque in the public headers. The full struct
  definition lives in lv_span_private.h which is not included by
  lvgl.h. Fix: replace all &spanXxx->style with lv_span_get_style(spanXxx)
  which is the public API function returning lv_style_t* for a span.
  Applied to all 12 call sites in buildMainUI(), applyTheme(), applyFont().
  No logic changes.
```

## v1.0.17-NeoGPS

```text
  TOTAL and TRIP readouts converted from separate lv_label pairs
  (lblOdoNum + lblOdoUnit, lblIntNum + lblIntUnit inside flex containers)
  to lv_spangroup widgets (spanOdo, spanInt), each containing two spans:
  a number span at the selected font 36pt and a unit span at
  montserrat_16 (fixed). Both spans share one inline text flow, eliminating
  alignment jitter when numeric values of different character widths update.

  CHANGE 1 — File-scope declarations.
    lblOdoNum, lblOdoUnit, lblIntNum, lblIntUnit (lv_obj_t*) replaced by:
      spanOdo, spanInt           (lv_obj_t*  — lv_spangroup widgets)
      spanOdoNum, spanOdoUnit    (lv_span_t* — inline spans)
      spanIntNum, spanIntUnit    (lv_span_t* — inline spans)
    uiCacheOdo and uiCacheInt cache variables retained unchanged.
    Revert: restore four lv_obj_t* label pointers and four lv_span_t* pointers.

  CHANGE 2 — buildMainUI().
    odoCont and intCont (flex lv_obj containers) removed.
    Replaced with spanOdo and spanInt (lv_spangroup, LV_SPAN_MODE_FIXED,
    centered, 160×50px, same position as prior containers).
    Each spangroup has two spans: Num (36pt selected font) + Unit (montserrat_16).
    Revert: restore odoCont/intCont flex containers and four lv_label children.

  CHANGE 3 — applyFont().
    lv_obj_set_style_text_font(lblOdoNum/lblIntNum) replaced with
    lv_style_set_text_font(&spanOdoNum/spanIntNum->style, f36) +
    lv_spangroup_refr_mode() on each spangroup.
    Revert: restore two lv_obj_set_style_text_font calls.

  CHANGE 4 — applyTheme().
    lv_obj_set_style_text_color for lblOdoNum/lblOdoUnit/lblIntNum/lblIntUnit
    replaced with lv_style_set_text_color on the four span styles +
    lv_spangroup_refr_mode() on each spangroup.
    Revert: restore four lv_obj_set_style_text_color calls.

  CHANGE 5 — ui_update().
    lv_label_set_text(lblOdoNum/lblIntNum) replaced with
    lv_span_set_text(spanOdoNum/spanIntNum) + lv_spangroup_refr_mode().
    Revert: restore two lv_label_set_text calls.

  lv_conf.h: LV_USE_SPAN must be 1.

  Font clip audit (160px container, "999.99" + "mi"):
    All fonts fit except DSEG14 (~162px). Clip accepted — consistent
    with prior LV_LABEL_LONG_CLIP behavior on lblOdoNum/lblIntNum.
```

## v1.0.16-NeoGPS

```text
  Production boot state: all three LED indicators revert to muted grey
  0x888899 on boot. Test green removed.

  LED behavior summary (production):

  GPS: (ledGps) — fix quality
    Grey  0x888899 — no fix (sat < GPS_MIN_SATS)
    Green 0x228B22 blink 500 ms — acquiring (sat ok, HDOP > 2.5)
    Green 0x228B22 steady — locked (sat ok, HDOP ≤ 2.5)

  SATS: (ledSats) — satellite count / fix dimension
    Grey  0x888899 — NA, fewer than 3 satellites
    Amber 0xCC8800 blink 800 ms — 2D fix, exactly 3 satellites
    Green 0x228B22 steady — 3D fix, 4+ satellites

  HDOP: (ledHdop) — horizontal dilution of precision
    Grey  0x888899 — no fix (h ≥ 99.0)
    Green 0x228B22 steady — good (h ≤ 2.5, GPS_MAX_HDOP)
    Amber 0xCC8800 blink 800 ms — degraded (2.5 < h ≤ 3.5, GPS_MAX_HDOP_ODO)
    Red   0xCC2200 blink 250 ms — poor (h > 3.5)

  All LEDs: lv_led_off() never called. lv_led_on() always active.
  Color is the sole state signal. Muted grey = inactive/no-data.
```

## v1.0.15-NeoGPS

```text
  lv_led_off() removed entirely. All LED states now use lv_led_on()
  exclusively. lv_led_off() applies brightness scaling (LV_LED_BRIGHT_MIN
  = 80, ~31%) which darkens colors unpredictably — this is the root cause
  of the GPS black appearance.

  Muted "inactive" state now: lv_led_on() + lv_led_set_color(0x888899).
  0x888899 is a visible mid-grey, clearly distinct from all semantic
  colors and the background 0xDDDDE8.

  Changed: gps_blink_cb, sats_blink_cb, hdop_blink_cb — off-tick now
  calls lv_led_on() + set_color(0x888899) instead of lv_led_off().
  Changed: ui_update() GPS no-fix, SATS NA, HDOP no-fix states.
  No logic changes. No position or timing changes.
```

## v1.0.14-NeoGPS

```text
  lv_led color order fix, HDOP position adjustment, muted color fix.

  CHANGE 1 — lv_led_on() called before lv_led_set_color() for all three
    LEDs in buildMainUI(). In LVGL 9, lv_led_on() sets brightness to
    LV_LED_BRIGHT_MAX and internally resets the color scaling — calling
    it after lv_led_set_color() can overwrite the stored color with the
    default (black). Correct order: lv_led_on() then lv_led_set_color().
    Applied to ledGps, ledSats, ledHdop.

  CHANGE 2 — HDOP label/LED position adjusted to clear text overlap.
    lblHdopStatic: x 238 → 233. ledHdop: x 276 → 281.
    "HDOP:" at montserrat_12 renders ~44px (was estimated at ~34px).
    Group re-centered under MENU button with correct text width.

  CHANGE 3 — Muted no-fix/NA colors in ui_update() updated from near-black
    (0x1A3320 / 0x1A1A33) to visible mid-grey 0x888899. The old colors
    were identical to the near-black muted colors but ui_update() fires on
    the first tick and overwrites the TEST green boot color, causing the
    GPS LED to appear black immediately at boot. 0x888899 is visibly
    distinct from both background 0xDDDDE8 and the active semantic colors.
    Changed in: GPS no-fix branch, SATS NA branch, HDOP no-fix reqCol
    and lv_led_set_color call.
```

## v1.0.13-NeoGPS

```text
  lv_led shape and color-order fixes.

  CHANGE 1 — lv_obj_set_style_radius(led, LV_RADIUS_CIRCLE, 0) added to
    all three LEDs. lv_led in LVGL 9 defaults to radius=0 (square).
    Added immediately after lv_obj_set_style_bg_opa() for ledGps, ledSats,
    ledHdop in buildMainUI().
    Revert: remove the three lv_obj_set_style_radius lines.

  TEST MODE retained from v1.0.12: all three LEDs boot solid green.
```

## v1.0.12-NeoGPS

```text
  lv_led bg_opa fix: lv_led_create() in LVGL 9 defaults to
  bg_opa = LV_OPA_TRANSP, making the LED background invisible regardless
  of lv_led_set_color or lv_led_on calls. Fix: add
  lv_obj_set_style_bg_opa(led, LV_OPA_COVER, 0) immediately after each
  lv_led_create() call in buildMainUI(). One line per LED, three total.
  No other changes. All blink callback and ui_update logic unchanged.

  TEST MODE: All three LEDs boot to solid green (0x228B22) + lv_led_on
  for Wokwi visual verification. Revert each LED to:
    lv_led_set_color(led, lv_color_hex(0x888899 / 0x1A3320 / 0x1A1A33))
    lv_led_off(led)
  per the /* TEST: revert */ comments in buildMainUI().

  CHANGE 1 — lv_obj_set_style_bg_opa(ledGps, LV_OPA_COVER, 0) added.
  CHANGE 2 — lv_obj_set_style_bg_opa(ledSats, LV_OPA_COVER, 0) added.
  CHANGE 3 — lv_obj_set_style_bg_opa(ledHdop, LV_OPA_COVER, 0) added.
```

## v1.0.11-NeoGPS

```text
  GPS fix, SATS, and HDOP indicators on scr_main replaced with lv_led
  widgets. All three display a static text label ("GPS:", "SATS:",
  "HDOP:") beside a 14×14 lv_led. No numeric or text values are shown
  on scr_main for these fields; full detail remains on scr_gps.

  CHANGE 1 — GPS fix lv_led (ledGps) replaces lblSignal GPS line.
    Position: "GPS:" label at (6,8), ledGps 14×14 at (38,9).
    States driven by sat and h in ui_update():
      No fix (sat < GPS_MIN_SATS): lv_led_off(), color 0x1A3320 (muted
        dark green).
      Acquiring (sat >= GPS_MIN_SATS but h > GPS_MAX_HDOP): blink green
        0x228B22 at 500 ms via gpsBlinkTimer.
      Locked (sat >= GPS_MIN_SATS and h <= GPS_MAX_HDOP): lv_led_on(),
        0x228B22, steady.
    lblSignal removed from buildMainUI(), applyTheme(), ui_update().
    New file-scope: ledGps, lblGpsStatic, gpsBlinkTimer, gpsBlinkState,
      gpsBlinkPeriod.
    Revert: restore lblSignal label widget and remove ledGps/lblGpsStatic
      and associated blink state.

  CHANGE 2 — SATS lv_led (ledSats) replaces lblSignal SATS line.
    Position: "SATS:" label at (6,26), ledSats 14×14 at (44,27).
    States driven by sat in ui_update():
      NA  (sat < 3):  lv_led_off(), color 0x1A1A33 (muted dark blue-grey).
      2D  (sat == 3): lv_led_on(), amber 0xCC8800, blink 800 ms.
      3D  (sat >= 4): lv_led_on(), green 0x228B22, steady.
    New file-scope: ledSats, lblSatsStatic, satsBlinkTimer, satsBlinkState,
      satsBlinkPeriod.
    Revert: remove ledSats/lblSatsStatic and associated blink state.

  CHANGE 3 — HDOP lv_led (ledHdop) replaces lblHdop text label.
    Position: "HDOP:" label at (214,44), ledHdop 14×14 at (258,45).
    GPS_MAX_HDOP_ODO 3.5f added (amber band upper bound).
    States driven by h in ui_update():
      No fix (h >= 99.0):          lv_led_off(), color 0x1A1A33.
      Green (h <= GPS_MAX_HDOP):   lv_led_on(), 0x228B22, steady.
      Amber (h <= GPS_MAX_HDOP_ODO): lv_led_on(), 0xCC8800, blink 800 ms.
      Red   (h >  GPS_MAX_HDOP_ODO): lv_led_on(), 0xCC2200, blink 250 ms.
    lblHdop, hdop_blink_cb(), stopHdopBlink(), and all prior hdopBlink*
      file-scope variables removed and replaced with LED-native pattern.
    New file-scope: ledHdop, lblHdopStatic, hdopBlinkTimer, hdopBlinkState,
      hdopBlinkPeriod, hdopBlinkCol.
    Revert: restore lblHdop label widget, hdop_blink_cb(), stopHdopBlink(),
      and remove ledHdop/lblHdopStatic and associated blink state.

============================================================
altura_rally_neogps.ino — Altura Rally Computer  v1.0.10-NeoGPS
```

## v1.0.10-NeoGPS

```text
  Speed container tap-cycle: avg speed and max speed views.

  CHANGE 1 — speedCont promoted to file scope; LV_EVENT_CLICKED handler
    added. Tapping the speed container on scr_main cycles speedViewIdx:
    0 = current speed ("mph"), 1 = avg speed ("avg"), 2 = max speed ("max").
    Tap is ignored while holdDisplay is true. Device always boots to
    speedViewIdx 0 (current speed). speedViewIdx is reset to 0 on
    factory reset.

  CHANGE 2 — clearOdo_cb() and confirm_freset_cb() reset avgSpeed,
    maxSpeed, avgSpeedStartMs, and avgSpeedTimerStarted inside their
    existing dataMutex sections. Avg and max are session values tied to
    the total odometer, so CLR ODO (left long-press) resets both.

  CHANGE 3 — gpsTask() avg/max computation.
    On first fix: avgSpeedStartMs = millis(), avgSpeedTimerStarted = true.
    On every speed-gate pass: maxSpeed updated if currentSpeedMph exceeds it.
    After distance accumulation: avgSpeed = totalTrip / elapsedHours, where
    elapsedHours = (millis() - avgSpeedStartMs) / 3600000.0. Both writes
    are inside the existing dataMutex section.
    Methodology matches reference (gps.ino): wall-clock time from first fix,
    total distance ÷ elapsed time. Adapted to imperial miles (not km).

  CHANGE 4 — ui_update() snapshots avgSpeed and maxSpeed under mutex.
    Display value and unit label selected by speedViewIdx before the
    existing freeze guard. uiCacheSpeedViewIdx tracks the last rendered
    view index; a view change forces an immediate label refresh even if
    the numeric value is unchanged.

  New RallyData fields: avgSpeed, maxSpeed, avgSpeedStartMs,
    avgSpeedTimerStarted.
  New file-scope state: speedViewIdx, uiCacheSpeedViewIdx.
  New file-scope object: speedCont (promoted from buildMainUI local).

============================================================
altura_rally_neogps.ino — Altura Rally Computer  v1.0.0
Target:    Elecrow CrowPanel HMI DIS04028H (ESP32 2.8" V2.1)
Framework: Arduino (PlatformIO / VS Code)
Authors:   Jason Hack, Ciprian Cristea, Eli Goethel

GPS LIBRARY MIGRATION — TinyGPSPlus → NeoGPS (SlashDevin/NeoGPS)
  Base: altura_rally_ciprian.ino (v1.0.4-aw Bronit haversine accumulator,
        no KF, no cal screens, TinyGPSPlus GPS pipeline)
  GPS pipeline: migrated from TinyGPSPlus 1.1.0 to NeoGPS 4.x,
  preserving 1:1 functional parity for all rally logic.

  Why NeoGPS:
    Coherency: NeoGPS accumulates an entire RMC+GGA sentence-set into a
    single gps_fix struct before returning it, eliminating the stale-field
    mixing problem inherent in TinyGPSPlus (e.g. speed from a prior RMC
    paired with location from a new GGA).
    Precision: NeoGPS stores HDOP and coordinates in integer-scaled form
    internally, avoiding floating-point accumulation in the parser itself.
    Performance: smaller code path, no per-byte encode() overhead;
    gps.available(GNSS) returns only on a complete, checksum-valid set.
    Phantom-spike elimination: fix.valid.location is set only when the
    coordinate parses cleanly — no equivalent of TinyGPSPlus's
    GPS_INVALID_F_ANGLE (~1e6) sentinel leaking through isValid().

  GPS pipeline changes (gpsTask):
    #include <TinyGPSPlus.h>         → #include <NMEAGPS.h>
    TinyGPSPlus gps;                 → static NMEAGPS gps; static gps_fix fix;
    while (GNSS.available())         → while (gps.available(GNSS))
      gps.encode(GNSS.read())            fix = gps.read()
    if (gps.location.isUpdated())    → if (!fix.valid.location) { update
                                         display fields; continue; }
    gps.location.isValid()           → fix.valid.location (always true at
                                         this point in the flow)
    gps.location.lat/lng()           → fix.latitude() / fix.longitude()
    gps.speed.kmph()                 → fix.speed_kph()
    gps.speed.mph()                  → fix.speed_mph()
    gps.hdop.hdop()                  → (double)fix.hdop / 1000.0
                                       (NeoGPS stores hdop as uint16 ×1000)
    gps.satellites.value()           → fix.satellites
    gps.time.isValid()&&isUpdated()  → fix.valid.time
    gps.time.hour/minute/second()    → fix.dateTime.hours/minutes/seconds
    TinyGPSPlus::distanceBetween()   → haversineM() local static function
                                       (NeoGPS has no built-in haversine;
                                        formula, Earth radius, and precision
                                        are identical to TinyGPSPlus)
  Required src/ files (add alongside this sketch):
    GPSfix_cfg.h   — enables LOCATION, SPEED, TIME, HDOP, SATELLITES only
    NMEAGPS_cfg.h  — enables RMC+GGA; LAST_SENTENCE=GGA; ACCUMULATE_FIX

Libraries:
  LVGL              9.2.2
  TFT_eSPI          2.5.x (Bodmer)
  XPT2046_Touchscreen 1.4 (Stoffregen)
  NeoGPS            4.x (SlashDevin)   ← replaces TinyGPSPlus

platformio.ini:
  [env:esp32dev]
  platform  = espressif32
  board     = esp32dev
  framework = arduino
  board_build.f_flash = 80000000L
  board_build.flash_mode = qio
  lib_deps  =
    lvgl/lvgl @ ^9.2.2
    bodmer/TFT_eSPI @ ^2.5.43
    paulstoffregen/XPT2046_Touchscreen @ ^1.4
    slashdevin/NeoGPS @ ^4.2.9           ; replaces mikalhart/TinyGPSPlus
  build_flags =
    -DUSER_SETUP_LOADED
    -DILI9341_2_DRIVER
    -DTFT_WIDTH=240
    -DTFT_HEIGHT=320
    -DTFT_MISO=12
    -DTFT_MOSI=13
    -DTFT_SCLK=14
    -DTFT_CS=15
    -DTFT_DC=2
    -DTFT_RST=-1
    -DTFT_BL=27
    -DTFT_BACKLIGHT_ON=1
    -DTOUCH_CS=33
    -DUSE_HSPI_PORT
    -DSPI_FREQUENCY=55000000
    -DSPI_READ_FREQUENCY=20000000
    -DSPI_TOUCH_FREQUENCY=2500000
    -DLV_CONF_INCLUDE_SIMPLE
    -O2
```
