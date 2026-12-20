# altura_rally_ubx_crowpanel_M9N_35_gpx_logger — implementation plan

Experimental, pre-production data-logger variant of the 3.5" M9N co-driver firmware.
Generated from `altura_rally_ubx_crowpanel_M9N_35` (the master) by `gen_gpx_variant.py`:
same sketch, same CHANGELOG.md, plus three variant-only files kept in this folder:

| file | purpose |
|---|---|
| `build_opt.h` | `-O2 -DALTURA_GPX_LOGGER` — the switch. The master's build_opt.h has no `-D`, so the master builds without any logger code. The flag must reach the separate `.cpp` files, which is why it lives here and not as a `#define` in the `.ino`. |
| `partitions.csv` | 8 MB layout: nvs 0x9000/0x5000 (same offset as production, so settings survive), otadata, app0 3 MB, app1 3 MB, spiffs 1.9 MB, coredump. |
| `PLAN.md` | this file |

Board menu for this variant: ESP32 Dev Module, 240 MHz, **Flash Size 8MB (64Mb)**,
**Partition Scheme "8M with spiffs (3MB APP/1.5MB SPIFFS)"**, **PSRAM Disabled**, Upload Speed 115200.
The master still builds with Flash 4MB / Huge APP — the board menu is global per board, so switch
Flash Size and Partition Scheme back before building the master, and back again before building this.

**Correction, 2026-12-12 (v1.1.33):** an earlier version of this line said the Partition Scheme menu
is ignored because the folder's partitions.csv wins. That is only half true, and the half that is
wrong costs a build. The folder's partitions.csv does produce the partition binary that gets
flashed, but the IDE's **size check uses the menu's scheme**: with the menu left on "Default 4MB
with spiffs" the build failed with "Sketch uses 2708320 bytes (206%) ... Maximum is 1310720 bytes",
and the flash_args said `--flash-size 4MB`. Opening another sketch in the same IDE (the M8 one) had
reset all three settings. Check Tools before every build here; the build log's `--flash-size` line
and the "Maximum is 3342336 bytes" figure are the two things to look for.

**PSRAM is off (decision 2026-11-27):** with Bluetooth + Wi-Fi + PSRAM the link overflows IRAM by
3.7 KB — IRAM is almost all prebuilt IDF code (BT controller 33 KB, FreeRTOS 16 KB, libc 11 KB,
PHY 9 KB, flash driver 9 KB, PSRAM driver 4.3 KB) and the sketch's share is a few hundred bytes.
Dropping the PSRAM driver fits with ~2 KB spare. The alternatives (no BLE button in this variant,
or custom-built core libs with the Wi-Fi/BT IRAM options off) were declined. Consequence: no
"LVGL heap to PSRAM" lever; the internal-RAM measurement in phase 1 decides what fits.

Version string: `FIRMWARE_VERSION_BASE "-GPX"`, menu text `Altura <version>-GPX EXPERIMENTAL`.

## Phase 0 — hardware checks (done 2026-11-27, `altura_test_m9n35_phase0`)

- ESP32-D0WD r1.0 (WROVER-B), 8 MB flash QIO, 4 MB PSRAM working (1 MB write 72 ms / read 44 ms).
- SD slot on its own bus VSPI 18/19/23/5: mounts first try, 30 GB SDHC, write+close 16 ms.
- LVGL draw path, NimBLE scan, Wi-Fi AP and a web server all run together.
- Internal RAM with one LVGL label: 185 KB boot → 117 KB after LVGL → 97 KB after BLE → 33 KB after
  Wi-Fi AP+STA. **The production UI is far heavier than one label, and a TLS handshake needs
  ~40–45 KB contiguous — so GitHub OTA and STA mode are dropped (decision 2026-11-27).**

## Decisions (2026-11-27)

- No GitHub firmware check/install, no TLS, no STA (home-network) mode. Wi-Fi is **AP only**,
  always on, hotspot `ALTURA-xxxx` (xxxx = last two MAC bytes), password `alturarally`.
- Firmware updates: **manual `.bin` upload** from the phone over the hotspot into the other app
  slot (ESP `Update` library), with the 15 s "confirm or roll back" step kept from cyd-gps.
- Units follow the GENERAL screen setting. English only. No rotation, no dev-mode toggle, no touch
  calibration, no 7-segment font, no NEO-8M code.
