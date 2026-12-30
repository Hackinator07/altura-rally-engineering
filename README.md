# Altura Rally Engineering

<p align="center">
  <img width="400" alt="loonbrophoto" src="https://github.com/user-attachments/assets/4795f775-3684-4309-998c-90018051f487" />
</p>

A co-driver-first interface tool and rally navigation computer for competitive stage rally use. GPS-derived distance, speed and time, with a GPX logger and a paired driver-facing speedometer.

**Authors:** Jason Hack, Eli Goethel

---

### Table of Contents
<p>
  <a href="#production-units">Production Units</a> <br/>
  <a href="#firmware">Firmware</a> <br/>
  <a href="#altura-button">Altura Button</a> <br/>
  <a href="#features">Features</a> <br/>
  <a href="#building">Building</a> <br/>
  <a href="#documentation">Documentation</a> <br/>
  <a href="#legacy-cyd--neo-6m-project">Legacy: CYD / NEO-6M Project</a> <br/>
  <a href="#licence">Licence</a> <br/>
  <a href="#third-party-software">Third-Party Software</a>
</p>
<br/>

---

## Production Units

Two units, sold as a pair or individually. The 3.5" co-driver unit is the instrument; the 4.3" driver display is optional and takes speed over a serial link from it.

### 3.5" co-driver unit

| Component | Part |
|---|---|
| MCU / Display | CrowPanel ESP32 3.5" (QD354801 / ILI9488, 320 x 480) |
| Touchscreen | XPT2046 resistive |
| GNSS | u-blox NEO-M9N, active antenna |
| GNSS link | HardwareSerial 2, UBX binary |
| Storage | microSD, for GPX tracks and timer runs |
| Wireless | Wi-Fi softAP for the log web page; BLE for the remote button |

The M9N is configured at boot over UBX and parsed as UBX — `NAV-PVT`, `NAV-DOP`, `NAV-EOE` — rather than NMEA. Each epoch closes on `NAV-EOE`, so position, speed and time in a fix always belong together.

### 4.3" driver display

| Component | Part |
|---|---|
| MCU / Display | CrowPanel ESP32-S3 4.3" RGB panel, 480 x 272 |
| Input | speed and distance over serial from the 3.5" unit, 115200 |

---

## Firmware

The source for both shipping builds is in [`firmware/`](firmware/).

| Build | Version | Unit |
|---|---|---|
| [`altura_rally_ubx_crowpanel_M9N_35_gpx_logger`](firmware/altura_rally_ubx_crowpanel_M9N_35_gpx_logger) | v1.7.0-35-M9N-GPX | 3.5" co-driver, all units |
| [`altura_35_updater`](firmware/altura_35_updater) | U1 | 3.5" SD-card updater for one-slot units |
| [`altura_driver_display_4_3_M9N`](firmware/altura_driver_display_4_3_M9N) | v1.2.0-43-M9N | 4.3" driver display |

Each folder carries its full source, the generated font arrays, `build_opt.h`, `partitions.csv`, `sketch.yaml` with the exact FQBN, `OFL.txt`, `FONTS.md` and a `CHANGELOG.md` with the complete change history, newest first.

