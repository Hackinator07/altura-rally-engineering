# altura_rally_ubx_crowpanel_M9N_35_gpx_logger — implementation plan

Experimental, pre-production data-logger variant of the 3.5" M9N co-driver firmware.
Generated from `altura_rally_ubx_crowpanel_M9N_35` (the master) by `gen_gpx_variant.py`:
same sketch, same CHANGELOG.md, plus three variant-only files kept in this folder:

| file | purpose |
|---|---|
| `build_opt.h` | `-O2 -DALTURA_GPX_LOGGER` — the switch. The master's build_opt.h has no `-D`, so the master builds without any logger code. The flag must reach the separate `.cpp` files, which is why it lives here and not as a `#define` in the `.ino`. |
| `partitions.csv` | 8 MB layout: nvs 0x9000/0x5000 (same offset as production, so settings survive), otadata, app0 3 MB, app1 3 MB, spiffs 1.9 MB, coredump. |
| `PLAN.md` | this file |

Board menu for this variant: ESP32 Dev Module, 240 MHz, **Flash Size 8MB (64Mb)**, **PSRAM Disabled**,
Upload Speed 115200. (Partition Scheme menu is ignored: the folder's partitions.csv wins.)
The master still builds with Flash 4MB / Huge APP — the board menu is global per board, so switch
Flash Size back before building the master.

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