- Logger status on the GPS screen. Crash/restart diagnostics on serial and the web page only.
- Logger logic (decide / GPX writer / accel timer / runs CSV) in plain C files with PC tests;
  Arduino glue (SD, Wi-Fi, WebServer, LVGL) in `gpx_logger.cpp`.

## Phase 1 — scaffolding + the measurement that counts  (v1.0.43-M9N-35)

1. Master gains the `ALTURA_GPX_LOGGER` hooks (all compiled out without the flag):
   `gpx_logger.h/.cpp` in the sketch folder, `gpxLoggerBegin()` at the end of `setup()`,
   `esp_wifi_stop()` skipped, version suffix, EXPERIMENTAL menu text.
2. `gpxLoggerBegin()` phase-1 content: heap trace before anything, SD mount (VSPI), AP-only
   hotspot, WebServer task on core 0 (`/` JSON status only), heap trace after each step.
   Serial tag `[GPX]`.
3. Generator `gen_gpx_variant.py` (in `$HOME/work`, run from the PC sandbox): copies the master
   folder into this one, renames the `.ino`, leaves the three variant-only files alone.
4. Build, flash, read `[GPX]` lines. Gate: ≥ 25 KB internal free with the full UI, AP and SD up.
   If under: Wi-Fi RX buffers down (esp_wifi init config), smaller web task stack, LVGL screens
   built on demand only (already the case for most), re-measure. No PSRAM lever (see above).

### Phase 1 result (2026-11-27, v1.0.43 → v1.0.47)