| Library | Version |
|---|---|
| LVGL | [9.6.0](https://github.com/lvgl/lvgl/tree/v9.6.0) |
| TFT_eSPI (Bodmer) | [2.5.43](https://github.com/Bodmer/TFT_eSPI/tree/V2.5.43) |
| NeoGPS (SlashDevin) | [4.2.9](https://github.com/SlashDevin/NeoGPS/tree/v4.2.9) |
| NimBLE-Arduino (h2zero) | [2.6.0](https://github.com/h2zero/NimBLE-Arduino/tree/2.6.0) |
| XPT2046_Touchscreen (Stoffregen) | [1.4](https://github.com/PaulStoffregen/XPT2046_Touchscreen/tree/v1.4) |

**Framework:** Arduino / ESP32 core [4.0.0](https://github.com/espressif/arduino-esp32/tree/4.0.0)
**RTOS:** FreeRTOS dual-core — GNSS pipeline on Core 0, LVGL UI on Core 1
**Persistence:** ESP32 NVS (odometers, UTC offset, brightness, theme, font, layout)

NeoGPS no longer parses anything on the M9N build — the UBX parser replaced it — but `gps_fix` and `Location_t::DistanceMiles()` are still used, so NeoGPS is compiled in and GPL-3.0 governs the combination.

---

## Altura Button

The hand button is a Holyiot nRF52810 BLE beacon. It is configured from an Android app whose source is in [`AlturaButton/`](AlturaButton/) — Kotlin and Jetpack Compose.

The signed APK is published as a release asset rather than committed, so clones stay small. This link always resolves to the newest release:

**[Download AlturaButton.apk](https://github.com/Hackinator07/altura-rally-engineering/releases/latest/download/AlturaButton.apk)**

| Item | Value |
|---|---|
| Package | `com.alturarally.button` |
| Requires | Android 8.0 (API 26) or later, Bluetooth LE |
| Signing certificate | `C=US, ST=Wisconsin, L=Madison, O=Altura Rally Engineering, CN=Jason Hack` |
| Certificate SHA-256 | `0A:EC:F4:B6:B1:59:59:B0:05:A8:65:0C:DD:9D:9C:31:11:59:DD:47:B7:71:06:86:FE:F1:F0:A2:8C:C0:AB:D1` |

Releases before 2.0.3 were development builds signed with a temporary key. Android will not install 2.0.3 over one of them — the earlier app has to be uninstalled first.

Built with `gradlew assembleRelease`. [`AlturaButton/README.md`](AlturaButton/README.md) covers the signing setup; [`AlturaButton/PROTOCOL.md`](AlturaButton/PROTOCOL.md) documents the beacon's configuration protocol.

---

## Features

The [user manual](Documentation/altura_rally_computer_manual.pdf) covers all of this properly. In brief:

- **Distance** — TOTAL and TRIP odometers, plus RECCE and RECCE10 readouts for note-taking
- **Speed and time** — current, average and max speed; GPS clock with configurable UTC offset
- **Stage timer** — run timing with the last runs retained
- **GPX logger** — tracks and timer runs written to microSD as GPX 1.1, served from a Wi-Fi hotspot at `http://192.168.4.1` with tabs for rides, runs, status and firmware
- **Remote button** — a BLE button for the driver or co-driver, configured from an Android app
- **Display** — 18 themes, 8 numeric fonts, row or column layout, 10 % brightness steps
- **GNSS diagnostics** — fix quality, satellites by constellation, HDOP, rejected steps, AGC and noise
- **Driver display link** — speed pushed to the 4.3" unit over serial

---

## Building

Open the sketch folder in the Arduino IDE. `sketch.yaml` carries the board configuration so the build does not depend on what the IDE last remembered.

Three of the libraries need our settings. They are in [`firmware/library-settings/`](firmware/library-settings/), laid out like the Arduino `libraries` folder: install the library versions listed above, then copy in these four files, replacing any of the same name.

| File | Goes to |
|---|---|
| `lv_conf.h` | `libraries/lv_conf.h`, beside the `lvgl` folder |
| `TFT_eSPI/User_Setup.h` | `libraries/TFT_eSPI/User_Setup.h` |
| `NeoGPS/src/NMEAGPS_cfg.h` | `libraries/NeoGPS/src/NMEAGPS_cfg.h` |
| `NeoGPS/src/GPSfix_cfg.h` | `libraries/NeoGPS/src/GPSfix_cfg.h` |

Firmware v1.7.1 and later for the 3.5" unit is built with NimBLE-Arduino 2.6.1 and one changed file, `NimBLE-Arduino/src/NimBLEScan.cpp`, also in that folder. It carries the library authors' own fix for a scan crash ([d35d507c](https://github.com/h2zero/NimBLE-Arduino/commit/d35d507cd514ca430d01f3e7dce94480a8f5495e)), which the 2.6.1 release does not contain. The v1.7.0 source published here needs neither.

PSRAM must stay **disabled** on the 3.5" build — with it enabled, the SPIRAM support and cache workarounds push the firmware past the IRAM limit and the link fails.

The `_gpx_logger` build differs from the master sketch by `-DALTURA_GPX_LOGGER` in `build_opt.h` and nothing else.

---

## Documentation

| File | What it is |
|---|---|
| [`Documentation/altura_rally_computer_manual.pdf`](Documentation/altura_rally_computer_manual.pdf) | Current user manual for the production units, including the terms of sale |
| `Documentation/altura_manual.md` / `.pdf` | Legacy manual for the CYD / NEO-6M unit |
| `Documentation/altura_hardware.md` / `.pdf` | Legacy hardware notes for the CYD build |
| `Documentation/ESP32-2432S028-*` | CYD schematics, specifications and pinout |

---

## Legacy: CYD / NEO-6M Project

The original Altura was built on the CYD (ESP32-2432S028R) with a u-blox NEO-6M on a 320 x 240 screen. It is kept here in full — `src/`, `include/`, `lib/`, `test/`, `platformio.ini`, the Wokwi simulation files and its documentation — and is not maintained. The production units above superseded it.

### Legacy hardware

| Component | Part |
|---|---|
| MCU / Display | ESP32-2432S028R "Cheap Yellow Display" (CYD) |
| Display driver | ILI9341 (CYD v1/v2) · ST7789 (CYD v3) |
| Touchscreen | XPT2046 resistive |
| GPS module | u-blox NEO-6M (active antenna recommended) |
| GPS UART | HardwareSerial 2 — RX GPIO 22, TX GPIO 27 |

The NEO-6M is configured at boot via UBX binary commands: 57600 baud, 5 Hz update rate, Automotive dynamic model, Static Hold at 40 cm/s, SBAS/WAAS differential corrections enabled, GGA+RMC only (all other sentences disabled). Settings are volatile and re-applied every power cycle.

### Legacy GPS pipeline

NeoGPS was used instead of TinyGPSPlus for one primary reason: **fix coherency**. NeoGPS accumulates an entire RMC+GGA sentence-set into a single `gps_fix` struct before returning it. TinyGPSPlus exposes fields as they arrive — speed from the current RMC can be paired with a location from a stale GGA. In testing that stale-field mixing produced measurable odometer error. NeoGPS eliminates it at the parser level. The production M9N build reaches the same end by a different route: UBX epochs close on `NAV-EOE`.

Odometer accumulation gates:
- Minimum speed: 1.864 mph (stationary noise rejection)
- Speed sanity: rejects any fix where speed changed more than 124 mph since the last accepted fix
- Step cap: rejects any single haversine increment over 1.0 mile (phantom jump guard)
- HDOP gate: amber ≥ 2.5, red > 3.5 (LED indicators only — not an accumulation gate)

NVS saves every 1 mile of accumulation to limit flash wear (~480 writes/day at 60 mph vs. ~7700 writes/day at the prior 100 m threshold).

### Legacy NeoGPS configuration

Two config files must be present alongside the sketch and must be edited inside the PlatformIO libdeps copy (`.pio/libdeps/<env>/NeoGPS/`):

**`GPSfix_cfg.h`** — enables LOCATION, SPEED, TIME, HDOP, SATELLITES only.

**`NMEAGPS_cfg.h`** — critical settings:
- `LAST_SENTENCE_IN_INTERVAL` must be `NMEA_GGA` — the NEO-6M outputs RMC before GGA, so GGA is the sentence that closes each fix set
- `NMEAGPS_ACCUMULATE_FIX` must be enabled
- GSV output must be disabled on the module (handled by UBX init) — trailing GSV sentences disrupt fix coherency

### Legacy build

```ini
[env:esp32dev]
platform  = espressif32
board     = esp32dev
framework = arduino
lib_deps  =
  lvgl/lvgl @ ^9.2.2
  bodmer/TFT_eSPI @ ^2.5.43
  paulstoffregen/XPT2046_Touchscreen @ ^1.4
  slashdevin/NeoGPS @ ^4.2.9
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
  -DTFT_BL=21
  -DTFT_BACKLIGHT_ON=1
  -DTOUCH_CS=33
  -DUSE_HSPI_PORT
  -DSPI_FREQUENCY=55000000
  -DSPI_READ_FREQUENCY=20000000
  -DSPI_TOUCH_FREQUENCY=2500000
  -DLV_CONF_INCLUDE_SIMPLE
```

For CYD v3 (ST7789), replace `-DILI9341_2_DRIVER` with `-DST7789_DRIVER -DTFT_INVERSION_ON -DTFT_RGB_ORDER=TFT_BGR`.

Custom font C files (`b612_*.c`, `din1451_*.c`, `dseg14_*.c`, etc.) live in `src/` alongside the sketch. Each is generated via `lv_font_conv --bpp 2 --range 0x20-0x7E` at 24, 36, and 48pt. Fonts guarded by `#ifdef` fall back to Montserrat if the C files are absent.

### Legacy simulation

The project can simulate in Wokwi (VS Code extension) using `wokwi-ili9341` in `diagram.json`. NVS state persists between simulation runs unless explicitly cleared. There is no `wokwi-st7789` part — the `diagram.json` does not need updating for ST7789 hardware builds.

---

## Licence

The firmware is free software, licensed under the **GNU General Public License, version 3.0**. The full text is in [`LICENSE`](LICENSE).

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more detail.

GPL-3.0 governs the combination because NeoGPS (SlashDevin) is linked into it.

Fonts are not covered by the GPL. They are under their own terms, almost all of them the SIL Open Font License 1.1; each firmware folder carries an `OFL.txt` with every notice, and a `FONTS.md` listing each font file and where it came from.

The Altura Button Android app in [`AlturaButton/`](AlturaButton/) is **not** GPL-3.0. It has no GPL dependency, and is released under the MIT License — see [`AlturaButton/LICENSE`](AlturaButton/LICENSE). The Altura name and loon mark are excluded from it and remain ours; [`AlturaButton/README.md`](AlturaButton/README.md) lists the files that covers.

The terms of sale for a unit — warranty, returns, liability — are in chapter 8 of the [user manual](Documentation/altura_rally_computer_manual.pdf), not here. Nothing in those terms limits the rights GPL-3.0 gives you in the firmware.

---

## Third-Party Software

The copyright notices and licence texts for the software compiled into the units are in [`licenses/`](licenses/), together with our written offer of source code.

| Component | Licence | Notes |
|---|---|---|
| NeoGPS | GPL-3.0 | `gps_fix` and distance maths — the reason the combination is GPL-3.0 |
| LVGL | MIT | Embedded graphics library |
| TFT_eSPI | MIT | TFT display driver, 3.5" unit |
| NimBLE-Arduino | Apache-2.0 | BLE stack for the remote button |
| XPT2046_Touchscreen | MIT | Resistive touch controller |
| FreeRTOS | MIT | Real-time operating system |
| Arduino ESP32 Core | LGPL-2.1 / Apache-2.0 | Hardware abstraction layer |
| Nayuki QR generator | MIT | Wi-Fi join QR code on the hotspot screen |
| TinyGPSPlus | LGPL-2.1 | GNSS parsing, legacy CYD project only |
| Adafruit FT6206 | BSD/MIT | Capacitive touch, Wokwi simulation only |
| AndroidX / Jetpack Compose | Apache-2.0 | Altura Button Android app |
| Holyiot beacon protocol (Michael Sidenius) | MIT | Reverse-engineered protocol the Altura Button app speaks; see `AlturaButton/LICENSE-holyiot-beacon-config.txt` |

**GPS signal standards:** the units operate using GPS L1 C/A signals per the U.S. DoD GPS SPS Performance Standard, 5th Edition (April 2020). The U.S. Government does not guarantee GPS availability and reserves the right to modify or discontinue SPS signals.

**Acknowledgments:** Altura gratefully acknowledges foundational contributions from the University of Michigan, Michigan Technological University, the Free Software Foundation, and the U.S. Department of Defense / U.S. Space Force. We thank the open-source community whose freely shared work made this project possible.