Internal RAM free, measured with GPX_TRACE on the unit (3.5" M9N, WROVER-B, PSRAM off):

| after | v1.0.45 (as production) | v1.0.47 (variant) |
|---|---|---|
| boot, GPS probed | 189.7 KB | 189.7 KB |
| lv_init + draw buffers | 124.0 KB (2 × 30 KB — see note) | 155.7 KB (1 × 30 KB) |
| display DMA task + touch | 108.4 KB | 140.2 KB |
| main + menu + splash screens | 81.2 KB | 113.0 KB |
| BLE (NimBLE + controller) | 45.1 KB (36 KB) | 77.0 KB |
| GPS task | 35.9 KB | 67.7 KB |
| SD mount | 7.2 KB (28.5 KB, max_files 5) | 55.9 KB (11.4 KB, max_files 1) |
| BLE shut down | — | 91.5 KB |
| Wi-Fi driver + AP | not possible | 36.2 KB (55.3 KB) |
| web server + 5 KB task | — | 29.8 KB |
| phone associated, page served | — | 23.9 KB free, 16.3 KB minimum |

Verified on the unit: hotspot up, phone connected, `/` served, MENU → GPS → back works.

Decisions taken in phase 1:
- **Hotspot and the BLE hand button are mutually exclusive.** `gpxHotspotSet(true)` shuts NimBLE
  down completely (`gpxBleOff()`, host + controller freed, +36 KB) and `gpxHotspotSet(false)`
  restarts it (`gpxBleOn()` → `bleWanted()`). Stopping the scan alone keeps the memory.
- Variant runs **one** LVGL draw buffer (30,720 B). Production note: the 1/5-screen pair has never
  fitted on the 3.5" M9N (largest block ~110 KB), so production has always used the 1/10 fallback.
- `SD.begin(..., "/sd", 1)`: each FAT file slot costs ~3.4 KB; the logger keeps one file open.
- NimBLE observer-only build flags save no RAM — not used.
- Web task stack 5 KB. SSID from the eFuse MAC (`ALTURA-4529` on the bench unit).
- Remaining levers if a later phase needs them: MENU screen built on demand (+9 KB), BLE advert
  ring parked while the hotspot is up, DMA flush task off while the hotspot is up.
- The hotspot currently starts at boot (measurement build); phase 4 moves it to the WI-FI screen
  toggle, default off, BLE back on when it is switched off.

## Status after the night session 2026-11-28 (v1.0.48 → v1.0.52, unattended)

| phase | state | where |
|---|---|---|
| 2 GPX logger | built, flashed, boot-checked on the unit; logic PC-tested (68 checks) | gpx_decide.c, gpx_format.c, gpx_logger.cpp |
| 3 acceleration timer | built, flashed; logic PC-tested (63 checks, exact on clean data, ±0.03 s with Doppler noise) | accel_timer.c, gpx_logger.cpp, TIMER screen |
| 4 Wi-Fi | hotspot toggle on the WI-FI screen, join QR (decodes with OpenCV) | WI-FI screen, altqr.c |
| 5 web page | built; tested end-to-end in jsdom against a mock server serving a GPX made by the real formatter | web/index.html → web_index.h |
| 6 firmware update | manual .bin upload, rollback-protected (confirmed after 15 s) — **not yet tried on the unit** | gpx_logger.cpp /update |
| 7 restart log | on the phone page STATUS tab | setup() + /api/log |
| 8 field tests | **for Jason**: drive with REC, timer runs, phone download, firmware upload | — |

RAM on the unit, v1.0.52 (internal heap free, IDE Serial Monitor with the link muted):
boot with BLE, logger, writer task 54.6 KB · hotspot + web server up 27.6 KB · with a phone joined ~21 KB
(v1.0.47 measurement: phone association ~6 KB, page request peak ~7 KB). Hotspot off → clean restart → 54.2 KB.

Morning checklist (needs hands, a phone or driving):
1. MENU shows 8 tiles; TIMER and WI-FI screens look right in your themes.
2. WI-FI → ON: the QR joins the phone to ALTURA-4529; http://192.168.4.1 opens the page; OFF restarts (≈6 s).
3. Drive with a fix: GPS screen LOG: REC n; RIDES lists the file; VIEW draws it; download opens in another app.
4. TIMER: stand still → READY → a run → LAST / BEST; RUNS tab shows it.
5. FIRMWARE: upload firmware/altura_M9N_35_gpx_logger_v1.0.52.bin from the phone; after the restart STATUS shows
   the other slot (app1) and, 15 s later, the serial line "new firmware in app1 confirmed".
6. Hand button works again after hotspot OFF.
7. Compile check of the master (Verify, 4 MB / Huge APP) — not done overnight.

Decisions taken during the night (all reversible, all in the changelog):
- **MENU is 4 × 2 tiles of 102 px in the variant** (GENERAL GPS CLOCK TIMER / DISPLAY BUTTON WI-FI F RST/RBT).
  The master keeps 3 × 2. (Departs from "MENU consistent across 3.5" and 4.3"" — variant only.)
- **Hotspot OFF restarts the unit** (≈6 s, TRIP/TOTAL kept). Measured: Wi-Fi gives back only 37 of its 55 KB
  when stopped, so toggling back to BLE without a restart left 15.9 KB free instead of 40.4 KB.
- **Hotspot defaults to OFF** and is remembered (NVS "wifi_on"); the original "always on like cyd-gps" became a
  toggle with the BLE trade-off.
- **Burst flush instead of DMA flush in the variant** (~11 KB for the hotspot; full-screen frame 139 ms vs 122 ms).
- GPX pending buffers 2 × 1.5 KB; GPX file opened per flush ("r+") so the one SD file slot is shared with the web
  server; downloads of the file being recorded are cut at the last flushed point and closed properly.
- Bench hook: serial `M1` mutes the driver-display link until power-off (`R` restarts) so the IDE Serial Monitor is
  readable; `H1`/`H0` hotspot, `S` status, `L` list files, `A` timer state.

## Phase 2 — SD / GPX logger

- `gpx_decide.c`: 5 m spacing, HDOP ≤ 4, sats ≥ 4, jump rejection (2×speed + 15 km/h), new
  `<trkseg>` after a 5 s gap; PC test harness.
- `gpx_writer.c`: 2 KB pending buffer, flush every 2 s on a core-0 writer task, closing tags
  rewritten on each flush so the file is always valid; card lock; new file per power-on and per
  TOTAL reset; ms time, speed/heading/sats/HDOP + `altura:trip` / `altura:total` extensions.
- GPS screen: REC indicator, file name, points, card free; serial commands L (list) D (dump) B (bench).

## Phase 3 — acceleration timer

- GPS-time sampled; mph targets 0–30, 0–60, 0–100, 60–100, ⅛ mile, ¼ mile; km/h set as cyd-gps;
  acc_step interpolation and grade fit from cyd-gps re-implemented in `accel_timer.c` with tests.
- TIMER screen; runs appended to `runs.csv` on the card.

## Phase 4 — Wi-Fi

- AP only, always on; WI-FI screen with SSID, password, IP, client count and a QR login code.

## Phase 5 — web page

- Served from flash (gzip), English, units per GENERAL: rides (GPX list, download, delete, map
  preview via Leaflet from the phone's connection — the unit has no internet), runs (accel CSV,
  phone-side maths as rides.js/runs.js), status, firmware.

## Phase 6 — firmware update (manual only)

- `/firmware` page: upload `.bin` → `Update` into the other slot → reboot → 15 s confirm window,
  else roll back. No GitHub, no TLS.

## Phase 7 — restart log

- Reset reason + last `[GPX]` step in RTC memory; shown on serial at boot and on the status page.

## Phase 8 — hardening / field tests

- Card removal while logging, power loss mid-flush, button-tap counting during a 2 MB download,
  24 h soak with the hotspot up, GPX validity check of every file produced.

## Waiting on an M9N receiver (added 2026-12-12, at v1.1.33)

The bench 3.5" has an M8N that never gets a fix, so nothing below can be written or tested here.
Attach an M9N, then work this list. Findings are numbered as in the code audit of v1.1.29 – v1.1.32;
the detail of 3, 7 and 8 is in the CHANGELOG under v1.1.32, which deliberately left them out.

### Code fixes that need a fix to test

- **Finding 3 — a run's trace start is lost if a false run precedes it.** `gpxTraceDrain()` in
  `gpx_logger.cpp` copies `gpxTrId` and the samples under `gpxAccMux`, then reads `gpxTrDiscard`
  *outside* the lock. If run A ends having reached no target (GPS noise while parked, which is what
  v1.0.58 CHANGE 3 added the discard for) and run B starts before the next 250 ms drain, `gpxTrId`
  already holds B's id: the drain deletes `RUNS/<B's id>.csv`, throws away B's opening samples and
  swallows its `fresh` flag, so B's trace ends up with no `ms,kmh` header and no start. The scenario
  is a car staged at a start line — noise while waiting, then the launch within 250 ms.
  Fix: read and clear `gpxTrDiscard` inside the same critical section and honour it only while
  `gpxTrId` still matches the copied `id`.
  Possible bench reproduction before an M9N arrives: the `-DALTURA_SIM` scripted drive already has a
  parked-with-drift leg followed by a moving one. Check first whether that drift crosses
  `ACC_TRIGGER_KMH` (3.0 km/h); as written it is 0–3 km/h of noise, so it may need nudging.

- **Finding 7 — satellite counts freeze above 50 satellites in view.** `ubxPay` is 608 bytes and
  NAV-SAT is `8 + 12 × numSvs`, so 608 is exactly 50 satellites. The branch requires
  `ubxLen <= sizeof(ubxPay)`, so a longer message is skipped whole. There is no overflow — the
  parser drops the excess bytes — but `ubxSatGps/Gal/Bds/Glo` are never cleared, so the GPS screen
  keeps showing the counts from the last message that fitted. An M9N tracking GPS, GLONASS, Galileo
  and BeiDou under open sky can list more than 50.
  Fix: raise the buffer to 776 bytes (64 satellites, +168 B of RAM), or count during reception
  instead of buffering.

- **Finding 8 — GPS time is used before the receiver has resolved it.** NAV-PVT byte 11 is the
  `valid` bitfield: bit 0 validDate, bit 1 validTime, bit 2 `fullyResolved`. The parser checks bits
  1 and 0 and ignores bit 2. u-blox sets validDate and validTime before UTC is fully resolved, while
  the leap-second offset is still an assumption, and the firmware stamps GPX track points, GPX file
  names and the clock from `fix.valid.date && fix.valid.time`. For the first part of a cold start
  those can be wrong by the leap-second error.
  Fix: require `(tv & 0x07) == 0x07`, or at minimum gate the GPX stamping on it.

### Measurements and checks that need a fix

- Stack sizing for the M9N: the five task stacks are reported on the 10 s status line
  (`stack left web / gps / wr / fl / loop`). Read them under a real 25 Hz fix with the hotspot up,
  not on the bench, before trimming anything.
- Splash-before-GPS-config reorder: measure the boot time cost with a receiver that answers the
  configuration, which the M8N does not.
- Current draw at the battery, metered, with a fix and the hotspot both up.
- Finding 16's clamp (v1.1.33 BUG FIX 1): confirm a standing start still times correctly, and that
  a creeping start no longer produces a start time earlier than the last standing sample.

### Unverified at v1.1.32 but bench-testable without an M9N

- The BRIGHT tile's deferred NVS write (v1.1.32 BUG FIX 2): hold the tile, release, reboot, and
  check the brightness came back.
- The GPS screen's units (v1.1.32 BUG FIX 3): set SPEED to KM/H and DISTANCE to KM, then confirm
  S ACC reads km/h and ALT reads metres.
- Finding 17 (v1.1.33 BUG FIX 2): reset TOTAL while parked to open an empty file, view that ride on
  the hotspot page and press MAP; it should do nothing rather than hide the track drawing.

## Open at v1.1.35 (added 2026-12-12)

Raised while building v1.1.34 and v1.1.35. None of these is started; none blocks anything shipped.

### Retune the REJECTS colour bands for 25 Hz

The row turns amber at 1 rejection and red at 5 (v1.1.0 CHANGE 1, bands inherited from the NeoGPS
branch). Those numbers were chosen when the receiver delivered 10 fixes a second. `M9N_MEAS_MS` is
40 ms, so the M9N delivers 25, and the same count of rejections now accumulates in 40% of the
wall-clock time — the bands trip 2.5x sooner for the same quality of signal.

This was not worth acting on before v1.1.35, because the second figure counted three different
faults at once and there was no way to tell which had driven the count up. With the speed-bound
rejections split out (v1.1.35 CHANGE 1), REJ SAN means the step test alone again, so a stage's
counts are finally evidence of one thing.

Do not guess new numbers. Run a stage, read step / sanity / blackout / speed bound off the GPS
screen, and set the bands from what a known-good run actually produces. Scaling the old numbers by
2.5 would only preserve a threshold nobody measured in the first place.

### Two optional GPS-robustness items, deliberately not built

Both came out of the v1.1.34 review of ArduPilot, PX4 and u-blox practice. Both were left out
because neither is needed to close a known fault, and each adds state to the hot path.

- **Parse NAV-STATUS for `spoofDetState`.** flags2 carries the receiver's own spoofing verdict
  (0 unknown or deactivated, 1 none, 2 indicated). NAV-STATUS is not parsed at all today — the grep
  count is zero. It needs protocol 18 or later and multi-GNSS, both of which this configuration has.
  The reason for caution: a documented test spoofed an M8T without the flag ever firing, so a 2 is
  worth believing and a 1 is not worth trusting. If it is built, it belongs on the GPS screen as
  information, not in the odometer gates.
- **A "healthy for N fixes" settling period before the speed reference is trusted.** v1.1.34's
  `spdTrust` tests each fix on its own; it does not ask whether the receiver has been behaving for a
  while before a reseed adopts a new reference. ArduPilot resets its EKF to GPS after roughly 7 s of
  glitch rather than on the first good sample. The equivalent here would be requiring N consecutive
  trusted fixes before `speedRefValid` is set again. Cheap in code; the open question is what N
  costs at the start of a stage, when the first fixes after a blackout are exactly the ones the
  odometer wants.

### Deferred — the m9v and NeoGPS-era sketches are patched but never compiled

Ten sketches carry the speed-gate latch fix as a text edit only, applied 2026-12-12 and not once put
through a compiler:

- m9v family: `altura_rally_ubx_crowpanel_m9v` v1.0.83-M9V, `altura_rally_udr_crowpanel_m9v` v2.1.9a,
  `..._led_m9v` v2.2.1a, `..._led_smile_m9v` v2.2.2a, `..._led_transit_m9v` v2.2.4a.
- NeoGPS era: `altura_rally_neogps_crowpanel_M8` v1.0.88a, `_imu` v1.0.88a-6M-IMU, `_6M` v1.0.87a,
  `altura_rally_neogps_cyd` v1.0.87a-CYD, `altura_rally_ubx_crowpanel_M9N_35_bench` v1.0.11a.

Each got the same five edits: the `speedRefValid` static, `GPS_SANITY_RESEED_RUN`, the seeding
branch, the accept-path reset and the reject-path run counter. The m9v family took them at file
scope with 0-space indent; the NeoGPS family as function-local statics at 2-space indent, with the
changelog block after line 3.

Before any of these is trusted, open it and Verify it — each board menu differs, and opening one of
these sketches is what reset the 3.5" window's Flash Size and Partition Scheme twice on 2026-12-12.
Check the gpx_logger window's Tools menu after working in any of them.

## Power-mode rework — both 3.5" and 4.3" (added 2026-12-14, at v1.1.35 / v1.0.37-DD43-M9N)

Agreed design, not yet built. Software only: no divider, no sense line, no hardware change of any
kind. Applies to altura_rally_ubx_crowpanel_M9N_35* and altura_driver_display_4_3_M9N, which carry
identical battery code (batUsb, batBackstop, batShutdown, esp_deep_sleep_start).

### What happened, 2026-12-13/14

A 3.5" bench unit on USB power, left overnight in BATTERY mode, ran its modelled estimate down to
BAT_SHUTDOWN_PCT, showed the LOW BATTERY countdown to an empty room, and deep-slept with TFT_BL
driven low and pin-held. Found next morning: black screen, unit apparently dead, 3.29 V still at the
module. The POWER pop-up seen on the next boot was the automatic bat_bs breadcrumb report, not a
pop-up anyone opened. batOnSec read 11h 01m, which is accumulated powered-on time from NVS and not
continuous uptime - it does not contradict the deep sleep.

### Why no amount of sensing fixes it

There is no battery or VBUS sense line on either board and none can be added. The 4.3" V2.1
schematic (CrowPanel ESP32 Display-4.3-inch-V2.1-20240314.sch) was read directly and settles it:

- USB_D+ / USB_D- reach only U6, a CH340C. The ESP32-S3's native USB pins are not connected to the
  USB-C port, so USB.vbusPresent() and HWCDC::isPlugged() have nothing to report.
- U6's VCC and V3 sit on 3V3, not VBUS, so the bridge is powered on battery too and none of its
  lines indicate USB presence.
- U26, the 4054A charger, has VCC on VBUS and BAT on BAT+, but its CHRG / STAT pin is not connected
  to anything.
- VBUS, BAT+, VIN and VIN2 touch no GPIO at all.

batUsedMah is therefore an open-loop coulomb count from fixed constants (BAT_I_BASE_MA 140,
BAT_I_BL_MA 130, BAT_I_RING_MA 20, BAT_I_BLE_MA 50, BAT_I_AP_MA 100, BAT_I_SD_MA 10). It always
falls, by construction, and nothing can contradict it. Every rule below follows from that one fact:
the estimate is a guess, so it may inform, nag or dim, but it must never terminate anything.

### Tiers

| Modelled SoC | Shown | Save cadence |
| --- | --- | --- |
| <= BAT_LOW_PCT (15%) | amber battery indicator only, no panel | 60 s (unchanged) |
| <= BAT_SHUTDOWN_PCT (5%) | persistent banner: BATTERY LOW - CONNECT POWER | 15 s |
| <= 0% | persistent banner: BATTERY ESTIMATE EMPTY - CONNECT POWER | 15 s |

The banner is visible at those tiers whatever the unit is doing - moving or parked, touched or not -
and never covers the odometer. It is the only element that reliably reaches a human, because it does
not depend on guessing when one is present.

### The panel opens on touch, never on absence

This is the core inversion. Today batWarnShow() fires after BAT_IDLE_MS (60 s) stationary AND
untouched, which is proof a human is NOT there. Instead: while in a <= 5% tier, the first touch after
entering that tier opens the panel once.

```text
LOW BATTERY
Estimated charge is empty.
Connect power, or this unit may stop
without warning.

[ ALREADY ON POWER ]      [ DISMISS ]
```

- ALREADY ON POWER - sets batUsb = true, stops counting, persists. One tap, permanent.
- DISMISS - banner stays; the panel does not reopen for 15 minutes (reuse BAT_POSTPONE_MS).

Wording rule: the headline states the action, not the internal state. "USB: running hardwired" named
a mode flag and expected the reader to translate it; for a decision made in seconds that is useless.

### Guards

1. No automatic deep sleep at any tier. batShutdown() becomes reachable only from an explicit
   SHUT DOWN button inside the panel. This single change removes the observed failure.
   Justification for retiring it: its two purposes were over-discharge protection and saving state
   before collapse. The cells in use have their own discharge-protection PCB, which is hardware and
   reliable where the estimate is a guess; and the 15 s saves cover the state. Nothing is left.
2. Never open the panel while in motion - banner only. Nothing modal lands over the odometer at
   speed.
3. Motion must be STICKY. Today `moving` reads rally.currentSpeed, which gpsStalled zeroes after
   GPS_STALL_MS (1 s) without an epoch, so a GPS blackout makes the unit believe it is parked. A
   tunnel, canyon or antenna fault plus a low estimate is the one path by which today's firmware can
   go dark at speed. Replace with: speed >= BAT_MOVING_MPH, OR a moving fix within the last 5
   minutes, OR the GPX logger holding an open file with recent points.

### The default, resolved

bat_usb currently defaults to false (BATTERY), which is the dangerous default for a unit that spends
most of its life hardwired into a car. Flipping it to true is also wrong: it silently disables the
estimate and every warning for a genuine battery user.

So do not guess. On first boot and after F RESET, with no stored bat_usb key, show a one-time POWER
SOURCE prompt - hardwired or battery. Until it is answered, count nothing and warn about nothing.
Fielded units keep whatever they already have stored.

### Accepted cost

No automatic over-discharge protection in firmware. A genuinely flat cell now discharges until the
pack's protection circuit cuts off, and the unit dies without a clean shutdown. The 15 s saves at
the low tiers bound the odometer loss to seconds. This is a deliberate trade: for a rally unit, a
dark screen mid-stage is worse than an ungraceful power loss, and the pack protects itself.

### 4.3" differences

Same tiers, same touch-to-open rule, same removal of automatic sleep, same first-run prompt. It has
no GPS of its own, so its motion guard comes from the speed it already receives over the link rather
than from rally.currentSpeed.

### Revision order

1. 3.5": retire automatic batShutdown(), add the SHUT DOWN button. Smallest change, removes the
   failure on its own, and is worth shipping before anything else.
2. 3.5": banner tiers and the touch-to-open panel, with the reworded text.
3. 3.5": sticky motion.
4. 3.5": first-run POWER SOURCE prompt.
5. 4.3": the same four, in the same order.

Note on versioning: the manual hardcodes FW_35 in D:\Altura\manual\content.py, so any 3.5" version
bump pulls a manual rebuild with it. Batch these revisions rather than bumping once per step.


### As built on the 3.5" — v1.3.0 to v1.5.0 (2026-12-16)

The sections above are the design as agreed on 2026-12-14 and are kept as written. Four things
changed before or during the build; where they differ, this section is what shipped.

1. No SHUT DOWN button (Guards, item 1). The unit has a physical power button, so batShutdown() was
   deleted outright in v1.3.0 rather than moved behind a control.
2. No first-run POWER SOURCE prompt (The default, resolved). A unit moves between pack and vehicle
   power in service, so one answer at first boot is no better than a default. v1.4.0 CHANGE 1
   defaults bat_usb to true (WIRED) when the key is absent; stored choices are kept.
3. Sticky motion became confirmedStill (Guards, item 3). Not "speed OR a moving fix in the last
   5 minutes OR an open GPX file", but: still = rally.locValid && speed < BAT_MOVING_MPH, and
   confirmedStill = still, uninterrupted, for BAT_STILL_MS (5 min). Moving or unknown restarts the
   clock. Sampled in batBackstop() under the mutex it already takes; gpsTask is untouched.
4. The banner became a badge, and there is no amber tier (Tiers). scr_main has no room for a strip:
   the speed readout holds x 140-340 from y 48 to 141, with the fix LEDs to its left and HDOP and
   the battery box to its right. The battery box itself turns into a solid red badge, 108 x 36 at
   x 369-476 — LOW / PLUG IN at <= 5 %, EMPTY / PLUG IN at zero. The <= 15 % tier keeps the red
   glyph and time it already had. The readout is time only; there is no percentage.

Shipped, by version:
  - v1.3.0  automatic shutdown removed; static dismissible panel; POWER screen.
  - v1.3.2  pop-ups on lv_layer_top(); F RESET and REBOOT as POWER tiles; 4-across grid.
  - v1.3.3 / v1.3.4  WIRED naming; CHARGED no longer changes the power source.
  - v1.4.0  default WIRED; confirmedStill; badge; panel opens on the first touch after arming
            (batTouchPoll() from loop()); 15 s saves at <= 5 %; BAT_IDLE_MS removed.
  - v1.5.0  USAGE tile and screen; ledger in NVS namespace "usage", which F RESET does not reach;
            REPLACE BATTERY behind the shared confirm (POP_REPLACE).

v1.4.0 and v1.5.0 were written without a compile. Bench checks are listed at the foot of each
block in CHANGELOG.md.

For the 4.3" this is the list to mirror, with its own constants and geometry: default WIRED,
confirmedStill with the link-staleness term described below in place of rally.locValid, the badge,
touch-to-open, the 15 s tier, and USAGE in its own namespace with REPLACE BATTERY inside it.


## 4.3" parity — battery, F RESET and REBOOT (noted 2026-12-16)

DONE 2026-12-16 in v1.1.0-43-M9N, compiled and flashed. The notes below are the plan as written
before the build; what shipped differs from them in these ways:
  - The panel is 480 x 272, not 800 x 480. POWER uses MENU's own grid: three 132 x 92 tiles across
    (source, CHARGED, USAGE) and two centred beneath (F RESET, REBOOT).
  - The pill keeps "USB" beside the USB glyph when wired. Every other control says WIRED.
  - confirmedStill uses loc = linkOkNow() && linkFix in place of rally.locValid.
  - USAGE has four rows. "Tracking since" and "Battery age" need a date and the link carries none.
  - The confirm pop-up is built once on lv_layer_top() (buildConfirmPop()); scr_freset is kept but
    is no longer reachable from MENU.
Also 2026-12-16: v1.5.2-35-M9N fixes "--" shown beside the USB glyph on a 3.5" that boots WIRED.
Written, mirrored, NOT yet flashed.

Parity is on BEHAVIOUR, not on constants: the hardware differs. The two share the shape of the
battery code — batUsb, batBackstop, batShutdown, esp_deep_sleep_start — and the same cell, so
BAT_CELL_NAMEPLATE_MAH 4000 / BAT_USABLE_FRAC 0.80 / BAT_CAPACITY_MAH 3200 (was 5000 / 4000 until
v1.5.1-35-M9N and v1.0.39-43-M9N, 2026-12-16) are identical and
carry the same unverified nameplate. Everything below that is per-platform:

  - Draw. 4.3": BAT_I_BASE_MA 100, BAT_I_BL_MA 180 (ESP32-S3 + RGB panel; more backlight, less
    base). 3.5": 140 and 130, plus BAT_I_BLE_MA / BAT_I_AP_MA / BAT_I_SD_MA terms the 4.3" has no
    equivalent for. Do not copy these across in either direction.
  - Motion. The 4.3" has no GPS; BAT_MOVING_MPH keys off link speed from
    "$ASPD,ddd.d,f[,M|K]". The payload does carry speed with a unit letter, so sticky motion has
    a source — but see below.

v1.3.0-35-M9N changed the 3.5" only. The 4.3" still has the automatic shutdown and is still
exposed to the 2026-12-14 failure.

To mirror, in this order:
  1. Retire automatic batShutdown() and delete the function, as 3.5" v1.3.0 CHANGE 1. Same
     reasoning: no sense line, physical power button, pack protection PCB.
  2. Static dismissible warning with the same DISMISS / ON POWER wording.
  3. POWER screen with the PWR/RST tile, F RESET and REBOOT inside. The 4.3" is 800 x 480, so
     none of the 3.5" geometry transfers; its menu row 2 already centres (R2X0 / R2X1), so the
     same centring approach applies at that screen's own tile size.
  4. Then steps 2-4 of the power-mode rework, and service life, matching whatever the 3.5" ships.

Open for the 4.3" specifically: the GPS-blackout hole exists there one layer out. On the 3.5" a
GPS stall zeroes rally.currentSpeed and the unit believes it is parked. On the 4.3" a LINK stall
does the same: if the 3.5" stops sending $ASPD, the 4.3" sees zero speed while the car is moving.
Its sticky-motion guard therefore needs a link-staleness term as well as a speed term — treat a
stale link as "unknown", not as "stationary". linkNew already tracks whether a valid $ASPD has
arrived; that is the hook.
