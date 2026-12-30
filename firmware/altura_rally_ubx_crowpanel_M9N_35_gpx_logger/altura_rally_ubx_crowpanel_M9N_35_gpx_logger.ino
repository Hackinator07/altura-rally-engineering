// ============================================================
// altura_rally_ubx_crowpanel_M9N_35.ino — Altura Rally Computer  v1.6.0-35-M9N
//
// Change history: CHANGELOG.md in this sketch folder, newest first.
// Every change gets a block there (version, CHANGE / BUG FIX, WAS, NOW,
// Scope, Revert); the change sites keep their version-keyed comments.
// ============================================================

#include <NMEAGPS.h> /* NeoGPS — replaces TinyGPSPlus (v1.0.0-NeoGPS CHANGE 1) */
#include <HardwareSerial.h>
#include <Preferences.h>
#include <esp_task_wdt.h>
#include <esp_wifi.h>
#include <esp_bt.h>
/* v1.1.23-M9N-35 CHANGE 1 — moved up from the splash section: altRestartShield() uses the same
   bitmap and is defined ~3,500 lines earlier. The header is #pragma once, so the splash's own
   include below is now a no-op and was left in place. */
#include "loon_argb8888.h"
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>
#include <stdarg.h> /* v1.2.1-NeoGPS-35 CHANGE 1 — va_list for gpsCellFmt() */
#include <esp_sleep.h> /* v1.0.7-M9N-35 CHANGE 1 — backstop deep sleep */
#include <driver/gpio.h> /* v1.0.7-M9N-35 CHANGE 1 — gpio_hold_en / gpio_hold_dis */
/* v1.0.11-M9N-35 CHANGE 8 — BLE hand button (Holyiot 21011 beacon, scan only, no connection).
   Comment out to build without the BLE stack. */
#define ALTURA_BLE_BUTTON
#ifdef ALTURA_BLE_BUTTON
#include <NimBLEDevice.h>            /* v1.7.1-35-M9N BUG FIX 1 — NimBLE-Arduino 2.6.1 (h2zero) plus upstream commit d35d507c, see CHANGELOG.md; was 2.6.0 (this comment still said 2.5.2) */
#include "esp32-hal-alloc-ble-mem.h" /* core: keep the BLE controller memory (NimBLE does not set this flag) */
#endif
/* v1.0.43-M9N-35 CHANGE 1 — GPX-logger variant. The switch is -DALTURA_GPX_LOGGER in build_opt.h of the
   generated altura_rally_ubx_crowpanel_M9N_35_gpx_logger folder (not a #define here: it has to reach
   gpx_logger.cpp). This master folder's build_opt.h has no -D, so nothing below changes its firmware. */
#include "gpx_logger.h"
#include "sim_route.h" /* v1.0.69-M9N-35 CHANGE 1 — empty unless ALTURA_SIM */
#include "service_code.h" /* v1.7.0-35-M9N CHANGE 1 — the battery service code; the same file as in the 4.3" sketch */
#ifdef ALTURA_GPX_LOGGER
#include "altqr.h" /* v1.0.52-M9N-35 CHANGE 1 — WI-FI screen join QR (Nayuki QR generator, MIT) */
#endif
#ifdef ALTURA_GPX_LOGGER
#define GPX_TRACE(tag) gpxHeapTrace(tag) /* v1.0.45-M9N-35 CHANGE 1 — setup() heap trace, variant only */
#else
#define GPX_TRACE(tag) ((void)0)
#endif
/* v1.1.31-M9N-35 CHANGE 1 — memory diagnostic build (-DALTURA_MEMDIAG in build_opt.h). It defines
   MEMDIAG, which childReady() has called inside #ifdef MEMDIAG since v1.0.11-M9N-35 without the
   macro ever being defined anywhere: the hooks were dead code. Production builds set no such flag
   and compile none of this. */
#if defined(ALTURA_MEMDIAG) && defined(ALTURA_GPX_LOGGER)
#include <esp_heap_caps.h>
#define MEMDIAG(tag) gpxHeapTrace(tag)
#endif

// =====================
// ====== CONFIG =======
// =====================
// Portrait native dims passed to lv_tft_espi_create — LVGL rotates to landscape
// via lv_display_set_rotation(LV_DISPLAY_ROTATION_90). UI layout coords are 320x240
// (unscaled in this version; canvas is 480x320 — see v1.0.0-NeoGPS-35 CHANGE 1).
#define SCREEN_WIDTH 320  /* v1.0.0-NeoGPS-35 CHANGE 1 — was 240 (QD354801 / ILI9488 320x480) */
#define SCREEN_HEIGHT 480 /* v1.0.0-NeoGPS-35 CHANGE 1 — was 320 */
/* v1.0.0-NeoGPS-35 CHANGE 2 — GPS UART header selection (UART2 peripheral either way).
   ALTURA_GPS_UART0 defined   → "UART0" header: IO3_RXD / IO1_TXD. Shares the CH340 USB
                                 bridge pins: no Serial Monitor, and panic/backtrace output is
                                 NOT visible on USB once GNSS.begin() has claimed GPIO1.
   ALTURA_GPS_UART0 undefined → GPIO_D header: IO25 (RX) / IO32 (TX). Keeps UART0 on USB for
                                 the Serial Monitor and crash backtraces. Requires the Dual
                                 Button unit to move to the I2C header (DUAL_BTN_* 21/22). */
//#define ALTURA_GPS_UART0
#ifdef ALTURA_GPS_UART0
#define GPS_RX_PIN 3 /* v1.0.0-NeoGPS-35 CHANGE 2 — was 16; 3.5" V2.2 "UART0" header IO3_RXD (UART2 via GPIO matrix) */
#define GPS_TX_PIN 1 /* v1.0.0-NeoGPS-35 CHANGE 2 — was 17; 3.5" V2.2 "UART0" header IO1_TXD */
#else
#define GPS_RX_PIN 25 /* v1.0.0-NeoGPS-35 CHANGE 2 — was 16; 3.5" V2.2 GPIO_D header IO25 (1 kΩ series R18) */
#define GPS_TX_PIN 32 /* v1.0.0-NeoGPS-35 CHANGE 2 — was 17; 3.5" V2.2 GPIO_D header IO32 (1 kΩ series R25) */
#endif

#define TOUCH_CS 12 /* v1.0.0-NeoGPS-35 CHANGE 3 — was 33; V2.2 schematic IO12_TP_CS (confirmed working v1.1.1) */
// TOUCH_IRQ (GPIO 36) intentionally not defined — tirqTouched() removed in v2.2.6.
// XPT2046_Touchscreen constructed with 255 (no IRQ pin) so the driver
// does not configure or poll GPIO 36. touch.touched() queries via SPI only.
#define TOUCH_MOSI 13
#define TOUCH_MISO 33 /* v1.0.0-NeoGPS-35 CHANGE 3 — was 12; V2.2 schematic IO33_TFT_SDO/TP_OUT (confirmed working v1.1.1) */
#define TOUCH_CLK 14

/* v1.0.0-NeoGPS-35 CHANGE 5 — Phase 1/2 touch calibration diagnostic.
   Comment out to restore the LLF row to its normal content. */
//#define ALTURA_TOUCH_DIAG /* v1.2.1-NeoGPS-35 CHANGE 2 — off: touch confirmed on hardware; LLF row and clock pill back to normal */

// v1.0.87-NeoGPS CHANGE 2 — M5Stack Dual Button unit pin assignments.
// v1.0.88-NeoGPS CHANGE 1 — pins corrected 21/22 → 25/32. The unit is wired
// to the CrowPanel GPIO_D connector, which exposes GPIO25 and GPIO32 (per
// hardware inspection). GPIO21/22 carry nothing on this board — the v1.0.87
// values were carried over from the M9V variant and the polling block read
// floating pins, so physical presses were never detected.
// The module has its own resistor network (10 kΩ pull-up to VCC, 20 kΩ to GND);
// pressing a button pulls its output LOW — active-low logic.
// GPIO25 (DAC1) and GPIO32 (ADC1) are unused by this firmware and are
// ordinary input-capable GPIOs — neither is input-only or a strapping pin.
// NOTE — A/B ↔ 25/32 assignment assumes blue on GPIO25. If testing shows
// blue clears TRIP instead of TOTAL, swap the two pin numbers below.
/* v1.0.0-NeoGPS-35 CHANGE 2 — Dual Button pins follow the GPS header choice:
   GPS on UART0 header → buttons stay on GPIO_D 25/32 (v1.0.88 assignment);
   GPS on GPIO_D header → buttons move to the I2C header 21/22 (IO21_SCL / IO22_SDA,
   1 kΩ pull-ups to 3V3 on the board; the unit's own divider still reads LOW when pressed). */
#ifdef ALTURA_GPS_UART0
#define DUAL_BTN_A_PIN 25 /* Blue button A — clears TOTAL (clearOdo_cb) — v1.0.88-NeoGPS CHANGE 1: was 21 */
#define DUAL_BTN_B_PIN 32 /* Red  button B — clears TRIP  (clearInt_cb) — v1.0.88-NeoGPS CHANGE 1: was 22 */
#else
#define DUAL_BTN_A_PIN 21 /* Blue button A — clears TOTAL — v1.0.0-NeoGPS-35 CHANGE 2: I2C header IO21_SCL */
#define DUAL_BTN_B_PIN 22 /* Red  button B — clears TRIP  — v1.0.0-NeoGPS-35 CHANGE 2: I2C header IO22_SDA */
#endif

/* v1.3.0-NeoGPS-35 CHANGE 1 — speed link to the 4.3" driver display:
   $ASPD lines on UART0 TXD0 (IO1, "UART0" header J10) at 115200, every fix.
   Comment out to stop transmitting. Cannot coexist with ALTURA_GPS_UART0. */
#define ALTURA_SPEED_LINK
#define SPEED_LINK_BAUD 115200 /* v1.3.0-NeoGPS-35 CHANGE 1 — shared with the Serial Monitor / ROM boot log rate */
#if defined(ALTURA_SPEED_LINK) && defined(ALTURA_GPS_UART0)
#error "ALTURA_SPEED_LINK uses the UART0 header (IO1/IO3); it cannot be used with ALTURA_GPS_UART0 (GPS on the same pins)."
#endif

//#define ALTURA_RICHO /* v1.0.9-M9N-35 CHANGE 2 — on only in the generated _RICHO folder (see the changelog) */
//#define ALTURA_ARGONAUT /* v1.0.15-M9N-35 CHANGE 1 — on only in the generated _ARGONAUT folder (see the changelog) */
#define FIRMWARE_VERSION_BASE "v1.7.2-35-M9N" /* v1.7.2-35-M9N; v1.7.1-35-M9N; v1.7.0-35-M9N; v1.6.1-35-M9N; v1.6.0-35-M9N; v1.5.5-35-M9N; v1.5.4-35-M9N; v1.5.3-35-M9N; v1.5.2-35-M9N; v1.5.1-35-M9N; v1.5.0-35-M9N; v1.4.0-35-M9N; v1.3.4-35-M9N; v1.3.3-35-M9N; v1.3.2-35-M9N; v1.3.1-35-M9N; v1.3.0-35-M9N; v1.2.0-35-M9N; v1.1.39-35-M9N; v1.1.38-35-M9N — v1.1.38-35-M9N CHANGE 5: version scheme is now v[VERSION]-[DISPLAY]-[GPS], matching the 4.3" from v1.0.38-43-M9N. Earlier entries keep the name they shipped under. v1.1.37-M9N-35; v1.1.36-M9N-35; v1.1.35-M9N-35; v1.1.34-M9N-35; v1.1.33-M9N-35; v1.1.32-M9N-35; v1.1.31-M9N-35; v1.1.30-M9N-35; v1.1.29-M9N-35; v1.1.28-M9N-35; v1.1.27-M9N-35; v1.1.26-M9N-35; v1.1.25-M9N-35; v1.1.24-M9N-35; v1.1.23-M9N-35; v1.1.22-M9N-35; v1.1.21-M9N-35; v1.1.20-M9N-35; v1.1.19-M9N-35; v1.1.18-M9N-35; v1.1.17-M9N-35; v1.1.16-M9N-35; v1.1.15-M9N-35; v1.1.14-M9N-35; v1.1.13-M9N-35; v1.1.12-M9N-35; v1.1.11-M9N-35; v1.1.10-M9N-35; v1.1.9-M9N-35; v1.1.8-M9N-35; v1.1.7-M9N-35; v1.1.6-M9N-35; v1.1.5-M9N-35; v1.1.4-M9N-35; v1.1.3-M9N-35; v1.1.2-M9N-35; v1.1.1-M9N-35; v1.1.0-M9N-35; v1.0.99-M9N-35; v1.0.98-M9N-35; v1.0.97-M9N-35; v1.0.96-M9N-35; v1.0.95-M9N-35; v1.0.94-M9N-35; v1.0.93-M9N-35; v1.0.92-M9N-35; v1.0.91-M9N-35; v1.0.90-M9N-35; v1.0.89-M9N-35; v1.0.88-M9N-35; v1.0.87-M9N-35; v1.0.86-M9N-35; v1.0.85-M9N-35; v1.0.84-M9N-35; v1.0.83-M9N-35; v1.0.82-M9N-35; v1.0.81-M9N-35; v1.0.80-M9N-35; v1.0.79-M9N-35; v1.0.78-M9N-35; v1.0.77-M9N-35; v1.0.76-M9N-35; v1.0.75-M9N-35; v1.0.74-M9N-35; v1.0.73-M9N-35; v1.0.72-M9N-35; v1.0.71-M9N-35; v1.0.70-M9N-35; v1.0.69-M9N-35; v1.0.68-M9N-35; v1.0.67-M9N-35; v1.0.66-M9N-35; v1.0.65-M9N-35; v1.0.64-M9N-35; v1.0.63-M9N-35; v1.0.62-M9N-35; v1.0.61-M9N-35; v1.0.60-M9N-35; v1.0.59-M9N-35; v1.0.58-M9N-35; v1.0.57-M9N-35; v1.0.56-M9N-35; v1.0.55-M9N-35; v1.0.54-M9N-35; v1.0.53-M9N-35; v1.0.52-M9N-35; v1.0.51-M9N-35; v1.0.50-M9N-35; v1.0.49-M9N-35; v1.0.48-M9N-35; v1.0.47-M9N-35; v1.0.46-M9N-35; v1.0.45-M9N-35; v1.0.44-M9N-35; v1.0.43-M9N-35; v1.0.42-M9N-35; v1.0.41-M9N-35; v1.0.40-M9N-35; v1.0.39-M9N-35; v1.0.38-M9N-35; v1.0.37-M9N-35; v1.0.36-M9N-35; v1.0.35-M9N-35; v1.0.34-M9N-35; v1.0.33-M9N-35; v1.0.32-M9N-35; v1.0.31-M9N-35; v1.0.30-M9N-35; v1.0.29-M9N-35; v1.0.28-M9N-35; v1.0.27-M9N-35; v1.0.26-M9N-35; v1.0.25-M9N-35; v1.0.24-M9N-35; v1.0.23-M9N-35; v1.0.22-M9N-35; v1.0.21-M9N-35; v1.0.20-M9N-35; v1.0.19-M9N-35; v1.0.18-M9N-35; v1.0.17-M9N-35; v1.0.16-M9N-35; v1.0.15-M9N-35; v1.0.14-M9N-35; v1.0.13-M9N-35; v1.0.12-M9N-35; v1.0.11-M9N-35; v1.0.10-M9N-35; v1.0.9-M9N-35; v1.0.8-M9N-35; v1.0.7-M9N-35; v1.0.6-M9N-35; v1.0.5-M9N-35; v1.0.4-M9N-35; v1.0.3-M9N-35; v1.0.2-M9N-35; v1.0.1-M9N-35; v1.0.0-M9N-35 — NEO-M9N build, from v1.3.11-NeoGPS-35; v1.3.10-NeoGPS-35; v1.3.9-NeoGPS-35; v1.3.8-NeoGPS-35; v1.3.7-NeoGPS-35; v1.3.6-NeoGPS-35; v1.3.5-NeoGPS-35; v1.3.4-NeoGPS-35; v1.3.3-NeoGPS-35; v1.3.2-NeoGPS-35; v1.3.1-NeoGPS-35; v1.3.0-NeoGPS-35; v1.2.7-NeoGPS-35; v1.2.6-NeoGPS-35; v1.2.5-NeoGPS-35; v1.2.4-NeoGPS-35; v1.2.3-NeoGPS-35; v1.2.2-NeoGPS-35; v1.2.1-NeoGPS-35; v1.2.0-NeoGPS-35; v1.1.1-NeoGPS-35; v1.1.0-NeoGPS-35; v1.0.0-NeoGPS-35 CHANGE 7 — was "v1.0.88-NeoGPS" */
/* v1.5.3-35-M9N CHANGE 1 — ALTURA_BAT_TEST: a bench build for LOOKING at the low-battery badge and
   panel without running a pack down. It is switched on from build_opt.h (-DALTURA_BAT_TEST), never
   from this file, so the source of a test build and of a production build is the same file.
   With it defined: the unit starts on BATTERY with the estimate at ALTURA_BAT_TEST_PCT, the
   "confirmed still" wait is 20 s instead of 5 min, and NOTHING about the battery or the usage ledger
   is written to NVS — so flashing the production build back restores the unit's real state. The
   version reads "...-BATTEST" on MENU, in the restart log and in the GPX creator, as -GPX-SIM does,
   so a test build cannot be mistaken for one to ship.
   CAUTION, found 2026-12-16 on the way back to production: the Arduino IDE does not recompile the
   sketch when ONLY build_opt.h has changed, and touching the file's date is not enough either. It
   reused the cached test object and the upload said "No changed sectors found". After adding or
   removing the flag, change the text of this file (the date on the next line will do) and confirm
   the version on MENU after flashing.
   Flag last toggled: 2026-12-16, removed. */
#ifdef ALTURA_BAT_TEST
#define ALTURA_BAT_TEST_TAG "-BATTEST"
#ifndef ALTURA_BAT_TEST_PCT
#define ALTURA_BAT_TEST_PCT 4.0f
#endif
#else
#define ALTURA_BAT_TEST_TAG ""
#endif
#ifdef ALTURA_RICHO
#define FIRMWARE_VERSION FIRMWARE_VERSION_BASE "-RICHO" /* v1.0.9-M9N-35 CHANGE 2 */
#elif defined(ALTURA_ARGONAUT)
#define FIRMWARE_VERSION FIRMWARE_VERSION_BASE "-ARGONAUT" /* v1.0.15-M9N-35 CHANGE 1 */
#elif defined(ALTURA_GPX_LOGGER)
#ifdef ALTURA_SIM
/* v1.0.69-M9N-35 CHANGE 3 — the simulator must never be mistaken for the real firmware: this marks
   the MENU screen, the GPX creator attribute and the restart log, which all derive from it. */
#define FIRMWARE_VERSION FIRMWARE_VERSION_BASE "-GPX-SIM"
#else
#define FIRMWARE_VERSION FIRMWARE_VERSION_BASE "-GPX" ALTURA_BAT_TEST_TAG /* v1.0.43-M9N-35 CHANGE 1; v1.5.3-35-M9N CHANGE 1 — + tag (empty in a production build) */
#endif
#else
#define FIRMWARE_VERSION FIRMWARE_VERSION_BASE
#endif
/* v1.0.15-M9N-35 CHANGE 1 — MENU version text, club logo for the boot screen */
#ifdef ALTURA_ARGONAUT
#define MENU_VERSION_TEXT "Argonaut " FIRMWARE_VERSION_BASE
#include "argonaut_argb8888.h"
#elif defined(ALTURA_GPX_LOGGER)
#define MENU_VERSION_TEXT FIRMWARE_VERSION /* v1.1.39-35-M9N CHANGE 3 — was "Altura " FIRMWARE_VERSION " EXPERIMENTAL": both the club prefix and the EXPERIMENTAL marker are dropped, the latter because the logger build is no longer experimental. v1.0.43-M9N-35 CHANGE 1 */
#else
#define MENU_VERSION_TEXT FIRMWARE_VERSION /* v1.1.39-35-M9N CHANGE 3 — was "Altura " FIRMWARE_VERSION; matches the 4.3" from v1.0.38-43-M9N. The ALTURA_ARGONAUT branch keeps its club prefix. */
#endif

/* v1.1.11-M9N-35 CHANGE 1 — 12 s, was 5. Core 4.0.0 WebServer.h lets _parseRequest() occupy the
   web task for up to WEBSERVER_MAX_HEADER_WAIT (10,000 ms) waiting on a client that stalls
   part-way through its request line and headers, and handleClient() sets the client timeout to
   HTTP_MAX_SEND_WAIT (5,000 ms) just before calling it. GPXWEB is priority 1 on core 0; IDLE0 is
   priority 0 and only runs when nothing above it is schedulable, so for the whole of that wait
   IDLE0 is starved and the 5 s watchdog fired. The window has to clear the library's own bounded
   worst case, so 12 s. This is not a timeout raised to hide a hang: 10 s is a documented ceiling
   in the library, not a runaway, and 12 s still catches a genuine lock-up anywhere else. */
#define WDT_TIMEOUT_S 12
#define METERS_TO_FEET 3.28084f /* meters to feet — altitude display */

/* v1.0.11-M9N-35 CHANGE 6 — clock offset in seconds, NVS key "clk_off" (UTC offset
   and the former rally-time adjustment in one value). Default -18000 = UTC-5.
   Range -43200 ... 43199. Was UTC_OFFSET_DEFAULT (-5) hours + "rt_adj" seconds. */
#define CLK_OFF_DEFAULT_S (-18000)
#define CLK_OFF_MIN_S (-43200)

// GPS quality gates for distance accumulation
/* v1.0.93-M9N-35 CHANGE 3 — GPS_CONFIGURED_HZ removed: nothing read it, and it was a second
   statement of the fix rate 8 000 lines from the one that sets it. M9N_MEAS_MS (40 ms = 25 Hz)
   is the only place the rate is declared; it is what CFG-RATE-MEAS is VALSET from. Note that
   GPS_SPEED_SANITY_MPH and GPS_MAX_STEP_MI below are sized for that interval — both are
   per-fix limits and must be revisited if M9N_MEAS_MS changes. */
#define GPS_MIN_SATS 3
#define GPS_MAX_HDOP 2.5f     /* tightened from 3.0; industry "good" threshold */
#define GPS_MAX_HDOP_ODO 3.5f /* amber band upper bound — HDOP LED (v1.0.11-NeoGPS CHANGE 3).
                                       Green: h <= GPS_MAX_HDOP (2.5). Amber: h <= GPS_MAX_HDOP_ODO (3.5).
                                       Red:   h >  GPS_MAX_HDOP_ODO. */
#define GPS_HDOP_NO_FIX_VALUE 99.9 /* v1.0.3-M9N-35 BUG FIX 2 — rally.hdop while GPS data is stalled (>= GPS_HDOP_NO_FIX) */
#define GPS_STALL_MS 1000u         /* v1.0.3-M9N-35 BUG FIX 2 — no epoch for this long = GPS data stalled: clear speed / fix state */
#define GPS_RECOVER_MS 10000u      /* v1.0.91-M9N-35 CHANGE 1 — stalled this long: probe and configure the module again, and again every GPS_RECOVER_MS while it stays silent */
#define GPS_HDOP_NO_FIX 99.0  /* sentinel value reported by the GPS module when no fix is available.
                                       The module outputs HDOP=99.9 in NMEA, which NeoGPS stores as
                                       fix.hdop = 99000 (uint16 ×1000); rally.hdop is initialised to
                                       99.9 at boot. The no-fix branch threshold is 99.0 — any value
                                       at or above this indicates no valid HDOP measurement. Used by
                                       ui_update() to select the red spinner state for ledHdop and
                                       to compute hdopBand for the gpsTable row highlight. */
// Speed gate — minimum speed to open accumulation (stationary noise rejection).
// with the now-native miles pipeline.
#define GPS_MIN_SPEED_MPH 1.864f /* mph — accumulation gate (was GPS_MIN_SPEED_KMH 3.0 km/h); v1.0.27-M9N-35 CHANGE 1 — now the MIN SPEED default */
#define MIN_SPD_LO_MPH 0.5f /* v1.0.27-M9N-35 CHANGE 1 — MIN SPEED limits (0.8-8.0 km/h) */
#define MIN_SPD_HI_MPH 5.0f
#define CATCHUP_CONFIRM_FIXES 5u      /* v1.0.27-M9N-35 CHANGE 2 — accepted fixes after the regain before catching up */
#define CATCHUP_MAX_GAP_MS 300000u    /* v1.0.27-M9N-35 CHANGE 2 — longest lost fix that is caught up (5 min) */
#define CATCHUP_SPEED_MARGIN 1.5      /* v1.0.27-M9N-35 CHANGE 2 — distance may be up to 1.5 x speed x gap */
#define CATCHUP_SLACK_MI 0.03         /* v1.0.27-M9N-35 CHANGE 2 — plus about 50 m */

// Speed-change sanity gate — mirrors source abs(fix.speed_kph() - speed) < 200.0,
// converted to mph. 200 km/h = 124.274 mph.
// Rejects any GPS fix where the reported speed changed by more than 124 mph
// since the previous accepted fix. Catches position/speed glitches that would
// otherwise inject a large spurious distance increment.
// v1.0.9-NeoGPS CHANGE 1: converted from km/h to mph for unit consistency.
#define GPS_SPEED_SANITY_MPH 25.0f /* v1.0.10-M9N-35 CHANGE 2 — per 40 ms fix (was 124.0, sized for 1 Hz); mph — max plausible speed change per fix (was 200.0 km/h) */

/* v1.1.34-M9N-35 CHANGE 1 — the two bounds that judge a fix's speed on its own terms, which
   GPS_SPEED_SANITY_MPH above cannot: it only asks how far this fix is from the last ACCEPTED one,
   so a run of spikes that each clear it walks the reference up with them.

   GPS_MAX_SPEED_MPH — an absolute ceiling. Nothing on a stage goes this fast. With
     CFG-NAVSPG-DYNMODEL = 4 (automotive, set in gpsConfigure) the M9N applies its own "altitude
     and velocity" sanity check at 100 m/s = 223.7 mph, so this sits just under the receiver's own
     bound and covers the window where that bound is not in force: the power-up default is
     Portable, whose limit is 310 m/s = 694 mph, which would pass a 300 mph multipath spike
     straight through. That window is bounded — the VALSETs are written to RAM + BBR
     (v1.0.91 CHANGE 1) and gpsConfigure() re-runs after GPS_RECOVER_MS of silence — but it is
     not zero, and it is exactly the window the M8 field failure of 2026-12-12 fell into.

   GPS_MAX_SACC_MPH — NAV-PVT sAcc, the receiver's own estimate of how wrong its speed may be.
     A fix whose speed the receiver itself does not trust must not become the reference the next
     fix is measured against. Deliberately loose: twice the GPS screen's red band (5 mph) and
     about nine times the 0.5 m/s PX4 requires before it will fly on a fix, so it cannot fire on
     a usable fix and cannot stop the odometer under tree cover, where GPS_MAX_HDOP_ODO already
     governs accumulation. Tighten it only with field data from a real event. */
#define GPS_MAX_SPEED_MPH 200.0f
#define GPS_MAX_SACC_MPH   10.0f

#define GPS_MAX_STEP_MI 0.05f /* v1.0.10-M9N-35 CHANGE 2 — 80 m per 40 ms fix = 4 500 mph (was 1.0, sized for 1 Hz); miles — hard cap on DistanceMiles() per tick.
                                         Rejects phantom jumps from any coordinate corruption that
                                         slips through fix.valid.location.
                                         Max legitimate tick at 130 mph = 0.0072 mi; cap is 139×
                                         that.  Smallest observed phantom = 4,600 mi — exceeds
                                         cap by 4 orders of magnitude. (v1.0.4-aw, unit v1.0.8) */

// GPS_MIN_SATS, GPS_MAX_HDOP, and GPS_MAX_HDOP_ODO retained: used by
// ui_update() for the GPS fix, SATS, and HDOP lv_led indicators on scr_main.
// NOT used as accumulation gates — the source did not gate on HDOP or
// satellite count.

// UI screen transition durations (v4.9.11 CHANGE 2 — reduced for snappier navigation).
// UI_ANIM_SLIDE_MS: slide-left / slide-right transitions between menu screens.
//   Reduced 250 → 150 ms. Applied to all lv_screen_load_anim MOVE_LEFT/MOVE_RIGHT calls.
// UI_ANIM_FADE_MS:  fade-in transitions (auto-return, cal screens, splash exit).
//   Reduced 300/400 → 200 ms. Applied to all lv_screen_load_anim FADE_IN calls.
// Revert: restore UI_ANIM_SLIDE_MS to 250 and UI_ANIM_FADE_MS to 300.
#define UI_ANIM_SLIDE_MS 150u /* ms — slide transition duration (was 250) */
#define UI_ANIM_FADE_MS 200u  /* ms — fade-in transition duration (was 300/400) */

/* v1.2.0-NeoGPS-35 CHANGE 3 — instant screen transitions on the 3.5".
   A full 480x320 frame over 18-bit SPI takes ~90 ms, so the 150 ms slide rendered
   as one or two half-drawn frames. With ALTURA_INSTANT_TRANSITIONS every
   lv_screen_load_anim() call uses LV_SCR_LOAD_ANIM_NONE / 0 ms; comment it out to
   restore the 2.8" slide/fade behaviour. */
#define ALTURA_INSTANT_TRANSITIONS
#ifdef ALTURA_INSTANT_TRANSITIONS
#define ALTURA_ANIM_LEFT  LV_SCR_LOAD_ANIM_NONE
#define ALTURA_ANIM_RIGHT LV_SCR_LOAD_ANIM_NONE
#define ALTURA_ANIM_FADE  LV_SCR_LOAD_ANIM_NONE
#define ALTURA_ANIM_SLIDE_MS 0u
#define ALTURA_ANIM_FADE_MS  0u
#else
#define ALTURA_ANIM_LEFT  LV_SCR_LOAD_ANIM_MOVE_LEFT
#define ALTURA_ANIM_RIGHT LV_SCR_LOAD_ANIM_MOVE_RIGHT
#define ALTURA_ANIM_FADE  LV_SCR_LOAD_ANIM_FADE_IN
#define ALTURA_ANIM_SLIDE_MS UI_ANIM_SLIDE_MS
#define ALTURA_ANIM_FADE_MS  UI_ANIM_FADE_MS
#endif

// Periodic ODO save threshold.
// v1.0.93-M9N-35 CHANGE 1 — the rationale below replaces the v4.9.8 CHANGE 7 one, which
// argued for 1 mile and was left in place when v1.3.2-NeoGPS-35 CHANGE 2 set the value to
// 0.1. It read "60 writes/hour, 480 writes/day, NVS life ~5000 days"; at 0.1 mi that is ten
// times off (600/hour, ~4 800 in an 8-hour day at 60 mph, so ~500 days by its own model),
// which put it within 1.6x of the 100 m interval the same text rejected as near the wear
// limit. The figures were also tied to a speed and a day length, which is what let them rot.
//
// Rate is better expressed per mile, since that is what the threshold counts: 10 saves per
// mile, each writing 4 doubles (odo, trip, avg_spd, max_spd; NVS skips a value that has not
// changed). The 20 KB NVS partition is wear-levelled across its 4 KB pages, so a page is
// erased roughly every few miles and 100 000-cycle flash lasts on the order of several
// hundred thousand miles. The full analysis is in the v1.3.2-NeoGPS-35 CHANGE 2 changelog
// block; keep the two in step.
//
// The trade bought by 0.1 mi: a hard power cut loses at most ~0.1 mi (528 ft) of TOTAL /
// TRIP rather than a mile. Note the cost recorded with it — the GPS UART interrupt is not
// IRAM-resident in this core, so a ~45 ms sector erase can drop part of one epoch; distance
// is point-to-point between accepted fixes, so none is lost, but the driver link misses a
// line, now ~10x as often as at 1 mile.
//
// Independent of this threshold, the odometer is saved on every ODO CLEAR, ADJUST CONFIRM
// and FACTORY RESET, and the RTC copy (v1.0.36-M9N-35 CHANGE 1) survives everything but a
// power cut.
//
#define ODO_SAVE_INTERVAL_MI (0.1) /* miles — NVS save threshold; trip and odo are natively miles. v1.3.2-NeoGPS-35 CHANGE 2 — was 1.0 */
#define ODO_ROLLOVER_MI (1000.0)  /* v1.3.2-NeoGPS-35 CHANGE 2 — TOTAL / TRIP run to 999.99 then continue from 0.00 */
#define ODO_ROLL() (1000.0 / DIST_FAC()) /* v1.0.26-M9N-35 BUG FIX 1 — rollover in miles for the unit shown: 1000 mi or 1000 km (621.371 mi); ODO_ROLLOVER_MI is now only the start-up sanity limit */
/* v1.0.11-M9N-35 CHANGE 6 — RALLY_ADJ_MAX_S removed (the clock offset is one value in seconds). */

// Backlight PWM — GPIO 27 (TFT_BL, CrowPanel IO27_LCD_BLK_CTR), channel 0, 5 kHz, 8-bit resolution
// v1.0.87-NeoGPS CHANGE 2 — comment corrected; was stale "GPIO 21" from the CYD era.
#define BL_PWM_CHANNEL 0
#define BL_PWM_FREQ 5000
#define BL_PWM_RES 8

/* v1.0.11-M9N-35 CHANGE 1 — backlight in 10 % steps, 10-100. NVS key "brightness"
   holds the percent; values above 100 are the old duty values 64 / 128 / 192 /
   255 and are migrated in setup(). Was BL_LEVELS[] = { 64, 128, 192, 255 }. */
#define BL_PCT_MIN 10
#define BL_PCT_STEP 10

// LVGL draw buffer — sized for 1/5th of the screen (v4.9.11 CHANGE 3, raised from 1/10).
// Two DMA-capable buffers allocated at runtime in setup() via heap_caps_malloc.
// Double-buffering: while Buffer A is sent to the ILI9341 via DMA, LVGL
// renders the next frame into Buffer B, eliminating CPU stalls at 55 MHz SPI.
// At 1/5: each buffer = 30,720 bytes; two buffers = 61,440 bytes total DMA SRAM.
// Effect: LVGL completes a full-screen render in 5 partial passes instead of 10,
// halving SPI DMA round-trips per frame. Most visible on scrolling screens and
// screen transitions. WiFi/BT disabled in setup() — no competing DMA allocation.
#ifdef ALTURA_GPX_LOGGER
#define DRAW_BUF_SIZE (SCREEN_WIDTH * SCREEN_HEIGHT / 10 * (LV_COLOR_DEPTH / 8)) /* v1.0.44-M9N-35 CHANGE 1 — logger variant: 2 x 30,720 B, frees 61 KB for SD + hotspot */
#else
#define DRAW_BUF_SIZE (SCREEN_WIDTH * SCREEN_HEIGHT / 5 * (LV_COLOR_DEPTH / 8))
#endif
/* v1.0.0-NeoGPS-35 CHANGE 6 — 1/10-screen fallback size if the 1/5 allocation fails. */
#define DRAW_BUF_SIZE_FALLBACK (SCREEN_WIDTH * SCREEN_HEIGHT / 10 * (LV_COLOR_DEPTH / 8))
static lv_color_t *draw_buf1 = nullptr;
static lv_color_t *draw_buf2 = nullptr;
static uint32_t drawBufBytes = DRAW_BUF_SIZE; /* v1.0.0-NeoGPS-35 CHANGE 6 — actual allocated size per buffer */
static uint32_t lastTick = 0; /* tracks real elapsed time for lv_tick_inc */

// =====================
// ====== THEMES =======
// =====================
// Each theme defines 5 colours used throughout all screens.
// COL_BG   — screen background
// COL_FG   — primary text, dividers
// COL_BTN  — navigation buttons (MENU, BACK, HOLD, CLR)
// COL_TILE — menu grid tiles (normal state)
// COL_GPS  — GPS signal label on main screen (muted variant of FG)
//
// Tile pressed state is always COL_TILE darkened ~30% (computed in applyTheme).
// Button pressed state is always COL_BTN darkened ~20%.

struct Theme {
  uint32_t bg;
  uint32_t fg;
  uint32_t btn;
  uint32_t tile;
  uint32_t gps;
};

// =====================
// ====== FONTS ========
// =====================
// Ten selectable display fonts for numeric readouts (speed, distances).
// UI chrome (headers, buttons, GPS, clock, font screens) always uses Montserrat.
//
// Font index (alphabetical, Montserrat pinned at 0):
//   0  Montserrat      — built into LVGL, always available, no C file needed
//   1  B612            — Airbus cockpit readability (SIL OFL). src/b612_24/40/48.c
//   2  DIN1451         — Alte DIN 1451 Mittelschrift (SIL OFL). src/din1451_24/40/48.c
//   3  DSEG14          — 14-segment LED Classic (SIL OFL). src/dseg14_24/40/48.c
//   4  DSEG7           — 7-segment LED Classic (SIL OFL). src/dseg7_24/40/48.c
//   5  LCD             — LCD14 14-segment (SIL OFL). src/lcd14_24/40/48.c
//   6  Segment7        — Authentic 7-seg calculator (SIL OFL). src/segment7_24/40/48.c
//   7  Share Tech Mono — Avionics/HMI mono (SIL OFL). src/sharetechmono_24/40/48.c
//
// All C files generated via lv_font_conv --bpp 2 --range 0x20-0x7E
// 24pt used on scr_font preview rows. 42pt/48pt used on main screen readouts. /* v1.0.87-NeoGPS CHANGE 4 — was 40pt/48pt */
// Fonts 1-4: ifdef guards fall back to Montserrat if C files absent.
// Fonts 5-7: C files present in src/, always resolve.
// v1.0.38-NeoGPS CHANGE 1 — _36 C files replaced with _40; #ifdef guards updated.

/* v1.0.92-M9N-35 CHANGE 10 — the _64 tier is gone for the seven families. v1.3.8-NeoGPS-35 CHANGE 1
   moved the speed readout to the digit-only spd35_* fonts and nothing has used FONT_<fam>_64 since;
   the seven *_64.c files (1.32 MB, 30 361 lines) were compiled on every build and dropped whole by
   the linker. They are parked in unused_64px/, which the IDE does not compile. montserrat_64 stays:
   the splash wordmark uses it. The LV_FONT_<fam>_64 guard names in lv_conf.h are unchanged, so the
   _32/_56 fallback still keys off them. */
// --- Font 1: B612 ---
/* v1.0.87-NeoGPS CHANGE 4 — sentinel/extern/macro _40 → _42 (M9V v2.1.6 parity).
   #else fallback for the 42 slot maps to montserrat_48, matching the M9V. */
/* v1.2.0-NeoGPS-35 CHANGE 1 — tiers _24/_42/_48 → _32/_56/_64 (3.5" font matrix);
   vestigial _12 tier removed (f12 was never applied). Fallback = Montserrat
   32 (built-in) / 56 / 64 (custom montserrat_56.c / montserrat_64.c). */
#ifdef LV_FONT_B612_64
extern lv_font_t b612_32;
extern lv_font_t b612_56;
#define FONT_B612_32 &b612_32
#define FONT_B612_56 &b612_56
#else
#define FONT_B612_32 &lv_font_montserrat_32
#define FONT_B612_56 &montserrat_56
#endif

// --- Font 2: DIN1451 ---
/* v1.0.87-NeoGPS CHANGE 4 — sentinel/extern/macro _40 → _42 (M9V v2.1.6 parity). */
/* v1.2.0-NeoGPS-35 CHANGE 1 — tiers _24/_42/_48 → _32/_56/_64 (3.5" font matrix);
   vestigial _12 tier removed (f12 was never applied). Fallback = Montserrat
   32 (built-in) / 56 / 64 (custom montserrat_56.c / montserrat_64.c). */
#ifdef LV_FONT_DIN1451_64
extern lv_font_t din1451_32;
extern lv_font_t din1451_56;
#define FONT_DIN1451_32 &din1451_32
#define FONT_DIN1451_56 &din1451_56
#else
#define FONT_DIN1451_32 &lv_font_montserrat_32
#define FONT_DIN1451_56 &montserrat_56
#endif

// --- Font 3: DSEG14 ---
/* v1.0.87-NeoGPS CHANGE 4 — sentinel/extern/macro _40 → _42 (M9V v2.1.6 parity). */
/* v1.2.0-NeoGPS-35 CHANGE 1 — tiers _24/_42/_48 → _32/_56/_64 (3.5" font matrix);
   vestigial _12 tier removed (f12 was never applied). Fallback = Montserrat
   32 (built-in) / 56 / 64 (custom montserrat_56.c / montserrat_64.c). */
#ifdef LV_FONT_DSEG14_64
extern lv_font_t dseg14_32;
extern lv_font_t dseg14_56;
#define FONT_DSEG14_32 &dseg14_32
#define FONT_DSEG14_56 &dseg14_56
#else
#define FONT_DSEG14_32 &lv_font_montserrat_32
#define FONT_DSEG14_56 &montserrat_56
#endif

// --- Font 4: DSEG7 ---
/* v1.0.87-NeoGPS CHANGE 4 — sentinel/extern/macro _40 → _42 (M9V v2.1.6 parity). */
/* v1.2.0-NeoGPS-35 CHANGE 1 — tiers _24/_42/_48 → _32/_56/_64 (3.5" font matrix);
   vestigial _12 tier removed (f12 was never applied). Fallback = Montserrat
   32 (built-in) / 56 / 64 (custom montserrat_56.c / montserrat_64.c). */
#ifdef LV_FONT_DSEG7_64
extern lv_font_t dseg7_32;
extern lv_font_t dseg7_56;
#define FONT_DSEG7_32 &dseg7_32
#define FONT_DSEG7_56 &dseg7_56
#else
#define FONT_DSEG7_32 &lv_font_montserrat_32
#define FONT_DSEG7_56 &montserrat_56
#endif

// --- Font 5: LCD (LCD14) ---
/* v1.0.87-NeoGPS CHANGE 4 — extern/macro _40 → _42 (M9V v2.1.6 parity). */
/* v1.2.0-NeoGPS-35 CHANGE 1 — tiers _24/_42/_48 → _32/_56/_64; _12 removed. */
extern lv_font_t lcd14_32;
extern lv_font_t lcd14_56;
#define FONT_LCD_32 &lcd14_32
#define FONT_LCD_56 &lcd14_56

// --- Font 6: Segment7 ---
/* v1.0.87-NeoGPS CHANGE 4 — extern/macro _40 → _42 (M9V v2.1.6 parity). */
/* v1.2.0-NeoGPS-35 CHANGE 1 — tiers _24/_42/_48 → _32/_56/_64; _12 removed. */
extern lv_font_t segment7_32;
extern lv_font_t segment7_56;
#define FONT_SEGMENT7_32 &segment7_32
#define FONT_SEGMENT7_56 &segment7_56

// --- Font 7: Share Tech Mono ---
/* v1.0.87-NeoGPS CHANGE 4 — extern/macro _40 → _42 (M9V v2.1.6 parity). */
/* v1.2.0-NeoGPS-35 CHANGE 1 — tiers _24/_42/_48 → _32/_56/_64; _12 removed. */
extern lv_font_t sharetechmono_32;
extern lv_font_t sharetechmono_56;
#define FONT_SHARETECHMONO_32 &sharetechmono_32
#define FONT_SHARETECHMONO_56 &sharetechmono_56

// --- Montserrat 56 / 64 (v1.2.0-NeoGPS-35 CHANGE 1) ---
// LVGL's built-in Montserrat stops at 48; the 3.5" speed (64) and distance (56)
// slots use montserrat_56.c / montserrat_64.c converted from the same
// Montserrat-Medium.ttf LVGL uses for its built-ins (lv_font_conv, bpp 2, 0x20-0x7F).
extern lv_font_t montserrat_56;
extern lv_font_t montserrat_64;
// --- Speed digits (v1.3.8-NeoGPS-35 CHANGE 1) ---
// Digit-only fonts (space, '-', 0-9) for lblSpeed, one per family, sized so
// the '8' is 62-63 px tall in every family. Files spd35_<family>.c in the
// sketch folder; lv_font_conv --bpp 2 --no-compress (sizes in the changelog).
LV_FONT_DECLARE(spd35_montserrat);
LV_FONT_DECLARE(spd35_b612);
LV_FONT_DECLARE(spd35_din1451);
LV_FONT_DECLARE(spd35_dseg14);
LV_FONT_DECLARE(spd35_dseg7);
LV_FONT_DECLARE(spd35_lcd14);
LV_FONT_DECLARE(spd35_segment7);
LV_FONT_DECLARE(spd35_sharetechmono);
/* v1.0.11-M9N-35 CHANGE 4 — 50 px digit fonts (space - . 0-9) for the stacked
   TOTAL / TRIP numbers: odo50_<family>.c, generated like spd35_* with the '8'
   50 px tall; widest 999.99 (LCD14) is under 250 px in the 280 px column. */
LV_FONT_DECLARE(odo50_montserrat);
LV_FONT_DECLARE(odo50_b612);
LV_FONT_DECLARE(odo50_din1451);
LV_FONT_DECLARE(odo50_dseg14);
LV_FONT_DECLARE(odo50_dseg7);
LV_FONT_DECLARE(odo50_lcd14);
LV_FONT_DECLARE(odo50_segment7);
LV_FONT_DECLARE(odo50_sharetechmono);
/* v1.0.14-M9N-35 CHANGE 1 — row layout digits: odo60_* ('8' 60 px, SHOW SPEED = YES) and odo76_*
   ('8' 76 px, LCD14 69 px, SHOW SPEED = NO); index = fontIdx. */
LV_FONT_DECLARE(odo60_montserrat);
LV_FONT_DECLARE(odo60_b612);
LV_FONT_DECLARE(odo60_din1451);
LV_FONT_DECLARE(odo60_dseg14);
LV_FONT_DECLARE(odo60_dseg7);
LV_FONT_DECLARE(odo60_lcd14);
LV_FONT_DECLARE(odo60_segment7);
LV_FONT_DECLARE(odo60_sharetechmono);
LV_FONT_DECLARE(odo76_montserrat);
LV_FONT_DECLARE(odo76_b612);
LV_FONT_DECLARE(odo76_din1451);
LV_FONT_DECLARE(odo76_dseg14);
LV_FONT_DECLARE(odo76_dseg7);
LV_FONT_DECLARE(odo76_lcd14);
LV_FONT_DECLARE(odo76_segment7);
LV_FONT_DECLARE(odo76_sharetechmono);
static const lv_font_t *const ODO60_FONTS[8] = {
  &odo60_montserrat, &odo60_b612, &odo60_din1451, &odo60_dseg14,
  &odo60_dseg7, &odo60_lcd14, &odo60_segment7, &odo60_sharetechmono
};
static const lv_font_t *const ODO76_FONTS[8] = {
  &odo76_montserrat, &odo76_b612, &odo76_din1451, &odo76_dseg14,
  &odo76_dseg7, &odo76_lcd14, &odo76_segment7, &odo76_sharetechmono
};
LV_FONT_DECLARE(fa_undo_48); /* v1.0.14-M9N-35 CHANGE 1 — reset button icon */
#define FA_UNDO_SYMBOL "\xEF\x83\xA2" /* U+F0E2 arrow-rotate-left */
LV_FONT_DECLARE(hdr28_montserrat); /* v1.0.16-M9N-35 CHANGE 1 — TOTAL / TRIP headers, Montserrat Medium 28 px */
LV_FONT_DECLARE(fa_undo_32); /* v1.0.17-M9N-35 CHANGE 1 — reset icon for the 40 px COLUMNS buttons (SHOW SPEED = NO) */

// --- FA clock symbol (v1.0.30-NeoGPS CHANGE 1) ---
// Single-glyph FontAwesome font for the CLOCK tile icon on scr_menu.
// U+F017 = FA classic regular clock outline. UTF-8: EF 80 97.
// Generated: lv_font_conv --bpp 2 --size 36 --range 0xF017 → fa_clock_36.c
// Source file: src/fa_clock_36.c
extern lv_font_t fa_clock_48; /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* was fa_clock_36 */
#ifdef ALTURA_GPX_LOGGER
extern lv_font_t fa_route_48; /* v1.0.56-M9N-35 CHANGE 2 — GPX LOG tile */
extern lv_font_t fa_stopwatch_48; /* v1.1.27-M9N-35 CHANGE 3 — TIMER tile */
#endif
#define FA_CLOCK_SYMBOL "\xEF\x80\x97"

// --- FA circle-half-stroke symbol (v1.0.31-NeoGPS CHANGE 1) ---
// Single-glyph FontAwesome font for the BRIGHT tile icon on scr_menu.
// U+F042 = FA solid circle-half-stroke. UTF-8: EF 81 82.
// Generated: lv_font_conv --bpp 2 --size 36 --range 0xF042 → fa_circle_half_36.c
// Source file: src/fa_circle_half_36.c
extern lv_font_t fa_circle_half_48; /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* was fa_circle_half_36 */
#define FA_CIRCLE_HALF_SYMBOL "\xEF\x81\x82"

// --- FA font symbol (v1.0.31-NeoGPS CHANGE 1) ---
// Single-glyph FontAwesome font for the FONT tile icon on scr_menu.
// U+F031 = FA solid font icon. UTF-8: EF 80 B1.
// Generated: lv_font_conv --bpp 2 --size 36 --range 0xF031 → fa_font_36.c
// Source file: src/fa_font_36.c
extern lv_font_t fa_font_48; /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* was fa_font_36 */
#define FA_FONT_SYMBOL "\xEF\x80\xB1"

/* v1.0.11-M9N-35 CHANGE 1 — FA sliders-h U+F1DE (GENERAL tile) and FA desktop
   U+F108 (DISPLAY tile), lv_font_conv --bpp 2 --size 48, files fa_sliders_48.c /
   fa_desktop_48.c in the sketch folder. */
extern lv_font_t fa_sliders_48;
#define FA_SLIDERS_SYMBOL "\xEF\x87\x9E"
extern lv_font_t fa_desktop_48;
#define FA_DESKTOP_SYMBOL "\xEF\x84\x88"

/* v1.1.3-M9N-35 CHANGE 1 — labels only; the fonts and their order are unchanged, and font_idx
   still indexes the same faces, so saved settings carry over untouched. */
static const char *FONT_NAMES[] = {
  "Montserrat", "Cockpit", "DIN1451", "Seg 14", "Seg 7",
  "LCD", "Calc", "Tech Mono"
};
static const uint8_t NUM_FONTS = 8;
static uint8_t fontIdx = 0;        /* Default: Montserrat */
static uint8_t pendingFontIdx = 0; /* staged selection on the font picker screen */

static const Theme THEMES[] = {
  // 0  Altura      — light blue-grey bg, deep navy fg (default)
  { 0xDDDDE8, 0x1A2A6C, 0x8A8A8A, 0x2A3A7C, 0x555577 },
  // 1  Night Stage — pure black bg, rally red fg (classic Brantz LED style)
  { 0x000000, 0xFF2200, 0x330000, 0x550000, 0xFF2200 },
  // 2  Day Stage   — white bg, black fg, orange btns (max sunlight contrast)
  { 0xD9D9D9, 0x000000, 0xE05000, 0xC04000, 0x333333 },
  // 3  Stealth     — charcoal bg, instrument green fg (night-vision safe)
  { 0x1A1A1A, 0x00CC44, 0x0A2A0A, 0x0A3A0A, 0x00CC44 },
  // 4  Cobalt      — navy bg, ice blue fg
  { 0x0D1B2A, 0x5BC8F5, 0x1A3A5C, 0x1A3A5C, 0x5BC8F5 },
  // 5  Ember       — near-black bg, amber fg (analogue instrument warmth)
  { 0x0F0A00, 0xFFB300, 0x3A2800, 0x3A2800, 0xFFB300 },
  // 6  Arctic      — pale ice bg, deep teal fg
  { 0xE8F4F8, 0x00474F, 0x2E7D8A, 0x2E7D8A, 0x005F6B },
  // 7  Motorsport  — pure white bg, racing red fg
  { 0xD9D9D9, 0xC8102E, 0x8B0000, 0xA0001A, 0xC8102E },
  // 8  Safari      — khaki bg, dark olive fg
  { 0xD4C5A9, 0x3B2F0A, 0x6B5A2A, 0x5A4A1A, 0x5A4A1A },
  // 9  Monochrome  — off-white bg, near-black fg
  { 0xF0F0F0, 0x101010, 0x505050, 0x404040, 0x303030 },
  // 10 Racetrack   — asphalt grey bg, vivid yellow fg
  { 0x2B2B2B, 0xFFE000, 0x3A3A00, 0x4A4A00, 0xFFE000 },
  // 11 Enduro      — forest green bg, sand fg
  { 0x1A2E1A, 0xD4C5A9, 0x2A4A2A, 0x2A4A2A, 0xD4C5A9 },
  // 12 Midnight    — deep navy bg, soft white fg
  { 0x0A0F1E, 0xE8EAF0, 0x1A2A4A, 0x1A2A4A, 0xA0A8C0 },
  // 13 Sunset      — warm terracotta bg, off-white fg
  { 0x2D1B0E, 0xF5CBA7, 0x6B3A1F, 0x6B3A1F, 0xF5CBA7 },
  // 14 Ice Rally   — white bg, vivid cyan fg
  { 0xD9D9D9, 0x007ACC, 0x0055A0, 0x0055A0, 0x007ACC },
  // 15 Tarmac      — dark charcoal bg, vivid orange fg
  { 0x1C1C1C, 0xFF6600, 0x402000, 0x402000, 0xFF6600 },
  // 16 Parchment   — warm cream bg, dark brown fg
  { 0xF5EDD6, 0x2C1A0E, 0x7A5C3A, 0x7A5C3A, 0x5A3A1E },
  // 17 Sun         — pure white bg, pure black fg, near-black btns/tiles (direct sun, no hood) — v1.0.8-M9N-35 CHANGE 1
  { 0xFFFFFF, 0x000000, 0x202020, 0x202020, 0x000000 },
#ifdef ALTURA_ARGONAUT
  // 18 Argonaut    — near-black bg, off-white fg, navy btns / tiles, gold accent (argonautmotorclub.com) — v1.0.15-M9N-35 CHANGE 1
  { 0x121212, 0xFAFAFA, 0x00264D, 0x001A33, 0xDDA73C },
#endif
};
static const char *THEME_NAMES[] = {
  "Altura", "Night Stage", "Day Stage", "Stealth",
  "Cobalt", "Ember", "Arctic", "Motorsport",
  "Safari", "Mono", "Racetrack", "Enduro",
  "Midnight", "Sunset", "Ice Rally", "Tarmac",
  "Parchment", "Sun" /* v1.0.8-M9N-35 CHANGE 1 */
#ifdef ALTURA_ARGONAUT
  , "Argonaut" /* v1.0.15-M9N-35 CHANGE 1 */
#endif
};
#ifdef ALTURA_ARGONAUT
static const uint8_t NUM_THEMES = 19; /* v1.0.15-M9N-35 CHANGE 1 — + Argonaut */
#define THEME_DEFAULT 18             /* v1.0.15-M9N-35 CHANGE 1 — theme of a unit with no saved theme, and after F RESET */
#else
static const uint8_t NUM_THEMES = 18; /* v1.0.8-M9N-35 / v1.0.5-DD43-M9N — was 17 */
#define THEME_DEFAULT 0
#endif
static uint8_t themeIdx = THEME_DEFAULT; /* v1.0.15-M9N-35 CHANGE 1 — was 0 */
static uint8_t pendingThemeIdx = THEME_DEFAULT; /* staged selection on the theme picker screen */

// =====================
// ====== OBJECTS =====
// =====================
/* v1.0.0-M9N-35 CHANGE 1 — the NMEAGPS parser object is gone: the M9N sends
   UBX-NAV-PVT / NAV-DOP / NAV-EOE and ubxPoll() parses them. NeoGPS is still
   used for gps_fix and Location_t::DistanceMiles(). */
static gps_fix fix; /* Coherent fix struct filled by ubxFillFix() from one UBX
                          epoch (was gps.read(), one RMC+GGA sentence-set).
                          Accessed only inside gpsTask() (Core 0). */
static double ubxHdop = 99.99;  /* v1.0.0-M9N-35 CHANGE 1 — NAV-DOP hDOP of the current epoch (x 0.01 -> double) */
static bool ubxHdopValid = false; /* v1.0.0-M9N-35 CHANGE 1 — a NAV-DOP arrived in this epoch */
static double ubxVdop = 99.99, ubxPdop = 99.99; /* v1.6.0-35-M9N GPX1.1-STD — NAV-DOP vDOP/pDOP of the current epoch (x0.01 -> double), for GPX <vdop>/<pdop>. Same validity as ubxHdopValid (same NAV-DOP message). */
static uint8_t ubxSatGps = 0, ubxSatGal = 0, ubxSatBds = 0, ubxSatGlo = 0; /* v1.0.10-M9N-35 CHANGE 1 — NAV-SAT used-satellite counts */
static uint8_t ubxSatOth = 0; /* v1.1.38-35-M9N CHANGE 4 — NAV-SAT used satellites from systems with no row of their own: SBAS (gnssId 1) and QZSS (5) */
static bool ubxSatOk = false;    /* v1.0.10-M9N-35 CHANGE 1 — a NAV-SAT arrived (never cleared: counts hold until the next one) */
static uint8_t ubxRfState = 0, ubxRfInd = 0; /* v1.0.10-M9N-35 CHANGE 1 — MON-RF block 0 jammingState / jamInd */
static bool ubxRfOk = false;     /* v1.0.10-M9N-35 CHANGE 1 */
static uint16_t ubxRfNoise = 0, ubxRfAgc = 0; /* v1.1.0-M9N-35 CHANGE 1 — MON-RF block 0 noisePerMS (+12)
   and agcCnt (+14): already in the frame the jamming state is read from */
static uint8_t ubxFixType = 0;   /* v1.0.10-M9N-35 CHANGE 1 — NAV-PVT fixType of the last epoch */
static bool ubxDiffSoln = false; /* v1.1.8-M9N-35 CHANGE 4 — NAV-PVT flags bit 1: differential corrections applied */
static int8_t ubxSbasSys = -1;   /* v1.1.8-M9N-35 CHANGE 4 — NAV-SBAS sys: 0 WAAS, 1 EGNOS, 2 MSAS, 3 GAGAN, -1 unknown */
static double ubxHAccM = 0.0, ubxSAccMph = 0.0; /* v1.0.10-M9N-35 CHANGE 1 — NAV-PVT hAcc (m), sAcc (mph) of the last epoch */
#ifdef ALTURA_GPX_LOGGER
static int32_t ubxNano = 0;  /* v1.0.48-M9N-35 CHANGE 1 — NAV-PVT nano of the epoch (fraction of the rounded UTC second), set by ubxFillFix() */
static uint32_t ubxItow = 0; /* v1.0.48-M9N-35 CHANGE 1 — NAV-PVT iTOW (GPS time of week, ms), set by ubxFillFix() */
#endif
/* v1.0.0-M9N-35 CHANGE 1 — forward declarations (defined after gpsTask()). */
static bool ubxPoll();
static void ubxFillFix();
static int ubxReadFrame(uint8_t wantCls, uint8_t wantId, uint8_t *payload, uint16_t maxLen,
                        uint32_t deadlineMs, uint8_t *gotId, uint32_t *rxBytes);
static int ubxWaitAck(uint8_t cls, uint8_t id, uint32_t timeoutMs, uint32_t *rxBytes);
static void gpsConfigure(bool boot); /* v1.0.91-M9N-35 CHANGE 1 */
static bool gpsFeedWdt = false;      /* v1.0.91-M9N-35 CHANGE 1 — gpsConfigure() runs from gpsTask: its waits feed the task watchdog */
static void ubxParserReset();        /* v1.0.91-M9N-35 CHANGE 1 */
static void gpsTxIdleHigh();         /* v1.0.91-M9N-35 CHANGE 1 — used by the recovery block in gpsTask */
HardwareSerial GNSS(2);
Preferences prefs;
SemaphoreHandle_t dataMutex;
SPIClass touchscreenSPI(HSPI);
XPT2046_Touchscreen touch(TOUCH_CS, 255); /* 255 = no IRQ pin; SPI-polled only */

// =====================
// ====== DATA ========
// =====================
struct RallyData {
  double totalTrip = 0.0;
  double intervalTrip = 0.0;
  double currentSpeed = 0.0; /* mph — odometer pipeline */
  double avgSpeed = 0.0;     /* mph — total distance ÷ accumulated moving time (v1.0.81-NeoGPS BUG FIX 1; was wall-clock time) */
  double maxSpeed = 0.0;     /* mph — session peak speed (v1.0.10-NeoGPS CHANGE 3) */
  double hdop = 99.9;
  int32_t satellites = 0;
  double altMeters = 0.0;
  double latitude = 0.0;
  double longitude = 0.0;
  uint8_t gpsHour = 0;
  uint8_t gpsMinute = 0;
  uint8_t gpsSecond = 0;
  bool timeValid = false;
  bool locValid = false;             /* fix.valid.location snapshot */
  uint32_t rejectedSteps = 0;        /* ticks discarded by GPS_MAX_STEP_MI — v1.0.0-NeoGPS CHANGE 3 */
  uint32_t sanityRejections = 0;     /* ticks discarded by GPS_SPEED_SANITY_MPH — v1.0.0-NeoGPS CHANGE 3 */
  uint32_t speedBoundRejections = 0; /* ticks discarded by GPS_MAX_SPEED_MPH or GPS_MAX_SACC_MPH — v1.1.35-M9N-35 CHANGE 1 */
  uint32_t lastLocFalse = 0;         /* blackout events (valid → invalid location transitions; v1.2.3-NeoGPS-35 BUG FIX 3 — was every invalid tick) — v1.0.2-NeoGPS CHANGE 1 */
  uint32_t observedHz = 0;           /* fix rate measured over rolling 1-second window in gpsTask() — v1.0.77-NeoGPS CHANGE 1 */
  uint32_t movingTimeMs = 0;         /* accumulated ms above speed gate — avg speed denominator (v1.0.81-NeoGPS BUG FIX 1) */
  double avgDistBase = 0.0;          /* miles of totalTrip excluded from avgSpeed — set at boot only when avg_spd cannot rebuild movingTimeMs (v1.2.3-NeoGPS-35 BUG FIX 1) */
  /* v1.0.10-M9N-35 CHANGE 1 — GPS LIVE DATA extended fields (display only, written by gpsTask under dataMutex) */
  uint8_t fixType = 0;               /* NAV-PVT fixType: 0 none, 2 = 2D, 3 = 3D (other values shown as NONE) */
  bool diffSoln = false;             /* v1.1.8-M9N-35 CHANGE 4 — NAV-PVT diffSoln: SBAS corrections applied */
  int8_t sbasSys = -1;               /* v1.1.8-M9N-35 CHANGE 4 — NAV-SBAS sys of the GEO in use */
  double hAccM = 0.0;                /* NAV-PVT hAcc, metres */
  double sAccMph = 0.0;              /* NAV-PVT sAcc, mph */
  bool accValid = false;             /* hAccM / sAccMph are from a fix with a valid location */
  double headingDeg = 0.0;           /* NAV-PVT headMot, degrees */
  bool headingValid = false;         /* location valid and moving above GPS_MIN_SPEED_MPH */
  uint8_t gpsDay = 0, gpsMonth = 0, gpsYear = 0; /* UTC date, year as 2 digits */
  bool dateValid = false;
  uint8_t satGps = 0, satGal = 0, satBds = 0, satGlo = 0; /* NAV-SAT: satellites used per system */
  uint8_t satOth = 0;                /* v1.1.38-35-M9N CHANGE 4 — SBAS + QZSS, shown as the (+n) suffix on SATS USD */
  bool satCountValid = false;        /* a NAV-SAT has been received */
  uint8_t rfJamState = 0;            /* MON-RF jammingState: 0 unknown, 1 OK, 2 WARN, 3 CRIT */
  uint8_t rfJamInd = 0;              /* MON-RF jamInd 0-255 */
  uint16_t rfNoise = 0;              /* v1.1.0-M9N-35 CHANGE 1 — MON-RF noisePerMS */
  uint16_t rfAgc = 0;                /* v1.1.0-M9N-35 CHANGE 1 — MON-RF agcCnt, 0..8191 */
  bool rfValid = false;              /* a MON-RF has been received */
} rally;
static volatile uint32_t gpsRecoverN = 0; /* v1.0.91-M9N-35 CHANGE 1 — module recoveries this boot (GPS screen CFG row).
   v1.0.92-M9N-35 CHANGE 9 — volatile: incremented by gpsTask (core 0), read by ui_update() (core 1), neither under dataMutex. */
static volatile uint8_t gpsCfgFails = 0; /* v1.0.10-M9N-35 CHANGE 1 — boot VALSETs not ACKed.
   v1.0.92-M9N-35 CHANGE 9 — volatile, and the old note "set in setup()" was wrong from v1.0.91-M9N-35 CHANGE 1 on:
   gpsConfigure() also runs from gpsTask (core 0) in the recovery block, while ui_update() (core 1) reads it. */

/* v1.0.11-M9N-35 CHANGE 6 — clock offset, seconds (NVS "clk_off"); was utcOffset
   (hours) + rallyAdjSec (seconds) with their pending copies. */
static int32_t clkOffSec = CLK_OFF_DEFAULT_S;
static int32_t pendingClkOff = CLK_OFF_DEFAULT_S; /* staged on scr_clock */
static uint8_t blPct = 100; /* v1.0.11-M9N-35 CHANGE 1 — backlight 10-100 % (NVS "brightness"); was blLevelIdx */
/* v1.0.11-M9N-35 CHANGE 2 — GENERAL settings (committed value, staged copy). */
#ifdef ALTURA_RICHO
#define CFG_SPD_UNIT_DEF 1u  /* km/h */
#define CFG_DIST_UNIT_DEF 1u /* km */
#else
#define CFG_SPD_UNIT_DEF 0u  /* mph */
#define CFG_DIST_UNIT_DEF 0u /* mi */
#endif
#define CFG_HOLD_TOT_DEF 2u
#define CFG_HOLD_TRIP_DEF 0u
static bool cfgShowSpeed = true, pendShowSpeed = true;                       /* NVS show_spd */
static uint8_t cfgLayout = 0; /* v1.0.17-M9N-35 CHANGE 1 — main screen layout: 0 ROWS, 1 COLUMNS; NVS "layout" */
#define LAYOUT_NAME() (cfgLayout ? "Columns" : "Rows")
static uint8_t cfgSpdUnit = CFG_SPD_UNIT_DEF, pendSpdUnit = CFG_SPD_UNIT_DEF;   /* NVS spd_unit: 0 mph, 1 km/h */
static volatile float cfgMinSpdMph = GPS_MIN_SPEED_MPH; /* v1.0.27-M9N-35 CHANGE 1 — trip gate, NVS "min_spd" (read by gpsTask) */
static float pendMinSpdMph = GPS_MIN_SPEED_MPH;
static volatile uint8_t cfgLostFix = 0; /* v1.0.27-M9N-35 CHANGE 2 — 0 FREEZE, 1 CATCH-UP; NVS "lost_fix" (read by gpsTask) */
static uint8_t pendLostFix = 0;
static volatile bool cuCancelReq = false; /* v1.0.27-M9N-35 CHANGE 2 — set by CLR / ADJUST / F RESET: drop a pending catch-up */
static uint8_t cfgRecUnit = CFG_DIST_UNIT_DEF, pendRecUnit = CFG_DIST_UNIT_DEF; /* v1.0.28-M9N-35 CHANGE 1 — RECCE units: 0 YD, 1 M (NVS "rec_unit") */
static volatile uint8_t cfgDistUnit = CFG_DIST_UNIT_DEF; /* v1.0.92-M9N-35 CHANGE 3 — volatile: gpsTask (core 0) reads it through ODO_ROLL() / DIST_FAC(), as it reads cfgMinSpdMph and cfgLostFix. NVS dist_unit: 0 mi, 1 km */
static uint8_t pendDistUnit = CFG_DIST_UNIT_DEF; /* v1.0.92-M9N-35 CHANGE 3 — staged copy, core 1 only */
static uint8_t cfgHoldTot = CFG_HOLD_TOT_DEF, pendHoldTot = CFG_HOLD_TOT_DEF;   /* NVS hold_tot: 0 off, 1-5 s */
static uint8_t cfgHoldTrip = CFG_HOLD_TRIP_DEF, pendHoldTrip = CFG_HOLD_TRIP_DEF; /* NVS hold_trip */
#define SPD_FAC() (cfgSpdUnit ? 1.609344 : 1.0)        /* mph -> displayed speed unit */
#define DIST_FAC() (cfgDistUnit ? 1.609344 : 1.0)      /* mi -> displayed distance unit */
#define RECCE_FAC() (cfgRecUnit ? 1609.344 : 1760.0)  /* mi -> RECCE unit (m or yd); v1.0.28-M9N-35 CHANGE 1 — was cfgDistUnit */
/* v1.0.11-M9N-35 — types used in function signatures below. They live here, ahead
   of every function, because the Arduino IDE inserts its generated prototypes
   before the first function definition (hold-repeat action; BLE advertisement
   and pairing candidate — CHANGE 8). */
typedef void (*holdAction_t)(void);
#define BTN_ADV_MAX 16      /* service-data bytes kept per advertisement */
struct BtnAdv { uint8_t mac[6]; int8_t rssi; uint8_t len; uint8_t data[BTN_ADV_MAX]; uint32_t ms; };
struct BtnCand { uint8_t mac[6]; uint8_t len; uint8_t base[BTN_ADV_MAX], last[BTN_ADV_MAX], ev[BTN_ADV_MAX], evVal[BTN_ADV_MAX]; };

static NeoGPS::Location_t gpsLastLoc; /* Anchor for DistanceMiles() — atomic struct copy. */
static bool gpsHasFix = false;
/* v1.3.11-NeoGPS-35 CHANGE 1 — running distance for the 4.3" Recce mode, miles.
   Same increments as rally.intervalTrip; never cleared or rolled over.
   Written and read only by gpsTask (core 0). */
static double linkDistMi = 0.0;
static double ubxHeadDeg = 0.0; /* v1.0.9-M9N-35 CHANGE 1 — NAV-PVT heading of motion, deg; gpsTask only */
static double ubxHeadAccDeg = 0.0; /* v1.1.14-M9N-35 CHANGE 2 — NAV-PVT headAcc, deg; gpsTask only. Written to the GPX
                                      as <altura:hdg_acc> beside gpxtpx:course. Read, not gated on: the display and the
                                      odometer are unchanged. */
static volatile bool holdDisplay = false; /* v1.1.6-M9N-35 CHANGE 1 — volatile: HOLD now gates
   distance accumulation, so gpsTask (core 0) reads this flag that the LVGL task writes, as it
   already reads cfgMinSpdMph, cfgLostFix and cfgDistUnit. */
static double lastSavedOdo = 0.0;
/* v1.3.5-NeoGPS-35 CHANGE 1 — monHw* state, antStatusName(), antPowerName() removed (ANTENNA row). */

// ui_update() label cache state (v4.3.0 — CHANGE 3).
// Each variable stores the last value successfully written to its corresponding
// label. ui_update() compares the current value against the cache before calling
// lv_label_set_text / lv_label_set_text_fmt. If the value is unchanged the call
// is skipped entirely, eliminating the snprintf + LVGL internal processing cost.
// All variables are written exclusively on Core 1 (LVGL timer context) — no mutex.
static int32_t uiCacheSpeed = -1;       /* last int speed written to lblSpeed */
static char uiCacheOdo[24] = { 0 };     /* last odo string written to spanOdoNum (v1.0.17: was lblOdoNum) */
static char uiCacheInt[24] = { 0 };     /* last interval string written to spanIntNum (v1.0.17: was lblIntNum) */
static int32_t uiCacheSigSat = -1;      /* last sat count composite gating ledGps update (v1.0.11: repurposed from lblSignal) */
static char uiCacheSigTxt[8] = { 0 };   /* last quality bucket gating ledGps update (v1.0.11: repurposed from lblSignal) */
static uint8_t uiCacheSecond = 0xFF;    /* last GPS second written to lblClock (0xFF = uninit) */
static char uiCacheTimeStr[12] = { 0 }; /* last full time string — detects validity flip */
/* v1.0.11-M9N-35 CHANGE 6 — uiCacheUtcOff removed with lblUtcOffset; the clock footer has its own cache. */

// Speed container view state (v1.0.10-NeoGPS CHANGE 1).
// 0 = current speed ("mph"), 1 = avg speed ("avg"), 2 = max speed ("max").
// Cycles on tap of speedCont. Always boots to 0. Reset to 0 on factory reset.
// Written exclusively on Core 1 (LVGL event/timer context) — no mutex required.
static uint8_t speedViewIdx = 0;         /* active view index */
static int32_t uiCacheSpeedViewIdx = -1; /* last rendered view index; -1 forces refresh on first tick */

// TRIP / RECCE / RECCE10 mode state (v1.0.74-NeoGPS CHANGE 10; v1.0.85-NeoGPS CHANGE 1).
// intDisplayMode cycles: TRIP (0) → RECCE (1) → RECCE10 (2) → TRIP (0).
//   INT_MODE_TRIP    — miles, 2 dp.
//   INT_MODE_RECCE   — whole-number meters (miles × 1609.344, rounded to nearest 1 m).
//   INT_MODE_RECCE10 — meters rounded to nearest 10 m (round(m / 10.0) * 10).
// Toggled by tapping lblIntHdr or spanInt. Boots to TRIP (0).
#define INT_MODE_TRIP    0u
#define INT_MODE_RECCE   1u
#define INT_MODE_RECCE10 2u
#ifdef ALTURA_RICHO
static uint8_t  intDisplayMode  = INT_MODE_RECCE; /* v1.0.9-M9N-35 CHANGE 2 — exact metres from power-up */
#else
static uint8_t  intDisplayMode  = INT_MODE_TRIP;
#endif
static uint8_t  uiCacheIntMode  = INT_MODE_TRIP;   /* last rendered mode; mismatch forces spanInt refresh */
static lv_obj_t *lblClearInt = nullptr;     /* file-scope so toggleRecceMode_cb can update button text */

// HOLD blink timer — non-null only while display is frozen.
// Alternates btnHold background at 500 ms. Deleted on unfreeze.
/* v1.2.0-35-M9N CHANGE 1 — the HOLD flash period and colour, named so StageTrigger's paused
   flash uses the same timing and the same red rather than inventing its own. */
#define BLINK_PERIOD_MS 500u
#define BLINK_RED       0xFF2200u
static lv_timer_t *holdBlinkTimer = nullptr;
static bool holdBlinkState = false; /* false = theme colour, true = red */

// GPS fix LED blink state (v1.0.11-NeoGPS CHANGE 1).
// Non-null only while GPS is in the acquiring state (sat >= GPS_MIN_SATS, h > GPS_MAX_HDOP).
// Blinks ledGps green at 500 ms. Deleted on fix lock or fix loss.
// gpsBlinkPeriod: 0 = no timer (locked). 800 = acquiring.
static lv_timer_t *gpsBlinkTimer = nullptr;
static bool gpsBlinkState = false;  /* false = on (green), true = off (muted) */
static uint32_t gpsBlinkPeriod = 0; /* period of running timer; 0 = none */

// SATS LED blink state (v1.0.11-NeoGPS CHANGE 2).
// Non-null only while sat == 3 (2D fix, amber 800 ms blink).
// satsBlinkPeriod: 0 = no timer (NA or 3D). 800 = 2D.
// satsBlinkCol: semantic colour for current band on-tick (v1.0.24-NeoGPS CHANGE 1).
// Mirrors hdopBlinkCol pattern — required because sat < 3 now also blinks (red 250 ms).
static lv_timer_t *satsBlinkTimer = nullptr;
static bool satsBlinkState = false;      /* false = on (semantic colour), true = off (muted) */
static uint32_t satsBlinkPeriod = 0;     /* period of running timer; 0 = none */
static uint32_t satsBlinkCol = 0xCC8800; /* semantic colour for current band on-tick (v1.0.24-NeoGPS CHANGE 1) */

// HDOP LED blink state (v1.0.11-NeoGPS CHANGE 3).
// Replaces prior hdopBlinkTimer/hdopBlinkCol/hdopBlinkPeriod/hdopBlinkState
// which drove text-colour toggling on lblHdop.
// Now drives lv_led_on/off toggling on ledHdop.
// hdopBlinkPeriod: 0 = boot default. 0xFFFFFFFEu = no-fix (spinner). 0xFFFFFFFFu = green steady. 800 = amber. 250 = red.
static lv_timer_t *hdopBlinkTimer = nullptr;
static bool hdopBlinkState = false;      /* false = on (semantic colour), true = off (led dim) */
static uint32_t hdopBlinkPeriod = 0;     /* period of running timer; 0 = none */
static uint32_t hdopBlinkCol = 0x228B22; /* semantic colour for current band on-tick */

// Shared scrollbar style for themeList and fontList (v4.6.0).
// Must be file-scope static — LVGL holds a pointer to this struct for the
// widget lifetime. Stack allocation would cause a dangling pointer.
static lv_style_t scrollbarStyle;
static bool scrollbarStyleInit = false;

// =====================
// ====== SCREENS =====
// =====================
static lv_obj_t *scr_splash;
static lv_obj_t *scr_main;
static lv_obj_t *scr_menu;
static lv_obj_t *scr_gps;
static lv_obj_t *scr_clock;
static lv_obj_t *scr_theme;
static lv_obj_t *scr_font;
static lv_obj_t *scr_freset;
static lv_obj_t *scr_display; /* v1.0.11-M9N-35 CHANGE 1 */
/* v1.3.0-35-M9N CHANGE 2 — POWER screen. The menu grid was full at eight tiles, so POWER takes the
   F RST/RBT slot and F RESET / REBOOT move inside it: power state, shutdown-class actions and reset
   are one family, and it leaves room for SERVICE LIFE without another slot. */
static lv_obj_t *scr_power;
static lv_obj_t *lblPowerTitle, *btnPowerBack, *divPower;
/* v1.5.0-35-M9N CHANGE 1 — USAGE, a child of POWER. */
static lv_obj_t *scr_usage;
static lv_obj_t *lblUsageTitle, *btnUsageBack, *divUsage, *btnUsageReplace;
#define USAGE_ROWS 6
static lv_obj_t *lblUsageKey[USAGE_ROWS], *lblUsageVal[USAGE_ROWS];
/* v1.7.0-35-M9N CHANGE 1 — BATTERY SERVICE (USAGE > BATTERY SERVICE) and SERVICE CODE (its keypad). */
static lv_obj_t *scr_batsvc, *lblBsTitle, *btnBsBack, *divBs, *lblBsTxt[4], *btnBsCode;
#define SVC_KEYS 12
static lv_obj_t *scr_svccode, *lblScTitle, *btnScBack, *divSc, *lblScTxt, *lblScMsg, *lblScUnit;
static lv_obj_t *svcBox[SVC_DIGITS], *svcDot[SVC_DIGITS], *svcKey[SVC_KEYS];
static void svcRefresh(); /* defined with buildSvcCodeUI(); called by applyTheme() */
static lv_obj_t *capPwrSrc = nullptr;
static lv_obj_t *iconPwrSrc = nullptr; /* v1.3.2-35-M9N CHANGE 3 — the POWER SOURCE glyph tracks the state too */
void open_power_cb(lv_event_t *e);
static lv_obj_t *scr_general; /* v1.0.11-M9N-35 CHANGE 2 */
static lv_obj_t *scr_adjust;  /* v1.0.11-M9N-35 CHANGE 7 */
static lv_obj_t *scr_button;  /* v1.0.11-M9N-35 CHANGE 8 */
#ifdef ALTURA_GPX_LOGGER
static lv_obj_t *scr_timer = nullptr, *scr_wifi = nullptr; /* v1.0.49-M9N-35 CHANGE 2 */
#endif

/* v1.0.36-M9N-35 CHANGE 1 / CHANGE 2 — RTC odometer backup and crash breadcrumbs.
   RTC_NOINIT_ATTR memory keeps its contents through software, panic,
   watchdog and brown-out resets, not through power loss. All writes are
   made on Core 1 (loop / LVGL callbacks), so no lock is needed. */
#define ALT_RTC_LAYOUT 1u
#define ALT_RTC_ODO_MAGIC 0x414C4F44u   /* "ALOD" */
#define ALT_RTC_CRUMB_MAGIC 0x414C4352u /* "ALCR" */
#define ALT_CRUMB_N 12
typedef struct {
  uint32_t magic;  /* not hashed: set to 0 while the fields change */
  uint32_t layout;
  double tot, trip, avg, mx, avgBase;
  uint32_t movMs;
  uint32_t hash;   /* FNV-1a of layout .. movMs */
} AltRtcOdo;
typedef struct {
  uint32_t t;      /* uptime, ms */
  uint8_t code;    /* ALT_CR_... */
  uint8_t scr;     /* altScrId() when it happened */
  int16_t a, b;
} AltCrumb;
typedef struct {
  uint32_t magic;
  uint32_t layout;
  uint32_t upMs;    /* uptime at the last ui_update() */
  uint32_t minHeap; /* esp_get_minimum_free_heap_size() */
  uint8_t scr;
  uint8_t head;     /* next slot in ev[] */
  uint8_t count;
  AltCrumb ev[ALT_CRUMB_N];
} AltRtcCrumbs;
static RTC_NOINIT_ATTR AltRtcOdo altRtcOdo;
static RTC_NOINIT_ATTR AltRtcCrumbs altRtcCrumbs;
#ifdef ALTURA_GPX_LOGGER
/* v1.0.49-M9N-35 CHANGE 3 — bench test hook (variant only): serial "M1" mutes the driver-display link
   sentences until power-off; RTC memory keeps it through the "R" restart so the boot trace can be read
   in the IDE Serial Monitor. Power-on contents are random, so a magic value is used. */
#define GPX_LINK_MUTE_MAGIC 0x4D555445u /* "MUTE" */
static RTC_NOINIT_ATTR uint32_t gpxLinkMute;
#define LINK_WRITE(b, n) do { if (gpxLinkMute != GPX_LINK_MUTE_MAGIC) Serial.write((const uint8_t *)(b), (size_t)(n)); } while (0)
void gpxLinkMuteSet(bool on) { gpxLinkMute = on ? GPX_LINK_MUTE_MAGIC : 0u; }
bool gpxLinkMuted(void) { return gpxLinkMute == GPX_LINK_MUTE_MAGIC; }
#else
#define LINK_WRITE(b, n) Serial.write((const uint8_t *)(b), (size_t)(n)) /* v1.0.49-M9N-35 CHANGE 3 — same call as before */
#endif
/* v1.0.70-M9N-35 CHANGE 1 — which task starved the watchdog. Only gpsTask and loop() are
   subscribed, and each stamps millis() here every time it feeds the dog. RTC memory survives the
   reset, so after a TASK WDT the older stamp names the task that stopped running.
   v1.0.71-M9N-35 CHANGE 2 — both stamps can be fresh: on 2026-11-29 the starved task was IDLE0,
   which the IDF watches too and which no app stamp can see. Fresh on both now reads as an idle
   task, which is the honest answer. */
static RTC_NOINIT_ATTR uint32_t altWdtFedGps;
static RTC_NOINIT_ATTR uint32_t altWdtFedLoop;
#define ALT_WDT_FRESH_MS 2000u /* a stamp this close to the reset means that task was still running */
/* v1.0.71-M9N-35 CHANGE 2 — a task-watchdog abort surfaces as ESP_RST_WDT, the same reason an RTS
   cable or upload reset gives (v1.0.37-M9N-35 BUG FIX 1), and the breadcrumbs cannot tell them
   apart: the ROM's second reset happens before the sketch runs, so the previous session's trail is
   still in RTC memory either way. The watchdog ISR can. esp_task_wdt_isr_user_handler() is weak in
   the IDF; overriding it costs one store, and the flag is what separates a real abort from a cable
   pull. Without it the 2026-11-29 download crash recorded nothing at all. */
#define ALT_WDT_TRIP_MAGIC 0x57445447u /* "WDTG" */
static RTC_NOINIT_ATTR uint32_t altWdtTrip;
/* v1.0.74-M9N-35 BUG FIX 4 — RTC_NOINIT holds random bytes until a sketch writes it, so on a cold
   power-on altWdtTrip could read as the magic by chance and record a crash that never happened, and
   the two feed stamps could print nonsense gaps. altWdtSeen is written once per boot in altCrashBoot()
   and says that a running sketch has been here: both words must match before any of the three is read. */
#define ALT_WDT_SEEN_MAGIC 0x57534E31u /* "WSN1" */
static RTC_NOINIT_ATTR uint32_t altWdtSeen;
extern "C" void IRAM_ATTR esp_task_wdt_isr_user_handler(void) { altWdtTrip = ALT_WDT_TRIP_MAGIC; }
static bool altOdoFromRtc = false;      /* this boot restored the odometer from RTC */
static esp_reset_reason_t altBootReason = ESP_RST_UNKNOWN;

enum { ALT_CR_SCREEN = 1, ALT_CR_TOUCH, ALT_CR_CLR_TOT, ALT_CR_CLR_TRIP, ALT_CR_ADJ_OK,
       ALT_CR_THEME_OK, ALT_CR_FONT_OK, ALT_CR_GEN_OK, ALT_CR_FRESET };
static const char *const ALT_CR_NAMES[] = { "?", "SCREEN", "TOUCH", "CLR TOTAL", "CLR TRIP", "ADJUST OK",
                                            "THEME OK", "FONT OK", "GENERAL OK", "F RESET" };
static const char *const ALT_SCR_NAMES[] = { "?", "SPLASH", "MAIN", "MENU", "GPS", "CLOCK", "THEME", "FONT",
                                             "F RESET", "DISPLAY", "GENERAL", "ADJUST", "BUTTON", "TIMER", "GPX LOG", "POWER", "USAGE", "BATTERY SERVICE", "SERVICE CODE" }; /* v1.7.0-35-M9N CHANGE 1 — 17, 18 */ /* v1.5.0-35-M9N CHANGE 1 — POWER (15, was "?") and USAGE (16) */ /* v1.0.58-M9N-35 CHANGE 4 — TIMER, GPX LOG (were "?") */

static uint32_t altFnv(const void *p, size_t n) {
  const uint8_t *b = (const uint8_t *)p;
  uint32_t h = 2166136261u;
  while (n--) {
    h ^= *b++;
    h *= 16777619u;
  }
  return h;
}
static uint32_t rtcOdoHash() {
  return altFnv(&altRtcOdo.layout, offsetof(AltRtcOdo, hash) - offsetof(AltRtcOdo, layout));
}
static void rtcOdoStore(double tot, double trip, double avg, double mx, double avgBase, uint32_t movMs) {
  altRtcOdo.magic = 0;
  altRtcOdo.layout = ALT_RTC_LAYOUT;
  altRtcOdo.tot = tot;
  altRtcOdo.trip = trip;
  altRtcOdo.avg = avg;
  altRtcOdo.mx = mx;
  altRtcOdo.avgBase = avgBase;
  altRtcOdo.movMs = movMs;
  altRtcOdo.hash = rtcOdoHash();
  altRtcOdo.magic = ALT_RTC_ODO_MAGIC;
}
static void rtcOdoInvalidate() { altRtcOdo.magic = 0; }
static bool rtcOdoValid() {
  return altRtcOdo.magic == ALT_RTC_ODO_MAGIC && altRtcOdo.layout == ALT_RTC_LAYOUT && altRtcOdo.hash == rtcOdoHash();
}

static uint8_t altScrId(lv_obj_t *o) {
  if (!o) return 0;
  if (o == scr_splash) return 1;
  if (o == scr_main) return 2;
  if (o == scr_menu) return 3;
  if (o == scr_gps) return 4;
  if (o == scr_clock) return 5;
  if (o == scr_theme) return 6;
  if (o == scr_font) return 7;
  if (o == scr_freset) return 8;
  if (o == scr_display) return 9;
  if (o == scr_general) return 10;
  if (o == scr_adjust) return 11;
  if (o == scr_button) return 12;
#ifdef ALTURA_GPX_LOGGER
  if (o == scr_timer) return 13; /* v1.0.58-M9N-35 CHANGE 4 */
  if (o == scr_wifi) return 14;
#endif
  if (o == scr_power) return 15; /* v1.3.0-35-M9N CHANGE 2 */
  if (o == scr_usage) return 16; /* v1.5.0-35-M9N CHANGE 1 */
  if (o == scr_batsvc) return 17; /* v1.7.0-35-M9N CHANGE 1 */
  if (o == scr_svccode) return 18;
  return 0;
}
static void crumbPush(uint8_t code, int16_t a, int16_t b) {
  if (altRtcCrumbs.magic != ALT_RTC_CRUMB_MAGIC) return;
  AltCrumb &c = altRtcCrumbs.ev[altRtcCrumbs.head];
  c.t = millis();
  c.code = code;
  c.scr = altRtcCrumbs.scr;
  c.a = a;
  c.b = b;
  altRtcCrumbs.head = (uint8_t)((altRtcCrumbs.head + 1) % ALT_CRUMB_N);
  if (altRtcCrumbs.count < ALT_CRUMB_N) altRtcCrumbs.count++;
}
/* ui_update(), every 40 ms */
static void crumbTick() {
  if (altRtcCrumbs.magic != ALT_RTC_CRUMB_MAGIC) return;
  altRtcCrumbs.upMs = millis();
  altRtcCrumbs.minHeap = esp_get_minimum_free_heap_size();
  uint8_t sc = altScrId(lv_screen_active());
  if (sc != altRtcCrumbs.scr) {
    altRtcCrumbs.scr = sc;
    crumbPush(ALT_CR_SCREEN, sc, 0);
  }
}

static const char *altResetName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "POWER ON";
    case ESP_RST_EXT: return "EXTERNAL";
    case ESP_RST_SW: return "SOFTWARE";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INT WDT";
    case ESP_RST_TASK_WDT: return "TASK WDT";
    case ESP_RST_WDT: return "RTC WDT";
    case ESP_RST_DEEPSLEEP: return "DEEP SLEEP";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    default: return "UNKNOWN";
  }
}
static bool altResetAbnormal(esp_reset_reason_t r) {
  return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_BROWNOUT; /* not ESP_RST_WDT: see the changelog */
}
static bool altResetWarm(esp_reset_reason_t r) { return altResetAbnormal(r) || r == ESP_RST_SW; }

/* setup(), right after the NVS odometer restore (prefs open, Serial maybe not
   started): store a crash record from the previous run's breadcrumbs, then
   start this run's breadcrumbs. */
static void altCrashBoot() {
  altBootReason = esp_reset_reason();
  if (prefs.isKey("crash_rec") && strstr(prefs.getString("crash_rec", "").c_str(), " OTHER WDT")) { /* v1.0.37-M9N-35 BUG FIX 1 — false records from v1.0.36-M9N-35 */
    prefs.remove("crash_rec");
    prefs.remove("crash_n");
  }
  bool had = altRtcCrumbs.magic == ALT_RTC_CRUMB_MAGIC && altRtcCrumbs.layout == ALT_RTC_LAYOUT &&
             altRtcCrumbs.head < ALT_CRUMB_N && altRtcCrumbs.count <= ALT_CRUMB_N;
  /* v1.0.71-M9N-35 CHANGE 2 — ESP_RST_WDT is a crash only when the watchdog ISR ran; a cable or
     upload reset gives the same reason with no flag and is still ignored, as v1.0.37 intended. */
  bool rtcSeen = altWdtSeen == ALT_WDT_SEEN_MAGIC; /* v1.0.74-M9N-35 BUG FIX 4 */
  altWdtSeen = ALT_WDT_SEEN_MAGIC;
  bool wdtAbort = rtcSeen && altWdtTrip == ALT_WDT_TRIP_MAGIC;
  altWdtTrip = 0;
  if (altResetAbnormal(altBootReason) || (altBootReason == ESP_RST_WDT && wdtAbort)) {
    char rec[640];
    size_t n = 0;
#define ALT_REC_CLAMP() do { if (n >= sizeof(rec)) n = sizeof(rec) - 1; } while (0) /* v1.0.76-M9N-35 BUG FIX 1 */
    if (had) {
      uint8_t sc = altRtcCrumbs.scr < (sizeof(ALT_SCR_NAMES) / sizeof(ALT_SCR_NAMES[0])) ? altRtcCrumbs.scr : 0;
      n = (size_t)snprintf(rec, sizeof(rec), "%s %s at %lu s on %s, heap min %lu |", FIRMWARE_VERSION,
                           altResetName(altBootReason), (unsigned long)(altRtcCrumbs.upMs / 1000u), ALT_SCR_NAMES[sc],
                           (unsigned long)altRtcCrumbs.minHeap);
      /* v1.0.76-M9N-35 BUG FIX 1 — snprintf returns the length it WANTED, and n is a size_t, so one
         truncated append would carry n past sizeof(rec) and make the NEXT call compute
         sizeof(rec) - n as about 1.8e19: an unbounded write at rec + n. Today's appends are short
         fixed-format strings, roughly 170 B against 640, so it cannot fire — but the record is
         assembled from four of them and only the crumb loop tested n. ALT_REC_CLAMP after each. */
      ALT_REC_CLAMP();
      /* v1.0.70-M9N-35 CHANGE 1; v1.0.71-M9N-35 CHANGE 2 — the starved task. Both stamps fresh
         means neither app task stopped, so what the dog missed was an idle task: a core 0 loop
         (the web task serving a download, most likely) that never yielded to priority 0. */
      if (rtcSeen && (altBootReason == ESP_RST_TASK_WDT || altBootReason == ESP_RST_INT_WDT || wdtAbort)) {
        uint32_t up = altRtcCrumbs.upMs;
        long gGps = (long)(up - altWdtFedGps), gLoop = (long)(up - altWdtFedLoop);
        /* v1.0.72-M9N-35 BUG FIX 1 — a gap is negative when the task fed the dog after the last
           ui_update() that set upMs, which is the healthiest case there is. v1.0.71 required
           gap >= 0, so the 2026-11-29 record (gps -20 ms, loop -33 ms) rejected both stamps and
           named gpsTask, a task that had been running the whole time. Only the upper bound matters. */
        bool fGps = gGps < (long)ALT_WDT_FRESH_MS, fLoop = gLoop < (long)ALT_WDT_FRESH_MS;
        const char *who = (fGps && fLoop) ? "an idle task, core 0 never yielded" : (gGps > gLoop ? "gpsTask" : "loop/LVGL");
        n += (size_t)snprintf(rec + n, sizeof(rec) - n, " starved: %s (gps fed %ld ms before, loop %ld ms before) |",
                              who, gGps, gLoop);
        ALT_REC_CLAMP(); /* v1.0.76-M9N-35 BUG FIX 1 */
      }
      for (uint8_t i = 0; i < altRtcCrumbs.count && n < sizeof(rec) - 1; i++) {
        uint8_t k = (uint8_t)((altRtcCrumbs.head + ALT_CRUMB_N - altRtcCrumbs.count + i) % ALT_CRUMB_N);
        const AltCrumb &c = altRtcCrumbs.ev[k];
        uint8_t code = c.code < (sizeof(ALT_CR_NAMES) / sizeof(ALT_CR_NAMES[0])) ? c.code : 0;
        uint8_t cs = c.scr < (sizeof(ALT_SCR_NAMES) / sizeof(ALT_SCR_NAMES[0])) ? c.scr : 0;
        float ago = (altRtcCrumbs.upMs >= c.t) ? (float)(altRtcCrumbs.upMs - c.t) / 1000.0f : 0.0f;
        if (code == ALT_CR_SCREEN) {
          uint8_t to = ((uint8_t)c.a < (sizeof(ALT_SCR_NAMES) / sizeof(ALT_SCR_NAMES[0]))) ? (uint8_t)c.a : 0;
          n += (size_t)snprintf(rec + n, sizeof(rec) - n, " -%.1fs >%s", ago, ALT_SCR_NAMES[to]);
        } else if (code == ALT_CR_TOUCH) {
          n += (size_t)snprintf(rec + n, sizeof(rec) - n, " -%.1fs touch %d,%d %s", ago, c.a, c.b, ALT_SCR_NAMES[cs]);
        } else {
          n += (size_t)snprintf(rec + n, sizeof(rec) - n, " -%.1fs %s", ago, ALT_CR_NAMES[code]);
        }
        ALT_REC_CLAMP(); /* v1.0.76-M9N-35 BUG FIX 1 — the loop test alone left n meaningless once past the end */
      }
    } else {
      snprintf(rec, sizeof(rec), "%s %s, no breadcrumbs", FIRMWARE_VERSION, altResetName(altBootReason));
    }
#undef ALT_REC_CLAMP
    prefs.putUInt("crash_n", prefs.getUInt("crash_n", 0) + 1);
    prefs.putString("crash_rec", rec);
  }
  memset(&altRtcCrumbs, 0, sizeof(altRtcCrumbs));
  altRtcCrumbs.layout = ALT_RTC_LAYOUT;
  altRtcCrumbs.magic = ALT_RTC_CRUMB_MAGIC;
}
/* setup(), once Serial is started */
static void altCrashPrint() {
  Serial.printf("[CRASH] reset %s, odometer from %s\n", altResetName(altBootReason), altOdoFromRtc ? "RTC" : "NVS");
  if (prefs.isKey("crash_rec")) {
    Serial.printf("[CRASH] %lu recorded, last: %s\n", (unsigned long)prefs.getUInt("crash_n", 0),
                  prefs.getString("crash_rec", "").c_str());
  } else {
    Serial.println("[CRASH] none recorded");
  }
}

// --- CLR ODO / CLR INT long-press progress timers (v4.5.1 UX 1) ---
// Every object that carries a theme colour is promoted to file scope.
// applyTheme() iterates these to recolour all screens in place.

// --- Backgrounds (one per screen) ---
// Screens themselves are the background — styled via lv_obj_set_style_bg_color on the screen obj.

// --- Main screen ---
static lv_obj_t *lblSpeed;
static lv_obj_t *lblSpeedUnit;
static lv_obj_t *speedCont; /* promoted to file scope — tap event cycles speed view (v1.0.10-NeoGPS CHANGE 1) */
/* v1.0.17-NeoGPS CHANGE 1 — TOTAL/TRIP readouts converted from lv_label pairs
   to lv_spangroup widgets. lblOdoNum/lblOdoUnit/lblIntNum/lblIntUnit removed.
   v1.0.35-NeoGPS CHANGE 1 — spanOdoUnit/spanIntUnit removed; "mi" unit dropped. */
static lv_obj_t *spanOdo;     /* lv_spangroup — TOTAL readout */
static lv_span_t *spanOdoNum; /* number span — selected font 40pt */
static lv_obj_t *spanInt;     /* lv_spangroup — TRIP readout */
static lv_span_t *spanIntNum; /* number span — selected font 40pt */
static lv_obj_t *lblOdoHdr;
static lv_obj_t *lblIntHdr;
/* v1.0.11-NeoGPS CHANGE 1/2/3 — GPS fix, SATS, and HDOP lv_led indicators.
   lblSignal and lblHdop removed; replaced with lv_led widgets + static text labels. */
static lv_obj_t *lblGpsStatic;  /* static "GPS:"  text beside ledGps  */
static lv_obj_t *ledGps;        /* lv_led — GPS fix state              */
static lv_obj_t *spinnerGps;    /* lv_spinner — shown only in no-fix state (v1.0.24-NeoGPS CHANGE 1) */
static lv_obj_t *lblSatsStatic; /* static "SATS:" text beside ledSats */
static lv_obj_t *ledSats;       /* lv_led — satellite count / fix type */
static lv_obj_t *lblHdopStatic; /* static "HDOP:" text beside ledHdop */
static lv_obj_t *ledHdop;       /* lv_led — HDOP band                  */
static lv_obj_t *spinnerHdop;   /* lv_spinner — shown only when h >= 99.0 (v1.0.24-NeoGPS CHANGE 1) */
static lv_obj_t *lblClock;
/* ============================================================================
   v1.2.0-35-M9N CHANGE 1 — StageTrigger: the clock pill as a stage stopwatch.

   States and the only transitions that exist:
     OFF      normal UTC clock.                 2 s hold        -> ARMED
     ARMED    "--:--.-", waiting for motion.    tap  = ignored
                                                 motion gate    -> RUNNING
     RUNNING  counting MM:SS.S.                 tap             -> PAUSED
     PAUSED   frozen time, pill flashing.       tap             -> IDLE
     IDLE     "00:00.0", disarmed.              tap             -> ARMED
     any StageTrigger state                     2 s hold        -> OFF

   IDLE exists because every dedicated rally timer surveyed (Brantz Rally Timer V2,
   Monit G-Series+, Terratrip) resets to a stopped, disarmed watch and makes arming a
   deliberate act at the start line. Re-arming on reset would quietly time the transit
   out of the finish control, so the pill would show transit time at the next start.

   Threading: stMode, stStartMs, stElapsedMs and stSeenStopped are written from both
   gpsTask (core 0) and the LVGL task (core 1). Each is a naturally aligned 8- or 32-bit
   scalar, so reads and writes are atomic on this part and volatile is enough; there is no
   composite that must be read as a unit. gpsTask writes stMode in exactly ONE place, the
   ARMED -> RUNNING latch, and the UI never writes stMode while it is ARMED (a tap there is
   ignored), so the two writers cannot contend. gpsTask NEVER calls an lv_* function: it
   only latches the state, and ui_update() notices and does the LVGL work on its own
   thread. That is why the 100 ms tick timer is created by ui_update() and not at the
   trigger, which costs at most one 200 ms tick before the first repaint but loses no
   elapsed time, since the elapsed is measured from stStartMs.
   ============================================================================ */
enum StMode : uint8_t { ST_OFF = 0, ST_IDLE, ST_ARMED, ST_RUNNING, ST_PAUSED };
static volatile uint8_t  stMode        = ST_OFF;
static volatile uint32_t stStartMs     = 0;     /* millis() latched when the gate first passed */
static volatile uint32_t stElapsedMs   = 0;     /* frozen elapsed while PAUSED */
static volatile bool     stSeenStopped = false; /* armed-while-already-moving guard; see CHANGE 3 */
/* v1.5.4-35-M9N BUG FIX 2 — the mode word is now written under a spinlock. The v1.2.0 note above
   argued the two writers could not contend because the UI never writes stMode while it is ARMED.
   That is true of a tap, which is ignored in ARMED, but NOT of the 2 s hold: clock_pill_hold_cb()
   takes the exit branch from any state, ARMED included. Read-decide-write on each side could then
   interleave so that gpsTask's ARMED -> RUNNING latch landed after the UI had set ST_OFF, leaving a
   stopwatch running on a pill the user had just put back to the clock. It needs the car to cross
   the speed gate in the same instant as the release, so it is rare, but a stage start is exactly
   where both happen at once. The section is a handful of instructions and holds no lv_* call. */
static portMUX_TYPE stMux = portMUX_INITIALIZER_UNLOCKED;
static lv_timer_t *stTickTimer  = nullptr;      /* 100 ms, exists only while RUNNING */
static lv_timer_t *stBlinkTimer = nullptr;      /* BLINK_PERIOD_MS, exists only while PAUSED */
static bool stBlinkState = false;
static void stApplyPillStyle(); /* v1.2.0-35-M9N CHANGE 2 — defined below; applyTheme() calls it */
static lv_obj_t *btnHold;
static lv_obj_t *lblHold;
static lv_obj_t *btnMenu;
static lv_obj_t *btnClearOdo;
static lv_obj_t *btnClearInt;
static lv_obj_t *lblClearOdo = nullptr; /* v1.0.11-M9N-35 CHANGE 4 — RESET label, font changes with the layout */

// --- Menu screen ---
static lv_obj_t *lblMenuTitle;
static lv_obj_t *lblMenuVersion;
static lv_obj_t *divMenu;
static lv_obj_t *btnMenuBack;
static lv_obj_t *tileBright;
static lv_obj_t *tileGpsMenu;
static lv_obj_t *tileClock;
static lv_obj_t *tileTheme;
static lv_obj_t *tileFont;
static lv_obj_t *tileLayout; /* v1.0.17-M9N-35 CHANGE 1 */
static lv_obj_t *tilePower;
static lv_obj_t *lblBrightPct;
static lv_obj_t *lblThemeName;
static lv_obj_t *lblFontName;
// Tile icon and caption labels — promoted to file scope so applyTheme()
// can recolour them when the active theme changes fg brightness.
static lv_obj_t *iconBright;
static lv_obj_t *capBright;
static lv_obj_t *iconGps;
static lv_obj_t *capGps;
static lv_obj_t *iconClk;
static lv_obj_t *capClk;
static lv_obj_t *iconTheme;
static lv_obj_t *capTheme;
static lv_obj_t *iconFont;
static lv_obj_t *capFont;
static lv_obj_t *iconLayout, *capLayout, *lblLayoutName; /* v1.0.17-M9N-35 CHANGE 1 */
static lv_obj_t *iconPower;
static lv_obj_t *capPower;
/* v1.0.11-M9N-35 CHANGE 1 — new menu tiles and the DISPLAY screen */
static lv_obj_t *tileGeneral, *iconGeneral, *capGeneral;
static lv_obj_t *tileDisplay, *iconDisplay, *capDisplay;
static lv_obj_t *tileButton, *iconButton, *capButton;
#ifdef ALTURA_GPX_LOGGER
static lv_obj_t *tileTimer = nullptr, *iconTimer = nullptr, *capTimer = nullptr; /* v1.0.49-M9N-35 CHANGE 2 */
static lv_obj_t *tileWifi = nullptr, *iconWifi = nullptr, *capWifi = nullptr;
static void open_timer_cb(lv_event_t *);
static void back_timer_cb(lv_event_t *);
static void open_wifi_cb(lv_event_t *);
static void back_wifi_cb(lv_event_t *);
static void gpxUiTheme();
#endif
static lv_obj_t *lblDisplayTitle, *divDisplay, *btnDisplayBack;
/* v1.0.11-M9N-35 CHANGE 2 — GENERAL screen */
static lv_obj_t *lblGeneralTitle, *divGeneral, *btnGeneralBack, *btnGeneralConfirm;
static lv_obj_t *lblGenRow[8]; /* v1.0.28-M9N-35 CHANGE 1 — was [7]: + RECCE UNITS */ /* v1.0.27-M9N-35 CHANGE 3 — was [5]: + MIN SPEED, LOST FIX */
static lv_obj_t *genList = nullptr; /* holds the two pages; v1.0.29-M9N-35 CHANGE 1 — was the scrolling list of the rows */
static lv_obj_t *genPg[2], *btnGenPrev, *btnGenNext, *lblGenPage; /* v1.0.29-M9N-35 CHANGE 1 — pages and page bar */
static uint8_t genPgIdx = 0; /* v1.0.29-M9N-35 CHANGE 1 — page shown (0-based) */
static lv_obj_t *genTog[5][2]; /* v1.0.28-M9N-35 CHANGE 1 — was [4][2]: row 4 = RECCE UNITS */ /* v1.0.27-M9N-35 CHANGE 2 — was [3][2]: row 3 = LOST FIX */      /* [row][0 = left, 1 = right] */
static lv_obj_t *btnGenMinus[3], *btnGenPlus[3], *lblGenVal[3]; /* v1.0.27-M9N-35 CHANGE 1 — was [2]: + MIN SPEED */
/* v1.0.11-M9N-35 CHANGE 7 — ADJUST screen */
static lv_obj_t *lblAdjTitle, *divAdjust, *btnAdjBack, *btnAdjConfirm;
static lv_obj_t *lblAdjValue, *lblAdjFoot, *lblAdjStep, *adjTog[3], *btnAdjstMinus, *btnAdjstPlus;
/* v1.0.11-M9N-35 CHANGE 8 — BUTTON screen and its pop-up */
static lv_obj_t *lblButtonTitle, *divButton, *btnButtonBack;
#define BTN_ROWS 6 /* v1.0.40-M9N-35 CHANGE 2 — was 8 */
static lv_obj_t *btnRowBg[BTN_ROWS], *lblBtnKey[BTN_ROWS], *lblBtnVal[BTN_ROWS];
static lv_obj_t *lblBtnUnit[BTN_ROWS], *lblBtnVal2[BTN_ROWS], *lblBtnUnit2[BTN_ROWS]; /* v1.0.38-M9N-35 BUG FIX 2 — unit / second number / second unit */
static lv_obj_t *lblPairTxt, *lblForgetTxt; /* v1.0.38-M9N-35 CHANGE 1 */
static lv_obj_t *lblBtnMode, *btnModeTog[2]; /* v1.0.40-M9N-35 CHANGE 1 — PRESS RESETS: DRIVER / CO-DRIVER */
static void btnStyleRefresh(bool force);    /* v1.0.38-M9N-35 CHANGE 1 — used by applyTheme() */
static lv_obj_t *btnPair, *btnForget;
static lv_obj_t *btnRadio, *lblRadioTxt; /* v1.1.20-M9N-35 CHANGE 4 — BLUETOOTH ON / OFF, leftmost of the action row */
static lv_obj_t *btnPopBackdrop, *btnPopPanel, *btnPopTitle, *btnPopMsg, *btnPopCount, *btnPopCancel, *btnPopConfirm;

// --- Theme picker screen ---
static lv_obj_t *lblThemeTitle;
static lv_obj_t *divTheme;
static lv_obj_t *btnThemeBack;
static lv_obj_t *btnThemeConfirm;
static lv_obj_t *themeList; /* tiles, one page shown at a time; v1.0.29-M9N-35 CHANGE 1 — was the scroll container */
static lv_obj_t *btnThemePrev, *btnThemeNext, *lblThemePage; /* v1.0.29-M9N-35 CHANGE 1 — page bar */
static uint8_t themePg = 0; /* v1.0.29-M9N-35 CHANGE 1 — page shown (0-based) */

// --- Font picker screen ---
static lv_obj_t *lblFontTitle;
static lv_obj_t *divFontScr;
static lv_obj_t *btnFontBack;
static lv_obj_t *btnFontConfirm;
static lv_obj_t *fontList; /* tiles, all on one page; v1.0.29-M9N-35 CHANGE 1 — was the scroll container */

// --- Factory reset confirm screen ---
static lv_obj_t *lblFresetTitle;
static lv_obj_t *divFreset;
static lv_obj_t *lblFresetWarning;
static lv_obj_t *lblFresetStatus;
static lv_obj_t *btnFresetCancel;
static lv_obj_t *btnFresetReboot; /* v1.3.6-NeoGPS-35 CHANGE 1 */
static lv_obj_t *btnFresetConfirm;
/* v1.3.9-NeoGPS-35 CHANGE 1 — confirmation pop-up on scr_freset */
static lv_obj_t *frPopBackdrop;     /* full-screen dimmed layer, hidden when closed */
static lv_obj_t *frPopPanel;        /* centred panel */
static lv_obj_t *frPopTitle;        /* "F RESET" / "REBOOT" */
static lv_obj_t *frPopMsg;          /* message, then "REBOOTING IN n" */
static lv_obj_t *frPopCancel;       /* CANCEL */
static lv_obj_t *frPopResetConfirm; /* CONFIRM for F RESET (dark red) */
static lv_obj_t *frPopRebootConfirm;/* CONFIRM for REBOOT (theme colours) */

// --- GPS screen ---
// v1.0.20-NeoGPS: replaced individual lv_label pairs + gpsScrollList flex container
// with a single lv_table widget (gpsTable). Row indices are named constants so
// buildGpsUI(), applyTheme(), and ui_update() all use the same mapping.
// lv_conf.h: LV_USE_TABLE must be 1.
/* v1.0.10-M9N-35 CHANGE 1 — GPS LIVE DATA field indices. Fields 0-9 are the left column (table
   columns 0 / 1), 10-18 the right column (table columns 2 / 3); the table row
   is the index modulo GPS_NUM_ROWS. The GPS_ROW_ names are kept for the
   fields that existed before (their values changed). */
#define GPS_ROW_LAT    0u
#define GPS_ROW_LON    1u
#define GPS_ROW_ALT    2u
#define GPS_ROW_FIX    3u   /* v1.0.10-M9N-35 CHANGE 1 — fix type 3D / 2D / NONE (was HDOP-graded FIX QUALITY at 4u) */
#define GPS_ROW_HDOP   4u   /* v1.0.10-M9N-35 CHANGE 1 — was 3u */
#define GPS_ROW_HACC   5u   /* v1.0.10-M9N-35 CHANGE 1 — NAV-PVT hAcc, m */
#define GPS_ROW_SACC   6u   /* v1.0.10-M9N-35 CHANGE 1 — NAV-PVT sAcc, mph */
#define GPS_ROW_HDG    7u   /* v1.0.10-M9N-35 CHANGE 1 — heading of motion, deg */
#define GPS_ROW_SATS   8u   /* v1.0.10-M9N-35 CHANGE 1 — was 5u */
#define GPS_ROW_RF     9u   /* v1.0.10-M9N-35 CHANGE 1 — MON-RF jamming state + indicator */
#define GPS_ROW_UTC    10u  /* v1.0.10-M9N-35 CHANGE 1 — UTC time HH:MM:SS (raw GPS, no offset) */
#define GPS_ROW_DATE   11u  /* v1.0.10-M9N-35 CHANGE 1 — UTC date DD/MM/YY */
#define GPS_ROW_HZ     12u  /* v1.0.10-M9N-35 CHANGE 1 — was 6u; v1.0.77-NeoGPS CHANGE 1 — poll rate row */
#define GPS_ROW_GPSGAL 13u  /* v1.0.10-M9N-35 CHANGE 1 — satellites used: GPS / Galileo */
#define GPS_ROW_BDSGLO 14u  /* v1.0.10-M9N-35 CHANGE 1 — satellites used: BeiDou / GLONASS */
#define GPS_ROW_CFG    15u  /* v1.0.10-M9N-35 CHANGE 1 — boot configuration result */
#define GPS_ROW_REJECTS 16u /* v1.1.0-M9N-35 CHANGE 1 — was GPS_ROW_LLF (v1.0.10-M9N-35 CHANGE 1, was 7u):
                               step / sanity / blackout in one cell, which frees 17 and 18 */
#define GPS_ROW_AGC    17u  /* v1.1.0-M9N-35 CHANGE 1 — was GPS_ROW_REJSTP; MON-RF agcCnt, % of full gain */
#define GPS_ROW_NOISE  18u  /* v1.1.0-M9N-35 CHANGE 1 — was GPS_ROW_REJSAN; MON-RF noisePerMS */
#ifdef ALTURA_GPX_LOGGER
#define GPS_ROW_LOG    19u  /* v1.0.48-M9N-35 CHANGE 1 — logger status in the free slot (row 9 right) */
#define GPS_NUM_FIELDS 20u
#else
#define GPS_NUM_FIELDS 19u  /* v1.0.10-M9N-35 CHANGE 1 */
#endif
#define GPS_NUM_ROWS   10u  /* v1.0.10-M9N-35 CHANGE 1 — table rows (10 per column); v1.3.5-NeoGPS-35 CHANGE 1 — back to 10u, GPS_ROW_ANT removed (v1.3.2 had 11u); v1.0.77-NeoGPS CHANGE 1 — was 9u */
#define GPS_FIELD_ROW(f) ((uint32_t)(f) % GPS_NUM_ROWS)                 /* v1.0.10-M9N-35 CHANGE 1 */
#define GPS_FIELD_COL(f) (((uint32_t)(f) < GPS_NUM_ROWS) ? 1u : 3u)      /* v1.0.10-M9N-35 CHANGE 1 — value column */

static lv_obj_t *lblGpsTitle;
static lv_obj_t *divGps;
static lv_obj_t *btnGpsBack;
static lv_obj_t *gpsTable; /* lv_table — 2-column diagnostics grid */

// --- CLR ODO / CLR INT press-transition style (v1.0.19-NeoGPS CHANGE 2) ---
// Replaces the custom 200 ms repeating timer approach (clrOdoTimer/clrIntTimer).
// A single shared lv_style_t carries an 1800 ms ease-in background-colour
// transition from the theme btn colour to its 20%-darkened variant on
// LV_STATE_PRESSED. File-scope + init-once flag: LVGL holds a pointer to
// this struct for the widget lifetime; stack allocation would be a dangling ptr.
static lv_style_t clrBtnPressedStyle;
static bool clrBtnStyleInit = false;

// v1.0.42-NeoGPS CHANGE 1 — CLR fill progress widgets and timer state.
// fillOdo / fillInt: plain lv_obj children of btnClearOdo / btnClearInt.
// Width advances from 0 → btn_width over 40 ticks (50 ms each = 2000 ms total).
// Clipped to button bounds automatically; drawn below the label child.
static lv_obj_t *fillOdo = nullptr;
static lv_obj_t *fillInt = nullptr;
static lv_timer_t *clrOdoFillTimer = nullptr;
static lv_timer_t *clrIntFillTimer = nullptr;
static uint8_t clrOdoFillTick = 0; /* 0–40; 40 ticks × btn_width/40 px = full fill over 2000 ms */
static uint8_t clrIntFillTick = 0;
/* v1.0.18-M9N-35 CHANGE 2 — clrOdoGraceTimer removed (dormant since v1.0.87-NeoGPS). */

// --- Factory-reset confirm button danger style (v1.0.19-NeoGPS CHANGE 4) ---
// Static styles replace inline lv_obj_set_style_bg_color in buildFResetUI()
// and the applyTheme() override block. Danger colour is theme-independent.
static lv_style_t dangerBtnStyle;
static lv_style_t dangerBtnPressedStyle;
static bool dangerBtnStyleInit = false;

// --- Clock screen ---
// pendingClkOff: staged offset while scr_clock is open. Seeded from clkOffSec on
// open_clock_cb; committed to clkOffSec + NVS by confirm_clock_cb; discarded by
// back_clock_cb. v1.0.11-M9N-35 CHANGE 6 — three ▲ / ▼ pairs (hours, minutes,
// seconds) and a footer replace the UTC ± / RALLY ± rows.
static lv_obj_t *lblClockTitle;
static lv_obj_t *divClock;
static lv_obj_t *btnClockBack;
static lv_obj_t *btnClockConfirm; /* v1.0.23-NeoGPS CHANGE 1; "SET" since v1.0.11-M9N-35 CHANGE 6 */
/* v1.1.39-35-M9N CHANGE 1 — the clock is three fixed-width segment labels plus two separators,
   replacing the single centred lblClockBig. See buildClockUI() for why. */
static lv_obj_t *lblClockSeg[3];   /* HH / MM / SS, each centred on its own arrow column */
static lv_obj_t *lblClockColon[2]; /* the two ':' separators, in the gaps between them */
static lv_obj_t *btnClkUp[3], *btnClkDown[3]; /* v1.0.11-M9N-35 CHANGE 6 — H / M / S */
/* v1.1.39-35-M9N CHANGE 2 — the footer is now fixed-position fields instead of one label.
   v1.0.11-M9N-35 CHANGE 6 */
static lv_obj_t *lblClockFootPre;      /* static "GPS UTC" */
static lv_obj_t *lblClockFootSeg[3];   /* GPS UTC hh / mm / ss, each in its own fixed box */
static lv_obj_t *lblClockFootCol[2];   /* the two ':' separators */
static lv_obj_t *lblClockFootTail;     /* "•  offset ±hh:mm:ss" — last on the line, so its own width moves nothing */

// =====================
// ====== TOUCH =======
// =====================
#ifdef ALTURA_TOUCH_DIAG
static volatile int16_t touchDiagRawX = -1; /* v1.0.0-NeoGPS-35 CHANGE 5 — last raw XPT2046 p.x */
static volatile int16_t touchDiagRawY = -1; /* v1.0.0-NeoGPS-35 CHANGE 5 — last raw XPT2046 p.y */
#endif
static uint32_t batLastTouchMs = 0; /* v1.0.7-M9N-35 CHANGE 1 — last press (backstop idle timer) */

#define TOUCH_RELEASE_READS 2u /* v1.0.25-M9N-35 CHANGE 2 — polls in a row without a touch before a release */
#define TOUCH_SETTLE_READS 1u  /* v1.0.25-M9N-35 CHANGE 3 — readings dropped at the start of a press */
static bool touchDown = false;   /* a press is being reported */
static uint8_t touchMiss = 0, touchSettle = 0;
static int32_t touchLastX = 0, touchLastY = 0;

void touch_read(lv_indev_t *indev, lv_indev_data_t *data) {
  // tirqTouched() removed — GPIO 36 (IRQ, input-only) has no hardware
  // pull-up and can float high mid-press, causing spurious RELEASED events
  // that reset LVGL's long-press counter. touch.touched() queries the
  // controller directly via SPI and is immune to IRQ pin state.
  if (touch.touched()) {
    TS_Point p = touch.getPoint();
    if (!touchDown && touchSettle < TOUCH_SETTLE_READS) { /* v1.0.25-M9N-35 CHANGE 3 — first reading of a press not used */
      touchSettle++;
      data->state = LV_INDEV_STATE_RELEASED;
      return;
    }
    data->state = LV_INDEV_STATE_PRESSED;
    batLastTouchMs = millis(); /* v1.0.7-M9N-35 CHANGE 1 */
    // v1.0.55-NeoGPS — hardcoded map() constants replace former
    // calibrated/uncalibrated branch. Matches the CYD reference
    // firmware (altura_rally_neogps.cpp). Axis swap preserved:
    // raw p.y feeds screen X, raw p.x feeds screen Y (landscape).
#ifdef ALTURA_TOUCH_DIAG
    touchDiagRawX = p.x; /* v1.0.0-NeoGPS-35 CHANGE 5 */
    touchDiagRawY = p.y; /* v1.0.0-NeoGPS-35 CHANGE 5 */
#endif
    /* v1.0.0-NeoGPS-35 CHANGE 4 — output ranges 239/319 → 319/479 (320x480 native).
       Raw input ranges are 2.8"/CYD placeholders pending Phase 2 calibration. */
    /* v1.1.1-NeoGPS-35 CHANGE 1 — both axes inverted vs the 2.8" (a bottom-right
       press landed on the top-left HOLD button): raw input limits swapped on both
       map() calls. Range end-points are still the 2.8"/CYD values pending corner
       measurement. */
    int32_t x = map(p.y, 3900, 157, 0, 319); /* v1.0.25-M9N-35 CHANGE 1 — calibrated (was 3800, 240) */
    int32_t y = map(p.x, 241, 3938, 0, 479); /* v1.0.25-M9N-35 CHANGE 1 — calibrated (was 200, 3700) */
    if (x < 0) x = 0; /* v1.0.25-M9N-35 BUG FIX 1 — clamp to the panel, as on the 4.3" */
    if (x > 319) x = 319;
    if (y < 0) y = 0;
    if (y > 479) y = 479;
    data->point.x = x;
    data->point.y = y;
    if (!touchDown) crumbPush(ALT_CR_TOUCH, (int16_t)x, (int16_t)y); /* v1.0.36-M9N-35 CHANGE 2 — press start */
    touchDown = true; /* v1.0.25-M9N-35 CHANGE 2 */
    touchMiss = 0;
    touchLastX = x;
    touchLastY = y;
  } else {
    touchSettle = 0;
    if (touchDown && ++touchMiss < TOUCH_RELEASE_READS) { /* v1.0.25-M9N-35 CHANGE 2 — hold through one missed reading */
      data->point.x = touchLastX;
      data->point.y = touchLastY;
      data->state = LV_INDEV_STATE_PRESSED;
      return;
    }
    touchDown = false;
    touchMiss = 0;
    data->state = LV_INDEV_STATE_RELEASED;
#ifdef ALTURA_TOUCH_DIAG
    touchDiagRawX = -1; /* v1.1.0-NeoGPS-35 CHANGE 2 — released */
    touchDiagRawY = -1;
#endif
  }
}

// =====================
// ====== BACKLIGHT ===
// =====================
void applyBrightness() {
  uint32_t duty = ((uint32_t)blPct * 255u + 50u) / 100u; /* v1.0.11-M9N-35 CHANGE 1 — percent -> 8-bit duty; was BL_LEVELS[blLevelIdx] */
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  ledcWrite(TFT_BL, duty); /* Core 3.x: pin-based */
#else
  ledcWrite(BL_PWM_CHANNEL, duty); /* Core 2.x: channel-based */
#endif
}

/* v1.7.2-35-M9N CHANGE 1 — startup fade, 0 to the saved brightness. Called once from setup(), after
   the splash is on the panel. Ends in applyBrightness(), so the final level is exactly the saved one. */
#define BL_FADE_STEPS 20
#define BL_FADE_STEP_MS 10 /* 20 x 10 ms = 200 ms */
static void blFadeUp() {
  uint32_t target = ((uint32_t)blPct * 255u + 50u) / 100u; /* the same sum as applyBrightness() */
  for (uint32_t i = 1; i < BL_FADE_STEPS; i++) {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
    ledcWrite(TFT_BL, target * i / BL_FADE_STEPS);
#else
    ledcWrite(BL_PWM_CHANNEL, target * i / BL_FADE_STEPS);
#endif
    delay(BL_FADE_STEP_MS);
  }
  applyBrightness();
}

// =====================
// ====== THEME =======
// =====================
// Recolours every themed object across all screens using the current themeIdx.
// Called once from setup() after all screens are built (applies restored NVS theme),
// and again from cycle_theme_cb() on each user tap.
//
// Tile icons and tile captions are always white — they sit on dark tile backgrounds
// across all themes and white gives the best contrast universally.
// Button labels are also always white.
//
// Helper: darken a packed 0xRRGGBB colour by reducing each channel by `pct` percent.
static uint32_t darken(uint32_t c, uint8_t pct) {
  uint8_t r = (c >> 16) & 0xFF;
  uint8_t g = (c >> 8) & 0xFF;
  uint8_t b = c & 0xFF;
  r = (uint8_t)((uint16_t)r * (100 - pct) / 100);
  g = (uint8_t)((uint16_t)g * (100 - pct) / 100);
  b = (uint8_t)((uint16_t)b * (100 - pct) / 100);
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

// isLight — returns true when a bg colour is perceptually light (>50% luminance).
// Used to decide whether tile icons/captions should be dark (on light tiles)
// or white (on dark tiles).
static bool isLight(uint32_t c) {
  uint8_t r = (c >> 16) & 0xFF;
  uint8_t g = (c >> 8) & 0xFF;
  uint8_t b = c & 0xFF;
  // Rec.601 luma approximation
  uint32_t luma = (uint32_t)r * 299 + (uint32_t)g * 587 + (uint32_t)b * 114;
  return (luma > 128000UL); /* 128000 = 128 * 1000 */
}

/* Forward declarations — required because PlatformIO compiles as C++ with
   strict forward-declaration rules (unlike the Arduino IDE which pre-scans).
   makeBtn is defined in the HELPERS section below makeClrBtn/initClrBtnStyle;
   it must be declared here so makeClrBtn (which calls it) can see it.
   initClrBtnStyle and makeClrBtn are called from applyTheme() and buildMainUI()
   respectively, both of which also precede the HELPERS section.
   v1.0.19-NeoGPS CHANGE 2. */
static lv_obj_t *makeBtn(lv_obj_t *parent, int32_t x, int32_t y,
                         int32_t w, int32_t h, lv_event_cb_t cb,
                         lv_event_code_t ev = LV_EVENT_CLICKED);
static void initClrBtnStyle(uint32_t btnCol, uint32_t btnPrCol);
static lv_obj_t *makeClrBtn(lv_obj_t *parent, int32_t x, int32_t y,
                            int32_t w, int32_t h);
static lv_obj_t *makeClrFill(lv_obj_t *btn, int32_t h); /* v1.0.42-NeoGPS CHANGE 1 */
void clearOdo_cb(lv_event_t *e);  /* v1.0.69-NeoGPS CHANGE 2 — needed by clrOdoRelease_cb */
void clearInt_cb(lv_event_t *e);  /* v1.0.69-NeoGPS CHANGE 2 — needed by clrIntRelease_cb */
static void toggleRecceMode_cb(lv_event_t *e);  /* v1.0.74-NeoGPS CHANGE 10 — needed by buildMainUI() */
static void genRefresh();                        /* v1.0.11-M9N-35 CHANGE 2 — needed by applyTheme() */
static void styleToggle(lv_obj_t *b, bool sel);  /* v1.0.11-M9N-35 CHANGE 2 */
static uint8_t adjStepIdx = 1;                   /* v1.0.11-M9N-35 CHANGE 7 — STEP toggle index (default middle) */
/* v1.0.11-M9N-35 CHANGE 9 — child screen builders (called on demand by childReady) */
void buildGpsUI();
void buildClockUI();
void buildThemeUI();
static void picker_highlight_row(lv_obj_t *list, uint8_t selectedIdx); /* v1.0.29-M9N-35 CHANGE 1 — used by applyTheme() */
static void themeBuildTiles(uint8_t p); /* v1.1.32-M9N-35 CHANGE 1 — defined after buildThemeUI, called by themeShowPage */
static void blCommit();                 /* v1.1.32-M9N-35 BUG FIX 2 — defined with blStep, called by hold_repeat_cb and goBack */
void buildFontUI();
void buildFResetUI();
void buildDisplayUI();
void buildGeneralUI();
void buildAdjustUI();
void buildButtonUI();
static uint32_t gpsBuildGen = 0, clkBuildGen = 0; /* v1.0.11-M9N-35 CHANGE 9 — bumped by buildGpsUI / buildClockUI so ui_update restarts its caches */

void applyTheme() {
  const Theme &t = THEMES[themeIdx];
  uint32_t btnPr = darken(t.btn, 20);
  uint32_t tilePr = darken(t.tile, 30);

  // --- Screen backgrounds ---
  lv_obj_set_style_bg_color(scr_main, lv_color_hex(t.bg), 0);
  if (scr_menu) lv_obj_set_style_bg_color(scr_menu, lv_color_hex(t.bg), 0); /* v1.0.56-M9N-35 CHANGE 1 — MENU is deleted by the hotspot lock */
  if (scr_gps) lv_obj_set_style_bg_color(scr_gps, lv_color_hex(t.bg), 0);
  if (scr_clock) lv_obj_set_style_bg_color(scr_clock, lv_color_hex(t.bg), 0);
  if (scr_display) lv_obj_set_style_bg_color(scr_display, lv_color_hex(t.bg), 0); /* v1.0.11-M9N-35 CHANGE 1 */
  if (scr_general) lv_obj_set_style_bg_color(scr_general, lv_color_hex(t.bg), 0); /* v1.0.11-M9N-35 CHANGE 2 */
  if (scr_adjust) lv_obj_set_style_bg_color(scr_adjust, lv_color_hex(t.bg), 0);  /* v1.0.11-M9N-35 CHANGE 7 */
  if (scr_button) lv_obj_set_style_bg_color(scr_button, lv_color_hex(t.bg), 0);  /* v1.0.11-M9N-35 CHANGE 8 */

  // --- Main screen labels ---
  lv_obj_set_style_text_color(lblSpeed, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(lblSpeedUnit, lv_color_hex(t.fg), 0);
  /* v1.0.17-NeoGPS CHANGE 4 — span style recolour replaces lv_obj label calls.
       v1.0.35-NeoGPS CHANGE 1 — spanOdoUnit/spanIntUnit lines removed ("mi" dropped). */
  lv_style_set_text_color(lv_span_get_style(spanOdoNum), lv_color_hex(t.fg));
  lv_style_set_text_color(lv_span_get_style(spanIntNum), lv_color_hex(t.fg));
  lv_spangroup_refr_mode(spanOdo);
  lv_spangroup_refr_mode(spanInt);
  lv_obj_set_style_text_color(lblOdoHdr, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(lblIntHdr, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(lblClock, lv_color_hex(t.fg), 0);
  lv_obj_set_style_bg_color(lblClock, lv_color_hex(t.fg), 0); /* v1.0.34-NeoGPS CHANGE 2 — tinted pill bg tracks theme fg */
  stApplyPillStyle(); /* v1.2.0-35-M9N CHANGE 2 — the StageTrigger border is theme-derived, so it must be re-applied with the rest */
  /* ledGps, ledSats, ledHdop use fixed semantic colours independent of theme —
       no applyTheme() recolouring needed (v1.0.11-NeoGPS CHANGE 1/2/3). */
  /* v1.0.74-NeoGPS CHANGE 3 — GPS/SAT/HDOP static labels recolored to theme fg.
       Previously hardcoded 0x555577 (Altura gps field) in buildMainUI(), never
       updated on theme change. Now tracks t.fg for cross-theme readability. */
  lv_obj_set_style_text_color(lblGpsStatic,  lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(lblSatsStatic, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(lblHdopStatic, lv_color_hex(t.fg), 0);

  // --- Main screen buttons ---
  lv_obj_set_style_bg_color(btnHold, lv_color_hex(t.btn), 0);
  lv_obj_set_style_bg_color(btnHold, lv_color_hex(btnPr), LV_STATE_PRESSED);
  lv_obj_set_style_bg_color(btnMenu, lv_color_hex(t.btn), 0);
  lv_obj_set_style_bg_color(btnMenu, lv_color_hex(btnPr), LV_STATE_PRESSED);
  /* v1.0.32-NeoGPS CHANGE 1 — CLR buttons: update base colour only.
       The pressed-style transition is removed; arc overlay is the sole progress
       signal. clrBtnPressedStyle and initClrBtnStyle() retained for the style
       object (btn BG stays flat on press — no darken transition).
       v1.0.19-NeoGPS CHANGE 2 originally re-inited the ease-in transition here;
       that block is replaced by a plain colour set.
       v1.0.33-NeoGPS BUG FIX 3 — re-init pressed style to new theme colour and
       re-attach so LV_STATE_PRESSED tracks the active theme after a theme change. */
  lv_obj_set_style_bg_color(btnClearOdo, lv_color_hex(t.btn), 0);
  lv_obj_set_style_bg_color(btnClearInt, lv_color_hex(t.btn), 0);
  initClrBtnStyle(t.btn, t.btn);
  lv_obj_remove_style(btnClearOdo, &clrBtnPressedStyle, LV_STATE_PRESSED);
  lv_obj_remove_style(btnClearInt, &clrBtnPressedStyle, LV_STATE_PRESSED);
  lv_obj_add_style(btnClearOdo, &clrBtnPressedStyle, LV_STATE_PRESSED);
  lv_obj_add_style(btnClearInt, &clrBtnPressedStyle, LV_STATE_PRESSED);
  /* v1.0.19-NeoGPS CHANGE 3 — speedCont pressed-state: translucent bg flash
       so the tap target gives visible confirmation on a vibrating dashboard. */
  lv_obj_set_style_bg_color(speedCont, lv_color_hex(t.bg), LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(speedCont, LV_OPA_20, LV_STATE_PRESSED);

  // --- Menu screen labels + divider ---
  if (scr_menu) lv_obj_set_style_text_color(lblMenuTitle, lv_color_hex(t.fg), 0);
  if (scr_menu) lv_obj_set_style_text_color(lblMenuVersion, lv_color_hex(t.fg), 0);
  if (scr_menu) lv_obj_set_style_bg_color(divMenu, lv_color_hex(t.fg), 0);
  if (scr_menu) lv_obj_set_style_bg_color(btnMenuBack, lv_color_hex(t.btn), 0);
  if (scr_menu) lv_obj_set_style_bg_color(btnMenuBack, lv_color_hex(btnPr), LV_STATE_PRESSED);

  // --- Menu tiles ---
  if (scr_display) lv_obj_set_style_bg_color(tileBright, lv_color_hex(t.tile), 0);
  if (scr_display) lv_obj_set_style_bg_color(tileBright, lv_color_hex(tilePr), LV_STATE_PRESSED);
  if (scr_menu) lv_obj_set_style_bg_color(tileGpsMenu, lv_color_hex(t.tile), 0);
  if (scr_menu) lv_obj_set_style_bg_color(tileGpsMenu, lv_color_hex(tilePr), LV_STATE_PRESSED);
  if (scr_menu) lv_obj_set_style_bg_color(tileClock, lv_color_hex(t.tile), 0);
  if (scr_menu) lv_obj_set_style_bg_color(tileClock, lv_color_hex(tilePr), LV_STATE_PRESSED);
  if (scr_display) lv_obj_set_style_bg_color(tileTheme, lv_color_hex(t.tile), 0);
  if (scr_display) lv_obj_set_style_bg_color(tileTheme, lv_color_hex(tilePr), LV_STATE_PRESSED);
  if (scr_display) lv_obj_set_style_bg_color(tileFont, lv_color_hex(t.tile), 0);
  if (scr_display) lv_obj_set_style_bg_color(tileFont, lv_color_hex(tilePr), LV_STATE_PRESSED);
  if (scr_display) lv_obj_set_style_bg_color(tileLayout, lv_color_hex(t.tile), 0); /* v1.0.17-M9N-35 CHANGE 1 */
  if (scr_display) lv_obj_set_style_bg_color(tileLayout, lv_color_hex(tilePr), LV_STATE_PRESSED);
  /* v1.0.11-M9N-35 CHANGE 1 — GENERAL, DISPLAY, BUTTON tiles and the DISPLAY screen chrome */
  if (scr_menu) lv_obj_set_style_bg_color(tileGeneral, lv_color_hex(t.tile), 0);
  if (scr_menu) lv_obj_set_style_bg_color(tileGeneral, lv_color_hex(tilePr), LV_STATE_PRESSED);
  if (scr_menu) lv_obj_set_style_bg_color(tileDisplay, lv_color_hex(t.tile), 0);
  if (scr_menu) lv_obj_set_style_bg_color(tileDisplay, lv_color_hex(tilePr), LV_STATE_PRESSED);
  if (scr_menu) lv_obj_set_style_bg_color(tileButton, lv_color_hex(t.tile), 0);
  if (scr_menu) lv_obj_set_style_bg_color(tileButton, lv_color_hex(tilePr), LV_STATE_PRESSED);
  if (scr_display) lv_obj_set_style_text_color(lblDisplayTitle, lv_color_hex(t.fg), 0);
  if (scr_display) lv_obj_set_style_bg_color(divDisplay, lv_color_hex(t.fg), 0);
  if (scr_display) lv_obj_set_style_bg_color(btnDisplayBack, lv_color_hex(t.btn), 0);
  if (scr_display) lv_obj_set_style_bg_color(btnDisplayBack, lv_color_hex(btnPr), LV_STATE_PRESSED);

  // Factory reset tile — red background regardless of theme to signal danger
  if (scr_menu) lv_obj_set_style_bg_color(tilePower, lv_color_hex(0x8B0000), 0);
  if (scr_menu) lv_obj_set_style_bg_color(tilePower, lv_color_hex(0x5A0000), LV_STATE_PRESSED);

  // Tile icons and captions: white on dark tiles, near-black on light tiles.
  uint32_t tileText = isLight(t.tile) ? 0x101010 : 0xD9D9D9;
  if (scr_display) lv_obj_set_style_text_color(iconBright, lv_color_hex(tileText), 0);
  if (scr_display) if (capBright) lv_obj_set_style_text_color(capBright, lv_color_hex(tileText), 0);
  if (scr_display) lv_obj_set_style_text_color(lblBrightPct, lv_color_hex(tileText), 0);
  if (scr_menu) lv_obj_set_style_text_color(iconGps, lv_color_hex(tileText), 0);
  if (scr_menu) lv_obj_set_style_text_color(capGps, lv_color_hex(tileText), 0);
  if (scr_menu) lv_obj_set_style_text_color(iconClk, lv_color_hex(tileText), 0);
  if (scr_menu) lv_obj_set_style_text_color(capClk, lv_color_hex(tileText), 0);
  if (scr_display) lv_obj_set_style_text_color(iconTheme, lv_color_hex(tileText), 0);
  if (scr_display) lv_obj_set_style_text_color(capTheme, lv_color_hex(tileText), 0);
  if (scr_display) lv_obj_set_style_text_color(lblThemeName, lv_color_hex(tileText), 0);
  if (scr_display) lv_obj_set_style_text_color(iconFont, lv_color_hex(tileText), 0);
  if (scr_display) lv_obj_set_style_text_color(capFont, lv_color_hex(tileText), 0);
  if (scr_display) lv_obj_set_style_text_color(lblFontName, lv_color_hex(tileText), 0);
  if (scr_display) lv_obj_set_style_text_color(iconLayout, lv_color_hex(tileText), 0); /* v1.0.17-M9N-35 CHANGE 1 */
  if (scr_display) lv_obj_set_style_text_color(capLayout, lv_color_hex(tileText), 0);
  if (scr_display) lv_obj_set_style_text_color(lblLayoutName, lv_color_hex(tileText), 0);
  if (scr_menu) lv_obj_set_style_text_color(iconGeneral, lv_color_hex(tileText), 0); /* v1.0.11-M9N-35 CHANGE 1 */
  if (scr_menu) lv_obj_set_style_text_color(capGeneral, lv_color_hex(tileText), 0);
  if (scr_menu) lv_obj_set_style_text_color(iconDisplay, lv_color_hex(tileText), 0);
  if (scr_menu) lv_obj_set_style_text_color(capDisplay, lv_color_hex(tileText), 0);
  if (scr_menu) lv_obj_set_style_text_color(iconButton, lv_color_hex(tileText), 0);
  if (scr_menu) lv_obj_set_style_text_color(capButton, lv_color_hex(tileText), 0);
  // Factory reset tile always uses white text (dark red bg across all themes)
  if (scr_menu) lv_obj_set_style_text_color(iconPower, lv_color_hex(0xD9D9D9), 0);
  if (scr_menu) lv_obj_set_style_text_color(capPower, lv_color_hex(0xD9D9D9), 0);

  // --- Factory reset confirm screen ---
  if (scr_freset) lv_obj_set_style_bg_color(scr_freset, lv_color_hex(t.bg), 0);
  if (scr_freset) lv_obj_set_style_text_color(lblFresetTitle, lv_color_hex(t.fg), 0);
  if (scr_power) { /* v1.3.0-35-M9N CHANGE 2 */
    lv_obj_set_style_bg_color(scr_power, lv_color_hex(t.bg), 0);
    lv_obj_set_style_text_color(lblPowerTitle, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(divPower, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(btnPowerBack, lv_color_hex(t.btn), 0);
  }
  if (scr_usage) { /* v1.5.0-35-M9N CHANGE 1 */
    lv_obj_set_style_bg_color(scr_usage, lv_color_hex(t.bg), 0);
    lv_obj_set_style_text_color(lblUsageTitle, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(divUsage, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(btnUsageBack, lv_color_hex(t.btn), 0);
    for (uint8_t r = 0; r < USAGE_ROWS; r++) {
      lv_obj_set_style_text_color(lblUsageKey[r], lv_color_hex(t.fg), 0);
      lv_obj_set_style_text_color(lblUsageVal[r], lv_color_hex(t.fg), 0);
    }
    lv_obj_set_style_bg_color(btnUsageReplace, lv_color_hex(t.btn), 0); /* v1.7.0-35-M9N CHANGE 1 — BATTERY SERVICE is an ordinary button (was dark red) */
  }
  if (scr_batsvc) { /* v1.7.0-35-M9N CHANGE 1 */
    lv_obj_set_style_bg_color(scr_batsvc, lv_color_hex(t.bg), 0);
    lv_obj_set_style_text_color(lblBsTitle, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(divBs, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(btnBsBack, lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnBsCode, lv_color_hex(t.btn), 0);
    for (lv_obj_t *l : lblBsTxt) lv_obj_set_style_text_color(l, lv_color_hex(t.fg), 0);
  }
  if (scr_svccode) { /* v1.7.0-35-M9N CHANGE 1 */
    lv_obj_set_style_bg_color(scr_svccode, lv_color_hex(t.bg), 0);
    lv_obj_set_style_text_color(lblScTitle, lv_color_hex(t.fg), 0);
    lv_obj_set_style_text_color(lblScTxt, lv_color_hex(t.fg), 0);
    lv_obj_set_style_text_color(lblScUnit, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(divSc, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(btnScBack, lv_color_hex(t.btn), 0);
    svcRefresh(); /* boxes, message and keys */
  }
  if (scr_freset) lv_obj_set_style_bg_color(divFreset, lv_color_hex(t.fg), 0);
  if (scr_freset) lv_obj_set_style_text_color(lblFresetWarning, lv_color_hex(t.fg), 0);
  if (scr_freset) lv_obj_set_style_text_color(lblFresetStatus, lv_color_hex(t.fg), 0);
  
  // Cancel Button - Standard theme colors
  if (scr_freset) lv_obj_set_style_bg_color(btnFresetCancel, lv_color_hex(t.btn), 0);
  if (scr_freset) lv_obj_set_style_bg_color(btnFresetCancel, lv_color_hex(btnPr), LV_STATE_PRESSED);
  // v1.3.6-NeoGPS-35 CHANGE 1 — Reboot button, standard theme colors (same as Cancel)
  if (scr_freset) lv_obj_set_style_bg_color(btnFresetReboot, lv_color_hex(t.btn), 0);
  if (scr_freset) lv_obj_set_style_bg_color(btnFresetReboot, lv_color_hex(btnPr), LV_STATE_PRESSED);

  // --- Factory Reset (Confirm) Button ---
  // Overriding dangerBtnStyle with specific dark reds for visual comfort
  if (scr_freset) lv_obj_set_style_bg_color(btnFresetConfirm, lv_color_hex(0x8B0000), LV_STATE_DEFAULT);
  if (scr_freset) lv_obj_set_style_bg_color(btnFresetConfirm, lv_color_hex(0x5A0000), LV_STATE_PRESSED);
  
  // Ensure text is white for high contrast on dark red
  if (scr_freset) lv_obj_set_style_text_color(btnFresetConfirm, lv_color_white(), 0);
  /* v1.0.19-NeoGPS CHANGE 4 — btnFresetConfirm uses static dangerBtnStyle;
       no theme override needed here. Danger colour is theme-independent. */

  // v1.3.9-NeoGPS-35 CHANGE 1 — confirmation pop-up: theme panel and buttons;
  // the F RESET CONFIRM uses the same dark reds as btnFresetConfirm.
  if (scr_freset) lv_obj_set_style_bg_color(frPopPanel, lv_color_hex(t.bg), 0);
  if (scr_freset) lv_obj_set_style_border_color(frPopPanel, lv_color_hex(t.fg), 0);
  if (scr_freset) lv_obj_set_style_text_color(frPopTitle, lv_color_hex(t.fg), 0);
  if (scr_freset) lv_obj_set_style_text_color(frPopMsg, lv_color_hex(t.fg), 0);
  if (scr_freset) lv_obj_set_style_bg_color(frPopCancel, lv_color_hex(t.btn), 0);
  if (scr_freset) lv_obj_set_style_bg_color(frPopCancel, lv_color_hex(btnPr), LV_STATE_PRESSED);
  /* v1.1.22-M9N-35 CHANGE 3 — amber, was the plain theme button colour. The REBOOT and F RESET
     confirms sit in the same place in the same panel and one of them erases everything, so the
     pair should not read alike. Dark red stays reserved for the irreversible one: amber says
     "this interrupts you", 0x8B0000 says "this destroys data". */
  if (scr_freset) lv_obj_set_style_bg_color(frPopRebootConfirm, lv_color_hex(0xB36B00), LV_STATE_DEFAULT);
  if (scr_freset) lv_obj_set_style_bg_color(frPopRebootConfirm, lv_color_hex(0x8A5200), LV_STATE_PRESSED);
  if (scr_freset) lv_obj_set_style_text_color(frPopRebootConfirm, lv_color_white(), 0);
  if (scr_freset) lv_obj_set_style_bg_color(frPopResetConfirm, lv_color_hex(0x8B0000), LV_STATE_DEFAULT);
  if (scr_freset) lv_obj_set_style_bg_color(frPopResetConfirm, lv_color_hex(0x5A0000), LV_STATE_PRESSED);
  if (scr_freset) lv_obj_set_style_text_color(frPopResetConfirm, lv_color_white(), 0);

  // --- Theme picker screen ---
  if (scr_theme) lv_obj_set_style_bg_color(scr_theme, lv_color_hex(t.bg), 0);
  if (scr_theme) lv_obj_set_style_text_color(lblThemeTitle, lv_color_hex(t.fg), 0);
  if (scr_theme) lv_obj_set_style_bg_color(divTheme, lv_color_hex(t.fg), 0);
  if (scr_theme) lv_obj_set_style_bg_color(btnThemeBack, lv_color_hex(t.btn), 0);
  if (scr_theme) lv_obj_set_style_bg_color(btnThemeBack, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_theme) lv_obj_set_style_bg_color(btnThemeConfirm, lv_color_hex(t.btn), 0);
  if (scr_theme) lv_obj_set_style_bg_color(btnThemeConfirm, lv_color_hex(btnPr), LV_STATE_PRESSED);
  // List rows inherit scr_theme bg; their text uses fg.
  if (scr_theme) lv_obj_set_style_bg_color(themeList, lv_color_hex(t.bg), 0);
  /* v1.0.29-M9N-35 CHANGE 1 — tiles: border / outline / check mark (was the row recolour loop); page bar */
  if (scr_theme) { /* v1.0.11-M9N-35 CHANGE 9 — screen built on demand */
    picker_highlight_row(themeList, pendingThemeIdx);
    lv_obj_set_style_bg_color(btnThemePrev, lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnThemePrev, lv_color_hex(btnPr), LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(btnThemeNext, lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnThemeNext, lv_color_hex(btnPr), LV_STATE_PRESSED);
    lv_obj_set_style_text_color(lblThemePage, lv_color_hex(t.fg), 0);
  }

  // --- Font picker screen ---
  if (scr_font) lv_obj_set_style_bg_color(scr_font, lv_color_hex(t.bg), 0);
  if (scr_font) lv_obj_set_style_text_color(lblFontTitle, lv_color_hex(t.fg), 0);
  if (scr_font) lv_obj_set_style_bg_color(divFontScr, lv_color_hex(t.fg), 0);
  if (scr_font) lv_obj_set_style_bg_color(btnFontBack, lv_color_hex(t.btn), 0);
  if (scr_font) lv_obj_set_style_bg_color(btnFontBack, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_font) lv_obj_set_style_bg_color(btnFontConfirm, lv_color_hex(t.btn), 0);
  if (scr_font) lv_obj_set_style_bg_color(btnFontConfirm, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_font) lv_obj_set_style_bg_color(fontList, lv_color_hex(t.bg), 0);
  /* v1.0.29-M9N-35 CHANGE 1 — tiles: picked one inverted, borders in the text colour (was the row recolour loop) */
  if (scr_font) picker_highlight_row(fontList, pendingFontIdx); /* v1.0.11-M9N-35 CHANGE 9 — screen built on demand */

  // --- GPS screen ---
  // v1.0.20-NeoGPS: individual label recolours replaced with table-part styles.
  // LV_PART_MAIN  → table background (matches screen bg).
  // LV_PART_ITEMS → all cell text colour (theme fg); the draw event callback
  //                 overrides the HDOP row bg independently of theme.
  if (scr_gps) lv_obj_set_style_bg_color(scr_gps, lv_color_hex(t.bg), 0);
  if (scr_gps) lv_obj_set_style_text_color(lblGpsTitle, lv_color_hex(t.fg), 0);
  if (scr_gps) lv_obj_set_style_bg_color(divGps, lv_color_hex(t.fg), 0);
  if (scr_gps) lv_obj_set_style_bg_color(btnGpsBack, lv_color_hex(t.btn), 0);
  if (scr_gps) lv_obj_set_style_bg_color(btnGpsBack, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_gps) lv_obj_set_style_bg_color(gpsTable, lv_color_hex(t.bg), LV_PART_MAIN);
  if (scr_gps) lv_obj_set_style_text_color(gpsTable, lv_color_hex(t.fg), LV_PART_ITEMS);
  if (scr_gps) lv_obj_set_style_bg_color(gpsTable, lv_color_hex(t.bg), LV_PART_ITEMS);
  if (scr_gps) lv_obj_set_style_bg_opa(gpsTable, LV_OPA_COVER, LV_PART_ITEMS);
  if (scr_gps) lv_obj_invalidate(gpsTable); /* trigger redraw so draw-event HDOP colour is re-evaluated */
  // --- Clock screen ---
  if (scr_clock) lv_obj_set_style_text_color(lblClockTitle, lv_color_hex(t.fg), 0);
  if (scr_clock) lv_obj_set_style_bg_color(divClock, lv_color_hex(t.fg), 0);
  if (scr_clock) lv_obj_set_style_bg_color(btnClockBack, lv_color_hex(t.btn), 0);
  if (scr_clock) lv_obj_set_style_bg_color(btnClockBack, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_clock) lv_obj_set_style_bg_color(btnClockConfirm, lv_color_hex(t.btn), 0); /* v1.0.23-NeoGPS CHANGE 4 */
  if (scr_clock) lv_obj_set_style_bg_color(btnClockConfirm, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_clock) { /* v1.1.39-35-M9N CHANGE 1 — five labels where there was one */
    for (uint8_t i = 0; i < 3; i++) lv_obj_set_style_text_color(lblClockSeg[i], lv_color_hex(t.fg), 0);
    for (uint8_t i = 0; i < 2; i++) lv_obj_set_style_text_color(lblClockColon[i], lv_color_hex(t.fg), 0);
  }
  /* v1.0.11-M9N-35 CHANGE 6 — ▲ / ▼ pairs and footer (was UTC ± / RALLY ± rows) */
  if (scr_clock) { /* v1.0.11-M9N-35 CHANGE 9 — screen built on demand */
  for (uint8_t i = 0; i < 3; i++) {
    lv_obj_set_style_bg_color(btnClkUp[i], lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnClkUp[i], lv_color_hex(btnPr), LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(btnClkDown[i], lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnClkDown[i], lv_color_hex(btnPr), LV_STATE_PRESSED);
  }
  }
  if (scr_clock) { /* v1.1.39-35-M9N CHANGE 2 — seven labels where there was one */
    lv_obj_set_style_text_color(lblClockFootPre, lv_color_hex(t.gps), 0);
    lv_obj_set_style_text_color(lblClockFootTail, lv_color_hex(t.gps), 0);
    for (uint8_t i = 0; i < 3; i++) lv_obj_set_style_text_color(lblClockFootSeg[i], lv_color_hex(t.gps), 0);
    for (uint8_t i = 0; i < 2; i++) lv_obj_set_style_text_color(lblClockFootCol[i], lv_color_hex(t.gps), 0);
  }

  // --- GENERAL screen (v1.0.11-M9N-35 CHANGE 2) ---
  if (scr_general) lv_obj_set_style_text_color(lblGeneralTitle, lv_color_hex(t.fg), 0);
  if (scr_general) lv_obj_set_style_bg_color(divGeneral, lv_color_hex(t.fg), 0);
  if (scr_general) lv_obj_set_style_bg_color(btnGeneralBack, lv_color_hex(t.btn), 0);
  if (scr_general) lv_obj_set_style_bg_color(btnGeneralBack, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_general) lv_obj_set_style_bg_color(btnGeneralConfirm, lv_color_hex(t.btn), 0);
  if (scr_general) lv_obj_set_style_bg_color(btnGeneralConfirm, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_general) for (uint8_t i = 0; i < 8; i++) lv_obj_set_style_text_color(lblGenRow[i], lv_color_hex(t.fg), 0); /* v1.0.28-M9N-35 CHANGE 1 — was 7 */ /* v1.0.27-M9N-35 CHANGE 3 — was 5 rows */
  if (scr_general) { /* v1.0.29-M9N-35 CHANGE 1 — page bar (was the genList scrollbar colour) */
    lv_obj_set_style_bg_color(btnGenPrev, lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnGenPrev, lv_color_hex(btnPr), LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(btnGenNext, lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnGenNext, lv_color_hex(btnPr), LV_STATE_PRESSED);
    lv_obj_set_style_text_color(lblGenPage, lv_color_hex(t.fg), 0);
  }
  if (scr_general) { /* v1.0.11-M9N-35 CHANGE 9 — screen built on demand */
  for (uint8_t i = 0; i < 3; i++) { /* v1.0.27-M9N-35 CHANGE 1 — was 2 */
    lv_obj_set_style_text_color(lblGenVal[i], lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(btnGenMinus[i], lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnGenMinus[i], lv_color_hex(btnPr), LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(btnGenPlus[i], lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnGenPlus[i], lv_color_hex(btnPr), LV_STATE_PRESSED);
  }
  }
  if (scr_general) genRefresh(); /* toggles carry theme colours */

  // --- ADJUST screen (v1.0.11-M9N-35 CHANGE 7) ---
  if (scr_adjust) lv_obj_set_style_text_color(lblAdjTitle, lv_color_hex(t.fg), 0);
  if (scr_adjust) lv_obj_set_style_bg_color(divAdjust, lv_color_hex(t.fg), 0);
  if (scr_adjust) lv_obj_set_style_bg_color(btnAdjBack, lv_color_hex(t.btn), 0);
  if (scr_adjust) lv_obj_set_style_bg_color(btnAdjBack, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_adjust) lv_obj_set_style_bg_color(btnAdjConfirm, lv_color_hex(t.btn), 0);
  if (scr_adjust) lv_obj_set_style_bg_color(btnAdjConfirm, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_adjust) lv_obj_set_style_text_color(lblAdjValue, lv_color_hex(t.fg), 0);
  if (scr_adjust) lv_obj_set_style_text_color(lblAdjFoot, lv_color_hex(t.gps), 0);
  if (scr_adjust) lv_obj_set_style_text_color(lblAdjStep, lv_color_hex(t.fg), 0);
  if (scr_adjust) lv_obj_set_style_bg_color(btnAdjstMinus, lv_color_hex(t.btn), 0);
  if (scr_adjust) lv_obj_set_style_bg_color(btnAdjstMinus, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_adjust) lv_obj_set_style_bg_color(btnAdjstPlus, lv_color_hex(t.btn), 0);
  if (scr_adjust) lv_obj_set_style_bg_color(btnAdjstPlus, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_adjust) for (uint8_t i = 0; i < 3; i++) styleToggle(adjTog[i], i == adjStepIdx);

  // --- BUTTON screen (v1.0.11-M9N-35 CHANGE 8) ---
  if (scr_button) lv_obj_set_style_text_color(lblButtonTitle, lv_color_hex(t.fg), 0);
  if (scr_button) lv_obj_set_style_bg_color(divButton, lv_color_hex(t.fg), 0);
  if (scr_button) lv_obj_set_style_bg_color(btnButtonBack, lv_color_hex(t.btn), 0);
  if (scr_button) lv_obj_set_style_bg_color(btnButtonBack, lv_color_hex(btnPr), LV_STATE_PRESSED);
  if (scr_button) { /* v1.0.11-M9N-35 CHANGE 9 — screen built on demand */
  for (uint8_t i = 0; i < BTN_ROWS; i++) { /* v1.0.38-M9N-35 — was 6 rows, one value label */
    lv_obj_set_style_text_color(lblBtnKey[i], lv_color_hex(t.fg), 0);
    lv_obj_set_style_text_color(lblBtnVal[i], lv_color_hex(t.fg), 0);
    lv_obj_set_style_text_color(lblBtnUnit[i], lv_color_hex(t.fg), 0);
    lv_obj_set_style_text_color(lblBtnVal2[i], lv_color_hex(t.fg), 0);
    lv_obj_set_style_text_color(lblBtnUnit2[i], lv_color_hex(t.fg), 0);
  }
  }
  if (scr_button) btnStyleRefresh(true); /* v1.0.38-M9N-35 CHANGE 1 — PAIR / FORGET by state (was: PAIR in the theme button colour) */
  if (scr_button) lv_obj_set_style_bg_color(btnPopPanel, lv_color_hex(t.bg), 0);
  if (scr_button) lv_obj_set_style_border_color(btnPopPanel, lv_color_hex(t.fg), 0);
  if (scr_button) lv_obj_set_style_text_color(btnPopTitle, lv_color_hex(t.fg), 0);
  if (scr_button) lv_obj_set_style_text_color(btnPopMsg, lv_color_hex(t.fg), 0);
  if (scr_button) lv_obj_set_style_text_color(btnPopCount, lv_color_hex(t.fg), 0);
  if (scr_button) lv_obj_set_style_bg_color(btnPopCancel, lv_color_hex(t.btn), 0);
  if (scr_button) lv_obj_set_style_bg_color(btnPopCancel, lv_color_hex(btnPr), LV_STATE_PRESSED);
#ifdef ALTURA_GPX_LOGGER
  gpxUiTheme(); /* v1.0.49-M9N-35 CHANGE 2 — TIMER / WI-FI tiles and screens */
#endif
}

// v1.0.58-NeoGPS — Dirty-state indicator for confirm buttons on scr_clock,
// scr_theme, and scr_font. Called from the seven staging handlers (three
// open-screen + two UTC ± + two picker-row taps).
//   isDirty == true  → fixed green 0x2E7D32 (commit-ready "go" signal).
//   isDirty == false → current theme btn colour (neutral "clean" state).
// Pressed-state colour is intentionally left untouched — theme's press
// darken still applies regardless of dirty/clean state. Selector is 0
// (default state), matching the pattern used by applyTheme() for the
// same button objects.
static void updateConfirmBtnDirty(lv_obj_t *btn, bool isDirty) {
  if (!btn) return;
  uint32_t col = isDirty ? 0x66CC33u : THEMES[themeIdx].btn;  /* v1.0.74-NeoGPS CHANGE 2 — 0x2E7D32 → 0x66CC33 */
  lv_obj_set_style_bg_color(btn, lv_color_hex(col), 0);
  /* v1.0.21-M9N-35 BUG FIX 1 — label dark on the green, light grey otherwise (was always 0xD9D9D9). */
  lv_obj_t *lbl = lv_obj_get_child(btn, 0);
  if (lbl) lv_obj_set_style_text_color(lbl, lv_color_hex(isDirty ? 0x101010 : 0xD9D9D9), 0);
}


// =====================
// ====== FONTS ========
// =====================
// Applies the selected display font to numeric readout labels only.
// Speed (48pt) and distances (42pt) swap font; all other labels stay Montserrat.
// Fonts 1-4 fall back to Montserrat if their C files are absent.
// Fonts 5-9 have C files present in src/ and always resolve.
// v1.0.35-NeoGPS CHANGE 1 — f36 renamed f40; FONT_Xxx_40 macros used for distances.
// v1.0.87-NeoGPS CHANGE 4 — f40 renamed f42; FONT_Xxx_42 macros (M9V v2.1.6 parity).
//   Montserrat default case maps f42 = montserrat_48 — Montserrat has no 42
//   slot in use on the M9V; mirrored here for identical rendering.
/* v1.3.8-NeoGPS-35 CHANGE 1 — speed area layout (screen coordinates).
   speedCont sits at (SPD35_CONT_X, SPD35_CONT_Y); its children are placed
   relative to it (pad 0). */
#define SPD35_CONT_X    140  /* speedCont x — v1.0.4-M9N-35 CHANGE 2: was 90 (touch area x 140-340) */
#define SPD35_CONT_Y     48  /* speedCont y (unchanged) */
#define SPD35_CONT_W    200  /* speedCont width — v1.0.4-M9N-35 CHANGE 2: was 300; widest 3-digit number 173 px */
#define SPD35_CONT_H     93  /* speedCont height: y 48-141, stops at the TOTAL / TRIP header row (was 80) */
#define SPD35_CENTER_X  240  /* centre of the digits box and the unit label */
#define SPD35_UNIT_Y     53  /* unit label box top; "mph" ink about y 56-71 (Montserrat 16) */
#define SPD35_DIGIT_TOP  75  /* top of the '8' glyph, every speed font */

static const lv_font_t *speedFont35 = NULL; /* v1.3.8-NeoGPS-35 CHANGE 1 — current lblSpeed font */
static int32_t speedDigitW35 = 0;           /* widest digit advance of speedFont35, px */
static int32_t speedLabelTop35 = 0;         /* lblSpeed y, relative to speedCont */

/* v1.3.8-NeoGPS-35 CHANGE 1 — centre the number: box = digit count x widest
   digit, centred on SPD35_CENTER_X, digits right-aligned in it, so the number
   moves only when the digit count changes (same rule as the 4.3"). Call after
   every lblSpeed text change. */
static void centreSpeed35() {
  if (!speedFont35) return;
  const char *txt = lv_label_get_text(lblSpeed);
  int32_t nDigits = (int32_t)strlen(txt);
  lv_point_t numSz;
  lv_text_get_size(&numSz, txt, speedFont35, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  int32_t numBoxW = nDigits * speedDigitW35;
  if (numBoxW < numSz.x) numBoxW = numSz.x; /* kerning can only widen it slightly — never clip */
  int32_t numRight = (SPD35_CENTER_X - SPD35_CONT_X) + numBoxW / 2; /* relative to speedCont */
  lv_obj_set_pos(lblSpeed, numRight - numSz.x, speedLabelTop35);
}

/* v1.3.8-NeoGPS-35 CHANGE 1 — vertical placement for font f: the top of the
   '8' glyph lands on SPD35_DIGIT_TOP whatever the font's line height and
   baseline; then measures the widest digit and centres. */
static void placeSpeed35(const lv_font_t *f) {
  lv_font_glyph_dsc_t g;
  int32_t boxH = 63, ofsY = 0;
  if (lv_font_get_glyph_dsc(f, &g, '8', 0)) {
    boxH = g.box_h;
    ofsY = g.ofs_y;
  }
  int32_t lineH = lv_font_get_line_height(f);
  int32_t baseLine = f->base_line;
  /* glyph top inside the label box = (lineH - baseLine) - (ofsY + boxH) */
  speedLabelTop35 = (SPD35_DIGIT_TOP - SPD35_CONT_Y) - ((lineH - baseLine) - (ofsY + boxH));
  speedFont35 = f;
  speedDigitW35 = 0;
  for (uint32_t c = '0'; c <= '9'; c++) {
    int32_t w = lv_font_get_glyph_width(f, c, 0);
    if (w > speedDigitW35) speedDigitW35 = w;
  }
  centreSpeed35();
}

/* v1.0.14-M9N-35 CHANGE 1 — TOTAL / TRIP numbers in rows: font tiers and placement.
   distTier[0] is the layout's font, [1] and [2] the next sizes down; a value
   takes the largest one whose widest rendering (every digit as wide as the
   widest digit) fits DIST_W. The digits are right-aligned and stand on the
   same line in every tier. */
#define DIST_X 4
#define DIST_W 386
static const lv_font_t *distTier[3] = { NULL, NULL, NULL };
static int32_t distRowY[2] = { 142, 231 }; /* top of the TOTAL / TRIP row, set by layoutMain() */
static int32_t distInkBottom = 83;         /* bottom of the digits below the row top, set by layoutMain() */
static uint8_t distKeyOdo = 0xFF, distKeyInt = 0xFF;

static int32_t distWorstW(const lv_font_t *f, const char *txt) {
  int32_t dmax = 0, w = 0;
  for (uint32_t c = '0'; c <= '9'; c++) {
    int32_t gw = lv_font_get_glyph_width(f, c, 0);
    if (gw > dmax) dmax = gw;
  }
  for (const char *p = txt; *p; p++) {
    w += (*p >= '0' && *p <= '9') ? dmax : (int32_t)lv_font_get_glyph_width(f, (uint32_t)(uint8_t)*p, 0);
  }
  return w;
}

/* v1.0.16-M9N-35 CHANGE 1 — TOTAL / TRIP headers in hdr28_montserrat (28 px, was Montserrat 18).
   hdrInk(): right edge of a header's text (screen x) and the bottom of its
   ink (px below the row top). */
#define HDR_X 10
#define HDR_GAP_X 8 /* clear px between a header and a number beside it */
#define HDR_GAP_Y 3 /* clear px between a header and a number under it */
static int32_t hdrUp = 6; /* top of a capital below the top of the header's line, set by layoutMain() */

static void hdrInk(lv_obj_t *lbl, int32_t *right, int32_t *bottom) {
  const lv_font_t *f = &hdr28_montserrat;
  int32_t base = lv_font_get_line_height(f) - f->base_line;
  int32_t w = 0, bot = 0;
  for (const char *p = lv_label_get_text(lbl); *p; p++) {
    lv_font_glyph_dsc_t g;
    w += (int32_t)lv_font_get_glyph_width(f, (uint32_t)(uint8_t)*p, (uint32_t)(uint8_t)p[1]);
    if (lv_font_get_glyph_dsc(f, &g, (uint32_t)(uint8_t)*p, 0) && g.box_h > 0) {
      int32_t b = base - g.ofs_y;
      if (b > bot) bot = b;
    }
  }
  *right = HDR_X + w;
  *bottom = bot - hdrUp;
}

/* v1.0.16-M9N-35 CHANGE 1 — a tier is also refused when its digits would reach under the row's
   header with less than HDR_GAP_Y px between them (was: width only,
   distFit(txt)). The smallest tier always clears the header. */
static const lv_font_t *distFit(const char *txt, lv_obj_t *hdr) {
  int32_t hdrRight = 0, hdrBottom = 0;
  hdrInk(hdr, &hdrRight, &hdrBottom);
  for (uint8_t t = 0; t < 2; t++) {
    const lv_font_t *f = distTier[t];
    if (!f) continue;
    int32_t w = distWorstW(f, txt);
    if (w > DIST_W) continue;
    lv_font_glyph_dsc_t g;
    int32_t boxH = lv_font_get_line_height(f);
    if (lv_font_get_glyph_dsc(f, &g, '8', 0)) boxH = g.box_h;
    bool under = (distInkBottom - boxH) - hdrBottom >= HDR_GAP_Y;
    bool beside = (DIST_X + DIST_W - w) - hdrRight >= HDR_GAP_X;
    if (under || beside) return f;
  }
  return distTier[2];
}

static void distApply(lv_obj_t *span, lv_span_t *num, const lv_font_t *f, int32_t rowY) {
  if (!f) return;
  lv_style_set_text_font(lv_span_get_style(num), f);
  lv_font_glyph_dsc_t g;
  int32_t lineH = lv_font_get_line_height(f);
  int32_t boxH = lineH, ofsY = 0;
  if (lv_font_get_glyph_dsc(f, &g, '8', 0)) {
    boxH = g.box_h;
    ofsY = g.ofs_y;
  }
  int32_t inkTop = (lineH - f->base_line) - (ofsY + boxH); /* top of the '8' below the top of the line */
  lv_obj_set_pos(span, DIST_X, rowY + distInkBottom - boxH - inkTop);
  lv_obj_set_size(span, DIST_W, lineH + 4);
  lv_spangroup_refr_mode(span);
}

/* Call after a number's text or the layout / font changed. force = place both. */
static void distPlace(bool force) {
  if (cfgLayout) return; /* v1.0.17-M9N-35 CHANGE 1 — COLUMNS: one font and fixed boxes, set by applyFont() / layoutMain() */
  const char *to = lv_span_get_text(spanOdoNum);
  const char *ti = lv_span_get_text(spanIntNum);
  uint8_t ko = (uint8_t)((strlen(to) & 0x7F) | (strchr(to, '.') ? 0x80 : 0));
  uint8_t ki = (uint8_t)((strlen(ti) & 0x7F) | (strchr(ti, '.') ? 0x80 : 0));
  if (force || ko != distKeyOdo) {
    distKeyOdo = ko;
    distApply(spanOdo, spanOdoNum, distFit(to, lblOdoHdr), distRowY[0]); /* v1.0.16-M9N-35 CHANGE 1 — was distFit(to) */
  }
  if (force || ki != distKeyInt) {
    distKeyInt = ki;
    distApply(spanInt, spanIntNum, distFit(ti, lblIntHdr), distRowY[1]); /* v1.0.16-M9N-35 CHANGE 1 — was distFit(ti) */
  }
}

void applyFont() {
  const lv_font_t *fSpd; /* v1.3.8-NeoGPS-35 CHANGE 1 — speed digits (spd35_*); was f64 (FONT_*_64); v1.2.0-NeoGPS-35 CHANGE 1 — was f48 */
  const lv_font_t *f56; /* v1.2.0-NeoGPS-35 CHANGE 1 — was f42 (distances, clock-big) */
  const lv_font_t *f50; /* v1.0.11-M9N-35 CHANGE 4 — 50 px digits for the stacked TOTAL / TRIP numbers */

  switch (fontIdx) {
    case 1:
      fSpd = &spd35_b612; /* v1.3.8-NeoGPS-35 CHANGE 1 — was FONT_B612_64 */
      f56 = FONT_B612_56; /* v1.2.0-NeoGPS-35 CHANGE 1 */
      f50 = &odo50_b612;  /* v1.0.11-M9N-35 CHANGE 4 */
      break;
    case 2:
      fSpd = &spd35_din1451; /* v1.3.8-NeoGPS-35 CHANGE 1 — was FONT_DIN1451_64 */
      f56 = FONT_DIN1451_56; /* v1.2.0-NeoGPS-35 CHANGE 1 */
      f50 = &odo50_din1451;  /* v1.0.11-M9N-35 CHANGE 4 */
      break;
    case 3:
      fSpd = &spd35_dseg14; /* v1.3.8-NeoGPS-35 CHANGE 1 — was FONT_DSEG14_64 */
      f56 = FONT_DSEG14_56; /* v1.2.0-NeoGPS-35 CHANGE 1 */
      f50 = &odo50_dseg14;  /* v1.0.11-M9N-35 CHANGE 4 */
      break;
    case 4:
      fSpd = &spd35_dseg7; /* v1.3.8-NeoGPS-35 CHANGE 1 — was FONT_DSEG7_64 */
      f56 = FONT_DSEG7_56; /* v1.2.0-NeoGPS-35 CHANGE 1 */
      f50 = &odo50_dseg7;  /* v1.0.11-M9N-35 CHANGE 4 */
      break;
    case 5:
      fSpd = &spd35_lcd14; /* v1.3.8-NeoGPS-35 CHANGE 1 — was FONT_LCD_64 */
      f56 = FONT_LCD_56; /* v1.2.0-NeoGPS-35 CHANGE 1 */
      f50 = &odo50_lcd14; /* v1.0.11-M9N-35 CHANGE 4 */
      break;
    case 6:
      fSpd = &spd35_segment7; /* v1.3.8-NeoGPS-35 CHANGE 1 — was FONT_SEGMENT7_64 */
      f56 = FONT_SEGMENT7_56; /* v1.2.0-NeoGPS-35 CHANGE 1 */
      f50 = &odo50_segment7;  /* v1.0.11-M9N-35 CHANGE 4 */
      break;
    case 7:
      fSpd = &spd35_sharetechmono; /* v1.3.8-NeoGPS-35 CHANGE 1 — was FONT_SHARETECHMONO_64 */
      f56 = FONT_SHARETECHMONO_56; /* v1.2.0-NeoGPS-35 CHANGE 1 */
      f50 = &odo50_sharetechmono;  /* v1.0.11-M9N-35 CHANGE 4 */
      break;
    default:
      fSpd = &spd35_montserrat; /* v1.3.8-NeoGPS-35 CHANGE 1 — was &montserrat_64 */
      f56 = &montserrat_56; /* v1.2.0-NeoGPS-35 CHANGE 1 */
      f50 = &odo50_montserrat; /* v1.0.11-M9N-35 CHANGE 4 */
      break;
  }

  lv_obj_set_style_text_font(lblSpeed, fSpd, 0); /* v1.3.8-NeoGPS-35 CHANGE 1 — was f64; v1.2.0-NeoGPS-35 CHANGE 1 */
  placeSpeed35(fSpd);                            /* v1.3.8-NeoGPS-35 CHANGE 1 — per-font position + centre */
  /* v1.0.17-NeoGPS CHANGE 3 — span style font replaces lv_obj label calls.
       v1.0.35-NeoGPS CHANGE 1 — f36 → f40 for distance readouts.
       v1.0.87-NeoGPS CHANGE 4 — f40 → f42 for distance readouts.
       v1.0.11-M9N-35 CHANGE 4 — f50 when the layout is stacked (SHOW SPEED = NO). */
  /* v1.0.14-M9N-35 CHANGE 1 — row layout: font tiers for the TOTAL / TRIP numbers, then place
     them (was one font: f56 with the speed shown, f50 stacked). */
  uint8_t fi = (fontIdx < 8) ? fontIdx : 0;
  distTier[0] = cfgShowSpeed ? ODO60_FONTS[fi] : ODO76_FONTS[fi];
  distTier[1] = cfgShowSpeed ? f50 : ODO60_FONTS[fi];
  distTier[2] = f50;
  if (cfgLayout) { /* v1.0.17-M9N-35 CHANGE 1 — COLUMNS: one font, f56 with the speed shown, f50 stacked (as before the row layout) */
    const lv_font_t *fDist = cfgShowSpeed ? f56 : f50;
    lv_style_set_text_font(lv_span_get_style(spanOdoNum), fDist);
    lv_style_set_text_font(lv_span_get_style(spanIntNum), fDist);
    lv_spangroup_refr_mode(spanOdo);
    lv_spangroup_refr_mode(spanInt);
  } else {
    distPlace(true);
  }
  if (scr_clock) { /* v1.1.39-35-M9N CHANGE 1 — five labels where there was one */
    for (uint8_t i = 0; i < 3; i++) lv_obj_set_style_text_font(lblClockSeg[i], f56, 0);
    for (uint8_t i = 0; i < 2; i++) lv_obj_set_style_text_font(lblClockColon[i], f56, 0);
  } /* v1.0.11-M9N-35 CHANGE 9 — built on demand */ /* v1.2.0-NeoGPS-35 CHANGE 1 */           /* v4.6.0: 48→36pt; v1.0.35: 36→40pt; v1.0.87 CHANGE 4: 40→42pt */
  if (scr_adjust) lv_obj_set_style_text_font(lblAdjValue, f56, 0); /* v1.0.11-M9N-35 CHANGE 9 — built on demand */ /* v1.0.11-M9N-35 CHANGE 7 — ADJUST value in the selected family */
  lv_obj_set_style_text_font(lblClock, FONT_SEGMENT7_32, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* Segment7 32 with DSEG7 colon; v1.0.67-NeoGPS — Segment7 (monospaced digits) */
}

// =====================
// ====== EVENTS ======
// =====================
// makeClrBtn — creates a CLR ODO/INT button with the press-transition style
// attached. Called from buildMainUI() for btnClearOdo and btnClearInt.
// The transition animates BG colour from the theme btn colour to its darkened
// variant over 1800 ms ease-in while held, giving the same "loading" visual
// that the old timer-based approach provided — without any per-tick timer.
// The static lv_style_transition_dsc_t and prop array must be file-scope
// (LVGL holds a pointer for the widget lifetime).
// applyTheme() re-attaches clrBtnPressedStyle after updating the colour so
// the transition start-colour always reflects the active theme.
// v1.0.32-NeoGPS CHANGE 1 — initClrBtnStyle: transition removed; pressed BG = btn
// colour (flat). Arc overlay is the sole progress signal during hold.
static void initClrBtnStyle(uint32_t btnCol, uint32_t /*btnPrCol*/) {
  if (!clrBtnStyleInit) {
    lv_style_init(&clrBtnPressedStyle);
    clrBtnStyleInit = true;
  }
  lv_style_set_bg_color(&clrBtnPressedStyle, lv_color_hex(btnCol));
}

// v1.0.42-NeoGPS CHANGE 1 — fill timer callbacks (replace arc timer callbacks).
// Each fires every 50 ms while the button is held. CLR_FILL_TICKS ticks ×
// (btn_width/CLR_FILL_TICKS) px = full button width over CLR_FILL_TICKS×50 ms.
// Fill colour shifts from amber (ticks 0–(CLR_FILL_TICKS*3/4)-1) to red
// (ticks CLR_FILL_TICKS*3/4 – CLR_FILL_TICKS) at 75%.
// CLR buttons are 150 px wide.
// v1.0.70-NeoGPS BUG FIX 1 — red threshold changed from literal 30 to
//   (CLR_FILL_TICKS * 3 / 4) to correctly track the 75% breakpoint after
//   CLR_FILL_TICKS was reduced from 40 to 20 in v1.0.69-NeoGPS CHANGE 2.
//   Only clrOdoFill_timer_cb is called during normal CLR TOTAL hold;
//   clrIntFill_timer_cb is no longer started by CLR TRIP (v1.0.70 CHANGE 2)
//   but the threshold is corrected here for symmetry and correctness.
/* v1.0.11-M9N-35 CHANGE 5 — hold-to-reset. The hold time comes from the GENERAL
   screen (cfgHoldTot / cfgHoldTrip, 0 = OFF = reset on press as before). Fill
   width is clrBtnW (225 px side by side, 280 px stacked — CHANGE 4); the tick
   count is hold seconds x 20 (50 ms period). Was CLR_BTN_W 225 / CLR_FILL_TICKS 20. */
#define CLR_FILL_PERIOD_MS 50
static int32_t clrBtnW = 225;                         /* current RESET width, set by layoutMain() */
static int32_t clrBtnH = 76; /* v1.0.14-M9N-35 CHANGE 1 — reset button height, set by layoutMain() */
static uint8_t clrOdoFillTicks = 0, clrIntFillTicks = 0;
/* v1.0.14-M9N-35 CHANGE 1 — the fill rises from the bottom of the square button (was: grew from the left of the wide button). */
static void clrFillStep(lv_obj_t *fill, uint8_t tick, uint8_t ticks) {
  if (cfgLayout) { /* v1.0.17-M9N-35 CHANGE 1 — COLUMNS: the fill grows from the left of the wide button */
    int32_t w = (ticks == 0) ? clrBtnW : (int32_t)((uint32_t)tick * (uint32_t)clrBtnW / ticks);
    lv_obj_set_size(fill, w, clrBtnH);
    lv_obj_set_pos(fill, 0, 0);
  } else {
    int32_t h = (ticks == 0) ? clrBtnH : (int32_t)((uint32_t)tick * (uint32_t)clrBtnH / ticks);
    lv_obj_set_size(fill, clrBtnW, h);
    lv_obj_set_pos(fill, 0, clrBtnH - h);
  }
  uint32_t col = (ticks == 0 || tick >= (uint8_t)((uint16_t)ticks * 3u / 4u)) ? 0xCC2200 : 0xCC8800;
  lv_obj_set_style_bg_color(fill, lv_color_hex(col), 0);
  lv_obj_clear_flag(fill, LV_OBJ_FLAG_HIDDEN);
}

static void clrOdoFill_timer_cb(lv_timer_t *tmr) {
  if (!fillOdo) return;
  if (clrOdoFillTick < clrOdoFillTicks) clrOdoFillTick++;
  clrFillStep(fillOdo, clrOdoFillTick, clrOdoFillTicks);
  if (clrOdoFillTick >= clrOdoFillTicks) {  /* v1.0.73-NeoGPS BUG FIX 1 — fire clear; pause timer; fill stays visible until release */
    clearOdo_cb(nullptr);
    lv_timer_pause(tmr);
  }
}

static void clrIntFill_timer_cb(lv_timer_t *tmr) {
  if (!fillInt) return;
  if (clrIntFillTick < clrIntFillTicks) clrIntFillTick++;
  clrFillStep(fillInt, clrIntFillTick, clrIntFillTicks);
  if (clrIntFillTick >= clrIntFillTicks) { /* v1.0.11-M9N-35 CHANGE 5 — TRIP hold complete */
    clearInt_cb(nullptr);
    lv_timer_pause(tmr);
  }
}

/* v1.0.18-M9N-35 CHANGE 2 — clrOdoGrace_cb() removed (dormant since v1.0.87-NeoGPS). */

// v1.0.42-NeoGPS CHANGE 1 — press/release callbacks for fill start/reset.
// v1.0.42-NeoGPS BUG FIX 2 — lv_obj_clear_flag HIDDEN removed from press callbacks.
//   Showing a 0-width fill object immediately on press is redundant — the timer
//   callback calls lv_obj_clear_flag on its first tick (50 ms) when the fill
//   already has a non-zero width. Showing it at width=0 risks a 1px render
//   artifact on some LVGL versions. The fill stays hidden until the first tick.
// v1.0.82-NeoGPS CHANGE 3 (L-4) — if a grace timer is active from a recent
//   release, cancel it and resume the existing fill from clrOdoFillTick rather
//   than restarting at 0.  This makes CLR TOTAL resilient to XPT2046 transient
//   release glitches on a vibrating dashboard.
/* v1.0.87-NeoGPS CHANGE 1 — CLR TOTAL clears immediately on press (M9V parity).
   The 1-second hold-to-clear (fill timer start on press, clear at completion,
   v1.0.82 grace-timer glitch resilience) is replaced by the M9V behavior:
   snap fill to full width at red, show it, fire clearOdo_cb immediately —
   identical to clrIntPress_cb. clrOdoFillTimer is no longer resumed anywhere;
   it remains created-paused in buildMainUI for byte-for-byte M9V parity. */
/* v1.0.11-M9N-35 CHANGE 5 — TOTAL HOLD off: clear on press as before (fill snaps
   to full red). With a hold time: start the fill timer; the clear fires when
   the fill completes; release before that cancels. */
static void clrOdoPress_cb(lv_event_t *e) {
  if (!fillOdo) return;
  clrOdoFillTicks = (uint8_t)(cfgHoldTot * (1000u / CLR_FILL_PERIOD_MS));
  if (clrOdoFillTicks == 0) {
    clrOdoFillTick = 0;
    clrFillStep(fillOdo, 0, 0); /* snap to full */
    clearOdo_cb(e); /* clear immediately on press — mirrors clrIntPress_cb */
    return;
  }
  clrOdoFillTick = 0;
  lv_obj_set_width(fillOdo, 0);
  if (clrOdoFillTimer) lv_timer_resume(clrOdoFillTimer);
}

// v1.0.73-NeoGPS BUG FIX 1 — clrOdoRelease_cb is the sole handler for fill
//   reset and hide. On hold completion the timer fires clear and pauses;
//   fill stays at full width/red until the user releases (or press is lost).
//   On early release, aborts: pauses timer, resets fill.
// v1.0.82-NeoGPS CHANGE 3 (L-4) — release no longer resets immediately; it
//   schedules the reset 100 ms later via clrOdoGraceTimer.  If clrOdoPress_cb
//   fires within that window (XPT2046 transient release on a moving rally car),
//   the grace timer is cancelled and the fill resumes from current state.
//   Pause clrOdoFillTimer immediately so progression halts during the grace
//   window — only the visual reset is deferred.
/* v1.0.87-NeoGPS CHANGE 1 — release resets and hides the fill immediately.
   The 100 ms grace timer (v1.0.82 CHANGE 3 / L-4) is no longer scheduled —
   glitch resilience is moot now that the clear fires on press.
   v1.0.18-M9N-35 CHANGE 2 — clrOdoGrace_cb and clrOdoGraceTimer removed (were dormant). */
static void clrOdoRelease_cb(lv_event_t *) {
  if (!clrOdoFillTimer) return;
  lv_timer_pause(clrOdoFillTimer);
  clrOdoFillTick = 0;
  lv_obj_set_width(fillOdo, 0);
  lv_obj_add_flag(fillOdo, LV_OBJ_FLAG_HIDDEN);
}

// v1.0.70-NeoGPS CHANGE 2 — clrIntPress_cb: CLR TRIP clears immediately on press.
//   Fill set to full-width red instantly; clearInt_cb fires on press.
//   Timer is not started — no hold duration required for CLR TRIP.
static void clrIntPress_cb(lv_event_t * e) {
  if (!fillInt) return;
  clrIntFillTicks = (uint8_t)(cfgHoldTrip * (1000u / CLR_FILL_PERIOD_MS)); /* v1.0.11-M9N-35 CHANGE 5 — TRIP HOLD */
  if (clrIntFillTicks == 0) {
    clrIntFillTick = 0;
    clrFillStep(fillInt, 0, 0);
    clearInt_cb(e);
    return;
  }
  clrIntFillTick = 0;
  lv_obj_set_width(fillInt, 0);
  if (clrIntFillTimer) lv_timer_resume(clrIntFillTimer);
}

// v1.0.70-NeoGPS CHANGE 2 — clrIntRelease_cb: no completion check needed;
//   clear already fired on press. Reset and hide fill only.
static void clrIntRelease_cb(lv_event_t *) {
  if (clrIntFillTimer) lv_timer_pause(clrIntFillTimer);
  clrIntFillTick = 0;
  lv_obj_set_width(fillInt, 0);
  lv_obj_add_flag(fillInt, LV_OBJ_FLAG_HIDDEN);
}

// v1.0.32-NeoGPS CHANGE 1 — makeClrBtn: press/release event callbacks added.
// v1.0.42-NeoGPS BUG FIX 1 — lv_obj_set_style_pad_all(btn, 0, 0) added.
//   lv_btn_create inherits a non-zero default pad_all (8px in LVGL 9). This
//   insets the content area, shifting all children away from the button edges.
//   The fill child (makeClrFill) is positioned at (0,0) relative to the content
//   area and sized to the full button height — without zeroing pad_all the fill
//   starts 8px from the left and clips 8px short top and bottom, never covering
//   the full button face. Zeroing pad_all makes the content area equal the visual
//   area so the fill child occupies the full button surface correctly.
static lv_obj_t *makeClrBtn(lv_obj_t *parent,
                            int32_t x, int32_t y,
                            int32_t w, int32_t h) {
  lv_obj_t *btn = makeBtn(parent, x, y, w, h, NULL, LV_EVENT_CLICKED);  /* v1.0.69-NeoGPS CHANGE 2 — cb removed from makeBtn; clear now fires from clrOdoRelease_cb/clrIntRelease_cb on fill completion */
  lv_obj_set_style_pad_all(btn, 0, 0);        /* v1.0.42-NeoGPS BUG FIX 1 — zero lv_btn default padding */
  /* v1.2.2-NeoGPS-35 CHANGE 1 — clip_corner removed (was v1.0.57-NeoGPS BUG FIX). It made LVGL draw the
     button through an ARGB8888 layer + lv_draw_mask_rect on every repaint. The fill child
     now carries the button's own radius instead (makeClrFill), which gives the same
     rounded red face because the fill always snaps to full width on press. */
  /* v1.0.69-NeoGPS CHANGE 2 — LV_EVENT_LONG_PRESSED_REPEAT removed; clear no longer fires during hold */
  /* v1.0.82-NeoGPS CHANGE 5 — unused cb parameter removed from signature */
  lv_obj_add_style(btn, &clrBtnPressedStyle, LV_STATE_PRESSED);
  return btn;
}

// v1.0.42-NeoGPS CHANGE 1 — makeClrFill: creates the fill overlay for a CLR button.
// A plain lv_obj child of the button, sized 0 × h at boot (invisible).
// Positioned at (0, 0) — top-left of button — so it fills left-to-right.
// LVGL clips all children to the parent's own bounds automatically, so the fill
// never escapes the button's rounded corners. No LV_OBJ_FLAG_OVERFLOW_VISIBLE needed.
// The label child is added AFTER this in buildMainUI(), so the label z-orders above
// the fill and remains readable throughout the hold animation.
// Hidden at boot; shown/animated by press callbacks; hidden on release.
static lv_obj_t *makeClrFill(lv_obj_t *btn, int32_t h) {
  lv_obj_t *fill = lv_obj_create(btn);
  lv_obj_set_size(fill, 0, h);
  lv_obj_set_pos(fill, 0, 0);
  lv_obj_set_style_bg_color(fill, lv_color_hex(0xCC8800), 0);
  lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(fill, 0, 0);
  lv_obj_set_style_pad_all(fill, 0, 0);
  lv_obj_set_style_radius(fill, 8, 0); /* v1.2.2-NeoGPS-35 CHANGE 1 — was 0; matches makeBtn radius 8 now that clip_corner is gone */
  lv_obj_clear_flag(fill, LV_OBJ_FLAG_CLICKABLE); /* non-interactive */
  lv_obj_clear_flag(fill, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(fill, LV_OBJ_FLAG_HIDDEN); /* hidden until press */
  return fill;
}

// =====================================================
// ====== v1.0.11-M9N-35 — SETTINGS, LAYOUT, ADJUST ====
// =====================================================
/* v1.0.11-M9N-35 — press-and-hold repeat for the clock ▲ / ▼, GENERAL - / +,
   ADJUST - / + and the BRIGHT tile: the action runs on press, then after
   HOLD_REPEAT_DELAY_MS every HOLD_REPEAT_MS while held. The action is a plain
   function stored in the object's user_data; register with LV_EVENT_ALL. */
#define HOLD_REPEAT_DELAY_MS 400u
#define HOLD_REPEAT_MS 150u
/* holdAction_t is declared with the globals */
static lv_obj_t *makeBtnLabel(lv_obj_t *btn); /* defined in HELPERS below */
static void applyDangerStyle(lv_obj_t *btn); /* defined before buildFResetUI(); used by buildButtonUI() */
static lv_obj_t *rptObj = nullptr;
static uint32_t rptPressMs = 0;
static uint16_t rptFired = 0;
static void hold_repeat_cb(lv_event_t *e) {
  lv_obj_t *obj = (lv_obj_t *)lv_event_get_target(e);
  holdAction_t act = reinterpret_cast<holdAction_t>(lv_obj_get_user_data(obj));
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_PRESSED) {
    rptObj = obj;
    rptPressMs = millis();
    rptFired = 0;
    if (act) act();
  } else if (c == LV_EVENT_PRESSING && obj == rptObj) {
    uint32_t el = millis() - rptPressMs;
    uint16_t n = (el < HOLD_REPEAT_DELAY_MS) ? 0 : (uint16_t)(1u + (el - HOLD_REPEAT_DELAY_MS) / HOLD_REPEAT_MS);
    while (rptFired < n) {
      rptFired++;
      if (act) act();
    }
  } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
    if (obj == rptObj) rptObj = nullptr;
    blCommit(); /* v1.1.32-M9N-35 BUG FIX 2 — the brightness of a finished press goes to NVS once */
  }
}
/* makeHoldBtn — makeBtn + hold-repeat action; the label is the caller's. */
static lv_obj_t *makeHoldBtn(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, holdAction_t act) {
  lv_obj_t *b = makeBtn(parent, x, y, w, h, hold_repeat_cb, LV_EVENT_ALL);
  lv_obj_set_user_data(b, reinterpret_cast<void *>(act));
  return b;
}

/* v1.0.11-M9N-35 CHANGE 2 — two-state toggle button: selected = tile colour and
   tile text, unselected = 2 px theme-fg outline on the screen background. */
static lv_obj_t *makeTog(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, const char *txt, lv_event_cb_t cb, uint32_t ud) {
  lv_obj_t *b = makeBtn(parent, x, y, w, h, cb);
  lv_obj_set_style_pad_all(b, 0, 0);
  lv_obj_set_user_data(b, (void *)(uintptr_t)ud);
  lv_obj_t *l = makeBtnLabel(b);
  lv_label_set_text(l, txt);
  lv_obj_set_style_text_font(l, &lv_font_montserrat_18, 0);
  return b;
}
static void styleToggle(lv_obj_t *b, bool sel) {
  if (!b) return;
  const Theme &t = THEMES[themeIdx];
  uint32_t tileText = isLight(t.tile) ? 0x101010 : 0xD9D9D9;
  lv_obj_t *l = lv_obj_get_child(b, 0);
  if (sel) {
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(t.tile), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(darken(t.tile, 30)), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b, 0, 0);
    if (l) lv_obj_set_style_text_color(l, lv_color_hex(tileText), 0);
  } else {
    lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(t.fg), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(b, LV_OPA_20, LV_STATE_PRESSED);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(t.fg), 0);
    lv_obj_set_style_border_opa(b, LV_OPA_COVER, 0);
    if (l) lv_obj_set_style_text_color(l, lv_color_hex(t.fg), 0);
  }
}

/* v1.0.11-M9N-35 CHANGE 4 — main-screen layout. SHOW SPEED = YES: the layout of
   v1.0.10 (speed over TOTAL | TRIP side by side, RESET 225 x 67 at y 248).
   SHOW SPEED = NO: speed hidden, TOTAL and TRIP stacked and centred in
   x 100-380 (caption Montserrat 18 y 86 / 204, number odo50 y 106 / 224,
   RESET 280 x 40 at y 160 / 278, label Montserrat 24). Lamps, battery, HOLD,
   clock and MENU never move. applyFont() picks the number font. */
static void layoutMain() {
  bool st = !cfgShowSpeed;
  if (st) lv_obj_add_flag(speedCont, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_clear_flag(speedCont, LV_OBJ_FLAG_HIDDEN);
  /* v1.0.17-M9N-35 CHANGE 1 — LAYOUT (DISPLAY screen). Numbers right-aligned in ROWS, centred in
     COLUMNS. COLUMNS is the layout before the rows, with the arrow icon on
     the reset buttons: speed shown — 240 px columns, header Montserrat 22,
     number box 240 x 75, button 225 x 67; speed hidden — centred 280 px
     stack, header Montserrat 18, number box 280 x 54, button 280 x 40. */
  lv_spangroup_set_align(spanOdo, cfgLayout ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_RIGHT);
  lv_spangroup_set_align(spanInt, cfgLayout ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_RIGHT);
  if (cfgLayout) {
    if (st) {
      lv_obj_set_pos(lblOdoHdr, 100, 86);  lv_obj_set_size(lblOdoHdr, 280, 22);
      lv_obj_set_pos(spanOdo, 100, 106);   lv_obj_set_size(spanOdo, 280, 54); /* 54, not 50: the round digits overshoot the baseline */
      lv_obj_set_pos(btnClearOdo, 100, 160);
      lv_obj_set_pos(lblIntHdr, 100, 204); lv_obj_set_size(lblIntHdr, 280, 22);
      lv_obj_set_pos(spanInt, 100, 224);   lv_obj_set_size(spanInt, 280, 54);
      lv_obj_set_pos(btnClearInt, 100, 278);
      clrBtnW = 280;
      clrBtnH = 40;
    } else {
      lv_obj_set_pos(lblOdoHdr, 0, 141);   lv_obj_set_size(lblOdoHdr, 240, 27);
      lv_obj_set_pos(spanOdo, 0, 171);     lv_obj_set_size(spanOdo, 240, 75);
      lv_obj_set_pos(btnClearOdo, 8, 248);
      lv_obj_set_pos(lblIntHdr, 240, 141); lv_obj_set_size(lblIntHdr, 240, 27);
      lv_obj_set_pos(spanInt, 240, 171);   lv_obj_set_size(spanInt, 240, 75);
      lv_obj_set_pos(btnClearInt, 248, 248);
      clrBtnW = 225;
      clrBtnH = 67;
    }
    lv_obj_t *cHdr[2] = { lblOdoHdr, lblIntHdr };
    lv_obj_t *cBtn[2] = { btnClearOdo, btnClearInt };
    lv_obj_t *cFill[2] = { fillOdo, fillInt };
    lv_obj_t *cLbl[2] = { lblClearOdo, lblClearInt };
    for (uint8_t i = 0; i < 2; i++) {
      lv_obj_set_style_text_font(cHdr[i], st ? &lv_font_montserrat_18 : &lv_font_montserrat_22, 0);
      lv_obj_set_style_text_align(cHdr[i], LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_size(cBtn[i], clrBtnW, clrBtnH);
      if (cLbl[i]) lv_obj_set_style_text_font(cLbl[i], st ? &fa_undo_32 : &fa_undo_48, 0);
      if (cFill[i]) {
        lv_obj_set_pos(cFill[i], 0, 0);
        lv_obj_set_size(cFill[i], 0, clrBtnH);
        lv_obj_add_flag(cFill[i], LV_OBJ_FLAG_HIDDEN);
      }
    }
    applyFont(); /* one number font for COLUMNS */
    return;
  }
  /* v1.0.14-M9N-35 CHANGE 1 — one full-width row each for TOTAL and TRIP in both layouts:
     label top left, number right-aligned (x 4-390), square reset button at
     the right. Speed shown: rows at y 142 / 231 (89 px), digits 60 px, button
     76 x 76. Speed hidden: rows at y 104 / 212 (108 px), digits 76 px, button
     80 x 84. Was: side by side columns (digits 56 pt, RESET 225 x 67) or a
     centred 280 px stack (digits 50 px, RESET 280 x 40). */
  int32_t rowH = st ? 108 : 89;
  distRowY[0] = st ? 104 : 142;
  distRowY[1] = distRowY[0] + rowH;
  distInkBottom = st ? 100 : 83;
  int32_t bx = st ? 394 : 398, by = st ? 14 : 7;
  clrBtnW = st ? 80 : 76;
  clrBtnH = st ? 84 : 76;
  lv_obj_t *hdr[2] = { lblOdoHdr, lblIntHdr };
  lv_obj_t *btn[2] = { btnClearOdo, btnClearInt };
  lv_obj_t *fill[2] = { fillOdo, fillInt };
  /* v1.0.16-M9N-35 CHANGE 1 — headers in hdr28_montserrat (was Montserrat 18, box 230 x 22 at
     (10, row top)): the box is raised by hdrUp so the capitals start on the
     row top. */
  {
    const lv_font_t *hf = &hdr28_montserrat;
    lv_font_glyph_dsc_t g;
    hdrUp = 0;
    if (lv_font_get_glyph_dsc(hf, &g, 'T', 0)) hdrUp = (lv_font_get_line_height(hf) - hf->base_line) - (g.ofs_y + g.box_h);
  }
  for (uint8_t i = 0; i < 2; i++) {
    lv_obj_set_pos(hdr[i], HDR_X, distRowY[i] - hdrUp);
    lv_obj_set_size(hdr[i], 230, lv_font_get_line_height(&hdr28_montserrat) + 2);
    lv_obj_set_style_text_font(hdr[i], &hdr28_montserrat, 0);
    lv_obj_set_style_text_align(hdr[i], LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_pos(btn[i], bx, distRowY[i] + by);
    lv_obj_set_size(btn[i], clrBtnW, clrBtnH);
    if (i ? lblClearInt : lblClearOdo) lv_obj_set_style_text_font(i ? lblClearInt : lblClearOdo, &fa_undo_48, 0); /* v1.0.17-M9N-35 CHANGE 1 — COLUMNS may have left fa_undo_32 */
    if (fill[i]) {
      lv_obj_set_size(fill[i], clrBtnW, 0);
      lv_obj_add_flag(fill[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
  applyFont(); /* sets the font tiers and places the numbers (distPlace) */
}

/* v1.0.11-M9N-35 CHANGE 9 — on-demand child screens. childReady builds a child the first time
   it is needed and themes it; freeChild forgets a child and deletes it; goBack
   loads the parent and frees the screen being left. MAIN and MENU are never
   freed. With 0 ms transitions the load is immediate, so the old screen is
   deleted asynchronously (after the BACK / CONFIRM event that got us here has
   finished); with animated transitions LVGL deletes it when the slide ends. */
static void childReady(lv_obj_t **scr, void (*build)()) {
  if (*scr) return;
#ifdef MEMDIAG
  MEMDIAG("child-pre");
#endif
  build();
  applyTheme();
  applyFont();
#ifdef MEMDIAG
  MEMDIAG("child-post");
#endif
}
static bool forgetChild(lv_obj_t *s) {
  lv_obj_t **list[] = { &scr_gps, &scr_clock, &scr_theme, &scr_font, &scr_freset,
                        &scr_display, &scr_general, &scr_adjust, &scr_button,
                        &scr_power, &scr_batsvc, &scr_svccode /* v1.7.0-35-M9N CHANGE 1 */, &scr_usage /* v1.5.0-35-M9N CHANGE 1 — USAGE; v1.3.0-35-M9N CHANGE 2 — rebuilt with the rest on a theme or font change */
#ifdef ALTURA_GPX_LOGGER
                        , &scr_timer, &scr_wifi /* v1.0.49-M9N-35 CHANGE 2 */
#endif
  };
  if (!s || s == scr_main || s == scr_menu) return false;
  for (lv_obj_t **p : list) {
    if (*p == s) { *p = nullptr; return true; }
  }
  return false;
}
static void goBack(lv_obj_t *dest, lv_screen_load_anim_t anim, uint32_t ms) {
  lv_obj_t *cur = lv_screen_active();
  if (cur == dest) return;
  rptObj = nullptr; /* no hold-repeat survives a screen change */
  blCommit();       /* v1.1.32-M9N-35 BUG FIX 2 — nor does an uncommitted brightness */
  bool child = forgetChild(cur);
  if (ms == 0) {
    lv_screen_load_anim(dest, anim, 0, 0, false);
    if (child) lv_obj_delete_async(cur);
  } else {
    lv_screen_load_anim(dest, anim, ms, 0, child); /* LVGL deletes the child when the animation ends */
  }
}

/* v1.0.11-M9N-35 CHANGE 1 — BRIGHT tile action: +10 %, wrapping to 10 after 100. */
/* v1.1.32-M9N-35 BUG FIX 2 — the BRIGHT tile runs blStep() through hold_repeat_cb, which repeats
   every HOLD_REPEAT_MS (150 ms) while held, and every step wrote NVS: about a hundred synchronous
   flash writes on the LVGL task over a fifteen-second hold, when only the value left on screen
   matters. The step now marks the value dirty and blCommit() writes it once, on release. */
static bool blNvsDirty = false;
static void blCommit() {
  if (!blNvsDirty) return;
  blNvsDirty = false;
  prefs.putUChar("brightness", blPct);
}
static void blStep() {
  blPct = (blPct >= 100) ? BL_PCT_MIN : (uint8_t)(blPct + BL_PCT_STEP);
  applyBrightness();
  blNvsDirty = true; /* v1.1.32-M9N-35 BUG FIX 2 — was prefs.putUChar("brightness", blPct) here */
  lv_label_set_text_fmt(lblBrightPct, "LVL\n%d%%", (int)blPct);
}

/* v1.0.11-M9N-35 CHANGE 2 — GENERAL screen staging. */
static bool generalDirty() {
  return pendShowSpeed != cfgShowSpeed || pendSpdUnit != cfgSpdUnit || pendDistUnit != cfgDistUnit ||
         pendHoldTot != cfgHoldTot || pendHoldTrip != cfgHoldTrip ||
         pendMinSpdMph != cfgMinSpdMph || pendLostFix != cfgLostFix ||
         pendRecUnit != cfgRecUnit; /* v1.0.28-M9N-35 CHANGE 1 */ /* v1.0.27-M9N-35 CHANGE 1 / v1.0.27-M9N-35 CHANGE 2 */
}
/* v1.0.27-M9N-35 CHANGE 1 — MIN SPEED in tenths of the staged speed unit. */
static float genSpdFac() { return pendSpdUnit ? 1.609344f : 1.0f; }
static int genMinSpdTenths() { return (int)lroundf(pendMinSpdMph * genSpdFac() * 10.0f); }
static void genMinSpdSet(int tenths) {
  int lo = (int)lroundf(MIN_SPD_LO_MPH * genSpdFac() * 10.0f), hi = (int)lroundf(MIN_SPD_HI_MPH * genSpdFac() * 10.0f);
  if (tenths < lo) tenths = lo;
  if (tenths > hi) tenths = hi;
  pendMinSpdMph = (float)tenths / 10.0f / genSpdFac();
}
static void genHoldLabel(lv_obj_t *l, uint8_t v) {
  if (v == 0) lv_label_set_text(l, "OFF");
  else lv_label_set_text_fmt(l, "%d s", (int)v);
}
static void genRefresh() {
  if (!scr_general) return; /* v1.0.11-M9N-35 CHANGE 9 — was: if (!genTog[0][0]) */
  styleToggle(genTog[0][0], pendShowSpeed);  styleToggle(genTog[0][1], !pendShowSpeed);
  styleToggle(genTog[1][0], pendSpdUnit == 0); styleToggle(genTog[1][1], pendSpdUnit != 0);
  styleToggle(genTog[2][0], pendDistUnit == 0); styleToggle(genTog[2][1], pendDistUnit != 0);
  styleToggle(genTog[4][0], pendRecUnit == 0); styleToggle(genTog[4][1], pendRecUnit != 0); /* v1.0.28-M9N-35 CHANGE 1 — RECCE UNITS */
  genHoldLabel(lblGenVal[0], pendHoldTot);
  genHoldLabel(lblGenVal[1], pendHoldTrip);
  { /* v1.0.27-M9N-35 CHANGE 1 — MIN SPEED in the staged speed unit */
    int t10 = genMinSpdTenths();
    lv_label_set_text(lblGenRow[6], pendSpdUnit ? "MIN SPEED KM/H" : "MIN SPEED MPH"); /* v1.0.28-M9N-35 CHANGE 1 — row 6 (was 5) */
    lv_label_set_text_fmt(lblGenVal[2], "%d.%d", t10 / 10, t10 % 10);
  }
  styleToggle(genTog[3][0], pendLostFix == 0); styleToggle(genTog[3][1], pendLostFix != 0); /* v1.0.27-M9N-35 CHANGE 2 */
  updateConfirmBtnDirty(btnGeneralConfirm, generalDirty());
}
static void gen_tog_cb(lv_event_t *e) {
  uint32_t ud = (uint32_t)(uintptr_t)lv_obj_get_user_data((lv_obj_t *)lv_event_get_target(e));
  uint32_t row = ud >> 1, right = ud & 1u;
  if (row == 0) pendShowSpeed = (right == 0);
  else if (row == 1) pendSpdUnit = (uint8_t)right;
  else if (row == 2) pendDistUnit = (uint8_t)right;
  else if (row == 4) pendRecUnit = (uint8_t)right; /* v1.0.28-M9N-35 CHANGE 1 — RECCE UNITS: 0 YD, 1 M */
  else pendLostFix = (uint8_t)right; /* v1.0.27-M9N-35 CHANGE 2 — row 3 LOST FIX: 0 FREEZE, 1 CATCH-UP */
  genRefresh();
}
static void genTotMinus() { if (pendHoldTot > 0) pendHoldTot--; genRefresh(); }
static void genTotPlus() { if (pendHoldTot < 5) pendHoldTot++; genRefresh(); }
static void genTripMinus() { if (pendHoldTrip > 0) pendHoldTrip--; genRefresh(); }
static void genTripPlus() { if (pendHoldTrip < 5) pendHoldTrip++; genRefresh(); }
static void genMinSpdMinus() { genMinSpdSet(genMinSpdTenths() - 1); genRefresh(); } /* v1.0.27-M9N-35 CHANGE 1 */
static void genMinSpdPlus() { genMinSpdSet(genMinSpdTenths() + 1); genRefresh(); }

/* v1.0.11-M9N-35 CHANGE 7 — odometer adjust. adjTarget 0 = TOTAL, 1 = TRIP; the
   staged change is kept in miles. */
static uint8_t adjTarget = 0;
static double adjDeltaMi = 0.0;
static char uiCacheAdjVal[24] = { 0 }, uiCacheAdjFoot[48] = { 0 };
static bool adjRecce() { return adjTarget == 1 && intDisplayMode != INT_MODE_TRIP; }
static double adjStepMi() {
  static const double S[3] = { 0.01, 0.10, 1.00 };
  static const double R[3] = { 1.0, 10.0, 100.0 };
  uint8_t i = (adjStepIdx < 3) ? adjStepIdx : 1;
  return adjRecce() ? (R[i] / RECCE_FAC()) : (S[i] / DIST_FAC());
}
static double adjLiveMi() {
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  double v = (adjTarget == 1) ? rally.intervalTrip : rally.totalTrip;
  xSemaphoreGive(dataMutex);
  return v;
}
/* format a mile value the way the main screen shows this odometer */
/* v1.0.88-M9N-35 CHANGE 6 — the one way a distance becomes the hundredths the screens show. The main screen
   truncates (0.899 shows 0.89, as it always has); the adjust screen used to round, so a value set to 0.90 there
   could read 0.89 on MAIN once the adjust had added floating-point steps. The 1e-6 keeps a value that is exactly
   a hundredth from truncating a digit low (0.29 * 100 is 28.999999999999996 in binary). */
static long distHundredths(double mi) {
  double d = mi * DIST_FAC();
  if (d >= 1000.0) d = fmod(d, 1000.0);
  return (long)(d * 100.0 + 1e-6);
}
static long recceUnits(double mi) {
  double u = mi * RECCE_FAC();
  return (intDisplayMode == INT_MODE_RECCE10) ? (long)(round(u / 10.0) * 10.0) : (long)(u + 0.5);
}
/* v1.0.88-M9N-35 CHANGE 6 — the value CONFIRM stores is exactly what the adjust screen showed: snapped to the
   hundredth of the display unit (or the whole recce unit) so MAIN cannot show a different number. */
static double adjSnapMi(double mi) {
  if (adjRecce()) return (double)recceUnits(mi) / RECCE_FAC();
  return (double)distHundredths(mi) / 100.0 / DIST_FAC();
}
static void adjFmt(char *b, size_t n, double mi, bool withUnit) {
  if (adjRecce()) {
    snprintf(b, n, withUnit ? "%ld %s" : "%ld", recceUnits(mi), cfgRecUnit ? "m" : "yd"); /* v1.0.28-M9N-35 CHANGE 1 — was cfgDistUnit */
  } else {
    long c = distHundredths(mi); /* v1.0.88-M9N-35 CHANGE 6 — was rounded here */
    snprintf(b, n, withUnit ? "%ld.%02ld %s" : "%ld.%02ld", c / 100, c % 100, cfgDistUnit ? "km" : "mi");
  }
}
/* v1.0.92-M9N-35 CHANGE 7 — "no change" at the resolution the screen shows, not an exact float
   compare. adjDeltaMi accumulates by += / -= of adjStepMi(), and in binary three presses up then
   three down leave about 3e-18 rather than 0.0, so adjDeltaMi == 0.0 read as a change: the footer
   said "change +0.00", CONFIRM stayed armed, and CONFIRM then took the mutex, wrote NVS and pushed
   a crumb for a 5e-18 mile adjustment. Quantises through the same helpers the screen formats with
   (v1.0.88-M9N-35 CHANGE 6), so "no change" means the display cannot show one; fabs() first because
   both helpers truncate toward zero and would read -0.01 as 0. */
static bool adjNoChange() {
  double a = fabs(adjDeltaMi);
  return adjRecce() ? (recceUnits(a) == 0) : (distHundredths(a) == 0);
}
static void adjRefresh() {
  if (!scr_adjust) return; /* v1.0.11-M9N-35 CHANGE 9 — was: if (!lblAdjValue) */
  double live = adjLiveMi();
  char v[24], f[48], l[24], d[24];
  adjFmt(v, sizeof(v), live + adjDeltaMi, false);
  adjFmt(l, sizeof(l), live, false);
  if (adjNoChange()) { /* v1.0.92-M9N-35 CHANGE 7 */
    snprintf(f, sizeof(f), "live %s  \xE2\x80\xA2  no change", l);
  } else {
    adjFmt(d, sizeof(d), fabs(adjDeltaMi), true);
    snprintf(f, sizeof(f), "live %s  \xE2\x80\xA2  change %s%s", l, (adjDeltaMi < 0.0) ? "-" : "+", d);
  }
  if (strcmp(v, uiCacheAdjVal) != 0) { lv_label_set_text(lblAdjValue, v); strncpy(uiCacheAdjVal, v, sizeof(uiCacheAdjVal) - 1); }
  if (strcmp(f, uiCacheAdjFoot) != 0) { lv_label_set_text(lblAdjFoot, f); strncpy(uiCacheAdjFoot, f, sizeof(uiCacheAdjFoot) - 1); }
  updateConfirmBtnDirty(btnAdjConfirm, !adjNoChange()); /* v1.0.92-M9N-35 CHANGE 7 */
}
static void adjMinus() {
  double live = adjLiveMi();
  double d = adjDeltaMi - adjStepMi();
  if (live + d < 0.0) d = -live;
  adjDeltaMi = d;
  adjRefresh();
}
static void adjPlus() {
  adjDeltaMi += adjStepMi();
  adjRefresh();
}
static void adjStepLabels() {
  static const char *const MI[3] = { "0.01", "0.10", "1.00" };
  static const char *const RC[3] = { "1", "10", "100" };
  for (uint8_t i = 0; i < 3; i++) {
    lv_obj_t *l = lv_obj_get_child(adjTog[i], 0);
    if (l) lv_label_set_text(l, adjRecce() ? RC[i] : MI[i]);
    styleToggle(adjTog[i], i == adjStepIdx);
  }
}
static void adj_tog_cb(lv_event_t *e) {
  adjStepIdx = (uint8_t)(uintptr_t)lv_obj_get_user_data((lv_obj_t *)lv_event_get_target(e));
  adjStepLabels();
}
static void openAdjust(uint8_t target) {
  childReady(&scr_adjust, buildAdjustUI); /* v1.0.11-M9N-35 CHANGE 9 */
  adjTarget = target;
  adjDeltaMi = 0.0;
  adjStepIdx = 1;
  lv_label_set_text(lblAdjTitle, (target == 0) ? "ADJ TOTAL" : (adjRecce() ? "ADJ RECCE" : "ADJ TRIP"));
  adjStepLabels();
  uiCacheAdjVal[0] = '\0';
  uiCacheAdjFoot[0] = '\0';
  adjRefresh();
  lv_screen_load_anim(scr_adjust, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}
/* v1.0.26-M9N-35 BUG FIX 1 — fold TOTAL / TRIP into 0 .. ODO_ROLL() after the distance unit is
   read or changed (values saved in MI can be above the KM limit). AVG keeps
   its value: its base moves with TOTAL, as at a normal rollover. */
static void odoFold() {
  rtcOdoInvalidate(); /* v1.0.36-M9N-35 CHANGE 1 — NVS gets the new value; RTC is rewritten next tick */
  const double roll = ODO_ROLL();
  if (dataMutex) xSemaphoreTake(dataMutex, portMAX_DELAY); /* NULL during setup(): created later, gpsTask not running yet */
  bool totFold = rally.totalTrip >= roll, intFold = rally.intervalTrip >= roll;
  if (totFold) {
    double f = fmod(rally.totalTrip, roll);
    rally.avgDistBase -= rally.totalTrip - f;
    rally.totalTrip = f;
    lastSavedOdo = f;
  }
  if (intFold) rally.intervalTrip = fmod(rally.intervalTrip, roll);
  double totSave = rally.totalTrip, intSave = rally.intervalTrip;
  if (dataMutex) xSemaphoreGive(dataMutex);
  if (totFold) prefs.putDouble("odo", totSave);
  if (intFold) prefs.putDouble("trip", intSave);
}
static void odo_longpress_cb(lv_event_t *) { openAdjust(0); }
static void int_longpress_cb(lv_event_t *) { openAdjust(1); }
static void confirm_adjust_cb(lv_event_t *) {
  rtcOdoInvalidate(); /* v1.0.36-M9N-35 CHANGE 1 — NVS gets the new value; RTC is rewritten next tick */
  crumbPush(ALT_CR_ADJ_OK, 0, 0); /* v1.0.36-M9N-35 CHANGE 2 */
  if (!adjNoChange()) { /* v1.0.92-M9N-35 CHANGE 7 */
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    if (adjTarget == 0) {
      double v = rally.totalTrip + adjDeltaMi;
      if (v < 0.0) v = 0.0;
      if (v >= ODO_ROLL()) v = fmod(v, ODO_ROLL()); /* v1.0.26-M9N-35 BUG FIX 1 — was ODO_ROLLOVER_MI */
      v = adjSnapMi(v); /* v1.0.88-M9N-35 CHANGE 6 */
      rally.avgDistBase += (v - rally.totalTrip); /* AVG speed is unaffected by a manual correction */
      rally.totalTrip = v;
      lastSavedOdo = v;
    } else {
      double v = rally.intervalTrip + adjDeltaMi;
      if (v < 0.0) v = 0.0;
      if (v >= ODO_ROLL()) v = fmod(v, ODO_ROLL()); /* v1.0.26-M9N-35 BUG FIX 1 — was ODO_ROLLOVER_MI */
      v = adjSnapMi(v); /* v1.0.88-M9N-35 CHANGE 6 */
      rally.intervalTrip = v;
    }
    double totSave = rally.totalTrip, intSave = rally.intervalTrip;
    xSemaphoreGive(dataMutex);
    cuCancelReq = true; /* v1.0.27-M9N-35 CHANGE 2 — the corrected value stands */
    if (adjTarget == 0) prefs.putDouble("odo", totSave);
    else prefs.putDouble("trip", intSave);
    uiCacheOdo[0] = '\0';
    uiCacheInt[0] = '\0';
  }
  goBack(scr_main, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9 */
}
static void back_adjust_cb(lv_event_t *) {
  adjDeltaMi = 0.0;
  goBack(scr_main, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9 */
}

// =====================================================
// ====== v1.0.11-M9N-35 CHANGE 8 — BLE HAND BUTTON ====
// =====================================================
/* Holyiot 21011 (nRF52810) stock firmware: iBeacon + 16-bit service data
   0x5242 (~10 bytes; battery is reported at byte 1, the button state later in
   the payload — exact index varies by firmware, so it is learned at pairing).
   The ESP32 scans (active scan: scan responses requested; no connection). The scan callback
   (NimBLE host task) copies matching advertisements into a small ring; the
   20 ms LVGL timer bleTick_cb drains it on core 1, so every UI call stays in
   LVGL context. */
#define BTN_SVC_UUID16 0x5242u
/* BTN_ADV_MAX, BtnAdv and BtnCand are declared with the globals */
#define BTN_RING 16 /* v1.1.28-M9N-35 BUG FIX 3 — was 8 (about 0.6 s of adverts from one button at 80 ms); power of two */
#define BTN_LEARN_MS 20000u /* PAIR window */
#define BTN_LEARN_PRESSES 3
#define BTN_LOCKOUT_MS 300u /* one press per 300 ms */
#define BTN_STALE_MS 5000u  /* SIGNAL / BATTERY show --- after this silence */
#define BTN_CAND_MAX 6      /* beacons tracked while learning */
#define BTN_RESULT_MS 1500u /* PAIRED / NO BUTTON FOUND shown this long */
#define BTN_RSSI_NONE (-128)
#define BTN_TYPE_BUTTON 0x06u /* v1.0.13-M9N-35 CHANGE 1 — Holyiot measurement type: button */
#define BTN_VAL_PRESSED 0x01u /* v1.0.13-M9N-35 CHANGE 1 — its value while pressed */
#define BTN_FMT 2u            /* v1.0.13-M9N-35 CHANGE 1 — NVS "btn_fmt": btn_idx is the type-byte position */
static BtnAdv btnRing[BTN_RING];
static volatile uint8_t btnRingWr = 0, btnRingRd = 0;
static portMUX_TYPE btnMux = portMUX_INITIALIZER_UNLOCKED;
static bool btnPaired = false;
static uint8_t btnMac[6] = { 0 };
static uint8_t btnIdx = 0;      /* learned byte index (v1.0.13-M9N-35 CHANGE 1 — of the type byte; the value byte follows) */
static uint8_t btnIdle = 0;     /* learned idle value of that byte */
static uint8_t btnLastVal = 0;  /* v1.0.13-M9N-35 CHANGE 1 — 1 while the pair reads pressed (was the last byte value) */
static bool btnLastValid = false;
static volatile uint32_t btnPressCount = 0; /* every press; v1.0.40-M9N-35 CHANGE 1 — $ABTN now carries btnLinkCount */
static volatile uint32_t btnLinkCount = 0;  /* v1.0.40-M9N-35 CHANGE 1 — presses made in DRIVER mode; read by gpsTask for $ABTN */
static uint8_t btnMode = 0;                 /* v1.0.40-M9N-35 CHANGE 1 — 0 DRIVER, 1 CO-DRIVER (NVS btn_mode) */
static bool btnTripDown = false, btnTripUpSeen = false; /* v1.0.40-M9N-35 CHANGE 1 — CO-DRIVER press in progress / release heard */
static uint32_t btnTripDownMs = 0;
#define BTN_TRIP_FLASH_MS 300u   /* shortest time the red fill shows */
#define BTN_TRIP_SILENCE_MS 600u /* no advertisement for this long counts as released */
static uint32_t btnLastPressMs = 0;
static bool btnEverPressed = false;
static int8_t btnRssi = BTN_RSSI_NONE;
static uint32_t btnSeenMs = 0;
static uint8_t btnBattery = 0;
static bool bleInited = false, bleScanning = false, bleFailed = false;
/* v1.1.20-M9N-35 CHANGE 1 — user radio switch (NVS "ble_off"). true = the BLE stack is torn
   down completely and stays down, whatever bleWanted() would otherwise want. Default false, so
   a unit updated from v1.1.19 behaves exactly as before. */
static bool bleRadioOff = false;
static bool bleWant = false;     /* v1.0.12-M9N-35 CHANGE 2 — scan wanted (set by bleSetScan) */
static uint32_t bleWatchMs = 0;  /* v1.0.12-M9N-35 CHANGE 2 — last scan watchdog check */
static bool btnLearning = false;
static uint32_t btnLearnEndMs = 0;
static BtnCand btnCand[BTN_CAND_MAX];
static uint8_t btnCandN = 0;
static uint8_t btnPopMode = 0; /* 0 closed, 1 pairing, 2 forget, 3 result */
static lv_timer_t *btnPopTimer = nullptr;
static char uiCacheBtnPop[64] = { 0 }, uiCacheBtnCount[12] = { 0 };
static char uiCacheBtnRow[BTN_ROWS][32] = { { 0 } }; /* v1.0.38-M9N-35 CHANGE 2 — was [6] */
static int16_t btnRowXs[BTN_ROWS][3]; /* v1.0.39-M9N-35 BUG FIX 2 — current x of unit / second number / second unit */
static uint8_t btnRowModeNow[BTN_ROWS] = { 0 }; /* v1.0.38-M9N-35 BUG FIX 2 — 0 text, 1 number + unit */
static int8_t btnRssiMin = 0, btnRssiMax = 0;   /* v1.0.38-M9N-35 CHANGE 2 — session range; valid while btnRssiSeen */
static bool btnRssiSeen = false;
static uint32_t btnAdvCount = 0, btnAdvCountPrev = 0, btnAdvRateMs = 0, btnAdvRate = 0; /* v1.0.38-M9N-35 CHANGE 2 — advertisements per second */
static int16_t btnStyleState = -1;              /* v1.0.38-M9N-35 CHANGE 1 — last state styled */
//#define ALTURA_BTN_DIAG /* v1.0.39-M9N-35 CHANGE 3 — diagnostic, off: one Serial line per advertisement of the paired beacon */
static uint32_t btnDiagPrevMs = 0;
static uint32_t btnRowsMs = 0;

#ifdef ALTURA_BLE_BUTTON
static NimBLEScan *bleScan = nullptr;
class BtnAdvCb : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *d) override {
    if (!d || !d->haveServiceData()) return;
    static const NimBLEUUID SVC((uint16_t)BTN_SVC_UUID16);
    uint8_t n = d->getServiceDataCount();
    for (uint8_t i = 0; i < n; i++) {
      if (!(d->getServiceDataUUID(i) == SVC)) continue;
      std::string sd = d->getServiceData(i);
      BtnAdv a;
      const uint8_t *v = d->getAddress().getVal(); /* NimBLE: least significant byte first */
      for (uint8_t k = 0; k < 6; k++) a.mac[k] = v[5 - k]; /* stored and shown most significant first */
      a.rssi = (int8_t)d->getRSSI();
      a.len = (uint8_t)((sd.length() > BTN_ADV_MAX) ? BTN_ADV_MAX : sd.length());
      memcpy(a.data, sd.data(), a.len);
      a.ms = millis();
      taskENTER_CRITICAL(&btnMux);
      /* v1.1.28-M9N-35 BUG FIX 3 — full: drop the oldest. Before, the write landed on an entry the
         reader had not taken yet and the reader, now more than a ring behind, walked stale and
         overwritten entries out of order. Dropping the oldest keeps the newest presses in order. */
      if ((uint8_t)(btnRingWr - btnRingRd) >= BTN_RING) btnRingRd++;
      btnRing[btnRingWr & (BTN_RING - 1)] = a;
      btnRingWr++;
      taskEXIT_CRITICAL(&btnMux);
      break;
    }
  }
};
static BtnAdvCb btnAdvCb;
#endif

/* start / stop the scan; the stack is initialised on first use */
static void bleSetScan(bool on) {
#ifdef ALTURA_BLE_BUTTON
  bleWant = on; /* v1.0.12-M9N-35 CHANGE 2 */
  if (on) {
    if (!bleInited) {
      if (bleFailed) return;
      NimBLEDevice::init("");
      if (!NimBLEDevice::isInitialized()) { bleFailed = true; return; }
      bleScan = NimBLEDevice::getScan();
      bleScan->setScanCallbacks(&btnAdvCb, true); /* duplicates wanted: every advertisement */
      bleScan->setActiveScan(true);               /* v1.0.12-M9N-35 CHANGE 1 — active: scan responses requested (was false, passive) */
      bleScan->setInterval(100);
      bleScan->setWindow(100);
      bleScan->setDuplicateFilter(0);             /* controller passes repeats through */
      bleScan->setMaxResults(0);                  /* keep no result list: nothing accumulates in RAM */
      bleInited = true;
    }
    if (!bleScanning) { bleScanning = bleScan->start(0, false, true); } /* 0 = scan until stopped */
  } else if (bleScanning) {
    bleScan->stop();
    bleScanning = false;
  }
#else
  (void)on;
  bleFailed = true;
#endif
}
/* v1.1.20-M9N-35 CHANGE 2 — the full teardown, lifted out of gpxBleOff() unchanged so both the
   logger and the plain build can reach it. gpxBleOff() now calls this and nothing else. */
static void bleShutdown(void) {
#ifdef ALTURA_BLE_BUTTON
  if (!bleInited) return;
  if (bleScanning) { bleScan->stop(); bleScanning = false; }
  NimBLEDevice::deinit(true); /* host + controller freed; esp_bt_controller_mem_release is not called, so init works again */
  bleScan = nullptr;
  bleInited = false;
#endif
}
static void bleWanted() {
  /* v1.1.20-M9N-35 CHANGE 3 — the user switch wins over everything and is tested first, so a
     hotspot cycle (gpxBleOn() → bleWanted()) cannot quietly bring the radio back up. */
  if (bleRadioOff) { bleShutdown(); bleWant = false; return; }
#ifdef ALTURA_GPX_LOGGER
  if (gpxHotspotOn()) return; /* v1.0.49-M9N-35 CHANGE 2 — BLE stays down while the hotspot is up (RAM) */
#endif
  bleSetScan(btnPaired || (scr_button && lv_screen_active() == scr_button));
}
#ifdef ALTURA_GPX_LOGGER
/* v1.0.46-M9N-35 CHANGE 2 — the hotspot and the BLE stack cannot both fit in RAM (36 KB for NimBLE +
   controller), so while the hotspot is up BLE is shut down completely and restarted when it goes down.
   bleSetScan(false) only stops scanning and keeps the memory. Called from gpx_logger.cpp. */
void gpxBleOff(void) { bleShutdown(); } /* v1.1.20-M9N-35 CHANGE 2 — body moved to bleShutdown(); behaviour unchanged */
void gpxBleOn(void) { bleWanted(); }
void gpxCrashPrint(void) { altCrashPrint(); } /* v1.0.91-M9N-35 CHANGE 2 — the serial B command */
#endif

static void btnPopHide() {
  btnPopMode = 0;
  if (btnPopTimer) { lv_timer_del(btnPopTimer); btnPopTimer = nullptr; }
  if (scr_button) lv_obj_add_flag(btnPopBackdrop, LV_OBJ_FLAG_HIDDEN); /* v1.0.11-M9N-35 CHANGE 9 */
}
static void btnPopResult_cb(lv_timer_t *) { btnPopHide(); }
static void btnPopShowResult(const char *msg) {
  btnPopMode = 3;
  lv_label_set_text(btnPopMsg, msg);
  lv_label_set_text(btnPopCount, "");
  lv_obj_add_flag(btnPopCancel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(btnPopConfirm, LV_OBJ_FLAG_HIDDEN);
  if (btnPopTimer) lv_timer_del(btnPopTimer);
  btnPopTimer = lv_timer_create(btnPopResult_cb, BTN_RESULT_MS, NULL);
  lv_timer_set_repeat_count(btnPopTimer, 1);
}
static void btnForgetNow() {
  btnPaired = false;
  btnLastValid = false;
  btnEverPressed = false;
  btnRssi = BTN_RSSI_NONE;
  btnRssiSeen = false; /* v1.0.38-M9N-35 CHANGE 2 */
  btnAdvRate = 0;
  btnSeenMs = 0;
  prefs.remove("btn_mac");
  prefs.remove("btn_idx");
  prefs.remove("btn_val");
  prefs.remove("btn_fmt"); /* v1.0.13-M9N-35 CHANGE 1 */
  bleWanted();
}
static void btnPairNow(const uint8_t *mac, uint8_t idx, uint8_t idle) {
  memcpy(btnMac, mac, 6);
  btnIdx = idx;
  btnIdle = idle;
  btnPaired = true;
  btnLastValid = false;
  btnEverPressed = false;
  btnPressCount = 0;
  btnLinkCount = 0; /* v1.0.40-M9N-35 CHANGE 1 */
  btnRssiSeen = false; /* v1.0.38-M9N-35 CHANGE 2 — range restarts with a new pairing */
  btnAdvRate = 0;
  prefs.putBytes("btn_mac", btnMac, 6);
  prefs.putUChar("btn_idx", btnIdx);
  prefs.putUChar("btn_val", btnIdle);
  prefs.putUChar("btn_fmt", BTN_FMT); /* v1.0.13-M9N-35 CHANGE 1 */
}
static void btnLearnFinish(bool ok, const uint8_t *mac, uint8_t idx, uint8_t idle) {
  btnLearning = false;
  if (!scr_button) { if (ok) btnPairNow(mac, idx, idle); return; } /* v1.0.11-M9N-35 CHANGE 9 — screen already left */
  if (ok) {
    btnPairNow(mac, idx, idle);
    btnPopShowResult("PAIRED");
  } else {
    btnPopShowResult("NO BUTTON FOUND");
  }
}
/* v1.0.13-M9N-35 CHANGE 1 — 1 when bytes i, i+1 of the service data read "button, pressed" */
static uint8_t btnPairAt(const uint8_t *d, uint8_t len, uint8_t i) {
  return ((uint8_t)(i + 1) < len && d[i] == BTN_TYPE_BUTTON && d[i + 1] == BTN_VAL_PRESSED) ? 1 : 0;
}
/* after every advertisement while learning: one beacon whose 06 01 pair
   appeared BTN_LEARN_PRESSES times at one position pairs; two such beacons
   is ambiguous (v1.0.13-M9N-35 CHANGE 1 — was: a byte that left its idle value) */
static void btnLearnEval() {
  uint8_t q = 0, bestC = 0, bestI = 0, bestEv = 0;
  for (uint8_t c = 0; c < btnCandN; c++) {
    uint8_t ci = 0, ce = 0;
    for (uint8_t i = 0; i < btnCand[c].len; i++) if (btnCand[c].ev[i] > ce) { ce = btnCand[c].ev[i]; ci = i; }
    if (ce >= BTN_LEARN_PRESSES) { q++; if (ce > bestEv) { bestEv = ce; bestC = c; bestI = ci; } }
  }
  if (q == 1) btnLearnFinish(true, btnCand[bestC].mac, bestI, 0); /* v1.0.13-M9N-35 CHANGE 1 — idle value no longer used (was base[bestI]) */
  else if (q >= 2) btnLearnFinish(false, nullptr, 0, 0);
}
/* v1.0.40-M9N-35 CHANGE 1 — end of a CO-DRIVER press: same as letting go of the TRIP reset button */
static void btnTripRelease() {
  if (!btnTripDown) return;
  btnTripDown = false;
  if (fillInt) clrIntRelease_cb(nullptr);
}
static void btnProcessAdv(const BtnAdv &a) {
  if (btnLearning) {
    uint8_t c;
    for (c = 0; c < btnCandN; c++) if (memcmp(btnCand[c].mac, a.mac, 6) == 0) break;
    if (c == btnCandN) {
      if (btnCandN < BTN_CAND_MAX) {
        BtnCand &k = btnCand[btnCandN++];
        memset(&k, 0, sizeof(k));
        memcpy(k.mac, a.mac, 6);
        k.len = a.len;
        memcpy(k.base, a.data, a.len);
        for (uint8_t i = 0; i < a.len; i++) k.last[i] = btnPairAt(a.data, a.len, i); /* v1.0.13-M9N-35 CHANGE 1 — pair state per position (was the byte values) */
      }
    } else {
      BtnCand &k = btnCand[c];
      uint8_t n = (a.len < k.len) ? a.len : k.len;
      for (uint8_t i = 0; i < n; i++) {
        /* v1.0.13-M9N-35 CHANGE 1 — count the pair at i becoming 06 01 (was: byte i leaving its first value) */
        uint8_t p = btnPairAt(a.data, n, i);
        if (p && !k.last[i] && k.ev[i] < 255) { k.ev[i]++; k.evVal[i] = a.data[i]; }
        k.last[i] = p;
      }
      btnLearnEval();
    }
  }
  if (btnPaired && memcmp(a.mac, btnMac, 6) == 0) {
    btnRssi = a.rssi;
    /* v1.0.38-M9N-35 CHANGE 2 — session range and advertisement count */
    if (!btnRssiSeen) { btnRssiMin = btnRssiMax = a.rssi; btnRssiSeen = true; }
    else { if (a.rssi < btnRssiMin) btnRssiMin = a.rssi; if (a.rssi > btnRssiMax) btnRssiMax = a.rssi; }
    btnAdvCount++;
#ifdef ALTURA_BTN_DIAG
    { /* v1.0.38-M9N-35 CHANGE 3 */
      char hx[BTN_ADV_MAX * 2 + 1];
      for (uint8_t i = 0; i < a.len; i++) snprintf(hx + 2 * i, 3, "%02X", a.data[i]);
      hx[2 * a.len] = '\0';
      Serial.printf("[BTN] t=%lu dt=%lu rssi=%d pressed=%u data=%s\n", (unsigned long)a.ms,
                    (unsigned long)(btnDiagPrevMs ? a.ms - btnDiagPrevMs : 0u), (int)a.rssi,
                    (unsigned)((a.len > (uint8_t)(btnIdx + 1)) ? btnPairAt(a.data, a.len, btnIdx) : 0), hx);
      btnDiagPrevMs = a.ms;
    }
#endif
    btnSeenMs = a.ms;
    btnBattery = (a.len > 1) ? a.data[1] : 0;
    if (a.len > (uint8_t)(btnIdx + 1)) {
      /* v1.0.13-M9N-35 CHANGE 1 — press = the paired position becoming 06 01 (was: the byte changing to a non-idle value) */
      uint8_t v = btnPairAt(a.data, a.len, btnIdx);
      if (btnLastValid && v && !btnLastVal && (a.ms - btnLastPressMs) >= BTN_LOCKOUT_MS) {
        btnPressCount++;
        /* v1.0.40-M9N-35 CHANGE 1 — DRIVER: the count the 4.3" acts on advances. CO-DRIVER: TRIP reset here, count unchanged. */
        if (btnMode == 0) btnLinkCount++;
        else {
          btnTripRelease(); /* a press whose release was never heard */
          btnTripDown = true;
          btnTripUpSeen = false;
          btnTripDownMs = a.ms;
          clrIntPress_cb(nullptr);
        }
#ifdef ALTURA_BTN_DIAG
        Serial.printf("[BTN] PRESS %lu\n", (unsigned long)btnPressCount); /* v1.0.38-M9N-35 CHANGE 3 */
#endif
        btnLastPressMs = a.ms;
        btnEverPressed = true;
      }
      if (!v && btnTripDown) btnTripUpSeen = true; /* v1.0.40-M9N-35 CHANGE 1 */
      btnLastVal = v;
      btnLastValid = true;
    }
  }
}
static uint8_t btnLearnMaxEv() {
  uint8_t m = 0;
  for (uint8_t c = 0; c < btnCandN; c++)
    for (uint8_t i = 0; i < btnCand[c].len; i++) if (btnCand[c].ev[i] > m) m = btnCand[c].ev[i];
  return m;
}
/* 20 ms LVGL timer: drain the ring, run the learning clock */
static void bleTick_cb(lv_timer_t *) {
#ifdef ALTURA_BLE_BUTTON
  /* v1.0.12-M9N-35 CHANGE 2 — scan watchdog, 1 Hz: wanted but stopped (host reset, failed start) -> start again */
  if (bleInited && bleWant && (millis() - bleWatchMs) >= 1000u) {
    bleWatchMs = millis();
    if (!bleScan->isScanning()) bleScanning = bleScan->start(0, false, true);
  }
#endif
  while (btnRingRd != btnRingWr) {
    BtnAdv a;
    taskENTER_CRITICAL(&btnMux);
    a = btnRing[btnRingRd & (BTN_RING - 1)];
    btnRingRd++;
    taskEXIT_CRITICAL(&btnMux);
    btnProcessAdv(a);
  }
  if (btnTripDown) { /* v1.0.40-M9N-35 CHANGE 1 — release: heard, or the beacon went silent; never before the fill has shown */
    uint32_t nowMs = millis();
    if ((btnTripUpSeen || (nowMs - btnSeenMs) > BTN_TRIP_SILENCE_MS) && (nowMs - btnTripDownMs) >= BTN_TRIP_FLASH_MS) btnTripRelease();
  }
  if (btnLearning) {
    uint32_t now = millis();
    if ((int32_t)(btnLearnEndMs - now) <= 0) {
      btnLearnFinish(false, nullptr, 0, 0);
      return;
    }
    /* v1.1.32-M9N-35 BUG FIX 4 — the hotspot lock (gpxLockCheck, reachable while pairing only
       through the serial "H1" command) deletes scr_button and its pop-up labels, but leaves
       btnLearning set. The countdown above still has to run so the learn ends; the labels below
       no longer exist. btnLearnFinish() already checks scr_button. */
    if (!scr_button) return;
    char m[64], cnt[12];
    snprintf(m, sizeof(m), "Press the button %d times\nHeard %u beacon%s  \xE2\x80\xA2  presses seen %u",
             BTN_LEARN_PRESSES, (unsigned)btnCandN, (btnCandN == 1) ? "" : "s", (unsigned)btnLearnMaxEv());
    snprintf(cnt, sizeof(cnt), "%lu s", (unsigned long)((btnLearnEndMs - now + 999u) / 1000u));
    if (strcmp(m, uiCacheBtnPop) != 0) { lv_label_set_text(btnPopMsg, m); strncpy(uiCacheBtnPop, m, sizeof(uiCacheBtnPop) - 1); }
    if (strcmp(cnt, uiCacheBtnCount) != 0) { lv_label_set_text(btnPopCount, cnt); strncpy(uiCacheBtnCount, cnt, sizeof(uiCacheBtnCount) - 1); }
  }
}
static void btnLblSet(lv_obj_t *l, const char *txt) { /* v1.0.39-M9N-35 BUG FIX 2 — write only on change */
  if (strcmp(lv_label_get_text(l), txt) != 0) lv_label_set_text(l, txt);
}
#define BTN_ROW_X 212                      /* left edge of every value */
#define BTN_ROW_FONT (&lv_font_montserrat_18)
/* v1.0.39-M9N-35 BUG FIX 2 — width of ASCII text in the row font; digitsAsZero measures
   every digit as '0', so the result depends on the digit count only */
static int32_t btnTextW(const char *t, bool digitsAsZero) {
  int32_t w = 0;
  for (; *t; t++) {
    char c = (digitsAsZero && *t >= '0' && *t <= '9') ? '0' : *t;
    char n = t[1];
    if (digitsAsZero && n >= '0' && n <= '9') n = '0';
    w += lv_font_get_glyph_width(BTN_ROW_FONT, (uint32_t)c, (uint32_t)n);
  }
  return w;
}
static void btnRowX(uint8_t i, uint8_t k, lv_obj_t *l, int32_t x) {
  if (btnRowXs[i][k] == (int16_t)x) return;
  btnRowXs[i][k] = (int16_t)x;
  lv_obj_set_x(l, x);
}
/* v1.0.39-M9N-35 BUG FIX 2 — row i as text (mode 0) or as number + unit (mode 1) */
static void btnRowMode(uint8_t i, uint8_t mode) {
  if (btnRowModeNow[i] == mode) return;
  btnRowModeNow[i] = mode;
  if (!mode) {
    btnLblSet(lblBtnUnit[i], "");
    btnLblSet(lblBtnVal2[i], "");
    btnLblSet(lblBtnUnit2[i], "");
  }
}
static void btnRowSet(uint8_t i, const char *txt) {
  btnRowMode(i, 0); /* v1.0.39-M9N-35 BUG FIX 2 */
  if (strncmp(uiCacheBtnRow[i], txt, sizeof(uiCacheBtnRow[i])) == 0) return;
  strncpy(uiCacheBtnRow[i], txt, sizeof(uiCacheBtnRow[i]) - 1);
  uiCacheBtnRow[i][sizeof(uiCacheBtnRow[i]) - 1] = '\0';
  lv_label_set_text(lblBtnVal[i], txt);
}
/* v1.0.39-M9N-35 BUG FIX 2 — number + unit, optional second number + unit, all starting
   at BTN_ROW_X; each unit sits after the '0'-width of its number */
static void btnRowNum(uint8_t i, long v, const char *unit, bool has2, long v2, const char *unit2) {
  char b[12];
  btnRowMode(i, 1);
  uiCacheBtnRow[i][0] = '\0'; /* the text cache no longer describes this row */
  snprintf(b, sizeof(b), "%ld", v);
  int32_t x = BTN_ROW_X + btnTextW(b, true) + 6;
  btnLblSet(lblBtnVal[i], b);
  btnRowX(i, 0, lblBtnUnit[i], x);
  btnLblSet(lblBtnUnit[i], unit);
  if (has2) {
    x += btnTextW(unit, false) + 16;
    snprintf(b, sizeof(b), "%ld", v2);
    btnRowX(i, 1, lblBtnVal2[i], x);
    btnLblSet(lblBtnVal2[i], b);
    x += btnTextW(b, true) + 6;
    btnRowX(i, 2, lblBtnUnit2[i], x);
    btnLblSet(lblBtnUnit2[i], unit2);
  } else {
    btnLblSet(lblBtnVal2[i], "");
    btnLblSet(lblBtnUnit2[i], "");
  }
}
/* v1.0.39-M9N-35 CHANGE 1 — PAIR and FORGET by pairing state and theme; both filled.
   FORGET's dark red comes from applyDangerStyle() in buildButtonUI(). */
static void btnStyleRefresh(bool force) {
  if (!scr_button) return;
  int16_t st = (int16_t)((themeIdx << 3) | ((bleRadioOff ? 1 : 0) << 2) | (btnMode << 1) | (btnPaired ? 1 : 0)); /* v1.1.20-M9N-35 CHANGE 6 — + radio; v1.0.40-M9N-35 CHANGE 1 — + mode */
  if (!force && st == btnStyleState) return;
  btnStyleState = st;
  const Theme &t = THEMES[themeIdx];
  lv_obj_set_style_text_color(lblBtnMode, lv_color_hex(t.fg), 0); /* v1.0.40-M9N-35 CHANGE 1 */
  styleToggle(btnModeTog[0], btnMode == 0);
  styleToggle(btnModeTog[1], btnMode == 1);
  lv_obj_set_style_bg_color(btnPair, lv_color_hex(t.btn), 0);
  lv_obj_set_style_bg_color(btnPair, lv_color_hex(darken(t.btn, 20)), LV_STATE_PRESSED);
  /* v1.1.20-M9N-35 CHANGE 4 — the radio button carries the Bluetooth glyph and the state word.
     styleToggle() gives it the same filled / outlined pair treatment as every other two-state
     control on the unit, so "filled" never has to be read on its own. */
  styleToggle(btnRadio, !bleRadioOff);
  btnLblSet(lblRadioTxt, bleRadioOff ? LV_SYMBOL_BLUETOOTH " OFF" : LV_SYMBOL_BLUETOOTH " ON");
  /* v1.1.20-M9N-35 CHANGE 5 — text only, one font size in both states. Measured against
     lv_font_montserrat_32: RE-PAIR is 136.7 px and FORGET 135.4 px in the 152 px buttons, but
     with a leading glyph RE-PAIR would be 173.7 px and would not fit. Dropping the glyphs also
     removes the label shift that the old 40 px / 32 px pair produced on pairing. */
  lv_obj_set_style_text_font(lblPairTxt, &lv_font_montserrat_32, 0);
  btnLblSet(lblPairTxt, btnPaired ? "RE-PAIR" : "PAIR");
  lv_obj_set_style_text_font(lblForgetTxt, &lv_font_montserrat_32, 0);
  btnLblSet(lblForgetTxt, "FORGET");
}
/* v1.0.40-M9N-35 CHANGE 1 — PRESS RESETS toggle: user data 0 DRIVER, 1 CO-DRIVER; applied and saved on tap */
static void btn_mode_cb(lv_event_t *e) {
  uint8_t m = (uint8_t)((uintptr_t)lv_obj_get_user_data((lv_obj_t *)lv_event_get_target(e)) & 1u);
  if (m == btnMode) return;
  btnTripRelease(); /* a CO-DRIVER press in progress ends with the mode */
  btnMode = m;
  prefs.putUChar("btn_mode", btnMode);
  btnStyleRefresh(true);
}
/* BUTTON screen rows, called at 1 Hz while the screen is showing */
static void btnRowsRefresh(bool force) {
  if (!scr_button) return; /* v1.0.11-M9N-35 CHANGE 9 */
  uint32_t now = millis();
  if (!force && (now - btnRowsMs) < 1000u) return;
  btnRowsMs = now;
  char b[32];
  /* v1.0.38-M9N-35 CHANGE 2 — advertisements per second over the time since the last rate update */
  if (btnAdvRateMs == 0 || (now - btnAdvRateMs) >= 1000u) {
    uint32_t dt = btnAdvRateMs ? (now - btnAdvRateMs) : 0u;
    uint32_t n = btnAdvCount - btnAdvCountPrev;
    btnAdvRate = dt ? (n * 1000u + dt / 2u) / dt : 0u;
    btnAdvCountPrev = btnAdvCount;
    btnAdvRateMs = now;
  }
  bool fresh = btnPaired && btnSeenMs != 0 && (now - btnSeenMs) < BTN_STALE_MS;
  /* v1.1.20-M9N-35 CHANGE 6 — radio state and pairing state are independent, so the row names both.
     bleFailed moves to the front: it was last, which made a failed stack with a remembered button
     read "PAIRED". Longest string is "ON - PAIRED, NO SIGNAL" at 230.6 px in the 260 px label.
     v1.0.38-M9N-35 CHANGE 1 — NO SIGNAL; tint for every state. */
  const char *st = bleFailed   ? "BLE FAILED - RESTART"
                 : bleRadioOff ? (btnPaired ? "OFF - PAIRED" : "OFF - NOT PAIRED")
                 : btnLearning ? "ON - PAIRING"
                 : btnPaired   ? (fresh ? "ON - PAIRED" : "ON - PAIRED, NO SIGNAL")
                               : "ON - NOT PAIRED";
  btnRowSet(0, st);
  uint32_t tint = bleFailed ? 0xCC2200 : bleRadioOff ? 0x808080 : btnLearning ? 0xCC8800
                : btnPaired ? (fresh ? 0x2E7D32 : 0xCC8800) : 0x808080;
  lv_obj_set_style_bg_opa(btnRowBg[0], bleFailed ? LV_OPA_40 : LV_OPA_30, 0);
  lv_obj_set_style_bg_color(btnRowBg[0], lv_color_hex(tint), 0);
  if (btnPaired && !bleRadioOff) { /* v1.1.20-M9N-35 CHANGE 6 — nothing is being heard, so the rows read --- */
    snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X", btnMac[0], btnMac[1], btnMac[2], btnMac[3], btnMac[4], btnMac[5]);
    btnRowSet(1, b);
    /* v1.0.40-M9N-35 CHANGE 2 — rows: 2 BATTERY, 3 SIGNAL + range, 4 HEARD, 5 PRESSES + last press */
    if (fresh && btnBattery > 0 && btnBattery <= 100) btnRowNum(2, (long)btnBattery, "%", false, 0, NULL);
    else btnRowSet(2, "---");
    if (fresh && btnRssiSeen) { /* "-41 dBm GOOD  -83 to -28": weakest to strongest this session */
      static char rng[12];
      snprintf(rng, sizeof(rng), "to %d", (int)btnRssiMax);
      btnRowNum(3, (long)btnRssi, (btnRssi >= -70) ? "dBm GOOD" : (btnRssi >= -85) ? "dBm FAIR" : "dBm WEAK", true, (long)btnRssiMin, rng);
    } else if (btnRssiSeen) {
      snprintf(b, sizeof(b), "---   %d to %d", (int)btnRssiMin, (int)btnRssiMax);
      btnRowSet(3, b);
    } else btnRowSet(3, "---");
    /* HEARD: time since the last advertisement, advertisements per second */
    if (btnSeenMs != 0) {
      uint32_t ago = (now - btnSeenMs) / 1000u;
      if (ago < 1000u) btnRowNum(4, (long)ago, "s ago", true, (long)btnAdvRate, "/s");
      else btnRowNum(4, (long)(ago / 60u), "min ago", true, (long)btnAdvRate, "/s");
    } else btnRowSet(4, "---");
    if (btnEverPressed) { /* "91 last  12 s ago" */
      uint32_t ago = (now - btnLastPressMs) / 1000u;
      if (ago < 1000u) btnRowNum(5, (long)btnPressCount, "last", true, (long)ago, "s ago");
      else btnRowNum(5, (long)btnPressCount, "last", true, (long)(ago / 60u), "min ago");
    } else btnRowNum(5, (long)btnPressCount, "", false, 0, NULL);
  } else {
    for (uint8_t i = 1; i < BTN_ROWS; i++) btnRowSet(i, "---");
  }
  /* FORGET only clears NVS and local state, so it needs no radio and keeps its own rule. */
  if (btnPaired) lv_obj_clear_state(btnForget, LV_STATE_DISABLED);
  else lv_obj_add_state(btnForget, LV_STATE_DISABLED);
  /* v1.1.20-M9N-35 CHANGE 7 — PAIR stays live with the radio off (it switches it on first), so the
     only dead-end state is a stack that failed to initialise. */
  if (bleFailed) { lv_obj_add_state(btnPair, LV_STATE_DISABLED); lv_obj_add_state(btnRadio, LV_STATE_DISABLED); }
  else { lv_obj_clear_state(btnPair, LV_STATE_DISABLED); lv_obj_clear_state(btnRadio, LV_STATE_DISABLED); }
  btnStyleRefresh(false); /* v1.0.38-M9N-35 CHANGE 1 */
}
/* v1.1.20-M9N-35 CHANGE 4 — BLUETOOTH ON / OFF. Applied and saved on the tap, like btn_mode_cb;
   no CONFIRM, because the firmware reserves those for commits (GENERAL, ADJUST, THEME, FONT,
   CLOCK) and for actions that cannot be undone (F RESET, REBOOT, FORGET). Turning the radio off
   is undone by turning it on, and the hotspot toggle — which restarts the unit — has no confirm
   either. The tap is silent: no result pop-up. */
static void btn_radio_cb(lv_event_t *) {
  bleRadioOff = !bleRadioOff;
  prefs.putUChar("ble_off", bleRadioOff ? 1 : 0);
  if (bleRadioOff) {
    btnTripRelease();      /* a CO-DRIVER press in progress ends with the radio */
    btnLastValid = false;  /* the press edge detector needs v && !btnLastVal, so a stale pressed
                              value left behind by the teardown would swallow the first press
                              after the radio comes back */
    btnLastVal = 0;
  } else {
    bleFailed = false;     /* the ON tap is the retry: bleSetScan() latches bleFailed and never
                              clears it, so without this a transient init failure is permanent */
  }
  bleWanted();
  btnStyleRefresh(true);
  btnRowsRefresh(true);
}
static void open_button_cb(lv_event_t *) {
  childReady(&scr_button, buildButtonUI); /* v1.0.11-M9N-35 CHANGE 9 */
  for (uint8_t i = 0; i < BTN_ROWS; i++) uiCacheBtnRow[i][0] = '\0'; /* v1.0.38-M9N-35 — was 6 */
  lv_screen_load_anim(scr_button, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
  bleWanted();
  btnRowsRefresh(true);
}
static void back_button_cb(lv_event_t *) {
  if (btnLearning) btnLearning = false;
  btnPopHide();
  goBack(scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9 */
  bleWanted();
}
static void pair_cb(lv_event_t *) {
  if (bleFailed) { btnPopShowResult("BLE NOT AVAILABLE"); lv_obj_clear_flag(btnPopBackdrop, LV_OBJ_FLAG_HIDDEN); return; }
  /* v1.1.20-M9N-35 CHANGE 7 — with the radio off and nothing paired, every other control on the
     screen is dead; a PAIR tap is unambiguous intent, so it switches the radio on rather than
     opening a learning window that cannot hear anything. The toggle flips in the same refresh. */
  if (bleRadioOff) {
    bleRadioOff = false;
    prefs.putUChar("ble_off", 0);
    btnStyleRefresh(true);
  }
  btnCandN = 0;
  btnLearning = true;
  btnLearnEndMs = millis() + BTN_LEARN_MS;
  btnPopMode = 1;
  uiCacheBtnPop[0] = '\0';
  uiCacheBtnCount[0] = '\0';
  lv_label_set_text(btnPopTitle, "PAIR BUTTON");
  lv_label_set_text(btnPopMsg, "");
  lv_label_set_text(btnPopCount, "");
  lv_obj_set_x(btnPopCancel, 120);
  lv_obj_clear_flag(btnPopCancel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(btnPopConfirm, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(btnPopBackdrop, LV_OBJ_FLAG_HIDDEN);
  bleWanted();
}
static void forget_ask_cb(lv_event_t *) {
  if (!btnPaired) return;
  btnPopMode = 2;
  lv_label_set_text(btnPopTitle, "FORGET BUTTON");
  lv_label_set_text(btnPopMsg, "Unpair the hand button?\nThe 4.3\" wired button keeps working.");
  lv_label_set_text(btnPopCount, "");
  lv_obj_set_x(btnPopCancel, 12);
  lv_obj_clear_flag(btnPopCancel, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(btnPopConfirm, LV_OBJ_FLAG_HIDDEN);
  lv_obj_clear_flag(btnPopBackdrop, LV_OBJ_FLAG_HIDDEN);
}
static void btn_pop_cancel_cb(lv_event_t *) {
  btnLearning = false;
  btnPopHide();
  btnRowsRefresh(true);
}
static void btn_pop_forget_cb(lv_event_t *) {
  btnForgetNow();
  btnPopHide();
  btnRowsRefresh(true);
}
#ifdef ALTURA_SPEED_LINK
/* $ABTN,<count>*HH — hand-button press count; gpsTask only, after $AHDG. */
static void btnLinkSend() {
  char line[32];
  int n = snprintf(line, sizeof(line), "$ABTN,%lu*", (unsigned long)btnLinkCount); /* v1.0.40-M9N-35 CHANGE 1 — was btnPressCount */
  if (n <= 0 || n > (int)sizeof(line) - 5) return;
  uint8_t cs = 0;
  for (int i = 1; i < n - 1; i++) cs ^= (uint8_t)line[i];
  n += snprintf(line + n, sizeof(line) - (size_t)n, "%02X\r\n", cs);
  LINK_WRITE(line, n); /* v1.0.49-M9N-35 CHANGE 3 — was Serial.write() */
}
#endif

void clearOdo_cb(lv_event_t *e) {
#ifdef ALTURA_GPX_LOGGER
  gpxLoggerNewFile(); /* v1.0.48-M9N-35 CHANGE 1 — a TOTAL reset starts a new GPX file */
#endif
  rtcOdoInvalidate(); /* v1.0.36-M9N-35 CHANGE 1 — NVS gets the new value; RTC is rewritten next tick */
  crumbPush(ALT_CR_CLR_TOT, 0, 0); /* v1.0.36-M9N-35 CHANGE 2 */
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  rally.totalTrip = 0.0;
  lastSavedOdo = 0.0;                 /* v4.9.6 BUG FIX 5: moved inside mutex — identical race to
                                v4.9.1 BUG FIX 3 in confirm_freset_cb(). lastSavedOdo is a
                                double (8 bytes, non-atomic on Xtensa LX6); writing it outside
                                the mutex risked a torn read in gpsTask() on Core 0. */
  rally.rejectedSteps = 0;            /* v1.0.0-NeoGPS: reset with odo — session diagnostics */
  rally.sanityRejections = 0;         /* v1.0.0-NeoGPS: reset with odo — session diagnostics */
  rally.speedBoundRejections = 0;     /* v1.1.35-M9N-35 CHANGE 1 — reset with the other three */
  rally.lastLocFalse = 0;             /* v1.0.2-NeoGPS CHANGE 1 — reset blackout event counter with ODO */
  rally.avgSpeed = 0.0;               /* v1.0.10-NeoGPS CHANGE 2 — reset avg speed with total odo */
  rally.maxSpeed = 0.0;               /* v1.0.10-NeoGPS CHANGE 2 — reset max speed with total odo */
  rally.movingTimeMs = 0;             /* v1.0.81-NeoGPS BUG FIX 1 — reset moving time accumulator */
  rally.avgDistBase = 0.0;            /* v1.2.3-NeoGPS-35 BUG FIX 1 — avg baseline cleared with moving time */
  gpsHasFix = false;                  /* v1.0.29-NeoGPS BUG FIX 3 — reset first-fix flag so gpsTask re-enters
                           the !gpsHasFix block on next valid fix, re-seeding lastFixMs to
                           the post-clear epoch. gpsLastLoc intentionally not cleared — anchor is
                           preserved to avoid a spurious accumulation pulse on the very next tick. */
  xSemaphoreGive(dataMutex);
  cuCancelReq = true; /* v1.0.27-M9N-35 CHANGE 2 — no catch-up into a cleared TOTAL */
  prefs.putDouble("odo", 0.0);
  prefs.putDouble("avg_spd", 0.0); /* v1.0.86-NeoGPS CHANGE 1 — clear avg speed from NVS on CLR TOTAL */
  prefs.putDouble("max_spd", 0.0); /* v1.0.86-NeoGPS CHANGE 1 — clear max speed from NVS on CLR TOTAL */
}

void clearInt_cb(lv_event_t *e) {
  rtcOdoInvalidate(); /* v1.0.36-M9N-35 CHANGE 1 — NVS gets the new value; RTC is rewritten next tick */
#ifdef ALTURA_GPX_LOGGER
  gpxLoggerTripMark(); /* v1.0.64-M9N-35 CHANGE 6 — stage start / TC: break the track and mark the point */
  /* v1.3.1-35-M9N CHANGE 3 — a TRIP reset now also starts a new GPX file, as a TOTAL reset has since
     v1.0.48. In stage rally TOTAL accumulates across a leg of several stages and TRIP is zeroed at
     each stage start line to measure that stage, so TRIP is the per-stage boundary and TOTAL the
     per-leg one. Both are real file boundaries; cyd-gps, which shares this lazy-open design, wires
     its only new-track call to the trip reset for the same reason.

     The TRIP0 mark is kept, not replaced. Since v1.5.4 BUG FIX 3 gpxLoggerTripMark() only raises a
     request; gpsTask consumes it at the top of the next gpxLoggerFix() and sets trip_pending and
     seg_pending on gpxDec there, before gpx_decide() runs in that same call. So the mark now lands
     AFTER this new-file request rather than before it, which is still safe: the request touches only
     the pending buffers and the stem, never gpxDec. The flags survive the file change and the first
     point of the NEW file still carries GPX_F_TRIP0 and opens its first segment.

     Pressing both resets together is harmless. gpxNewFileReq is a latch, not a queue: two calls
     before the writer services it collapse into one, and two with a service pass between produce a
     second close of a file that lazy-open never created. */
  gpxLoggerNewFile();
#endif
  crumbPush(ALT_CR_CLR_TRIP, 0, 0); /* v1.0.36-M9N-35 CHANGE 2 */
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  rally.intervalTrip = 0.0;
  xSemaphoreGive(dataMutex);
  cuCancelReq = true; /* v1.0.27-M9N-35 CHANGE 2 — no catch-up into a cleared TRIP */
  prefs.putDouble("trip", 0.0); /* v1.0.84-NeoGPS CHANGE 1 — make CLR TRIP durable across power loss */
}

// toggleRecceMode_cb — tapping lblIntHdr or spanInt cycles display mode.
// TRIP     (intDisplayMode=0): intervalTrip as miles, 2 dp.
// RECCE    (intDisplayMode=1): intervalTrip as whole-number meters.
// RECCE10  (intDisplayMode=2): intervalTrip as meters rounded to nearest 10.
// Cycle: TRIP → RECCE → RECCE10 → TRIP.
// v1.0.74-NeoGPS CHANGE 10; v1.0.85-NeoGPS CHANGE 1 — extended to three-state.
/* v1.0.11-M9N-35 CHANGE 3 — interval header: TRIP, "RECCE yd" / "RECCE10 yd"
   (MI) or "RECCE m" / "RECCE10 m" (KM). */
static void intHdrRefresh() {
  const char *u = cfgRecUnit ? "m" : "yd"; /* v1.0.28-M9N-35 CHANGE 1 — was cfgDistUnit */
  if (intDisplayMode == INT_MODE_RECCE) lv_label_set_text_fmt(lblIntHdr, "RECCE %s", u);
  else if (intDisplayMode == INT_MODE_RECCE10) lv_label_set_text_fmt(lblIntHdr, "RECCE10 %s", u);
  else lv_label_set_text(lblIntHdr, "TRIP");
  if (spanOdoNum && spanIntNum) distPlace(true); /* v1.0.16-M9N-35 CHANGE 1 — the header's width and descender decide the number's font */
  if (lblClearInt) lv_label_set_text(lblClearInt, FA_UNDO_SYMBOL); /* v1.0.14-M9N-35 CHANGE 1 — was "RESET" */ /* v1.0.87-NeoGPS CHANGE 3 */
}

static void toggleRecceMode_cb(lv_event_t *) {
  intDisplayMode = (intDisplayMode + 1u) % 3u;  /* v1.0.85-NeoGPS CHANGE 1 */
  intHdrRefresh(); /* v1.0.11-M9N-35 CHANGE 3 — was three lv_label_set_text branches */
  uiCacheIntMode = intDisplayMode + 1u;  /* mismatch forces spanInt refresh on next tick */
}

// HOLD blink timer callback — fires every 500 ms while display is frozen.
// Alternates btnHold between red and the current theme btn colour.
static void hold_blink_cb(lv_timer_t *tmr) {
  holdBlinkState = !holdBlinkState;
  if (holdBlinkState) {
    lv_obj_set_style_bg_color(btnHold, lv_color_hex(BLINK_RED), 0); /* v1.2.0-35-M9N CHANGE 1 — was the literal 0xFF2200 */
  } else {
    // Restore to current theme btn colour
    lv_obj_set_style_bg_color(btnHold, lv_color_hex(THEMES[themeIdx].btn), 0);
  }
}

// Helper — stops the blink timer and restores btnHold to the theme colour.
// Called from hold_cb (unfreeze), ui_update (auto-expire), confirm_freset_cb.
// v1.0.19-NeoGPS CHANGE 1: also clears LV_STATE_CHECKED so the checkable toggle
// state stays in sync when the unfreeze is triggered programmatically (e.g. the
// 60 s auto-expire path in ui_update) rather than by a user tap.
static void stopHoldBlink() {
  if (holdBlinkTimer) {
    lv_timer_del(holdBlinkTimer);
    holdBlinkTimer = nullptr;
  }
  holdBlinkState = false;
  lv_obj_set_style_bg_color(btnHold, lv_color_hex(THEMES[themeIdx].btn), 0);
  lv_obj_clear_state(btnHold, LV_STATE_CHECKED); /* v1.0.19-NeoGPS CHANGE 1 */
}

/* ============================================================================
   v1.2.0-35-M9N CHANGE 2 — StageTrigger presentation and state transitions.
   Everything here runs on the LVGL task only. ============================= */

/* MM:SS.S. Clamped at 99:59.9 rather than rolled over: a stage time that has run past
   99 minutes is wrong, and a wrapped display that silently reads 00:0x would be worse
   than one that visibly pegs. */
static void stFmtElapsed(char *b, size_t n, uint32_t ms) {
  uint32_t t = ms / 100u;
  uint32_t tenths = t % 10u, secs = (t / 10u) % 60u, mins = t / 600u;
  if (mins > 99u) { mins = 99u; secs = 59u; tenths = 9u; }
  snprintf(b, n, "%02lu:%02lu.%lu", (unsigned long)mins, (unsigned long)secs, (unsigned long)tenths);
}

/* Pill styling per state. The pill carries border_width 0 normally, so the border is free
   to use as the mode indicator and costs no layout. Colours come from the active theme so
   contrast holds across all of them; only the paused flash uses a fixed red, the same one
   HOLD uses. */
static void stApplyPillStyle() {
  const Theme &t = THEMES[themeIdx];
  switch (stMode) {
    case ST_IDLE:    lv_obj_set_style_border_width(lblClock, 2, 0);
                     lv_obj_set_style_border_color(lblClock, lv_color_hex(t.btn), 0); break;
    case ST_ARMED:   lv_obj_set_style_border_width(lblClock, 3, 0);
                     lv_obj_set_style_border_color(lblClock, lv_color_hex(t.gps), 0); break;
    case ST_RUNNING: lv_obj_set_style_border_width(lblClock, 3, 0);
                     lv_obj_set_style_border_color(lblClock, lv_color_hex(t.fg), 0); break;
    case ST_PAUSED:  lv_obj_set_style_border_width(lblClock, 3, 0);
                     lv_obj_set_style_border_color(lblClock,
                       lv_color_hex(stBlinkState ? BLINK_RED : t.fg), 0); break;
    default:         lv_obj_set_style_border_width(lblClock, 0, 0); break; /* ST_OFF */
  }
}

/* The pill text for whatever state we are in. ST_OFF is not handled here: the normal clock
   text is written by ui_update() as it always was. */
static void stRenderText() {
  char b[12];
  switch (stMode) {
    /* v1.3.1-35-M9N CHANGE 2 — ARMED and IDLE swapped their displays. The dedicated rally timers all
       sit at ZERO while armed and auto-start from there: on a Brantz, Auto Start fires "only if the
       stopwatch is at zero", so zero IS the armed state; a Monit clears the counters and arms in one
       act. Altura has a state those units do not — IDLE, added so leaving a finish control does not
       time the transit — so the placeholder moves there, where "nothing staged" is what it means.
       Zero now reads as ready to count, matching the convention, and the two stay distinguishable. */
    case ST_IDLE:    lv_label_set_text(lblClock, "--:--.-"); break;
    case ST_ARMED:   lv_label_set_text(lblClock, "00:00.0"); break;
    case ST_RUNNING: stFmtElapsed(b, sizeof b, (uint32_t)(millis() - stStartMs));
                     lv_label_set_text(lblClock, b); break;
    case ST_PAUSED:  stFmtElapsed(b, sizeof b, stElapsedMs);
                     lv_label_set_text(lblClock, b); break;
    default: break;
  }
}

static void st_blink_cb(lv_timer_t *tmr) {
  stBlinkState = !stBlinkState;
  stApplyPillStyle();
}
static void stStopBlink() {
  if (stBlinkTimer) { lv_timer_del(stBlinkTimer); stBlinkTimer = nullptr; }
  stBlinkState = false;
}
/* v1.2.0-35-M9N CHANGE 2 — the paused flash deliberately drives the pill BORDER, where HOLD
   drives btnHold's background; the period and the red are shared (BLINK_PERIOD_MS, BLINK_RED)
   so the two read as the same behaviour on different targets. */
static void stStartBlink() {
  if (!stBlinkTimer) stBlinkTimer = lv_timer_create(st_blink_cb, BLINK_PERIOD_MS, NULL);
}

static void st_tick_cb(lv_timer_t *tmr) {
  /* v1.5.4-35-M9N BUG FIX 1 — ... and not while HOLD is on. v1.2.0 CHANGE 2 decided that the pill
     freezes with the rest of the display and the stopwatch keeps counting underneath, and that is
     what the changelog says, but this timer repainted the pill every 100 ms regardless, so a running
     stopwatch was the one field HOLD did not freeze. The elapsed was always right; only the freeze
     was missing. hold_cb() repaints once on release. */
  if (stMode == ST_RUNNING && !holdDisplay) stRenderText();
}

/* Enter a state and bring the pill fully into line with it. */
static void stSetMode(uint8_t m) {
  /* v1.5.4-35-M9N BUG FIX 2 — the mode word and its guard move together, so gpsTask cannot latch
     ARMED -> RUNNING between them. The lv_* work stays outside the section. */
  portENTER_CRITICAL(&stMux);
  stMode = m;
  if (m == ST_ARMED) stSeenStopped = false; /* CHANGE 3: must see a stop before it may fire */
  portEXIT_CRITICAL(&stMux);
  if (m != ST_PAUSED) stStopBlink(); else stStartBlink();
  stApplyPillStyle();
  stRenderText();
}

/* 2 s hold: in from the clock, or out from anywhere in StageTrigger. */
static void clock_pill_hold_cb(lv_event_t *e) {
  if (stMode == ST_OFF) {
    stStartMs = millis(); stElapsedMs = 0;
    stSetMode(ST_ARMED);
  } else {
    stSetMode(ST_OFF);
    /* v1.2.0-35-M9N CHANGE 2 — write the clock back immediately. ui_update() skips lblClock
       entirely while holdDisplay is set, so without this an exit taken during HOLD would leave
       the stopwatch value frozen on the pill until HOLD was released. */
    lv_label_set_text(lblClock, uiCacheTimeStr[0] ? uiCacheTimeStr : "--:--:--");
  }
}

/* Instant tap. ARMED is deliberately inert: at a start line a brush of the pill must not be
   able to start or disturb the stage clock. */
static void clock_pill_tap_cb(lv_event_t *e) {
  switch (stMode) {
    case ST_RUNNING: stElapsedMs = (uint32_t)(millis() - stStartMs); stSetMode(ST_PAUSED);
#if defined(ALTURA_GPX_LOGGER) && !defined(ALTURA_SIM)
      /* v1.5.5-35-M9N CHANGE 1 — the tap at the flying finish goes into the GPX file with the
         elapsed time now frozen on the pill, so the page shows the co-driver's own figure. Only
         this transition: the 2 s hold out to the clock abandons the run and writes nothing. */
      gpxLoggerSwPause(stElapsedMs);
#endif
      break;
    case ST_PAUSED:  stElapsedMs = 0; stSetMode(ST_IDLE); break;
    case ST_IDLE:    stStartMs = millis(); stElapsedMs = 0; stSetMode(ST_ARMED); break;
    default: break; /* ST_OFF and ST_ARMED: nothing */
  }
}

// GPS fix LED blink callback — fires every 800 ms while GPS is acquiring.
// Toggles ledGps between amber and muted grey. lv_led_off never called. (v1.0.15)
// Period changed 500 → 800 ms; colour changed green → amber. (v1.0.24-NeoGPS CHANGE 4)
static void gps_blink_cb(lv_timer_t *tmr) { /* v1.0.11-NeoGPS CHANGE 1 */
  gpsBlinkState = !gpsBlinkState;
  if (gpsBlinkState) {
    lv_led_on(ledGps);
    lv_led_set_color(ledGps, lv_color_hex(0x888899));
  } else {
    lv_led_on(ledGps);
    lv_led_set_color(ledGps, lv_color_hex(0xCC8800));
  }
}

// Helper — deletes the GPS blink timer and resets blink state.
// After this call gpsBlinkTimer = nullptr, gpsBlinkPeriod = 0, gpsBlinkState = false.
static void stopGpsBlink() { /* v1.0.11-NeoGPS CHANGE 1 */
  if (gpsBlinkTimer) {
    lv_timer_del(gpsBlinkTimer);
    gpsBlinkTimer = nullptr;
  }
  gpsBlinkState = false;
  gpsBlinkPeriod = 0;
}

// SATS LED blink callback — fires at satsBlinkPeriod ms.
// Toggles ledSats between satsBlinkCol and muted grey. lv_led_off never called. (v1.0.15)
// satsBlinkCol set by ui_update() before starting timer; supports both NA-red (v1.0.24)
// and 2D-amber bands from the same callback. (v1.0.24-NeoGPS CHANGE 3)
static void sats_blink_cb(lv_timer_t *tmr) { /* v1.0.11-NeoGPS CHANGE 2 */
  satsBlinkState = !satsBlinkState;
  if (satsBlinkState) {
    lv_led_on(ledSats);
    lv_led_set_color(ledSats, lv_color_hex(0x888899));
  } else {
    lv_led_on(ledSats);
    lv_led_set_color(ledSats, lv_color_hex(satsBlinkCol));
  }
}

// Helper — deletes the SATS blink timer and resets blink state.
// After this call satsBlinkTimer = nullptr, satsBlinkPeriod = 0, satsBlinkState = false.
static void stopSatsBlink() { /* v1.0.11-NeoGPS CHANGE 2 */
  if (satsBlinkTimer) {
    lv_timer_del(satsBlinkTimer);
    satsBlinkTimer = nullptr;
  }
  satsBlinkState = false;
  satsBlinkPeriod = 0;
}

// HDOP LED blink callback — fires at hdopBlinkPeriod ms while HDOP is amber or red.
// Toggles ledHdop between semantic colour and muted grey. lv_led_off never called. (v1.0.15)
// hdopBlinkCol holds the semantic colour for the current band, set by ui_update().
static void hdop_blink_cb(lv_timer_t *tmr) { /* v1.0.11-NeoGPS CHANGE 3 */
  hdopBlinkState = !hdopBlinkState;
  if (hdopBlinkState) {
    lv_led_on(ledHdop);
    lv_led_set_color(ledHdop, lv_color_hex(0x888899));
  } else {
    lv_led_on(ledHdop);
    lv_led_set_color(ledHdop, lv_color_hex(hdopBlinkCol));
  }
}

// Helper — deletes the HDOP blink timer and resets blink state.
// After this call hdopBlinkTimer = nullptr, hdopBlinkPeriod = 0, hdopBlinkState = false.
static void stopHdopBlink() { /* v1.0.11-NeoGPS CHANGE 3 */
  if (hdopBlinkTimer) {
    lv_timer_del(hdopBlinkTimer);
    hdopBlinkTimer = nullptr;
  }
  hdopBlinkState = false;
  hdopBlinkPeriod = 0;
}

void hold_cb(lv_event_t *e) {
  holdDisplay = !holdDisplay;
  /* v1.1.7-M9N-35 BUG FIX 1 — void any pending catch-up on BOTH transitions. v1.1.6 tested
     holdDisplay where the catch-up fires, not where it was armed, so a blackout that began during
     a hold and was regained after RES passed the test and handed the held miles back. Cancelling
     on engage drops a catch-up armed before the hold; cancelling on release drops one armed during
     it. Any blackout straddling a HOLD edge is therefore dropped whole — the same trade LOST FIX
     FREEZE already makes, and the same idiom as CLR TOTAL, CLR TRIP, ADJUST CONFIRM and F RESET. */
  cuCancelReq = true;
  if (holdDisplay) {
    lv_label_set_text(lblHold, LV_SYMBOL_PLAY " RES");
    // Start blink — 500 ms period, repeating
    holdBlinkState = false;
    holdBlinkTimer = lv_timer_create(hold_blink_cb, BLINK_PERIOD_MS, NULL); /* v1.2.0-35-M9N CHANGE 1 — was the literal 500 */
  } else {
    lv_label_set_text(lblHold, LV_SYMBOL_PAUSE " HOLD");
    stopHoldBlink();
    /* v1.5.4-35-M9N BUG FIX 1 — the pill was frozen while held, so bring it back to the live value
       at once. ui_update() does this for the clock, but it skips lblClock entirely whenever
       StageTrigger owns the pill. */
    if (stMode != ST_OFF) stRenderText();
  }
}

// --- Screen navigation ---
void menu_cb(lv_event_t *e) {
  lv_screen_load_anim(scr_menu, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}

void back_to_main_cb(lv_event_t *e) {
  lv_screen_load_anim(scr_main, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS, 0, false);
}

void open_gps_cb(lv_event_t *e) {
  childReady(&scr_gps, buildGpsUI); /* v1.0.11-M9N-35 CHANGE 9 */
  lv_screen_load_anim(scr_gps, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}

/* v1.0.11-M9N-35 CHANGE 6 — clock offset staging (was setRallyAdjLabel / UTC ±).
   SET is dirty when the staged offset differs. ▲ / ▼ step hours, minutes or
   seconds; the offset wraps inside -43200 ... 43199. */
static bool clockDirty() {
  return pendingClkOff != clkOffSec;
}
static int32_t clkWrap(int32_t v) {
  v = ((v - CLK_OFF_MIN_S) % 86400 + 86400) % 86400 + CLK_OFF_MIN_S;
  return v;
}
static void clkStep(int32_t d) {
  pendingClkOff = clkWrap(pendingClkOff + d);
  uiCacheSecond = 0xFF; /* lblClockSeg[] previews the staged offset on the next tick */
  uiCacheTimeStr[0] = '\0';
  updateConfirmBtnDirty(btnClockConfirm, clockDirty());
}
static void clkHourUp() { clkStep(3600); }
static void clkHourDown() { clkStep(-3600); }
static void clkMinUp() { clkStep(60); }
static void clkMinDown() { clkStep(-60); }
static void clkSecUp() { clkStep(1); }
static void clkSecDown() { clkStep(-1); }

void open_clock_cb(lv_event_t *e) {
  childReady(&scr_clock, buildClockUI);          /* v1.0.11-M9N-35 CHANGE 9 */
  pendingClkOff = clkOffSec;                     /* v1.0.11-M9N-35 CHANGE 6 — stage from the committed value */
  updateConfirmBtnDirty(btnClockConfirm, false); /* v1.0.58-NeoGPS — clean on open */
  uiCacheSecond = 0xFF;                          /* v1.2.2-NeoGPS-35 CHANGE 3 — force lblClockSeg[] refresh on the next tick */
  uiCacheTimeStr[0] = '\0';
  lv_screen_load_anim(scr_clock, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}

/* v1.0.11-M9N-35 CHANGE 1 — DISPLAY screen navigation; THEME and FONT return here. */
void open_display_cb(lv_event_t *e) {
  childReady(&scr_display, buildDisplayUI); /* v1.0.11-M9N-35 CHANGE 9 */
  lv_screen_load_anim(scr_display, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}
void back_to_display_cb(lv_event_t *e) {
  goBack(scr_display, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9 */
}

/* v1.0.11-M9N-35 CHANGE 2 — GENERAL screen navigation. */
void open_general_cb(lv_event_t *e) {
  childReady(&scr_general, buildGeneralUI); /* v1.0.11-M9N-35 CHANGE 9 */
  pendShowSpeed = cfgShowSpeed;
  pendSpdUnit = cfgSpdUnit;
  pendDistUnit = cfgDistUnit;
  pendHoldTot = cfgHoldTot;
  pendHoldTrip = cfgHoldTrip;
  pendMinSpdMph = cfgMinSpdMph; /* v1.0.27-M9N-35 CHANGE 1 */
  pendRecUnit = cfgRecUnit;      /* v1.0.28-M9N-35 CHANGE 1 */
  pendLostFix = cfgLostFix;      /* v1.0.27-M9N-35 CHANGE 2 */
  genRefresh();
  lv_screen_load_anim(scr_general, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}
void confirm_general_cb(lv_event_t *e) {
  crumbPush(ALT_CR_GEN_OK, 0, 0); /* v1.0.36-M9N-35 CHANGE 2 */
  cfgShowSpeed = pendShowSpeed;
  cfgSpdUnit = pendSpdUnit;
#ifdef ALTURA_GPX_LOGGER
  gpxAccelSetUnit(cfgSpdUnit != 0); /* v1.0.49-M9N-35 CHANGE 1 */
#endif
  cfgDistUnit = pendDistUnit;
  cfgRecUnit = pendRecUnit; /* v1.0.28-M9N-35 CHANGE 1 */
  prefs.putUChar("rec_unit", cfgRecUnit);
  odoFold(); /* v1.0.26-M9N-35 BUG FIX 1 — TOTAL / TRIP into the new unit's range */
  cfgHoldTot = pendHoldTot;
  cfgHoldTrip = pendHoldTrip;
  cfgMinSpdMph = pendMinSpdMph; /* v1.0.27-M9N-35 CHANGE 1 */
  cfgLostFix = pendLostFix;     /* v1.0.27-M9N-35 CHANGE 2 */
  if (!cfgLostFix) cuCancelReq = true; /* FREEZE: drop a pending catch-up */
  prefs.putFloat("min_spd", cfgMinSpdMph);
  prefs.putUChar("lost_fix", cfgLostFix);
  prefs.putUChar("show_spd", cfgShowSpeed ? 1 : 0);
  prefs.putUChar("spd_unit", cfgSpdUnit);
  prefs.putUChar("dist_unit", cfgDistUnit);
  prefs.putUChar("hold_tot", cfgHoldTot);
  prefs.putUChar("hold_trip", cfgHoldTrip);
  layoutMain();
  intHdrRefresh();
  uiCacheSpeedViewIdx = -1; /* unit label */
  uiCacheSpeed = -1;
  uiCacheOdo[0] = '\0';
  uiCacheInt[0] = '\0';
  goBack(scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9 */
}
void back_general_cb(lv_event_t *e) {
  goBack(scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9 */
}

void back_to_menu_cb(lv_event_t *e) {
  goBack(scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9 — GPS and DISPLAY BACK */
}

/* v1.0.29-M9N-35 CHANGE 1 — page bar at the bottom of THEME and GENERAL: < n / N >.
   The arrow at an end is dimmed (40 % background and text). */
#define PAGER_Y 274 /* 320 - 46 */
static void pagerDim(lv_obj_t *btn, bool dim) {
  lv_obj_set_style_bg_opa(btn, dim ? LV_OPA_40 : LV_OPA_COVER, 0);
  lv_obj_t *l = lv_obj_get_child(btn, 0);
  if (l) lv_obj_set_style_text_opa(l, dim ? LV_OPA_40 : LV_OPA_COVER, 0);
}
static void pagerSet(lv_obj_t *prev, lv_obj_t *next, lv_obj_t *lbl, uint8_t p, uint8_t pages) {
  pagerDim(prev, p == 0);
  pagerDim(next, p + 1 >= pages);
  char t[12];
  snprintf(t, sizeof(t), "%u / %u", (unsigned)(p + 1), (unsigned)pages);
  lv_label_set_text(lbl, t);
}
static lv_obj_t *makePager(lv_obj_t *scr, lv_event_cb_t prevCb, lv_event_cb_t nextCb,
                           lv_obj_t **prev, lv_obj_t **next) {
  *prev = makeBtn(scr, 15, PAGER_Y, 110, 40, prevCb);
  lv_obj_t *lp = makeBtnLabel(*prev);
  lv_label_set_text(lp, LV_SYMBOL_LEFT);
  lv_obj_set_style_text_font(lp, &lv_font_montserrat_24, 0);
  *next = makeBtn(scr, 355, PAGER_Y, 110, 40, nextCb);
  lv_obj_t *ln = makeBtnLabel(*next);
  lv_label_set_text(ln, LV_SYMBOL_RIGHT);
  lv_obj_set_style_text_font(ln, &lv_font_montserrat_24, 0);
  lv_obj_t *l = lv_label_create(scr);
  lv_obj_set_width(l, 200);
  lv_obj_set_pos(l, 140, PAGER_Y + 9);
  lv_obj_set_style_text_font(l, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  return l;
}
#define THEME_PAGES ((uint8_t)((NUM_THEMES + 8) / 9)) /* 9 tiles a page */
/* Show page p of THEME. v1.1.32-M9N-35 CHANGE 1 — the page's tiles are built here and the
   previous page's are deleted; was: all NUM_THEMES tiles existed at once and this hid the ones
   off the page. Nine tiles of six objects each instead of eighteen. */
static void themeShowPage(uint8_t p) {
  if (p >= THEME_PAGES) p = (uint8_t)(THEME_PAGES - 1);
  bool rebuild = (p != themePg) || lv_obj_get_child_count(themeList) == 0; /* a freshly built screen has none */
  themePg = p;
  if (rebuild) themeBuildTiles(p);
  picker_highlight_row(themeList, pendingThemeIdx); /* the new tiles start unmarked */
  pagerSet(btnThemePrev, btnThemeNext, lblThemePage, p, THEME_PAGES);
}
static void theme_prev_cb(lv_event_t *e) {
  if (themePg > 0) themeShowPage((uint8_t)(themePg - 1));
}
static void theme_next_cb(lv_event_t *e) {
  if (themePg + 1 < THEME_PAGES) themeShowPage((uint8_t)(themePg + 1));
}
/* Show page p (0 or 1) of GENERAL. */
static void genShowPage(uint8_t p) {
  if (p > 1) p = 1;
  genPgIdx = p;
  for (uint8_t i = 0; i < 2; i++) {
    if (i == p) lv_obj_clear_flag(genPg[i], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(genPg[i], LV_OBJ_FLAG_HIDDEN);
  }
  pagerSet(btnGenPrev, btnGenNext, lblGenPage, p, 2);
}
static void gen_prev_cb(lv_event_t *e) {
  if (genPgIdx > 0) genShowPage((uint8_t)(genPgIdx - 1));
}
static void gen_next_cb(lv_event_t *e) {
  if (genPgIdx < 1) genShowPage((uint8_t)(genPgIdx + 1));
}

static void picker_highlight_row(lv_obj_t *list, uint8_t selectedIdx) {
  uint32_t rowBg = THEMES[themeIdx].bg;
  uint32_t rowFg = THEMES[themeIdx].fg; /* v1.0.21-M9N-35 BUG FIX 2 */
  uint32_t childCount = lv_obj_get_child_count(list);
  for (uint32_t ci = 0; ci < childCount; ci++) {
    lv_obj_t *child = lv_obj_get_child(list, (int32_t)ci);
    bool sel = (ci == (uint32_t)selectedIdx);
    if (scr_theme && list == themeList) { /* v1.0.30-M9N-35 BUG FIX 1 — was list == themeList (stale after THEME was freed) */
      /* v1.1.32-M9N-35 CHANGE 1 — only the current page's tiles exist, so the child index is no
         longer the theme index; the tile carries its own index in user_data. */
      sel = ((uint8_t)(uintptr_t)lv_obj_get_user_data(child) == selectedIdx);
      /* v1.0.29-M9N-35 CHANGE 1 — THEME tile keeps its own colours; border in the current text
         colour; the picked one gets a 3 px outline and its check mark (last child). */
      lv_obj_set_style_border_color(child, lv_color_hex(rowFg), 0);
      lv_obj_set_style_outline_color(child, lv_color_hex(rowFg), 0);
      lv_obj_set_style_outline_width(child, sel ? 3 : 0, 0);
      lv_obj_t *ok = lv_obj_get_child(child, -1);
      if (ok) {
        if (sel) lv_obj_clear_flag(ok, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(ok, LV_OBJ_FLAG_HIDDEN);
      }
      continue;
    }
    /* v1.0.21-M9N-35 BUG FIX 2 — selected inverted: background = text colour, text =
       background colour. v1.0.29-M9N-35 CHANGE 1 — FONT tile: border in the text colour; both
       labels (sample and name) recoloured (was the row's one label). */
    lv_obj_set_style_bg_color(child, lv_color_hex(sel ? rowFg : rowBg), 0);
    lv_obj_set_style_border_color(child, lv_color_hex(rowFg), 0);
    uint32_t kids = lv_obj_get_child_count(child);
    for (uint32_t k = 0; k < kids; k++) lv_obj_set_style_text_color(lv_obj_get_child(child, (int32_t)k), lv_color_hex(sel ? rowBg : rowFg), 0);
  }
}

// Opens the theme picker screen; sets pendingThemeIdx to the current theme.
void open_theme_cb(lv_event_t *e) {
  pendingThemeIdx = themeIdx;
  childReady(&scr_theme, buildThemeUI); /* v1.0.11-M9N-35 CHANGE 9 */
  picker_highlight_row(themeList, pendingThemeIdx); /* pre-highlight active theme */
  themeShowPage((uint8_t)(pendingThemeIdx / 9));    /* v1.0.29-M9N-35 CHANGE 1 — page of the current theme */
  updateConfirmBtnDirty(btnThemeConfirm, false);    /* v1.0.58-NeoGPS — clean on open */
  lv_screen_load_anim(scr_theme, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}

// Commits the pending theme: saves to NVS, applies to all screens, updates tile label.
void confirm_theme_cb(lv_event_t *e) {
  crumbPush(ALT_CR_THEME_OK, pendingThemeIdx, 0); /* v1.0.36-M9N-35 CHANGE 2 */
  themeIdx = pendingThemeIdx;
  prefs.putUChar("theme", themeIdx);
  lv_label_set_text(lblThemeName, THEME_NAMES[themeIdx]);
  applyTheme();
  goBack(scr_display, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9; v1.0.11-M9N-35 CHANGE 1 — was scr_menu */
}

// Discards the pending selection and returns to the menu.
void back_theme_cb(lv_event_t *e) {
  pendingThemeIdx = themeIdx; /* reset staged selection */
  goBack(scr_display, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9; v1.0.11-M9N-35 CHANGE 1 — was scr_menu */
}

// Opens font picker screen; stages pendingFontIdx to current font.
void open_font_cb(lv_event_t *e) {
  pendingFontIdx = fontIdx;
  childReady(&scr_font, buildFontUI); /* v1.0.11-M9N-35 CHANGE 9 */
  picker_highlight_row(fontList, pendingFontIdx); /* pre-highlight active font */
  updateConfirmBtnDirty(btnFontConfirm, false);   /* v1.0.58-NeoGPS — clean on open */
  lv_screen_load_anim(scr_font, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}

// Commits the pending font: saves to NVS, applies to all screens, updates tile label.
void confirm_font_cb(lv_event_t *e) {
  crumbPush(ALT_CR_FONT_OK, pendingFontIdx, 0); /* v1.0.36-M9N-35 CHANGE 2 */
  fontIdx = pendingFontIdx;
  prefs.putUChar("font_idx", fontIdx);
  lv_label_set_text(lblFontName, FONT_NAMES[fontIdx]);
  applyFont();
  goBack(scr_display, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9; v1.0.11-M9N-35 CHANGE 1 — was scr_menu */
}

// Discards the pending font selection and returns to the menu.
void back_font_cb(lv_event_t *e) {
  pendingFontIdx = fontIdx;
  goBack(scr_display, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9; v1.0.11-M9N-35 CHANGE 1 — was scr_menu */
}

// Opens the factory reset confirmation screen.
void open_freset_cb(lv_event_t *e) {
  childReady(&scr_freset, buildFResetUI); /* v1.0.11-M9N-35 CHANGE 9 */
  lv_label_set_text(lblFresetStatus, "");
  lv_screen_load_anim(scr_freset, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}

// Cancels factory reset and returns to menu.
void cancel_freset_cb(lv_event_t *e) {
  goBack(scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9 */
}

/* v1.3.7-NeoGPS-35 CHANGE 1 — REBOOT countdown state (LVGL context only). */
#define REBOOT_COUNTDOWN_S 5
static lv_timer_t *rebootTimer = NULL; /* non-NULL while counting down */
static int8_t rebootCountdown = 0;     /* seconds left */

/* v1.1.22-M9N-35 CHANGE 1 — painted immediately before every ESP.restart().
   The ILI9488 holds the last image written to it and nothing refreshes it from the MCU, so from
   the moment the restart fires until buildSplashUI() runs the user is looking at a frozen
   screenshot of whatever happened to be on screen. Filmed 2026-12-11: the reboot countdown
   stopped at "REBOOTING IN 1" and sat there, and the GPX LOG screen sat on "Restarting to turn
   the hotspot off...", in both cases for the whole of boot. The shield makes that frozen frame
   a deliberate message instead of a stale one. It goes on lv_layer_top() so it covers whatever
   screen is loaded without disturbing it, and lv_refr_now() forces it out before the restart. */
#define LOON_W 109
#define LOON_H 37
/* v1.1.24-M9N-35 CHANGE 1 — 2500, was 1200. 589 px of travel (480 screen + 109 of loon) is 90.7 mm
   of glass at 0.154 mm/px, so 1200 ms was 76 mm/s and the crossing was over in a second. 2500 ms
   is 36 mm/s with the loon on screen for about two of them. The whole of it is added to every
   restart, which is the point: it is the only part of the wait that shows the unit is alive. */
#define LOON_TRAVEL_MS 2500u
static void altRestartShield(const char *sub) {
  const Theme &t = THEMES[themeIdx];
  lv_obj_t *sh = lv_obj_create(lv_layer_top());
  lv_obj_set_size(sh, 480, 320);
  lv_obj_set_pos(sh, 0, 0);
  lv_obj_set_style_bg_color(sh, lv_color_hex(t.bg), 0);
  lv_obj_set_style_bg_opa(sh, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(sh, 0, 0);
  lv_obj_set_style_radius(sh, 0, 0);
  lv_obj_set_style_pad_all(sh, 0, 0);
  lv_obj_clear_flag(sh, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *lt = lv_label_create(sh);
  lv_label_set_text(lt, "RESTARTING");
  lv_obj_set_size(lt, 440, 40);
  lv_obj_set_pos(lt, 20, 124);
  lv_obj_set_style_text_font(lt, &lv_font_montserrat_32, 0);
  lv_obj_set_style_text_color(lt, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_align(lt, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t *ls = lv_label_create(sh);
  lv_label_set_text(ls, sub);
  lv_obj_set_size(ls, 440, 26);
  lv_obj_set_pos(ls, 20, 174);
  lv_obj_set_style_text_font(ls, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_color(ls, lv_color_hex(t.gps), 0);
  lv_obj_set_style_text_align(ls, LV_TEXT_ALIGN_CENTER, 0);
  /* v1.1.23-M9N-35 CHANGE 1 — the loon crosses once, left to right, and leaves the screen; the
     restart follows. Three things decided its shape:
       1. It must FINISH before the restart. ESP.restart() freezes whatever is on the glass for
          the whole of boot, and a loon stopped in mid-flight would read as a hang — worse than
          the still screen this replaced. It exits right and the frozen frame is clean again.
       2. lv_refr_now(), not lv_anim. This runs inside an LVGL timer callback (reboot_tick_cb),
          where re-entering lv_timer_handler() is not safe; lv_refr_now() is what the rest of
          this file already calls from callbacks, and the position is set by hand anyway.
       3. x comes from millis(), not from a frame counter, so the crossing takes the same
          LOON_TRAVEL_MS whatever the redraw rate turns out to be.
     Flash cost is the animation code only: the bitmap is the splash's, 109 x 37 ARGB8888,
     16,132 B, already linked. Drawn at native size — the splash scales it 1.5x, which would
     make every frame's redraw area 2.25x larger for no gain here. */
  static const lv_img_dsc_t loon_dsc = {
    .header = { .cf = LV_COLOR_FORMAT_ARGB8888, .w = LOON_W, .h = LOON_H },
    .data_size = LOON_W * LOON_H * 4,
    .data = loon_argb8888,
  };
  lv_obj_t *loon = lv_img_create(sh);
  lv_img_set_src(loon, &loon_dsc);
  lv_obj_set_pos(loon, -LOON_W, 226);
  lv_refr_now(NULL); /* the shield itself, before the first step */
  uint32_t t0 = millis(), el, frames = 0;
  while ((el = millis() - t0) < LOON_TRAVEL_MS) {
    lv_obj_set_x(loon, (int32_t)(-LOON_W + (int32_t)(((uint64_t)(480 + LOON_W) * el) / LOON_TRAVEL_MS)));
    lv_refr_now(NULL); /* moving the object invalidates the old and new rects only */
    frames++;
  }
  lv_obj_set_x(loon, 480); /* at rest off the right edge: the restart freezes a clean panel */
  lv_refr_now(NULL);
  /* v1.1.24-M9N-35 CHANGE 2 — what the crossing actually achieved. The step is set from millis(),
     so the duration is right whatever the redraw rate; this says whether it LOOKS smooth. Under
     about 20 fps the loon is jumping more than 12 px a frame and no change to LOON_TRAVEL_MS will
     fix that — the answer would be fewer invalidated pixels, not a longer crossing. Flushed here
     because reboot_tick_cb() restarts on the next line and would lose the line otherwise. */
  { uint32_t ms = millis() - t0;
    Serial.printf("[SHIELD] loon %lu frames in %lu ms = %.1f fps, %.1f px/frame\n",
                  (unsigned long)frames, (unsigned long)ms,
                  ms ? (float)frames * 1000.0f / (float)ms : 0.0f,
                  frames ? (float)(480 + LOON_W) / (float)frames : 0.0f);
    Serial.flush(); }
}
#ifdef ALTURA_GPX_LOGGER
/* v1.1.22-M9N-35 CHANGE 1 — the same shield for the hotspot-off restart, which lives in
   gpx_logger.cpp. Declared in gpx_logger.h beside gpxBleOff() / gpxCrashPrint(). */
void gpxRestartShield(void) { altRestartShield("Turning the hotspot off"); }
#endif

/* v1.3.7-NeoGPS-35 CHANGE 1 — stop a running countdown.
   v1.3.9-NeoGPS-35 CHANGE 1 — the countdown text is in the pop-up, which the
   callers close; was: also cleared lblFresetStatus. */
static void stopRebootCountdown() {
  if (rebootTimer) {
    lv_timer_del(rebootTimer);
    rebootTimer = NULL;
  }
}

/* v1.3.7-NeoGPS-35 CHANGE 1 — one tick per second; restarts at 0.
   v1.3.9-NeoGPS-35 CHANGE 1 — text in the pop-up (was lblFresetStatus). */
static void reboot_tick_cb(lv_timer_t *t) {
  (void)t;
  rebootCountdown--;
  /* v1.1.22-M9N-35 CHANGE 2 — the text was written after the restart check, so at zero the call
     to ESP.restart() happened first and "REBOOTING IN 1" stayed on the glass for the whole boot.
     The countdown now only writes while it is still counting, and zero paints the shield. */
  if (rebootCountdown > 0) {
    lv_label_set_text_fmt(frPopMsg, "REBOOTING IN %d", (int)rebootCountdown);
    return;
  }
  altRestartShield("");
  ESP.restart();
}

/* v1.3.9-NeoGPS-35 CHANGE 1 — confirmation pop-up modes. */
#define POP_RESET  1
#define POP_REBOOT 2
#define POP_REPLACE 3 /* v1.5.0-35-M9N CHANGE 2 — REPLACE BATTERY (USAGE screen) */
static uint8_t frPopMode = 0; /* v1.5.0-35-M9N CHANGE 2 — which question the pop-up is asking; read by confirm_freset_cb() */
static void usageReplace();   /* v1.5.0-35-M9N CHANGE 2 — defined with the USAGE ledger */

/* v1.3.9-NeoGPS-35 CHANGE 1 — open the pop-up for F RESET or REBOOT. */
static void showFresetPopup(uint8_t mode) {
  frPopMode = mode; /* v1.5.0-35-M9N CHANGE 2 */
  lv_obj_set_style_text_font(frPopMsg, &lv_font_montserrat_18, 0);
  if (mode == POP_RESET) {
    lv_label_set_text(frPopTitle, "F RESET");
    lv_label_set_text(frPopMsg, "All saved data will be erased.\nThis cannot be undone.");
    lv_obj_clear_flag(frPopResetConfirm, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(frPopRebootConfirm, LV_OBJ_FLAG_HIDDEN);
  } else if (mode == POP_REPLACE) {
    /* v1.5.0-35-M9N CHANGE 2 — the red CONFIRM is shared with F RESET; confirm_freset_cb() tells
       the two apart by frPopMode. */
    lv_label_set_text(frPopTitle, "REPLACE BATTERY");
    lv_label_set_text(frPopMsg, "Clears the usage history kept for\nthe old battery. Cannot be undone.");
    lv_obj_clear_flag(frPopResetConfirm, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(frPopRebootConfirm, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_label_set_text(frPopTitle, "REBOOT");
    lv_label_set_text(frPopMsg, "Restart the unit now?");
    lv_obj_add_flag(frPopResetConfirm, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(frPopRebootConfirm, LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_clear_flag(frPopBackdrop, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_to_index(frPopBackdrop, -1); /* v1.3.2-35-M9N CHANGE 1 — last child of lv_layer_top() */
}

/* v1.3.9-NeoGPS-35 CHANGE 1 — close the pop-up. */
static void hideFresetPopup() {
  lv_obj_add_flag(frPopBackdrop, LV_OBJ_FLAG_HIDDEN);
}

/* v1.3.7-NeoGPS-35 CHANGE 1 — leaving scr_freset by any route stops the countdown.
   v1.3.9-NeoGPS-35 CHANGE 1 — and closes the pop-up. */
static void freset_unload_cb(lv_event_t *e) {
  (void)e;
  stopRebootCountdown();
  hideFresetPopup(); /* v1.3.9-NeoGPS-35 CHANGE 1 */
}

/* v1.3.6-NeoGPS-35 CHANGE 1 — REBOOT: restart the unit, like the board's RST
   button. Nothing is saved first (the RST button does not save either);
   TOTAL / TRIP / AVG / MAX come back as last saved to NVS.
   v1.3.7-NeoGPS-35 CHANGE 1 — restarts after a REBOOT_COUNTDOWN_S countdown.
   v1.3.9-NeoGPS-35 CHANGE 1 — opens the confirmation pop-up; the countdown
   starts from its CONFIRM (pop_reboot_confirm_cb). */
void reboot_freset_cb(lv_event_t *e) {
  (void)e;
  showFresetPopup(POP_REBOOT);
}

/* v1.3.9-NeoGPS-35 CHANGE 1 — F RESET on the screen opens the pop-up; its
   CONFIRM runs confirm_freset_cb(). */
static void ask_freset_cb(lv_event_t *e) {
  (void)e;
  showFresetPopup(POP_RESET);
}

/* v1.3.9-NeoGPS-35 CHANGE 1 — pop-up CANCEL: stop any countdown, close the
   pop-up, stay on the RESET / REBOOT screen. */
static void svcPopDone(); /* v1.7.0-35-M9N CHANGE 1 — defined with buildSvcCodeUI() */
static void pop_cancel_cb(lv_event_t *e) {
  (void)e;
  stopRebootCountdown();
  hideFresetPopup();
  if (frPopMode == POP_REPLACE) svcPopDone(); /* v1.7.0-35-M9N CHANGE 1 — the accepted code is spent: back to USAGE */
}

/* v1.3.9-NeoGPS-35 CHANGE 1 — pop-up CONFIRM for REBOOT: count down
   REBOOT_COUNTDOWN_S seconds in the pop-up, then restart (reboot_tick_cb).
   A tap while already counting is ignored. */
static void pop_reboot_confirm_cb(lv_event_t *e) {
  (void)e;
  if (rebootTimer) return;
  rebootCountdown = REBOOT_COUNTDOWN_S;
  lv_obj_add_flag(frPopRebootConfirm, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_text_font(frPopMsg, &lv_font_montserrat_22, 0);
  lv_label_set_text_fmt(frPopMsg, "REBOOTING IN %d", (int)rebootCountdown);
  rebootTimer = lv_timer_create(reboot_tick_cb, 1000, NULL);
}

// Executes factory reset: clears NVS, resets all runtime state, reapplies defaults,
// shows "RESET COMPLETE" for 1 second then navigates to scr_main.
void confirm_freset_cb(lv_event_t *e) {
  /* v1.5.0-35-M9N CHANGE 2 — the same red CONFIRM answers REPLACE BATTERY. That clears the usage
     ledger and nothing else: no NVS "rally" key, no odometer, no setting. */
  if (frPopMode == POP_REPLACE) {
    hideFresetPopup();
    usageReplace();
    svcPopDone(); /* v1.7.0-35-M9N CHANGE 1 — the pop-up is over the keypad now, not over USAGE */
    return;
  }
#ifdef ALTURA_GPX_LOGGER
  gpxLoggerNewFile(); /* v1.0.48-M9N-35 CHANGE 1 */
  gpxApPassReset();   /* v1.0.57-M9N-35 CHANGE 5 — factory reset makes a new hotspot password */
  gpxAccelClearBest(); /* v1.1.30-M9N-35 BUG FIX 2 — the timer best times live in NVS namespace "acc", which
                          prefs.clear() does not reach; same request path as the TIMER screen's CLR BEST */
#endif
  rtcOdoInvalidate(); /* v1.0.36-M9N-35 CHANGE 1 — NVS gets the new value; RTC is rewritten next tick */
  crumbPush(ALT_CR_FRESET, 0, 0); /* v1.0.36-M9N-35 CHANGE 2 */
  stopRebootCountdown(); /* v1.3.7-NeoGPS-35 CHANGE 1 — F RESET cancels a running REBOOT countdown */
  hideFresetPopup();     /* v1.3.9-NeoGPS-35 CHANGE 1 — called from the pop-up CONFIRM */

  // 1. Clear all NVS keys
  prefs.clear();

  // 2. Reset runtime values to factory defaults
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  rally.totalTrip = 0.0;
  rally.intervalTrip = 0.0;
  lastSavedOdo = 0.0;                 /* v4.9.1 BUG FIX 3: moved inside mutex — lastSavedOdo is a
                                    double (non-atomic on Xtensa LX6); writing it outside the
                                    mutex risked a torn read in gpsTask() on Core 0. */
  rally.rejectedSteps = 0;            /* v1.0.0-NeoGPS: reset on factory reset */
  rally.sanityRejections = 0;         /* v1.0.0-NeoGPS: reset on factory reset */
  rally.speedBoundRejections = 0;     /* v1.1.35-M9N-35 CHANGE 1 — reset with the other three */
  rally.lastLocFalse = 0;             /* v1.0.2-NeoGPS CHANGE 1 — reset blackout event counter on factory reset */
  rally.avgSpeed = 0.0;               /* v1.0.10-NeoGPS CHANGE 2 */
  rally.maxSpeed = 0.0;               /* v1.0.10-NeoGPS CHANGE 2 */
  cuCancelReq = true; /* v1.0.27-M9N-35 CHANGE 2 */
  rally.movingTimeMs = 0;             /* v1.0.81-NeoGPS BUG FIX 1 — reset moving time accumulator */
  rally.avgDistBase = 0.0;            /* v1.2.3-NeoGPS-35 BUG FIX 1 — avg baseline cleared with moving time */
  gpsHasFix = false;                  /* v1.0.29-NeoGPS BUG FIX 2 — reset first-fix flag so gpsTask re-enters
                           the !gpsHasFix block on next valid fix, re-seeding lastFixMs and
                           gpsLastLoc from the post-reset epoch. */
  xSemaphoreGive(dataMutex);

  // Ensure hold state and blink timer are cleared
  if (holdDisplay) {
    holdDisplay = false;
    stopHoldBlink();
    lv_label_set_text(lblHold, LV_SYMBOL_PAUSE " HOLD");
  }

  /* v1.0.74-NeoGPS CHANGE 10 — reset RECCE mode to TRIP on factory reset.
     v1.0.85-NeoGPS CHANGE 1 — recceModeActive/uiCacheRecceMode → intDisplayMode/uiCacheIntMode. */
  intDisplayMode  = INT_MODE_TRIP;
  uiCacheIntMode  = INT_MODE_TRIP;
  lv_label_set_text(lblIntHdr, "TRIP");
  if (lblClearInt) lv_label_set_text(lblClearInt, FA_UNDO_SYMBOL); /* v1.0.14-M9N-35 CHANGE 1 — was "RESET" */ /* v1.0.87-NeoGPS CHANGE 3 — was "CLR TRIP" */

  /* v1.0.10-NeoGPS CHANGE 1 — reset speed view to current speed on factory reset */
  speedViewIdx = 0;
  uiCacheSpeedViewIdx = -1;

  themeIdx = THEME_DEFAULT; /* v1.0.15-M9N-35 CHANGE 1 — was 0 */
  fontIdx = 0;
  blPct = 100;                      /* v1.0.11-M9N-35 CHANGE 1 — maximum brightness; was blLevelIdx */
  clkOffSec = CLK_OFF_DEFAULT_S;    /* v1.0.11-M9N-35 CHANGE 6 — NVS "clk_off" already removed by prefs.clear() */
  pendingClkOff = CLK_OFF_DEFAULT_S;
  /* v1.0.11-M9N-35 CHANGE 2 — GENERAL defaults */
  cfgShowSpeed = pendShowSpeed = true;
  cfgLayout = 0; /* v1.0.17-M9N-35 CHANGE 1 — ROWS (NVS "layout" already removed by prefs.clear()) */
  cfgSpdUnit = pendSpdUnit = CFG_SPD_UNIT_DEF;
#ifdef ALTURA_GPX_LOGGER
  gpxAccelSetUnit(cfgSpdUnit != 0); /* v1.1.30-M9N-35 BUG FIX 1 — the timer's target set follows the speed
                                       default here too, as it does on a GENERAL save and at boot */
#endif
  cfgDistUnit = pendDistUnit = CFG_DIST_UNIT_DEF;
  cfgRecUnit = pendRecUnit = cfgDistUnit; /* v1.0.28-M9N-35 CHANGE 1 — RECCE UNITS match DISTANCE UNITS after F RESET */
  cfgHoldTot = pendHoldTot = CFG_HOLD_TOT_DEF;
  cfgHoldTrip = pendHoldTrip = CFG_HOLD_TRIP_DEF;
  cfgMinSpdMph = pendMinSpdMph = GPS_MIN_SPEED_MPH; /* v1.0.27-M9N-35 CHANGE 1 (NVS already cleared) */
  cfgLostFix = pendLostFix = 0;                     /* v1.0.27-M9N-35 CHANGE 2 — FREEZE */
  intHdrRefresh();
  uiCacheSpeedViewIdx = -1;
  /* v1.0.11-M9N-35 CHANGE 8 — forget the hand button (keys already cleared) */
  btnLearning = false;
  btnPaired = false;
  btnLastValid = false;
  btnEverPressed = false;
  btnPressCount = 0;
  btnLinkCount = 0; /* v1.0.40-M9N-35 CHANGE 1 */
  btnMode = 0;      /* v1.0.40-M9N-35 CHANGE 1 — DRIVER */
  bleRadioOff = false; /* v1.1.20-M9N-35 CHANGE 1 — radio on (NVS already cleared) */
  bleWanted();

  pendingThemeIdx = THEME_DEFAULT;
  pendingFontIdx = 0;

  // 3. Apply defaults to all screens immediately
  applyBrightness();
  applyTheme();
  layoutMain(); /* v1.0.11-M9N-35 CHANGE 4 — side-by-side layout; calls applyFont() */

  // 4. Update menu tile labels to reflect defaults (DISPLAY is rebuilt from the
  //    defaults on its next opening if it is not built now — v1.0.11-M9N-35 CHANGE 9)
  if (scr_display) {
    lv_label_set_text_fmt(lblBrightPct, "LVL\n%d%%", (int)blPct); /* v1.0.11-M9N-35 CHANGE 1 */
    lv_label_set_text(lblThemeName, THEME_NAMES[themeIdx]);
    lv_label_set_text(lblFontName, FONT_NAMES[fontIdx]);
    lv_label_set_text(lblLayoutName, LAYOUT_NAME()); /* v1.0.17-M9N-35 CHANGE 1 */
  }

  // 5. Show confirmation message
  lv_label_set_text(lblFresetStatus, "RESET COMPLETE");

  // 6. v1.0.55-NeoGPS — navigate to scr_main after 1 second.
  //    (v1.0.43 navigated to scr_cal, removed in v1.0.55 with cal subsystem.)
  lv_timer_t *t = lv_timer_create([](lv_timer_t *tmr) {
    goBack(scr_main, ALTURA_ANIM_FADE, ALTURA_ANIM_FADE_MS); /* v1.0.11-M9N-35 CHANGE 9 — frees F RST (MENU stays) */
    lv_timer_del(tmr);
  },
                                  1000, NULL);
  (void)t;
}

/* v1.0.11-M9N-35 CHANGE 1 — brightness_cb removed: the BRIGHT tile runs blStep()
   through hold_repeat_cb (tap +10 %, hold repeats).
   v1.0.11-M9N-35 CHANGE 6 — utc_minus_cb / utc_plus_cb / adj_minus_cb /
   adj_plus_cb removed: the clock ▲ / ▼ buttons run clkHourUp() ... clkSecDown()
   through hold_repeat_cb. */

// confirm_clock_cb — SET: commits pendingClkOff → clkOffSec, writes NVS clk_off,
// invalidates the clock caches so lblClock refreshes on the very next tick.
// v1.0.23-NeoGPS CHANGE 4; v1.0.11-M9N-35 CHANGE 6 — one offset in seconds.
void confirm_clock_cb(lv_event_t *e) {
  if (lv_obj_has_state(btnClockConfirm, LV_STATE_DISABLED)) return; /* no GPS time yet */
  clkOffSec = pendingClkOff;
  prefs.putInt("clk_off", clkOffSec);
  uiCacheSecond = 0xFF;     /* force lblClock refresh — offset changed mid-second */
  uiCacheTimeStr[0] = '\0'; /* clear time string cache to guarantee redraw */
  goBack(scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9 */
}

// back_clock_cb — discards the staged offset and returns to scr_menu without
// writing NVS. v1.0.23-NeoGPS CHANGE 5; v1.0.11-M9N-35 CHANGE 6.
void back_clock_cb(lv_event_t *e) {
  pendingClkOff = clkOffSec; /* discard staged changes */
  uiCacheSecond = 0xFF;
  uiCacheTimeStr[0] = '\0';
  goBack(scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS); /* v1.0.11-M9N-35 CHANGE 9 */
}

// =====================
// ====== HELPERS =====
// =====================
// makeBtn — creates a button and returns the button object (not the label).
// Caller must create a label child separately.
// Initial colours use Altura defaults; applyTheme() recolours on boot.
static lv_obj_t *makeBtn(lv_obj_t *parent,
                         int32_t x, int32_t y,
                         int32_t w, int32_t h,
                         lv_event_cb_t cb,
                         lv_event_code_t ev) {
  lv_obj_t *btn = lv_btn_create(parent);
  lv_obj_set_size(btn, w, h);
  lv_obj_set_pos(btn, x, y);
  lv_obj_set_style_bg_color(btn, lv_color_hex(0x8A8A8A), 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(btn, lv_color_hex(0x6E6E6E), LV_STATE_PRESSED);
  lv_obj_set_style_border_width(btn, 0, 0);
  lv_obj_set_style_radius(btn, 8, 0); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_add_event_cb(btn, cb, ev, NULL);
  return btn;
}

// makeBtnLabel — adds a centred white label to a button created by makeBtn.
static lv_obj_t *makeBtnLabel(lv_obj_t *btn) {
  lv_obj_t *lbl = lv_label_create(btn);
  lv_obj_set_style_text_color(lbl, lv_color_hex(0xD9D9D9), 0);
  lv_obj_center(lbl);
  return lbl;
}

// makeTile — creates a flex-column tile and returns the tile object.
static lv_obj_t *makeTile(lv_obj_t *parent,
                          int32_t x, int32_t y,
                          int32_t w, int32_t h,
                          lv_event_cb_t cb) {
  lv_obj_t *tile = lv_btn_create(parent);
  lv_obj_set_size(tile, w, h);
  lv_obj_set_pos(tile, x, y);
  lv_obj_set_style_bg_color(tile, lv_color_hex(0x2A3A7C), 0);
  lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(tile, lv_color_hex(0x1A2A6C), LV_STATE_PRESSED);
  lv_obj_set_style_border_width(tile, 0, 0);
  lv_obj_set_style_radius(tile, 14, 0); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_add_event_cb(tile, cb, LV_EVENT_CLICKED, NULL);
  lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(tile, 4, 0);
  return tile;
}

// =====================
// ====== UI BUILD ====
// =====================

// --- Main screen ---
/* v1.0.4-M9N-35 CHANGE 1 — battery estimate (no sense line): software power model. */
/* v1.1.19-M9N-35 CHANGE 1 — BAT_CAPACITY_MAH was the cell's nameplate rating, used directly as
   if all of it were available. It is not: a LiPo is taken out of service near 3.5 V/cell under
   load, well before it is empty, so roughly a fifth of the nameplate charge is never drawn. The
   model is unchanged in shape — it still coulomb-counts, which is the right method here because
   there is no sense line and the discharge curve has no closed form — only the denominator moves.
   The symbol keeps its name so none of its six call sites change. */
/* v1.5.1-35-M9N CHANGE 1 — nameplate 4000, was 5000. Some cells sold as 706090 deliver what a
   606090 does, and the model has no sense line to find that out for itself. An estimate that
   reads low costs an early warning; one that reads high lets a pack go flat while the readout
   still shows time. Usable capacity is therefore 3200 mAh (was 4000), and every figure derived
   from BAT_CAPACITY_MAH moves with it. */
#define BAT_CELL_NAMEPLATE_MAH 4000.0f /* 706090 cell, vendor rating. VERIFY against the cell's own
                                          data sheet: 706090 pouches are commonly sold at 4000. */
#define BAT_USABLE_FRAC        0.80f   /* stop near 3.5 V/cell under load */
#define BAT_CAPACITY_MAH       (BAT_CELL_NAMEPLATE_MAH * BAT_USABLE_FRAC) /* 3200 mAh usable; v1.5.1-35-M9N CHANGE 1 — was 4000 */
#define BAT_I_BASE_MA    140.0f  /* board + GPS + antenna, backlight off (estimate) */
#define BAT_I_BL_MA      130.0f   /* extra backlight current at duty 255 (estimate) */
#define BAT_I_RING_MA    20.0f    /* v1.0.22-M9N-35 CHANGE 1 — power switch LED ring, lit whenever the unit is on */
#define BAT_I_BLE_MA     50.0f    /* v1.0.12-M9N-35 CHANGE 3 — extra current while the BLE scan runs (estimate) */
/* v1.0.85-M9N-35 CHANGE 1 — the logger's two loads, absent from the model until now. Both estimates.
   AP: a SoftAP beacons and listens continuously and cannot sleep, so the radio sits in receive;
   published ESP32 Wi-Fi RX is 95-100 mA. Transfers burst higher but are short.
   SD: gated on the card being mounted, NOT on writing. At this logger's flush rate (921 B or 2000 ms,
   about one flush every 1.3 s while driving) the writing itself is only 1-5 mA; the real cost is the
   card's idle draw, which published measurements put anywhere from 1.25 to 28 mA by card. 10 is a
   midpoint and is the first number to revisit once anyone puts a meter on this. */
#define BAT_I_AP_MA      100.0f   /* v1.0.85-M9N-35 CHANGE 1 — hotspot up (estimate) */
#define BAT_I_SD_MA      10.0f    /* v1.0.85-M9N-35 CHANGE 1 — SD card mounted (estimate) */
#define BAT_LOW_PCT      15.0f    /* red at or below this */
#define BAT_SAVE_MS      300000u  /* NVS save interval */
#define BAT_SAVE_LOW_MS  60000u   /* NVS save interval at or below BAT_LOW_PCT */
#define BAT_SAVE_CRIT_MS 15000u   /* v1.4.0-35-M9N CHANGE 5 — NVS save interval at or below BAT_SHUTDOWN_PCT */
#define BAT_LONGPRESS_MS 2000u    /* hold to open the reset pop-up */
/* v1.0.7-M9N-35 CHANGE 1 — low-battery backstop. */
#define BAT_SHUTDOWN_PCT   5.0f     /* shut down at or below this */
#define BAT_MOVING_MPH     0.5f     /* at or above = moving (shows 1 mph) */
/* v1.4.0-35-M9N CHANGE 4 — BAT_IDLE_MS (60000u, "stationary and untouched this long") removed with
   the rule it timed: the panel no longer opens on absence, it opens on a touch. */
#ifdef ALTURA_BAT_TEST
#define BAT_STILL_MS       20000u   /* v1.5.3-35-M9N CHANGE 1 — bench build only */
#else
#define BAT_STILL_MS       300000u  /* v1.4.0-35-M9N CHANGE 2 — located and below BAT_MOVING_MPH this long = confirmed still */
#endif
#define BAT_POSTPONE_MS    900000u  /* CANCEL: no shutdown for 15 min */
#define BAT_BOOT_GUARD_MS  600000u  /* after a backstop restart: none for 10 min */
static uint32_t batStillSince = 0;      /* v1.0.7-M9N-35 CHANGE 1 — last time moving; v1.4.0-35-M9N CHANGE 2 — last time NOT confirmed still (moving, or no location) */
static bool batHold = false;            /* v1.0.7-M9N-35 CHANGE 1 — postponed (CANCEL / boot guard) */
static uint32_t batHoldUntil = 0;
static bool batWarnActive = false;      /* v1.0.7-M9N-35 CHANGE 1 — countdown showing */
static bool batBsPopupPending = false;  /* v1.0.7-M9N-35 CHANGE 1 — open POWER after a backstop restart */
static lv_obj_t *batWarnBackdrop = nullptr, *batWarnPanel = nullptr, *batWarnTitle = nullptr, *batWarnMsg = nullptr; /* v1.0.7-M9N-35 CHANGE 1 */
static float batUsedMah = 0.0f;   /* mAh used since the last reset */
static uint32_t batOnSec = 0;     /* powered-on seconds since the last reset */
static uint32_t batMsAcc = 0;     /* ms not yet counted into batOnSec */
static bool batKnown = false;     /* a reset has been done since first boot / F RESET */
static bool batUsb = false;       /* v1.0.6-M9N-35 CHANGE 1 — USB power mode: shows USB, counts nothing */
static lv_obj_t *batPopMidLbl = nullptr; /* v1.0.6-M9N-35 CHANGE 1 — middle pop-up button label: "WIRED" / "BATTERY" (v1.3.3-35-M9N CHANGE 1) */
static uint32_t batTickMs = 0, batLastSaveMs = 0;
static uint32_t batPressMs = 0;
static bool batPressFired = false;
static lv_obj_t *batBox = nullptr, *batIcon = nullptr, *batTxt = nullptr;
static lv_obj_t *batPopBackdrop = nullptr, *batPopPanel = nullptr, *batPopTitle = nullptr, *batPopMsg = nullptr;
static char batTxtCache[12] = { 0 };
static const char *batSymCache = nullptr;
static uint32_t batIconColCache = 0xFFFFFFFFu, batTxtColCache = 0xFFFFFFFFu;
/* v1.4.0-35-M9N CHANGE 3 — the low / empty badge: a solid red box over the right 108 px of batBox. */
static lv_obj_t *batBadge = nullptr, *batBadgeLbl = nullptr;
static uint8_t batBadgeCache = 0xFF;    /* 0 none, 1 LOW, 2 EMPTY; 0xFF = not drawn yet */
/* v1.4.0-35-M9N CHANGE 4 — the panel opens on a touch. batBackstop() arms it once a second;
   batTouchPoll() opens it from loop() when a press that began after arming has been released. */
static bool batPanelArmed = false;
static uint32_t batArmTouchMs = 0;      /* batLastTouchMs when it was armed: a later press differs */

/* ============================================================================
   v1.5.0-35-M9N CHANGE 1 — USAGE ledger: what this unit can truthfully say about its battery.
   Five counters and a date, all of them things the firmware observes or is told: the first GPS
   date it saw, powered-on time, time in BATTERY mode, CHARGED presses, and the mAh the model has
   counted in BATTERY mode. There is deliberately NO health percentage and no cycle estimate: with
   no sense line the firmware cannot observe capacity, and a figure derived from the model would
   only be the model's own assumptions shown back as a measurement.

   Kept in its own NVS namespace, "usage". F RESET is prefs.clear() on "rally", which cannot reach
   it — the ledger describes the pack, not the settings, and must outlive a settings reset. Only
   REPLACE BATTERY on the USAGE screen clears it.

   Saved every USE_SAVE_MS. The unit is switched off at a hardware button with no notice, so up to
   a minute of the hour counters is lost per session; NVS skips a key whose value has not changed,
   so on WIRED only "on" is rewritten. ======================================================= */
static Preferences usagePrefs;
#define USE_SAVE_MS 60000u
static uint32_t useSince = 0;   /* YYYYMMDD (UTC) of the first GPS date seen since the ledger began; 0 = none yet */
static uint32_t useOnSec = 0;   /* powered-on seconds, WIRED or BATTERY */
static uint32_t useBatSec = 0;  /* seconds in BATTERY mode */
static uint32_t useChg = 0;     /* CHARGED presses */
/* v1.5.1-35-M9N BUG FIX 3 — whole mAh in an integer, the remainder in a float below 1. Was a single
   float with about 0.08 mAh added to it every second. A float carries 24 bits, so the larger the
   total the coarser each addition is rounded: 0.4 % low after 600 Ah in a simulation at 300 mA,
   tens of per cent past about 1000 Ah, and past about 2000 Ah an addition that small rounds to
   nothing and the counter stops. An integer total does not drift. */
static uint32_t useMahWhole = 0; /* mAh counted by the model in BATTERY mode */
static float useMahFrac = 0.0f;  /* the part of a mAh not yet carried; not saved (under 1 mAh per power cycle) */
static uint32_t useOnMsAcc = 0, useBatMsAcc = 0, useLastSaveMs = 0;
static void usageRefresh();     /* defined with buildUsageUI() */

static void usageSave() {
#ifndef ALTURA_BAT_TEST /* v1.5.3-35-M9N CHANGE 1 */
  usagePrefs.putULong("on", useOnSec);
  usagePrefs.putULong("bat", useBatSec);
  usagePrefs.putULong("mah", useMahWhole); /* v1.5.1-35-M9N BUG FIX 3 — was putFloat */
#endif
  useLastSaveMs = millis();
}

static void usageRestore() {
  usagePrefs.begin("usage", false);
  useSince = usagePrefs.getULong("since", 0);
  useOnSec = usagePrefs.getULong("on", 0);
  useBatSec = usagePrefs.getULong("bat", 0);
  useChg = usagePrefs.getULong("chg", 0);
  useMahWhole = usagePrefs.getULong("mah", 0); /* v1.5.1-35-M9N BUG FIX 3 — was getFloat with a NaN guard */
  useLastSaveMs = millis();
}

/* Once a second from batTick_cb(), in both power modes. dMah is 0 on WIRED. */
static void usageTick(uint32_t now, uint32_t dt, bool onBattery, float dMah) {
  useOnMsAcc += dt;
  useOnSec += useOnMsAcc / 1000u;
  useOnMsAcc %= 1000u;
  if (onBattery) {
    useBatMsAcc += dt;
    useBatSec += useBatMsAcc / 1000u;
    useBatMsAcc %= 1000u;
    useMahFrac += dMah; /* v1.5.1-35-M9N BUG FIX 3 */
    if (useMahFrac >= 1.0f) {
      uint32_t w = (uint32_t)useMahFrac;
      useMahWhole += w;
      useMahFrac -= (float)w;
    }
  }
  if (useSince == 0) { /* the ledger's start date: the first valid GPS date, stored once */
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    bool dv = rally.dateValid;
    uint8_t d = rally.gpsDay, m = rally.gpsMonth, y = rally.gpsYear;
    xSemaphoreGive(dataMutex);
    if (dv && y >= 26 && m >= 1 && m <= 12 && d >= 1 && d <= 31) { /* y >= 26: this build dates from 2026 */
      useSince = (2000u + y) * 10000u + (uint32_t)m * 100u + d;
      usagePrefs.putULong("since", useSince);
    }
  }
  if (now - useLastSaveMs >= USE_SAVE_MS) usageSave();
}

/* REPLACE BATTERY, after its confirm: the ledger starts again. The start date is taken from the
   next valid GPS date, normally within a second. The estimate (batUsedMah, batKnown) and the
   power source are not touched: those are CHARGED and BATTERY / WIRED. */
static void usageReplace() {
  useSince = 0;
  useOnSec = 0;
  useBatSec = 0;
  useChg = 0;
  useMahWhole = 0;
  useMahFrac = 0.0f;
  useOnMsAcc = 0;
  useBatMsAcc = 0;
  usagePrefs.clear();
  useLastSaveMs = millis();
  usageRefresh();
}

/* Days since 1970-01-01 for a YYYYMMDD date (civil-from-days, proleptic Gregorian). */
static int32_t usageDayNo(uint32_t ymd) {
  int32_t y = (int32_t)(ymd / 10000u), m = (int32_t)((ymd / 100u) % 100u), d = (int32_t)(ymd % 100u);
  if (m <= 2) y -= 1;
  int32_t era = (y >= 0 ? y : y - 399) / 400;
  int32_t yoe = y - era * 400;
  int32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

static float batCurrentMa() {
  float ma = BAT_I_BASE_MA + BAT_I_RING_MA + BAT_I_BL_MA * (float)blPct / 100.0f; /* v1.0.11-M9N-35 CHANGE 1 — was BL_LEVELS[blLevelIdx] / 255 */ /* v1.0.22-M9N-35 CHANGE 1 — + BAT_I_RING_MA */
  if (bleScanning) ma += BAT_I_BLE_MA; /* v1.0.12-M9N-35 CHANGE 3 */
#ifdef ALTURA_GPX_LOGGER
  /* v1.0.85-M9N-35 CHANGE 1 — before this, starting the hotspot made the model read 50 mA LOWER,
     because gpxBleOff() drops BAT_I_BLE_MA and nothing replaced it, while the real draw rose. */
  if (gpxHotspotOn()) ma += BAT_I_AP_MA;
  if (gpxSdOk()) ma += BAT_I_SD_MA;
#endif
  return ma;
}

static void batSave() {
#ifndef ALTURA_BAT_TEST /* v1.5.3-35-M9N CHANGE 1 — a bench build writes none of its made-up state */
  prefs.putFloat("bat_used", batUsedMah);
  prefs.putULong("bat_sec", batOnSec);
  prefs.putBool("bat_known", batKnown);
  prefs.putBool("bat_usb", batUsb); /* v1.0.6-M9N-35 CHANGE 1 */
#endif
  batLastSaveMs = millis();
}

static void batRestore() {
  batKnown = prefs.getBool("bat_known", false);
  batUsedMah = prefs.getFloat("bat_used", 0.0f);
  batOnSec = prefs.getULong("bat_sec", 0);
  /* v1.4.0-35-M9N CHANGE 1 — the default is WIRED (was false = BATTERY). With no stored key the unit
     has never been told where its power comes from, and BATTERY is the one answer that can be
     harmfully wrong: it starts an estimate nothing can contradict, which is the 2026-12-14 incident.
     WIRED counts nothing and warns about nothing until someone who is running on the pack says so,
     with POWER > BATTERY or the pop-up. A unit that already stored a choice keeps it. No first-run
     prompt: a unit moves between pack and vehicle power in service, so one answer at first boot
     would be no more true than the default. */
  batUsb = prefs.getBool("bat_usb", true); /* v1.0.6-M9N-35 CHANGE 1 */
  if (!(batUsedMah >= 0.0f) || batUsedMah > 2.0f * BAT_CAPACITY_MAH) batUsedMah = 2.0f * BAT_CAPACITY_MAH; /* NaN / corrupt guard: reads empty */
#ifdef ALTURA_BAT_TEST /* v1.5.3-35-M9N CHANGE 1 — bench build: on BATTERY, baseline known, estimate at the test figure */
  batUsb = false;
  batKnown = true;
  batUsedMah = BAT_CAPACITY_MAH * (1.0f - ALTURA_BAT_TEST_PCT / 100.0f);
#endif
  batTickMs = millis();
  batLastSaveMs = batTickMs;
  batLastTouchMs = batTickMs;  /* v1.0.7-M9N-35 CHANGE 1 */
  batStillSince = batTickMs;   /* v1.0.7-M9N-35 CHANGE 1 */
  if (prefs.getBool("bat_bs", false)) { /* v1.0.7-M9N-35 CHANGE 1 — the backstop shut the unit down */
    prefs.putBool("bat_bs", false);
    batHold = true;
    batHoldUntil = batTickMs + BAT_BOOT_GUARD_MS;
    batBsPopupPending = true;
  }
}

/* Icon, colour and text from the current estimate; each written only when it changes. */
static void batRefresh() {
  if (!batIcon || !batTxt) return;
  const char *sym;
  uint32_t icCol, txCol;
  char buf[12];
  uint8_t badge = 0; /* v1.4.0-35-M9N CHANGE 3 — 0 none, 1 LOW (<= BAT_SHUTDOWN_PCT), 2 EMPTY (estimate at zero) */
  if (batUsb) { /* v1.0.6-M9N-35 CHANGE 1 — USB power mode */
    sym = LV_SYMBOL_USB;
    icCol = THEMES[themeIdx].fg;
    txCol = THEMES[themeIdx].fg;
    /* v1.5.4-35-M9N CHANGE 4 — "USB" is back. v1.3.4 CHANGE 1 blanked this slot when wired, as part
       of renaming the state to WIRED everywhere: the readout still said "USB", "WIRED" did not fit,
       so the text went rather than keep the retired name. Two things were wrong with that.
       First, the slot is not free to be empty. batTxt sits at screen x 356 and "HDOP:" sits at x 356;
       batIcon centres on x 427 and ledHdop centres on x 427. It is a pixel-aligned two-row column, so
       a blank cell reads as a missing value under a label, which is what it looks like on the glass.
       Second, the width objection was never about this word. Measured against lv_font_montserrat_16:
       "WIRED" is 58.50 px against the 56 px available, but "USB" is 34.69 px — narrower than "1h45"
       (36.69 px), which this slot shows routinely. Only "WIRED" ever failed to fit.
       The 4.3" pill already prints "USB" beside the same glyph while its own buttons say WIRED, so
       this also makes the two units agree with each other.
       Deliberately NOT a full revert of the v1.3.4 rename: every control that NAMES the state in
       words still says WIRED, which stays accurate for a hardwired 12 V feed. This is the readout,
       where the glyph carries the mode and the word just labels the column. */
    snprintf(buf, sizeof(buf), "USB");
  } else if (!batKnown) {
    sym = LV_SYMBOL_BATTERY_EMPTY;
    icCol = 0x888899;
    txCol = 0x888899;
    snprintf(buf, sizeof(buf), "--");
  } else {
    float rem = BAT_CAPACITY_MAH - batUsedMah;
    if (rem < 0.0f) rem = 0.0f;
    float pct = rem * 100.0f / BAT_CAPACITY_MAH;
    float hrs = rem / batCurrentMa();
    bool low = (pct <= BAT_LOW_PCT);
    if (pct <= BAT_SHUTDOWN_PCT) badge = (rem <= 0.0f) ? 2 : 1; /* v1.4.0-35-M9N CHANGE 3 — only reached on BATTERY with a known baseline */
    sym = (pct > 80.0f) ? LV_SYMBOL_BATTERY_FULL
        : (pct > 60.0f) ? LV_SYMBOL_BATTERY_3
        : (pct > 40.0f) ? LV_SYMBOL_BATTERY_2
        : (pct > BAT_LOW_PCT) ? LV_SYMBOL_BATTERY_1
        : LV_SYMBOL_BATTERY_EMPTY;
    icCol = low ? 0xCC2200 : 0x228B22;
    txCol = low ? 0xCC2200 : THEMES[themeIdx].fg;
    if (hrs >= 2.0f) {
      snprintf(buf, sizeof(buf), "%dh", (int)(hrs + 0.5f)); /* v1.0.5-M9N-35 CHANGE 1 — "~" dropped */
    } else {
      int q = (int)(hrs * 4.0f + 0.5f); /* quarter hours */
      int h = q / 4, m = (q % 4) * 15;
      if (h > 0 && m > 0) snprintf(buf, sizeof(buf), "%dh%02d", h, m); /* v1.0.5-M9N-35 CHANGE 1 — "~" dropped */
      else if (h > 0) snprintf(buf, sizeof(buf), "%dh", h);
      else snprintf(buf, sizeof(buf), "%dm", m);
    }
  }
  if (sym != batSymCache) { lv_label_set_text(batIcon, sym); batSymCache = sym; }
  if (icCol != batIconColCache) { lv_obj_set_style_text_color(batIcon, lv_color_hex(icCol), 0); batIconColCache = icCol; }
  if (strncmp(buf, batTxtCache, sizeof(batTxtCache)) != 0) {
    lv_label_set_text(batTxt, buf);
    strncpy(batTxtCache, buf, sizeof(batTxtCache) - 1);
    batTxtCache[sizeof(batTxtCache) - 1] = '\0';
  }
  if (txCol != batTxtColCache) { lv_obj_set_style_text_color(batTxt, lv_color_hex(txCol), 0); batTxtColCache = txCol; }
  /* v1.4.0-35-M9N CHANGE 3 — the badge replaces the glyph and the time while it shows; they are
     hidden, not cleared, so their caches stay true and they return as they were. It does not depend
     on motion, touch or DISMISS: it is the one element that reaches a human without guessing when
     one is present. Steady, not flashing — the estimate is a guess. */
  if (batBadge && badge != batBadgeCache) {
    batBadgeCache = badge;
    if (badge) {
      lv_label_set_text(batBadgeLbl, badge == 2 ? "EMPTY\nPLUG IN" : "LOW\nPLUG IN");
      lv_obj_add_flag(batIcon, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(batTxt, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(batBadge, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(batBadge, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(batIcon, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(batTxt, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

static void batBackstop(uint32_t now); /* v1.0.7-M9N-35 CHANGE 1 */

/* 1 s timer (core 1): count used mAh and powered time, save when due, redraw. */
static void batTick_cb(lv_timer_t *) {
  uint32_t now = millis();
  uint32_t dt = now - batTickMs;
  batTickMs = now;
  if (batUsb) { usageTick(now, dt, false, 0.0f); usageRefresh(); /* v1.5.0-35-M9N CHANGE 1 */ batBackstop(now); batRefresh(); return; } /* v1.0.6-M9N-35 CHANGE 1 — USB mode: nothing counted, nothing to save; v1.0.7-M9N-35 CHANGE 1 — backstop runs first (hides a countdown) */
  float dMah = batCurrentMa() * (float)dt / 3600000.0f; /* v1.5.0-35-M9N CHANGE 1 — named, so the ledger counts the same figure; was added to batUsedMah inline */
  batUsedMah += dMah;
  usageTick(now, dt, true, dMah); /* v1.5.0-35-M9N CHANGE 1 */
  if (batUsedMah > 2.0f * BAT_CAPACITY_MAH) batUsedMah = 2.0f * BAT_CAPACITY_MAH;
  batMsAcc += dt;
  batOnSec += batMsAcc / 1000u;
  batMsAcc %= 1000u;
  float pctNow = (BAT_CAPACITY_MAH - batUsedMah) * 100.0f / BAT_CAPACITY_MAH;
  bool low = batKnown && (pctNow <= BAT_LOW_PCT);
  /* v1.4.0-35-M9N CHANGE 5 — a third cadence at the badge tier. Nothing shuts the unit down any more,
     so at this tier the pack's own protection can cut power at any moment; 15 s bounds what the
     estimate loses when it does. TOTAL / TRIP are saved by distance (ODO_SAVE_INTERVAL_MI) and are
     not affected. Was: (low ? BAT_SAVE_LOW_MS : BAT_SAVE_MS). */
  bool crit = batKnown && (pctNow <= BAT_SHUTDOWN_PCT);
  if (now - batLastSaveMs >= (crit ? BAT_SAVE_CRIT_MS : low ? BAT_SAVE_LOW_MS : BAT_SAVE_MS)) batSave();
  batBackstop(now); /* v1.0.7-M9N-35 CHANGE 1 */
  batRefresh();
  usageRefresh(); /* v1.5.0-35-M9N CHANGE 1 — only does anything while the USAGE screen exists */
}

static void batHidePopup() {
  if (batPopBackdrop) lv_obj_add_flag(batPopBackdrop, LV_OBJ_FLAG_HIDDEN);
}

static void batShowPopup() {
  if (!batPopBackdrop) return;
  const Theme &t = THEMES[themeIdx];
  lv_obj_set_style_bg_color(batPopPanel, lv_color_hex(t.bg), 0);
  lv_obj_set_style_border_color(batPopPanel, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(batPopTitle, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(batPopMsg, lv_color_hex(t.fg), 0);
  uint32_t mins = batOnSec / 60u;
  /* v1.0.6-M9N-35 CHANGE 1 — what each button does, by mode */
  /* v1.3.4-35-M9N BUG FIX 1 — CHARGED reads the same in both modes, because it now does the same thing
     in both; v1.3.4-35-M9N CHANGE 1 — "USB: running hardwired" -> "WIRED: running on mains". */
  lv_label_set_text_fmt(batPopMsg, batUsb ? "BATTERY: resume the estimate\nCHARGED: set the estimate to full\nOn since last reset: %luh %02lum"
                                          : "CHARGED: set the estimate to full\nWIRED: running on mains\nOn since last reset: %luh %02lum",
                        (unsigned long)(mins / 60u), (unsigned long)(mins % 60u));
  if (batPopMidLbl) lv_label_set_text(batPopMidLbl, batUsb ? "BATTERY" : "WIRED"); /* v1.3.3-35-M9N CHANGE 1 — was "USB" */
  lv_obj_clear_flag(batPopBackdrop, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_to_index(batPopBackdrop, -1); /* v1.3.2-35-M9N CHANGE 1 — last child of lv_layer_top() = above any overlay built there after it */
}

/* v1.0.7-M9N-35 CHANGE 1 — low-battery backstop. */
static void batPanelSleep(); /* after alturaTft (TFT_eSPI) is declared */

static void batWarnHide() {
  batWarnActive = false;
  if (batWarnBackdrop) lv_obj_add_flag(batWarnBackdrop, LV_OBJ_FLAG_HIDDEN);
}

/* v1.3.0-35-M9N CHANGE 1 — static text, was a per-second countdown to batShutdown(). The headline
   states what to do rather than naming an internal mode: "USB: running hardwired" named a flag and
   left the reader to translate it, which is useless for a decision taken in seconds. */
static void batWarnText(uint32_t now) {
  (void)now;
  /* v1.4.0-35-M9N CHANGE 4 — the first line follows the badge: "low" at <= BAT_SHUTDOWN_PCT, "empty"
     only once the estimate is at zero. Was "empty" at both. */
  bool empty = (BAT_CAPACITY_MAH - batUsedMah) <= 0.0f;
  lv_label_set_text(batWarnMsg, empty ? "Estimated charge is empty.\nConnect power to this unit.\nWIRED: already on mains."
                                      : "Estimated charge is low.\nConnect power to this unit.\nWIRED: already on mains.");
}

static void batWarnShow(uint32_t now) {
  if (!batWarnBackdrop) return;
  const Theme &t = THEMES[themeIdx];
  lv_obj_set_style_bg_color(batWarnPanel, lv_color_hex(t.bg), 0);
  lv_obj_set_style_border_color(batWarnPanel, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(batWarnTitle, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(batWarnMsg, lv_color_hex(t.fg), 0);
  batWarnActive = true; /* v1.3.0-35-M9N CHANGE 1 — batWarnEndMs no longer set: nothing expires */
  batWarnText(now);
  lv_obj_clear_flag(batWarnBackdrop, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_to_index(batWarnBackdrop, -1); /* v1.1.30-M9N-35 BUG FIX 3 — last child of lv_layer_top(): above
                                                any overlay built there after it (LAST RUNS) */
}

/* v1.3.0-35-M9N CHANGE 1 — batShutdown() removed. It saved odo/trip/avg/max, set the bat_bs
   breadcrumb, drove TFT_BL low and pin-held it, sent the GPS to backup, then called
   esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL) followed by esp_deep_sleep_start() —
   deliberately unwakeable, recoverable only by cycling power. Nothing calls it now, so it is
   gone rather than left dormant where a later edit could reach it. The state it saved is
   covered by the periodic saves; see CHANGE 1 at the backstop for the full reasoning.
   The boot-time read of bat_bs is deliberately KEPT: a fielded unit may still have the flag
   set from before this build, and that path reports it once and clears it. */

/* Once a second from batTick_cb(). */
static void batBackstop(uint32_t now) {
  if (batBsPopupPending && lv_screen_active() == scr_main) {
    batBsPopupPending = false;
    batShowPopup();
  }
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  /* v1.4.0-35-M9N CHANGE 2 — "still" is something the receiver has to state, not the absence of a
     speed. WAS: moving = (rally.currentSpeed >= BAT_MOVING_MPH), and the stall block zeroes
     rally.currentSpeed after GPS_STALL_MS without an epoch — so a tunnel, a canyon or an antenna
     fault made a moving car read as parked, and this path would then open a modal panel over the
     odometer at speed. No data is unknown, never stopped: acc_step() drops ARMED to IDLE on an
     invalid fix for the same reason, and the GPX decider only counts a stop across fixes.
     rally.locValid is cleared by both the stall block and a no-location epoch and is read here
     under the same mutex as the speed, so gpsTask is not touched. */
  bool loc = rally.locValid;
  bool moving = loc && (rally.currentSpeed >= (double)BAT_MOVING_MPH);
  xSemaphoreGive(dataMutex);
  bool still = loc && !moving;
  if (!still) batStillSince = now; /* moving OR unknown restarts the clock: movement inside a blackout cannot be ruled out */
  bool confirmedStill = still && (now - batStillSince >= BAT_STILL_MS);
  if (batHold && (int32_t)(now - batHoldUntil) >= 0) batHold = false;
  /* v1.3.0-35-M9N CHANGE 1 — this path no longer shuts the unit down; it only warns.

     On 2026-12-14 a bench unit on USB power, left in BATTERY mode, ran its modelled estimate to
     BAT_SHUTDOWN_PCT overnight, showed a 30-second countdown to an empty room and deep-slept with
     the backlight pin held low. It was indistinguishable from dead. The estimate is an open-loop
     integrator over fixed BAT_I_* constants with no sense line anywhere in the hardware, so it
     always falls and nothing can contradict it. A guess must not be allowed to terminate anything.

     Automatic shutdown had two justifications and both are gone: over-discharge is handled by the
     pack's own protection PCB, which is hardware where this is a guess, and state is covered by the
     periodic saves (BAT_SAVE_LOW_MS at the low tier). The unit also has a physical power button, so
     deep sleep was only ever the firmware impersonating a button the user had not pressed.

     Two existing guards were already correct and are kept as they are: batKnown means a unit that
     has never been told it was CHARGED has no baseline and therefore warns about nothing, and the
     moving test below hides the panel rather than showing it at speed. */
  bool warnDue = !batUsb && batKnown && !batHold &&
                 ((BAT_CAPACITY_MAH - batUsedMah) * 100.0f / BAT_CAPACITY_MAH <= BAT_SHUTDOWN_PCT);
  if (!warnDue || !still) { /* v1.4.0-35-M9N CHANGE 2 — was (!warnDue || moving): an unknown position now hides it too */
    /* Clears itself the moment the condition resolves: CHARGED resets batUsedMah and ON POWER sets
       batUsb, and either makes warnDue false on the next tick, which lands here. */
    batPanelArmed = false; /* v1.4.0-35-M9N CHANGE 4 */
    if (batWarnActive) batWarnHide();
    return;
  }
  if (batWarnActive) { batPanelArmed = false; return; } /* v1.3.0-35-M9N CHANGE 1 — static panel: nothing to count down, nothing to re-render */
  /* v1.4.0-35-M9N CHANGE 4 — the panel opens on a touch, never on absence.
     WAS: batWarnShow() after BAT_IDLE_MS (60 s) stationary AND untouched — which is evidence that
     nobody is there, so the one moment it chose was the moment it could not be read. NOW: once the
     warning is due and the unit is confirmed still, the panel is ARMED, and batTouchPoll() opens it
     after the next press is released. Arming records batLastTouchMs so that a press from before it
     does not count. DISMISS holds this off for BAT_POSTPONE_MS through batHold (warnDue above), and
     the first touch after that opens it again. The badge is not gated by any of this. */
  if (confirmedStill && !batPanelArmed) batArmTouchMs = batLastTouchMs;
  batPanelArmed = confirmedStill;
}

/* v1.4.0-35-M9N CHANGE 4 — from loop(), straight after lv_task_handler(). touch_read() clears
   touchDown in the same read that reports RELEASED to LVGL, and LVGL sends that press its CLICKED
   inside the same handler call, so by the time this runs the tap has done whatever it was for and
   the panel lands on top of the result. Runs on the LVGL thread; touches no GPS state. */
static void batTouchPoll() {
  if (!batPanelArmed || batWarnActive) return;
  if (touchDown || batLastTouchMs == batArmTouchMs) return; /* still pressed, or no press since arming */
  /* v1.5.1-35-M9N BUG FIX 1 — found in audit, before the first compile. batBackstop() arms once a
     second, so for up to a second after a tap this flag is stale. The tap that ANSWERS the warning
     (POWER > WIRED tile, or WIRED / CHARGED in the pop-up) made it not due, and without this test the
     panel opened straight after that same tap and stayed until the next tick hid it. The condition
     is re-read here, in the same terms as warnDue. */
  bool due = !batUsb && batKnown && !batHold &&
             ((BAT_CAPACITY_MAH - batUsedMah) * 100.0f / BAT_CAPACITY_MAH <= BAT_SHUTDOWN_PCT);
  if (!due) { batPanelArmed = false; return; }
  /* v1.5.1-35-M9N BUG FIX 1 — and not over another pop-up. A hold on the battery readout opens the
     POWER pop-up; the panel landing on top of it let WIRED be pressed there, leaving the pop-up
     underneath with a middle button still labelled for the old state. It stays armed and opens when
     that pop-up, or the F RESET / REBOOT / REPLACE confirm, has been closed. */
  if (batPopBackdrop && !lv_obj_has_flag(batPopBackdrop, LV_OBJ_FLAG_HIDDEN)) return;
  if (frPopBackdrop && !lv_obj_has_flag(frPopBackdrop, LV_OBJ_FLAG_HIDDEN)) return;
  batPanelArmed = false; /* batBackstop() re-arms on a later tick if it is still due */
  batWarnShow(millis());
}

/* Hold the battery for BAT_LONGPRESS_MS to open the reset pop-up. */
static void batBox_cb(lv_event_t *e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_PRESSED) {
    batPressMs = millis();
    batPressFired = false;
  } else if (c == LV_EVENT_PRESSING) {
    if (!batPressFired && (millis() - batPressMs) >= BAT_LONGPRESS_MS) {
      batPressFired = true;
      batShowPopup();
    }
  }
}

/* v1.5.1-35-M9N BUG FIX 2 — defined with buildPowerUI(); the two pop-up buttons below that change the source call it. */
static void powerRefresh();

/* Battery readout and its reset pop-up on scr_main (end of buildMainUI()). */
static void batBuildUI() {
  batBox = lv_obj_create(scr_main);
  lv_obj_set_size(batBox, 126, 36); /* v1.0.19-M9N-35 BUG FIX 1 — was 126 x 46: y 80-125 covered the top 8 px of the TOTAL reset button (y 118) in ROWS with the speed hidden */
  lv_obj_set_pos(batBox, 352, 80);
  lv_obj_set_style_bg_opa(batBox, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(batBox, 0, 0);
  lv_obj_set_style_radius(batBox, 0, 0);
  lv_obj_set_style_pad_all(batBox, 0, 0);
  lv_obj_set_style_shadow_width(batBox, 0, 0);
  lv_obj_clear_flag(batBox, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(batBox, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(batBox, batBox_cb, LV_EVENT_ALL, NULL);

  batIcon = lv_label_create(batBox);
  lv_label_set_text(batIcon, LV_SYMBOL_BATTERY_EMPTY);
  lv_obj_set_width(batIcon, 30);                                     /* v1.0.5-M9N-35 CHANGE 1 */
  lv_obj_set_style_text_align(batIcon, LV_TEXT_ALIGN_CENTER, 0);     /* v1.0.5-M9N-35 CHANGE 1 */
  lv_obj_set_pos(batIcon, 60, 5);  /* v1.0.5-M9N-35 CHANGE 1 — screen x 412-442, centred on the HDOP LED column (x 427); was (4, 5) */
  lv_obj_set_style_text_font(batIcon, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(batIcon, lv_color_hex(0x888899), 0);

  batTxt = lv_label_create(batBox);
  lv_label_set_text(batTxt, "--");
  /* v1.5.2-35-M9N BUG FIX 1 — the cache starts equal to what the label shows. It started empty, and
     since v1.3.4 the wired state writes an empty string: the first batRefresh() of a unit that
     boots WIRED compared "" with "" and wrote nothing, leaving this "--" beside the USB glyph until
     the source was next changed. */
  strncpy(batTxtCache, "--", sizeof(batTxtCache) - 1);
  lv_obj_set_pos(batTxt, 4, 5);    /* v1.0.5-M9N-35 CHANGE 1 — screen (356, 85), under "HDOP:"; was (30, 5) */
  lv_obj_set_style_text_font(batTxt, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(batTxt, lv_color_hex(0x888899), 0);

  /* v1.4.0-35-M9N CHANGE 3 — LOW / EMPTY badge. 108 x 36 at box x 17 = screen x 369-476, y 80-115.
     Not the full 126 px: in COLUMNS with the speed hidden TOTAL is centred in x 100-380 and its
     widest value (999.99, under 250 px) reaches about x 365 with its top near y 108, so a solid
     box from x 352 would cover the corner of the last digit. From x 369 it clears every layout:
     ROWS reset button at y 149 (speed shown) / y 118 (hidden), COLUMNS headers at y 141. The text is
     montserrat_14 on two lines (16 px each): "PLUG IN" is 60 px, the widest line. Not clickable, so
     a hold on it still reaches batBox_cb and opens the POWER pop-up. */
  batBadge = lv_obj_create(batBox);
  lv_obj_set_size(batBadge, 108, 36);
  lv_obj_set_pos(batBadge, 17, 0);
  lv_obj_set_style_bg_color(batBadge, lv_color_hex(0xCC2200), 0);
  lv_obj_set_style_bg_opa(batBadge, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(batBadge, 0, 0);
  lv_obj_set_style_radius(batBadge, 4, 0);
  lv_obj_set_style_pad_all(batBadge, 0, 0);
  lv_obj_set_style_shadow_width(batBadge, 0, 0);
  lv_obj_clear_flag(batBadge, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(batBadge, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(batBadge, LV_OBJ_FLAG_HIDDEN);
  batBadgeLbl = lv_label_create(batBadge);
  lv_label_set_text(batBadgeLbl, "LOW\nPLUG IN");
  lv_obj_set_style_text_font(batBadgeLbl, &lv_font_montserrat_14, 0);
  lv_obj_set_style_text_color(batBadgeLbl, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_text_align(batBadgeLbl, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_line_space(batBadgeLbl, 0, 0);
  lv_obj_center(batBadgeLbl);

  /* v1.3.2-35-M9N CHANGE 1 — lv_layer_top(), was scr_main. Parented to scr_main the panel could only
     appear over scr_main: CHARGED on the POWER screen unhid a backdrop on a screen that was not
     showing, so nothing happened until BACK, and then the pop-up was sitting there. The low-battery
     panel was moved to the top layer for the same reason in v1.1.30-M9N-35 BUG FIX 3. */
  batPopBackdrop = lv_obj_create(lv_layer_top());
  lv_obj_set_size(batPopBackdrop, 480, 320);
  lv_obj_set_pos(batPopBackdrop, 0, 0);
  lv_obj_set_style_bg_color(batPopBackdrop, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(batPopBackdrop, LV_OPA_50, 0);
  lv_obj_set_style_border_width(batPopBackdrop, 0, 0);
  lv_obj_set_style_radius(batPopBackdrop, 0, 0);
  lv_obj_set_style_pad_all(batPopBackdrop, 0, 0);
  lv_obj_clear_flag(batPopBackdrop, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(batPopBackdrop, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(batPopBackdrop, LV_OBJ_FLAG_HIDDEN);

  batPopPanel = lv_obj_create(batPopBackdrop);
  lv_obj_set_size(batPopPanel, 440, 210);
  lv_obj_set_pos(batPopPanel, 20, 55);
  lv_obj_set_style_bg_color(batPopPanel, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(batPopPanel, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(batPopPanel, 2, 0);
  lv_obj_set_style_border_color(batPopPanel, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_radius(batPopPanel, 12, 0);
  lv_obj_set_style_pad_all(batPopPanel, 0, 0);
  lv_obj_clear_flag(batPopPanel, LV_OBJ_FLAG_SCROLLABLE);

  batPopTitle = lv_label_create(batPopPanel);
  lv_label_set_text(batPopTitle, "POWER"); /* v1.0.6-M9N-35 CHANGE 1 — was "BATTERY CHARGED?" */
  lv_obj_set_size(batPopTitle, 436, 28);
  lv_obj_set_pos(batPopTitle, 0, 14);
  lv_obj_set_style_text_font(batPopTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_align(batPopTitle, LV_TEXT_ALIGN_CENTER, 0);

  batPopMsg = lv_label_create(batPopPanel);
  lv_label_set_text(batPopMsg, "");
  lv_obj_set_size(batPopMsg, 436, 70);
  lv_obj_set_pos(batPopMsg, 0, 56);
  lv_obj_set_style_text_font(batPopMsg, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_align(batPopMsg, LV_TEXT_ALIGN_CENTER, 0);

  /* v1.0.6-M9N-35 CHANGE 1 — three buttons, 136 x 55 at x 8 / 150 / 292 (were CANCEL / CONFIRM 200 x 55). */
  lv_obj_t *bCancel = makeBtn(batPopPanel, 8, 137, 136, 55, [](lv_event_t *) { batHidePopup(); });
  lv_obj_t *lCancel = makeBtnLabel(bCancel);
  lv_label_set_text(lCancel, "CANCEL");
  lv_obj_set_style_text_font(lCancel, &lv_font_montserrat_22, 0);

  lv_obj_t *bMid = makeBtn(batPopPanel, 150, 137, 136, 55, [](lv_event_t *) {
    batUsb = !batUsb;          /* USB <-> BATTERY; the estimate resumes where it stopped */
    batTickMs = millis();
    batSave();
    batHidePopup();
    batRefresh();
    /* v1.5.1-35-M9N BUG FIX 2 — both pop-ups show over any screen since v1.3.2, so this can run with
       POWER underneath (its CHARGED tile opens this pop-up). The source tile kept its old caption and
       glyph until POWER was left and re-entered. scr_power is null whenever that screen is not built. */
    if (scr_power) powerRefresh();
  });
  batPopMidLbl = makeBtnLabel(bMid);
  lv_label_set_text(batPopMidLbl, "WIRED"); /* v1.3.4-35-M9N CHANGE 1 — initial label, was "USB"; batShowPopup() sets the real one */
  lv_obj_set_style_text_font(batPopMidLbl, &lv_font_montserrat_22, 0);

  lv_obj_t *bConfirm = makeBtn(batPopPanel, 292, 137, 136, 55, [](lv_event_t *) {
    batUsedMah = 0.0f;
    batOnSec = 0;
    batMsAcc = 0;
    batKnown = true;
    useChg++; /* v1.5.0-35-M9N CHANGE 1 — USAGE: one charge, written now (it is the user's statement, not a running total) */
#ifndef ALTURA_BAT_TEST /* v1.5.3-35-M9N CHANGE 1 */
    usagePrefs.putULong("chg", useChg);
#endif
    /* v1.3.4-35-M9N BUG FIX 1 — batUsb is no longer touched here (was batUsb = false, "charged: back on
       battery"). CHARGED states that the PACK is full; WIRED / BATTERY states where power is coming
       from. They are independent facts with their own controls, and folding the second into the first
       meant pressing CHARGED while wired silently switched to BATTERY and started counting down on
       mains — the exact state behind the 2026-12-14 incident. Now: on BATTERY it sets full and counts
       on from full, as before; on WIRED it sets full and still counts nothing, and the estimate starts
       from full whenever the user switches to BATTERY. */
    batTickMs = millis();
    batSave();
    batHidePopup();
    batRefresh();
  });
  lv_obj_t *lConfirm = makeBtnLabel(bConfirm);
  lv_label_set_text(lConfirm, "CHARGED"); /* v1.0.6-M9N-35 CHANGE 1 — was CONFIRM */
  lv_obj_set_style_text_font(lConfirm, &lv_font_montserrat_22, 0);

  /* v1.0.7-M9N-35 CHANGE 1 — LOW BATTERY countdown pop-up on the top layer (shows over any screen). */
  batWarnBackdrop = lv_obj_create(lv_layer_top());
  lv_obj_set_size(batWarnBackdrop, 480, 320);
  lv_obj_set_pos(batWarnBackdrop, 0, 0);
  lv_obj_set_style_bg_color(batWarnBackdrop, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(batWarnBackdrop, LV_OPA_50, 0);
  lv_obj_set_style_border_width(batWarnBackdrop, 0, 0);
  lv_obj_set_style_radius(batWarnBackdrop, 0, 0);
  lv_obj_set_style_pad_all(batWarnBackdrop, 0, 0);
  lv_obj_clear_flag(batWarnBackdrop, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(batWarnBackdrop, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(batWarnBackdrop, LV_OBJ_FLAG_HIDDEN);

  batWarnPanel = lv_obj_create(batWarnBackdrop);
  lv_obj_set_size(batWarnPanel, 440, 210);
  lv_obj_set_pos(batWarnPanel, 20, 55);
  lv_obj_set_style_bg_color(batWarnPanel, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(batWarnPanel, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(batWarnPanel, 2, 0);
  lv_obj_set_style_border_color(batWarnPanel, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_radius(batWarnPanel, 12, 0);
  lv_obj_set_style_pad_all(batWarnPanel, 0, 0);
  lv_obj_clear_flag(batWarnPanel, LV_OBJ_FLAG_SCROLLABLE);

  batWarnTitle = lv_label_create(batWarnPanel);
  lv_label_set_text(batWarnTitle, "LOW BATTERY");
  lv_obj_set_size(batWarnTitle, 436, 28);
  lv_obj_set_pos(batWarnTitle, 0, 14);
  lv_obj_set_style_text_font(batWarnTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_align(batWarnTitle, LV_TEXT_ALIGN_CENTER, 0);

  batWarnMsg = lv_label_create(batWarnPanel);
  lv_label_set_text(batWarnMsg, "");
  lv_obj_set_size(batWarnMsg, 436, 70);
  lv_obj_set_pos(batWarnMsg, 0, 56);
  lv_obj_set_style_text_font(batWarnMsg, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_align(batWarnMsg, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t *bWarnCancel = makeBtn(batWarnPanel, 8, 137, 200, 55, [](lv_event_t *) {
    batHold = true;            /* v1.3.0-35-M9N CHANGE 1 — no warning for BAT_POSTPONE_MS (was: no shutdown) */
    batHoldUntil = millis() + BAT_POSTPONE_MS;
    batWarnHide();
  });
  lv_obj_t *lWarnCancel = makeBtnLabel(bWarnCancel);
  lv_label_set_text(lWarnCancel, "DISMISS"); /* v1.3.0-35-M9N CHANGE 1 — was "CANCEL", which cancelled a shutdown that no longer happens */
  lv_obj_set_style_text_font(lWarnCancel, &lv_font_montserrat_22, 0);

  lv_obj_t *bWarnUsb = makeBtn(batWarnPanel, 228, 137, 200, 55, [](lv_event_t *) {
    batUsb = true;             /* USB mode, as the POWER pop-up's USB button */
    batTickMs = millis();
    batSave();
    batWarnHide();
    batRefresh();
    if (scr_power) powerRefresh(); /* v1.5.1-35-M9N BUG FIX 2 — as the POWER pop-up above */
  });
  lv_obj_t *lWarnUsb = makeBtnLabel(bWarnUsb);
  lv_label_set_text(lWarnUsb, "WIRED"); /* v1.3.3-35-M9N CHANGE 1 — was "ON POWER"; v1.3.0-35-M9N CHANGE 1 — was "USB" */
  lv_obj_set_style_text_font(lWarnUsb, &lv_font_montserrat_22, 0);

  batRefresh();
}

void buildMainUI() {
  scr_main = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_main, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_main, LV_OPA_COVER, 0);

  /* v1.0.11-NeoGPS CHANGE 1 — GPS fix lv_led + static label.
       Replaces lblSignal GPS line. "GPS:" at (6,8); ledGps 14×14 at (38,9).
       Initial state: muted no-fix colour, led off.
       v1.0.26-NeoGPS CHANGE 3 — y shifted down beneath new HOLD button:
       lblGpsStatic y=8→44, ledGps/spinnerGps y=9→45. */
  lblGpsStatic = lv_label_create(scr_main);
  lv_label_set_text(lblGpsStatic, "GPS:");
  lv_obj_set_pos(lblGpsStatic, 9, 59); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblGpsStatic, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblGpsStatic, lv_color_hex(0x555577), 0);

  ledGps = lv_led_create(scr_main);
  lv_obj_set_size(ledGps, 18, 18); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(ledGps, 57, 60); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_bg_opa(ledGps, LV_OPA_COVER, 0);     /* v1.0.12: fix bg_opa=TRANSP default */
  lv_obj_set_style_radius(ledGps, LV_RADIUS_CIRCLE, 0); /* v1.0.13: fix square default */
  lv_obj_set_style_shadow_width(ledGps, 0, 0);            /* v1.3.3-NeoGPS-35 CHANGE 4 — LED glow off (theme default LV_DPX(15)) */
  lv_obj_set_style_shadow_spread(ledGps, 0, 0);           /* v1.3.3-NeoGPS-35 CHANGE 4 — theme default LV_DPX(5) */
  lv_led_on(ledGps);                                    /* always on; color encodes state */
  lv_led_set_color(ledGps, lv_color_hex(0x888899));     /* boot: muted grey (no fix) */

  /* v1.0.24-NeoGPS CHANGE 2 — GPS no-fix spinner.
       Same position and size as ledGps (38,45 14×14). Hidden at boot; shown by
       ui_update() in the no-fix branch while ledGps is hidden.
       v1.0.26-NeoGPS CHANGE 3 — y=9→45 to match ledGps.
       lv_conf.h: LV_USE_SPINNER must be 1. */
  spinnerGps = lv_spinner_create(scr_main);
  lv_obj_set_size(spinnerGps, 18, 18); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(spinnerGps, 57, 60); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_spinner_set_anim_params(spinnerGps, 1000, 60);
  lv_obj_set_style_arc_color(spinnerGps, lv_color_hex(0xCC2200), LV_PART_INDICATOR);
  lv_obj_set_style_arc_width(spinnerGps, 3, LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(spinnerGps, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_width(spinnerGps, 3, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(spinnerGps, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(spinnerGps, 0, 0);
  lv_obj_add_flag(spinnerGps, LV_OBJ_FLAG_HIDDEN); /* hidden until no-fix state */

  /* v1.0.11-NeoGPS CHANGE 2 — SATS fix-type lv_led + static label.
       Replaces lblSignal SATS line. "SAT:" at (6,62); ledSats 14×14 at (38,63).
       Initial state: muted NA colour, led off.
       v1.0.26-NeoGPS CHANGE 3 — y shifted down beneath new HOLD button:
       lblSatsStatic y=26→62, text "SATS:"→"SAT:"; ledSats y=27→63, x=44→38
       (aligns LED column with ledGps). */
  lblSatsStatic = lv_label_create(scr_main);
  lv_label_set_text(lblSatsStatic, "SAT:");
  lv_obj_set_pos(lblSatsStatic, 9, 83); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblSatsStatic, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblSatsStatic, lv_color_hex(0x555577), 0);

  ledSats = lv_led_create(scr_main);
  lv_obj_set_size(ledSats, 18, 18); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(ledSats, 57, 84); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_bg_opa(ledSats, LV_OPA_COVER, 0);     /* v1.0.12: fix bg_opa=TRANSP default */
  lv_obj_set_style_radius(ledSats, LV_RADIUS_CIRCLE, 0); /* v1.0.13: fix square default */
  lv_obj_set_style_shadow_width(ledSats, 0, 0);            /* v1.3.3-NeoGPS-35 CHANGE 4 — LED glow off (theme default LV_DPX(15)) */
  lv_obj_set_style_shadow_spread(ledSats, 0, 0);           /* v1.3.3-NeoGPS-35 CHANGE 4 — theme default LV_DPX(5) */
  lv_led_on(ledSats);                                    /* always on; color encodes state */
  lv_led_set_color(ledSats, lv_color_hex(0x888899));     /* boot: muted grey (NA) */

  // HOLD button: top-left, top bar — matches btnMenu size (100×36) at y=4.
  // v1.0.19-NeoGPS CHANGE 1 — LV_OBJ_FLAG_CHECKABLE + LV_EVENT_VALUE_CHANGED.
  // LVGL now tracks checked/unchecked state natively; hold_cb logic unchanged.
  // v1.0.26-NeoGPS CHANGE 1 — repositioned from (4,46,60×28) to (6,4,100×36).
  btnHold = makeBtn(scr_main, 9, 5, 150, 48, hold_cb, LV_EVENT_VALUE_CHANGED); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_add_flag(btnHold, LV_OBJ_FLAG_CHECKABLE);
  lblHold = makeBtnLabel(btnHold);
  lv_label_set_text(lblHold, LV_SYMBOL_PAUSE " HOLD");
  lv_obj_set_style_text_font(lblHold, &lv_font_montserrat_24, 0); /* v1.3.8-NeoGPS-35 CHANGE 2 — was 18; v1.2.0-NeoGPS-35 CHANGE 1 */ /* v1.0.65-NeoGPS CHANGE 1 — 12→14 to match lblMenu */

  // Clock: centred in the gap between HOLD (right edge x=106) and MENU (left edge x=214).
  // v1.0.26-NeoGPS CHANGE 2 — x=80→108, y=4→12, w=160→104.
  // Gap = 108px; label w=104px (2px margin each side).
  // v1.0.27-NeoGPS CHANGE 1 — h=20→16 (tightens bottom edge to y=28, reducing
  // vertical overlap with speedCont at y=24). Font montserrat_12→14, locked to
  // montserrat regardless of selected display font (see applyFont CHANGE 2).
  // v1.0.34-NeoGPS CHANGE 2 — h=16→22, y=12→9: tinted pill container.
  //   Pill vertically centres in 36px button row: y = 4 + (36-22)/2 = 11 → 9 (optical).
  //   bg_color: theme fg at LV_OPA_15 — tracks applyTheme(). radius=11 (pill shape).
  //   Revert: restore h=16, y=12; remove bg_color/bg_opa/radius/border/pad lines.
  // v1.0.36-NeoGPS BUG FIX 1 — lv_label_set_long_mode(LV_LABEL_LONG_CLIP) added.
  //   Root cause: lv_label in LVGL 9 defaults to LV_LABEL_LONG_SCROLL_CIRCULAR,
  //   which collapses the rendered width to the text content width, causing
  //   lv_obj_set_style_text_align CENTER to have no effect (nothing to centre
  //   against). Setting CLIP locks the label to its declared 104px width so
  //   the text centres correctly within the pill.
  //   Revert: remove lv_label_set_long_mode line.
  lblClock = lv_label_create(scr_main);
  lv_label_set_text(lblClock, "--:--:--");                   /* v1.0.61-NeoGPS — "HH:MM:SS" → "--:--:--" (safe placeholder for DSEG7 glyph coverage) */
  lv_label_set_long_mode(lblClock, LV_LABEL_LONG_CLIP);      /* v1.0.36-NeoGPS BUG FIX 1 */
  lv_obj_set_size(lblClock, 156, 48); /* v1.1.0-NeoGPS-35 CHANGE 1 */                        /* v1.0.59-NeoGPS — h=22→36 (match top-bar buttons) */
  lv_obj_set_pos(lblClock, 162, 5); /* v1.1.0-NeoGPS-35 CHANGE 1 */                          /* v1.0.59-NeoGPS — y=9→4 (top-align with buttons) */
  lv_obj_set_style_text_font(lblClock, FONT_SEGMENT7_32, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* Segment7 32 + DSEG7 colon: 6×18.75 + 2×6.4 = 125 px in the 156 px pill; v1.0.67-NeoGPS */
  lv_obj_set_style_text_letter_space(lblClock, 0, 0);        /* v1.0.67-NeoGPS — -4→0 (natural spacing; 6×14.06 + 2×7.5 = 99.4px fits 104px pill with 4.6px margin) */
  lv_obj_set_style_text_color(lblClock, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(lblClock, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_bg_color(lblClock, lv_color_hex(0x1A2A6C), 0); /* v1.0.34-NeoGPS CHANGE 2 */
  lv_obj_set_style_bg_opa(lblClock, LV_OPA_10, 0);                /* v1.0.34-NeoGPS CHANGE 2 */
  lv_obj_set_style_radius(lblClock, 15, 0); /* v1.1.0-NeoGPS-35 CHANGE 1 */                       /* v1.0.34-NeoGPS CHANGE 2 */
  lv_obj_set_style_border_width(lblClock, 0, 0);                  /* v1.0.34-NeoGPS CHANGE 2 */
  lv_obj_set_style_pad_top(lblClock, 10, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* (48-28)/2 for Segment7 32 line_height 28; v1.1.0 was 14 for Segment7 24; v1.0.69-NeoGPS BUG FIX 2 — 4→8: centres Segment7 24 line_height=20 in 36px pill ((36-20)/2=8); prior value 4 was correct for B612/Montserrat line_height=28 */
  lv_obj_set_style_pad_bottom(lblClock, 0, 0);                    /* v1.0.37-NeoGPS BUG FIX 1 */
  lv_obj_set_style_pad_left(lblClock, 0, 0);                      /* v1.0.37-NeoGPS BUG FIX 1 */
  lv_obj_set_style_pad_right(lblClock, 0, 0);                     /* v1.0.37-NeoGPS BUG FIX 1 */
  /* v1.2.0-35-M9N CHANGE 2 — the pill becomes interactive. It was a plain lv_label with no
     CLICKABLE flag and no callbacks, so nothing that worked before changes here.
     LV_EVENT_SHORT_CLICKED, not LV_EVENT_CLICKED: CLICKED also fires on release after a long
     press, so entering or leaving StageTrigger would immediately be followed by a phantom tap.
     The 2 s hold is lv_indev_set_long_press_time(indev, 2000), the same global the TRIP/TOTAL
     adjust controls use — no new constant. */
  lv_obj_add_flag(lblClock, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(lblClock, clock_pill_tap_cb, LV_EVENT_SHORT_CLICKED, NULL);
  lv_obj_add_event_cb(lblClock, clock_pill_hold_cb, LV_EVENT_LONG_PRESSED, NULL);

  // MENU button: top-right
  btnMenu = makeBtn(scr_main, 321, 5, 150, 48, menu_cb); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_t *lblMenu = makeBtnLabel(btnMenu);
  lv_label_set_text(lblMenu, LV_SYMBOL_SETTINGS " MENU");
  lv_obj_set_style_text_font(lblMenu, &lv_font_montserrat_24, 0); /* v1.3.8-NeoGPS-35 CHANGE 2 — was 18; v1.2.0-NeoGPS-35 CHANGE 1 */

  // Speed container — file-scope; tap cycles spd/avg/max view (v1.0.10-NeoGPS CHANGE 1)
  // v1.0.19-NeoGPS CHANGE 3 — converted from lv_obj_create to lv_btn_create so the
  // tap target provides visible press feedback (translucent bg flash). Default state
  // keeps LV_OPA_TRANSP so the container remains visually invisible; LV_STATE_PRESSED
  // applies a brief LV_OPA_20 bg flash for tactile confirmation on the dashboard.
  // The theme-colour pressed style is applied by applyTheme(). Tap logic unchanged.
  speedCont = lv_btn_create(scr_main);
  lv_obj_set_size(speedCont, SPD35_CONT_W, SPD35_CONT_H); /* v1.3.8-NeoGPS-35 CHANGE 1 — was 300 x 80 (v1.1.0-NeoGPS-35 CHANGE 1) */ /* v1.0.68-NeoGPS BUG FIX — h=52→60; bottom stays at y=92, gains 8px headroom for DSEG7 48pt box_h=48 under flex-end alignment */
  lv_obj_set_pos(speedCont, SPD35_CONT_X, SPD35_CONT_Y); /* v1.3.8-NeoGPS-35 CHANGE 1 — same (90, 48); v1.1.0-NeoGPS-35 CHANGE 1 */   /* v1.0.71-NeoGPS CHANGE 1 — y=32→36; glyph top moves y=44→52, 24px below pill bottom; bottom edge 92→96, 10px above lblOdoHdr */
  lv_obj_set_style_bg_opa(speedCont, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(speedCont, 0, 0);
  lv_obj_set_style_pad_all(speedCont, 0, 0);
  lv_obj_set_style_shadow_width(speedCont, 0, 0); /* lv_btn default shadow — remove */
  lv_obj_set_style_radius(speedCont, 0, 0);       /* lv_btn default radius — remove */
  /* v1.3.8-NeoGPS-35 CHANGE 1 — flex row removed (was LV_FLEX_FLOW_ROW,
     CENTER / END / CENTER): the unit and digits are placed separately by
     absolute positions. Not scrollable. */
  lv_obj_clear_flag(speedCont, LV_OBJ_FLAG_SCROLLABLE);

  lblSpeed = lv_label_create(speedCont);
  lv_label_set_text(lblSpeed, "0");
  lv_label_set_long_mode(lblSpeed, LV_LABEL_LONG_CLIP);  /* v1.0.69-NeoGPS BUG FIX 1 — prevents scroll-circular mode with wide fonts (e.g. DSEG7 48) that collapse text to a rectangle */
  lv_obj_set_style_text_font(lblSpeed, &spd35_montserrat, 0); /* v1.3.8-NeoGPS-35 CHANGE 1 — was &montserrat_64; applyFont() sets the selected family and position */
  lv_obj_set_style_text_color(lblSpeed, lv_color_hex(0x1A2A6C), 0);

  lblSpeedUnit = lv_label_create(speedCont);
  lv_label_set_text(lblSpeedUnit, cfgSpdUnit ? "km/h" : "mph"); /* v1.0.11-M9N-35 CHANGE 3 — from the SPEED UNITS setting; was #ifdef ALTURA_RICHO */
  lv_obj_set_style_text_font(lblSpeedUnit, &lv_font_montserrat_16, 0); /* v1.3.8-NeoGPS-35 CHANGE 1 — was 18; v1.2.0-NeoGPS-35 CHANGE 1 */ /* v1.0.41-NeoGPS CHANGE 1 — 16→14pt */
  lv_obj_set_style_text_color(lblSpeedUnit, lv_color_hex(0x1A2A6C), 0);
  /* v1.3.8-NeoGPS-35 CHANGE 1 — centred above the digits, fixed; was a flex
     item right of the digits with pad_bottom 8 (removed). */
  lv_obj_align(lblSpeedUnit, LV_ALIGN_TOP_MID, (SPD35_CENTER_X - SPD35_CONT_X) - SPD35_CONT_W / 2, SPD35_UNIT_Y - SPD35_CONT_Y);

  // Tap handler — cycles speedViewIdx: 0=spd, 1=avg, 2=max (v1.0.10-NeoGPS CHANGE 1).
  // Ignored while frozen. uiCacheSpeedViewIdx invalidated to force immediate label refresh.
  lv_obj_add_event_cb(
    speedCont, [](lv_event_t *) {
      if (!holdDisplay) {
        speedViewIdx = (speedViewIdx + 1) % 3;
        uiCacheSpeedViewIdx = -1;
      }
    },
    LV_EVENT_CLICKED, NULL);

  // TOTAL header
  // v1.0.35-NeoGPS CHANGE 1 — y=110→96, h=22→20 (reclaims space freed by divMain removal).
  // v1.0.40-NeoGPS CHANGE 1 — y=96→106 (Option C: +10px gap between speedCont and odo zone).
  lblOdoHdr = lv_label_create(scr_main);
  lv_label_set_text(lblOdoHdr, "TOTAL");
  lv_obj_set_pos(lblOdoHdr, 0, 141); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_size(lblOdoHdr, 240, 27); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblOdoHdr, &lv_font_montserrat_22, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblOdoHdr, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(lblOdoHdr, LV_TEXT_ALIGN_CENTER, 0);

  /* v1.0.17-NeoGPS CHANGE 2 — TOTAL readout: lv_spangroup replaces odoCont flex container.
       v1.0.35-NeoGPS CHANGE 1 — y=134→118, h=50→66; spanOdoUnit removed ("mi" dropped);
       number font bumped 36pt→40pt via applyFont(). Same bottom edge (184) as before.
       v1.0.40-NeoGPS CHANGE 1 — y=118→128, h=66→56 (Option C: odo zone pushed down 10px;
       bottom edge stays at 184). Revert: restore y=118, h=66. */
  spanOdo = lv_spangroup_create(scr_main);
  lv_obj_set_size(spanOdo, 240, 75); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(spanOdo, 0, 171); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_spangroup_set_align(spanOdo, LV_TEXT_ALIGN_RIGHT); /* v1.0.14-M9N-35 CHANGE 1 — was CENTER */
  lv_spangroup_set_mode(spanOdo, LV_SPAN_MODE_FIXED);
  lv_obj_set_style_bg_opa(spanOdo, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(spanOdo, 0, 0);
  lv_obj_set_style_pad_all(spanOdo, 0, 0);

  spanOdoNum = lv_spangroup_new_span(spanOdo);
  lv_span_set_text(spanOdoNum, "0.00");
  lv_style_set_text_font(lv_span_get_style(spanOdoNum), &montserrat_56); /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* v1.0.87-NeoGPS CHANGE 4 — was montserrat_40 (M9V parity) */
  lv_style_set_text_color(lv_span_get_style(spanOdoNum), lv_color_hex(0x1A2A6C));

  lv_spangroup_refr_mode(spanOdo);
  /* v1.0.11-M9N-35 CHANGE 7 — 2 s hold on the TOTAL number opens ADJ TOTAL */
  lv_obj_add_flag(spanOdo, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(spanOdo, odo_longpress_cb, LV_EVENT_LONG_PRESSED, NULL);

  // TRIP header
  // v1.0.35-NeoGPS CHANGE 1 — y=110→96, h=22→20 (matches TOTAL header).
  // v1.0.40-NeoGPS CHANGE 1 — y=96→106 (matches TOTAL header).
  lblIntHdr = lv_label_create(scr_main);
  lv_label_set_text(lblIntHdr, "TRIP");
  lv_obj_set_pos(lblIntHdr, 240, 141); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_size(lblIntHdr, 240, 27); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblIntHdr, &lv_font_montserrat_22, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblIntHdr, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(lblIntHdr, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_add_flag(lblIntHdr, LV_OBJ_FLAG_CLICKABLE);                          /* v1.0.74-NeoGPS CHANGE 10 — tap toggles TRIP/RECCE */
  lv_obj_add_event_cb(lblIntHdr, toggleRecceMode_cb, LV_EVENT_SHORT_CLICKED, NULL); /* v1.0.74-NeoGPS CHANGE 10; v1.0.11-M9N-35 CHANGE 7 — SHORT_CLICKED (a hold must not also cycle) */

  /* v1.0.17-NeoGPS CHANGE 2 — TRIP readout: lv_spangroup replaces intCont flex container.
       v1.0.35-NeoGPS CHANGE 1 — y=134→118, h=50→66; spanIntUnit removed ("mi" dropped);
       number font bumped 36pt→40pt via applyFont(). Same bottom edge (184) as before.
       v1.0.40-NeoGPS CHANGE 1 — y=118→128, h=66→56 (matches spanOdo). Revert: restore y=118, h=66. */
  spanInt = lv_spangroup_create(scr_main);
  lv_obj_set_size(spanInt, 240, 75); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(spanInt, 240, 171); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_spangroup_set_align(spanInt, LV_TEXT_ALIGN_RIGHT); /* v1.0.14-M9N-35 CHANGE 1 — was CENTER */
  lv_spangroup_set_mode(spanInt, LV_SPAN_MODE_FIXED);
  lv_obj_set_style_bg_opa(spanInt, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(spanInt, 0, 0);
  lv_obj_set_style_pad_all(spanInt, 0, 0);

  spanIntNum = lv_spangroup_new_span(spanInt);
  lv_span_set_text(spanIntNum, "0.00");
  lv_style_set_text_font(lv_span_get_style(spanIntNum), &montserrat_56); /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* v1.0.87-NeoGPS CHANGE 4 — was montserrat_40 (M9V parity) */
  lv_style_set_text_color(lv_span_get_style(spanIntNum), lv_color_hex(0x1A2A6C));

  lv_spangroup_refr_mode(spanInt);
  lv_obj_add_flag(spanInt, LV_OBJ_FLAG_CLICKABLE);                          /* v1.0.74-NeoGPS CHANGE 10 — tap toggles TRIP/RECCE */
  lv_obj_add_event_cb(spanInt, toggleRecceMode_cb, LV_EVENT_SHORT_CLICKED, NULL); /* v1.0.74-NeoGPS CHANGE 10; v1.0.11-M9N-35 CHANGE 7 — SHORT_CLICKED */
  lv_obj_add_event_cb(spanInt, int_longpress_cb, LV_EVENT_LONG_PRESSED, NULL);    /* v1.0.11-M9N-35 CHANGE 7 — 2 s hold opens ADJ TRIP / ADJ RECCE */

  // CLR ODO — long press clears total odometer.
  // v1.0.19-NeoGPS CHANGE 2 — replaced custom 200 ms timer approach with a
  // CSS-style lv_style_transition on LV_STATE_PRESSED (1800 ms ease-in colour
  // animation). makeClrBtn() wraps makeBtn + LONG_PRESSED_REPEAT + style attach.
  // initClrBtnStyle must be called before makeClrBtn; Altura default btn/pressed
  // colours used here — applyTheme() will re-init with the restored NVS theme.
  // v1.0.32-NeoGPS CHANGE 1 — transition replaced by arc overlay; see makeClrArc.
  // v1.0.42-NeoGPS CHANGE 1 — arc overlay replaced by left-to-right fill child.
  initClrBtnStyle(0x8A8A8A, 0x8A8A8A);
  btnClearOdo = makeClrBtn(scr_main, 8, 248, 225, 67); /* v1.1.0-NeoGPS-35 CHANGE 1 */  /* v1.0.82-NeoGPS CHANGE 5 — unused cb arg removed */
  /* v1.0.42-NeoGPS CHANGE 1 — fill child created BEFORE label so it z-orders below */
  fillOdo = makeClrFill(btnClearOdo, 67); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_add_event_cb(btnClearOdo, clrOdoPress_cb, LV_EVENT_PRESSED, NULL);      /* v1.0.32 */
  lv_obj_add_event_cb(btnClearOdo, clrOdoRelease_cb, LV_EVENT_RELEASED, NULL);   /* v1.0.32 */
  lv_obj_add_event_cb(btnClearOdo, clrOdoRelease_cb, LV_EVENT_PRESS_LOST, NULL); /* v1.0.32 */
  lblClearOdo = makeBtnLabel(btnClearOdo); /* v1.0.11-M9N-35 CHANGE 4 — file scope (was local lblCO); layoutMain() sets the font */
  lv_label_set_text(lblClearOdo, FA_UNDO_SYMBOL); /* v1.0.14-M9N-35 CHANGE 1 — was "RESET" */                            /* v1.0.30-NeoGPS CHANGE 2; v1.0.87-NeoGPS CHANGE 3 — was "CLR TOTAL" */
  lv_obj_set_style_text_font(lblClearOdo, &fa_undo_48, 0); /* v1.0.14-M9N-35 CHANGE 1 — was &lv_font_montserrat_40 */ /* v1.3.8-NeoGPS-35 CHANGE 3 — was 24; v1.2.0-NeoGPS-35 CHANGE 1 */ /* v1.0.30-NeoGPS CHANGE 3 */

  // CLR TRIP — long press clears interval trip.
  // v1.0.42-NeoGPS CHANGE 1 — fill overlay replaces arc overlay.
  btnClearInt = makeClrBtn(scr_main, 248, 248, 225, 67); /* v1.1.0-NeoGPS-35 CHANGE 1 */  /* v1.0.82-NeoGPS CHANGE 5 — unused cb arg removed */
  /* v1.0.42-NeoGPS CHANGE 1 — fill child created BEFORE label so it z-orders below */
  fillInt = makeClrFill(btnClearInt, 67); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_add_event_cb(btnClearInt, clrIntPress_cb, LV_EVENT_PRESSED, NULL);      /* v1.0.32 */
  lv_obj_add_event_cb(btnClearInt, clrIntRelease_cb, LV_EVENT_RELEASED, NULL);   /* v1.0.32 */
  lv_obj_add_event_cb(btnClearInt, clrIntRelease_cb, LV_EVENT_PRESS_LOST, NULL); /* v1.0.32 */
  lblClearInt = makeBtnLabel(btnClearInt);
  lv_label_set_text(lblClearInt, FA_UNDO_SYMBOL); /* v1.0.14-M9N-35 CHANGE 1 — was "RESET" */                            /* v1.0.30-NeoGPS CHANGE 2; v1.0.74 — promoted to file-scope lblClearInt; v1.0.87-NeoGPS CHANGE 3 — was "CLR TRIP" */
  lv_obj_set_style_text_font(lblClearInt, &fa_undo_48, 0); /* v1.0.14-M9N-35 CHANGE 1 — was &lv_font_montserrat_40 */ /* v1.3.8-NeoGPS-35 CHANGE 3 — was 24; v1.2.0-NeoGPS-35 CHANGE 1 */ /* v1.0.30-NeoGPS CHANGE 3 */

  // v1.0.42-NeoGPS CHANGE 1 — fill timers (replace arc timers).
  // Timers created paused; resumed on LV_EVENT_PRESSED, paused on LV_EVENT_RELEASED.
  // Period 50 ms; v1.0.69-NeoGPS CHANGE 2 — 20 ticks × CLR_BTN_W/20 px = full fill over 1000 ms.
  clrOdoFillTimer = lv_timer_create(clrOdoFill_timer_cb, 50, NULL);
  lv_timer_pause(clrOdoFillTimer);
  clrIntFillTimer = lv_timer_create(clrIntFill_timer_cb, 50, NULL);
  lv_timer_pause(clrIntFillTimer);

  /* v1.0.11-NeoGPS CHANGE 3 — HDOP lv_led + static label.
       MENU button: x=214, w=100, center=264.
       "HDOP:" renders ~44px at montserrat_12. Group = 44+4+14 = 62px.
       Group x = 264 - 62/2 = 233. LED x = 233 + 44 + 4 = 281.
       v1.0.14: x adjusted (label 238→233, LED 276→281) to clear text overlap. */
  lblHdopStatic = lv_label_create(scr_main);
  lv_label_set_text(lblHdopStatic, "HDOP:");
  lv_obj_set_pos(lblHdopStatic, 356, 61); /* v1.2.0-NeoGPS-35 CHANGE 1 — MENU centre 396 - (58+4+18)/2 at Montserrat 16; v1.1.0 was 363 */
  lv_obj_set_style_text_font(lblHdopStatic, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblHdopStatic, lv_color_hex(0x555577), 0);

  ledHdop = lv_led_create(scr_main);
  lv_obj_set_size(ledHdop, 18, 18); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(ledHdop, 418, 60); /* v1.2.0-NeoGPS-35 CHANGE 1 — 356+58+4; v1.1.0 was 411 */
  lv_obj_set_style_bg_opa(ledHdop, LV_OPA_COVER, 0);     /* v1.0.12: fix bg_opa=TRANSP default */
  lv_obj_set_style_radius(ledHdop, LV_RADIUS_CIRCLE, 0); /* v1.0.13: fix square default */
  lv_obj_set_style_shadow_width(ledHdop, 0, 0);            /* v1.3.3-NeoGPS-35 CHANGE 4 — LED glow off (theme default LV_DPX(15)) */
  lv_obj_set_style_shadow_spread(ledHdop, 0, 0);           /* v1.3.3-NeoGPS-35 CHANGE 4 — theme default LV_DPX(5) */
  lv_led_on(ledHdop);                                    /* always on; color encodes state */
  lv_led_set_color(ledHdop, lv_color_hex(0x888899));     /* boot: muted grey (no fix) */

  /* v1.0.24-NeoGPS CHANGE 2 — HDOP no-fix spinner.
       Same position and size as ledHdop (281,45 14×14). Hidden at boot; shown by
       ui_update() when h >= 99.0 while ledHdop is hidden.
       lv_conf.h: LV_USE_SPINNER must be 1. */
  spinnerHdop = lv_spinner_create(scr_main);
  lv_obj_set_size(spinnerHdop, 18, 18); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(spinnerHdop, 418, 60); /* v1.2.0-NeoGPS-35 CHANGE 1 — matches ledHdop */
  lv_spinner_set_anim_params(spinnerHdop, 1000, 60);
  lv_obj_set_style_arc_color(spinnerHdop, lv_color_hex(0xCC2200), LV_PART_INDICATOR);
  lv_obj_set_style_arc_width(spinnerHdop, 3, LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(spinnerHdop, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_width(spinnerHdop, 3, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(spinnerHdop, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(spinnerHdop, 0, 0);
  lv_obj_add_flag(spinnerHdop, LV_OBJ_FLAG_HIDDEN); /* hidden until no-fix state */

  batBuildUI(); /* v1.0.4-M9N-35 CHANGE 1 — battery readout + reset pop-up (created last: on top) */
}

// --- Menu screen ---
// 3×2 tile grid: [GENERAL] [GPS] [CLOCK] / [DISPLAY] [BUTTON] [F RST/RBT]
// (v1.0.11-M9N-35 CHANGE 1 — BRIGHT / THEME / FONT moved to scr_display)
// Tile size: 88×80 px. H gap: 8 px. Total: 3×88+2×8 = 280 px → left margin 20 px.
// V gap: 10 px. Row 1 y=51, Row 2 y=51+80+10=141. Version label y=230.
void buildMenuUI() {
  scr_menu = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_menu, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_menu, LV_OPA_COVER, 0);

  lblMenuTitle = lv_label_create(scr_menu);
  lv_label_set_text(lblMenuTitle, "MENU");
  lv_obj_set_pos(lblMenuTitle, 15, 16); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblMenuTitle, &lv_font_montserrat_22, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblMenuTitle, lv_color_hex(0x1A2A6C), 0);

  lblMenuVersion = lv_label_create(scr_menu);
  lv_label_set_text(lblMenuVersion, MENU_VERSION_TEXT) /* v1.0.15-M9N-35 CHANGE 1 — was "Altura " FIRMWARE_VERSION */;
  lv_obj_set_size(lblMenuVersion, 300, 21); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(lblMenuVersion, 90, 299); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblMenuVersion, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblMenuVersion, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(lblMenuVersion, LV_TEXT_ALIGN_CENTER, 0);

  btnMenuBack = makeBtn(scr_menu, 321, 5, 150, 48, back_to_main_cb); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_t *lblBack = makeBtnLabel(btnMenuBack);
  lv_label_set_text(lblBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblBack, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px; v1.2.0-NeoGPS-35 CHANGE 1 */

  // v1.0.55-NeoGPS — btnCalTouch block removed with calibration subsystem.
  // Previously occupied x=116, y=4, size 88x36 in the menu header.
  // The gap is intentional per user direction; no widget shifted to fill it.

  divMenu = lv_obj_create(scr_menu);
  lv_obj_set_size(divMenu, 480, 2); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(divMenu, 0, 61); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_bg_color(divMenu, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divMenu, LV_OPA_COVER, 0); /* v1.0.33-M9N-35 BUG FIX 1 — was unset (transparent with the default theme off) */
  lv_obj_set_style_border_width(divMenu, 0, 0);
  lv_obj_set_style_pad_all(divMenu, 0, 0);

#ifdef ALTURA_GPX_LOGGER
  /* v1.0.49-M9N-35 CHANGE 2 — logger variant: 4 x 2 tiles (TIMER and WI-FI added): 4*102 + 3*10 = 438 -> 21 px margins */
  const int32_t TW = 102;
  const int32_t TH = 107;
  const int32_t HGAP = 10;
  const int32_t VGAP = 13;
  const int32_t X0 = 21;
#else
  const int32_t TW = 132; /* tile width — v1.1.0-NeoGPS-35 CHANGE 1: was 88 */
  const int32_t TH = 107; /* tile height — v1.1.0-NeoGPS-35 CHANGE 1: was 80 */
  const int32_t HGAP = 12; /* v1.1.0-NeoGPS-35 CHANGE 1 */
  const int32_t VGAP = 13; /* v1.1.0-NeoGPS-35 CHANGE 1 */
  const int32_t X0 = 30; /* v1.1.0-NeoGPS-35 CHANGE 1 */ /* 3*132+2*12 = 420 → 30 px margins */
#endif
  const int32_t X1 = X0 + TW + HGAP;
  const int32_t X2 = X1 + TW + HGAP;
  const int32_t Y0 = 68; /* v1.1.0-NeoGPS-35 CHANGE 1 */
  const int32_t Y1 = Y0 + TH + VGAP;

  // Row 1: GENERAL | GPS | CLOCK
  /* v1.0.11-M9N-35 CHANGE 1 — GENERAL tile in the old BRIGHT slot */
  tileGeneral = makeTile(scr_menu, X0, Y0, TW, TH, open_general_cb);
  iconGeneral = lv_label_create(tileGeneral);
  lv_label_set_text(iconGeneral, FA_SLIDERS_SYMBOL); /* FA sliders-h U+F1DE */
  lv_obj_set_style_text_font(iconGeneral, &fa_sliders_48, 0);
  lv_obj_set_style_text_color(iconGeneral, lv_color_hex(0xD9D9D9), 0);
  capGeneral = lv_label_create(tileGeneral);
  lv_label_set_text(capGeneral, "GENERAL");
  lv_obj_set_style_text_font(capGeneral, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(capGeneral, lv_color_hex(0xD9D9D9), 0);

  // GPS tile
  tileGpsMenu = makeTile(scr_menu, X1, Y0, TW, TH, open_gps_cb);
  iconGps = lv_label_create(tileGpsMenu);
  lv_label_set_text(iconGps, LV_SYMBOL_GPS);
  lv_obj_set_style_text_font(iconGps, &lv_font_montserrat_48, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(iconGps, lv_color_hex(0xD9D9D9), 0);
  capGps = lv_label_create(tileGpsMenu);
  lv_label_set_text(capGps, "GPS");
  lv_obj_set_style_text_font(capGps, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(capGps, lv_color_hex(0xD9D9D9), 0);

  // Clock tile
  tileClock = makeTile(scr_menu, X2, Y0, TW, TH, open_clock_cb);
  iconClk = lv_label_create(tileClock);
  lv_label_set_text(iconClk, FA_CLOCK_SYMBOL);          /* v1.0.30-NeoGPS CHANGE 1 — FA clock U+F017 */
  lv_obj_set_style_text_font(iconClk, &fa_clock_48, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* v1.0.30-NeoGPS CHANGE 1 */
  lv_obj_set_style_text_color(iconClk, lv_color_hex(0xD9D9D9), 0);
  capClk = lv_label_create(tileClock);
  lv_label_set_text(capClk, "CLOCK");
  lv_obj_set_style_text_font(capClk, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(capClk, lv_color_hex(0xD9D9D9), 0);

  // Row 2: DISPLAY | BUTTON | F RESET
  /* v1.0.11-M9N-35 CHANGE 1 — DISPLAY tile (opens scr_display) in the old THEME slot */
  tileDisplay = makeTile(scr_menu, X0, Y1, TW, TH, open_display_cb);
  iconDisplay = lv_label_create(tileDisplay);
  lv_label_set_text(iconDisplay, FA_DESKTOP_SYMBOL); /* FA desktop U+F108 */
  lv_obj_set_style_text_font(iconDisplay, &fa_desktop_48, 0);
  lv_obj_set_style_text_color(iconDisplay, lv_color_hex(0xD9D9D9), 0);
  capDisplay = lv_label_create(tileDisplay);
  lv_label_set_text(capDisplay, "DISPLAY");
  lv_obj_set_style_text_font(capDisplay, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(capDisplay, lv_color_hex(0xD9D9D9), 0);

  /* v1.0.11-M9N-35 CHANGE 8 — BUTTON tile (opens scr_button) in the old FONT slot */
  tileButton = makeTile(scr_menu, X1, Y1, TW, TH, open_button_cb);
  iconButton = lv_label_create(tileButton);
  lv_label_set_text(iconButton, LV_SYMBOL_BLUETOOTH);
  lv_obj_set_style_text_font(iconButton, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(iconButton, lv_color_hex(0xD9D9D9), 0);
  capButton = lv_label_create(tileButton);
  lv_label_set_text(capButton, "BUTTON");
  lv_obj_set_style_text_font(capButton, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(capButton, lv_color_hex(0xD9D9D9), 0);

#ifdef ALTURA_GPX_LOGGER
  /* v1.0.49-M9N-35 CHANGE 2 — TIMER (row 1, 4th) and WI-FI (row 2, 3rd); F RST/RBT moves to row 2, 4th */
  const int32_t X3 = X2 + TW + HGAP;
  tileTimer = makeTile(scr_menu, X3, Y0, TW, TH, open_timer_cb);
  iconTimer = lv_label_create(tileTimer);
  lv_label_set_text(iconTimer, "\xEF\x8B\xB2"); /* v1.1.27-M9N-35 CHANGE 3 — FontAwesome stopwatch U+F2F2; was LV_SYMBOL_CHARGE (a lightning bolt) */
  lv_obj_set_style_text_font(iconTimer, &fa_stopwatch_48, 0); /* v1.1.27-M9N-35 CHANGE 3 — was montserrat_48 */
  capTimer = lv_label_create(tileTimer);
  lv_label_set_text(capTimer, "TIMER");
  lv_obj_set_style_text_font(capTimer, &lv_font_montserrat_16, 0);
  tileWifi = makeTile(scr_menu, X2, Y1, TW, TH, open_wifi_cb);
  iconWifi = lv_label_create(tileWifi);
  lv_label_set_text(iconWifi, "\xEF\x93\x97"); /* v1.0.56-M9N-35 CHANGE 2 — FontAwesome route U+F4D7; was LV_SYMBOL_WIFI */
  lv_obj_set_style_text_font(iconWifi, &fa_route_48, 0); /* v1.0.56-M9N-35 CHANGE 2 — was montserrat_48 */
  capWifi = lv_label_create(tileWifi);
  lv_label_set_text(capWifi, "GPX LOG"); /* v1.0.56-M9N-35 CHANGE 2 — was "WI-FI" */
  lv_obj_set_style_text_font(capWifi, &lv_font_montserrat_16, 0);
  for (lv_obj_t *l : { iconTimer, capTimer, iconWifi, capWifi }) lv_obj_set_style_text_color(l, lv_color_hex(0xD9D9D9), 0);
#endif
  // Factory reset tile — dark red, always; signals danger independent of theme
  tilePower = lv_btn_create(scr_menu);
  lv_obj_set_size(tilePower, TW, TH);
#ifdef ALTURA_GPX_LOGGER
  lv_obj_set_pos(tilePower, X3, Y1); /* v1.0.49-M9N-35 CHANGE 2 */
#else
  lv_obj_set_pos(tilePower, X2, Y1);
#endif
  lv_obj_set_style_bg_color(tilePower, lv_color_hex(0x8B0000), 0);
  lv_obj_set_style_bg_opa(tilePower, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(tilePower, lv_color_hex(0x5A0000), LV_STATE_PRESSED);
  lv_obj_set_style_border_width(tilePower, 0, 0);
  lv_obj_set_style_radius(tilePower, 14, 0); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_add_event_cb(tilePower, open_power_cb, LV_EVENT_CLICKED, NULL); /* v1.3.0-35-M9N CHANGE 2 — was open_freset_cb */
  lv_obj_set_flex_flow(tilePower, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(tilePower, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(tilePower, 4, 0);

  iconPower = lv_label_create(tilePower);
  lv_label_set_text(iconPower, LV_SYMBOL_CHARGE); /* v1.3.0-35-M9N CHANGE 2 — FontAwesome bolt, already in LVGL's built-in symbol set: no new font file */
  lv_obj_set_style_text_font(iconPower, &lv_font_montserrat_48, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(iconPower, lv_color_hex(0xD9D9D9), 0);
  capPower = lv_label_create(tilePower);
  lv_label_set_text(capPower, "PWR/RST"); /* v1.3.0-35-M9N CHANGE 2 — names the tile for its contents, as F RST/RBT did; v1.3.7-NeoGPS-35 CHANGE 2 — was "F RESET" */
  lv_obj_set_style_text_font(capPower, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(capPower, lv_color_hex(0xD9D9D9), 0);
}

// --- DISPLAY screen (v1.0.11-M9N-35 CHANGE 1) ---
// BRIGHT | THEME | FONT in the row-1 tile positions of scr_menu. BACK returns
// to scr_menu; THEME and FONT return here.
/* v1.0.17-M9N-35 CHANGE 1 — LAYOUT tile: a tap switches the main screen between ROWS and
   COLUMNS, saves the choice and re-lays the main screen. */
static void layout_toggle_cb(lv_event_t *e) {
  cfgLayout = cfgLayout ? 0 : 1;
  prefs.putUChar("layout", cfgLayout);
  if (scr_display) lv_label_set_text(lblLayoutName, LAYOUT_NAME());
  layoutMain();
}

/* ============================================================================
   v1.3.0-35-M9N CHANGE 2 — POWER. Two rows of two, both centred: POWER SOURCE and CHARGED above,
   F RESET and REBOOT below. Row 1 takes a third tile (SERVICE LIFE) in a later revision; centring
   now means no empty slot sits there in the meantime.

   POWER SOURCE writes the same batUsb flag the scr_main battery pop-up writes, so the two mirror
   each other with no second piece of state. CHARGED opens that pop-up rather than duplicating its
   confirm. There is no SHUT DOWN control: the unit has a physical power button, and the deep sleep
   that used to back one had every wake source explicitly disabled. ======================= */
/* v1.3.2-35-M9N CHANGE 3 — the tile states what it IS, not what it is doing: "BATTERY" (was
   "ON BATTERY"), and the glyph follows — a USB plug on mains, a part-filled cell on battery. The
   bolt it used to carry is the PWR/RST menu tile's mark and said nothing about which source is set,
   and a full-cell glyph would have collided with the CHARGED tile beside it. */
static void powerRefresh() {
  if (!capPwrSrc) return;
  lv_label_set_text(capPwrSrc, batUsb ? "WIRED" : "BATTERY"); /* v1.3.3-35-M9N CHANGE 1 — "HARDWIRED" overran the 102 px tile */
  if (iconPwrSrc) lv_label_set_text(iconPwrSrc, batUsb ? LV_SYMBOL_USB : LV_SYMBOL_BATTERY_2);
}

static void pwrSrc_cb(lv_event_t *e) {
  batUsb = !batUsb;
  batTickMs = millis();
  batSave();
  /* v1.3.0-35-M9N CHANGE 2 — clear on resolve: switching to HARDWIRED answers the warning, so it
     goes now rather than waiting out BAT_POSTPONE_MS. */
  if (batWarnActive) batWarnHide();
  batRefresh();
  powerRefresh();
}

static void pwrCharged_cb(lv_event_t *e) { batShowPopup(); }

/* ============================================================================
   v1.5.0-35-M9N CHANGE 1 — USAGE screen (POWER > USAGE). Six rows, label left and value right,
   and REPLACE BATTERY under them. Rebuilt on each opening and freed on BACK like every other
   child; usageRefresh() rewrites the values once a second while it exists. ================= */
static void usageRefresh() {
  if (!scr_usage) return;
  static const char *const MON[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
  char b[28];
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  bool dv = rally.dateValid;
  uint8_t d = rally.gpsDay, m = rally.gpsMonth, y = rally.gpsYear;
  xSemaphoreGive(dataMutex);
  uint32_t sm = (useSince / 100u) % 100u;
  if (useSince && sm >= 1 && sm <= 12) {
    snprintf(b, sizeof b, "%lu %s %lu", (unsigned long)(useSince % 100u), MON[sm - 1], (unsigned long)(useSince / 10000u));
  } else {
    snprintf(b, sizeof b, "needs GPS date");
  }
  lv_label_set_text(lblUsageVal[0], b);
  if (useSince && dv && m >= 1 && m <= 12 && d >= 1 && d <= 31) {
    int32_t days = usageDayNo((2000u + y) * 10000u + (uint32_t)m * 100u + d) - usageDayNo(useSince);
    if (days < 0) days = 0;
    snprintf(b, sizeof b, "%ld %s", (long)days, days == 1 ? "day" : "days");
  } else {
    snprintf(b, sizeof b, "--"); /* age needs today's date from the receiver */
  }
  lv_label_set_text(lblUsageVal[1], b);
  snprintf(b, sizeof b, "%luh %02lum", (unsigned long)(useOnSec / 3600u), (unsigned long)((useOnSec / 60u) % 60u));
  lv_label_set_text(lblUsageVal[2], b);
  snprintf(b, sizeof b, "%luh %02lum", (unsigned long)(useBatSec / 3600u), (unsigned long)((useBatSec / 60u) % 60u));
  lv_label_set_text(lblUsageVal[3], b);
  snprintf(b, sizeof b, "%lu", (unsigned long)useChg);
  lv_label_set_text(lblUsageVal[4], b);
  /* v1.5.4-35-M9N CHANGE 1 — whole mAh below 1 Ah. One decimal of an amp-hour has a resolution of
     100 mAh, which this unit takes about 20 minutes to draw, so a new ledger read "0.0 Ah" for the
     first third of an hour on battery and looked broken. */
  if (useMahWhole < 1000u) snprintf(b, sizeof b, "%lu mAh", (unsigned long)useMahWhole);
  else snprintf(b, sizeof b, "%lu.%lu Ah", (unsigned long)(useMahWhole / 1000u), (unsigned long)((useMahWhole % 1000u) / 100u)); /* v1.5.1-35-M9N BUG FIX 3 */
  lv_label_set_text(lblUsageVal[5], b);
}

void open_batsvc_cb(lv_event_t *e); /* v1.7.0-35-M9N CHANGE 1 — was usage_replace_ask_cb(), which raised the confirm at once; the confirm now follows the service code (svc_key_cb) */

void back_to_power_cb(lv_event_t *e) {
  (void)e;
  goBack(scr_power ? scr_power : scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS);
}

void buildUsageUI() {
  scr_usage = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_usage, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_usage, LV_OPA_COVER, 0);

  lblUsageTitle = lv_label_create(scr_usage);
  lv_label_set_text(lblUsageTitle, "USAGE");
  lv_obj_set_pos(lblUsageTitle, 15, 16);
  lv_obj_set_style_text_font(lblUsageTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(lblUsageTitle, lv_color_hex(0x1A2A6C), 0);

  btnUsageBack = makeBtn(scr_usage, 321, 5, 150, 48, back_to_power_cb);
  lv_obj_t *lblUsgBack = makeBtnLabel(btnUsageBack);
  lv_label_set_text(lblUsgBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblUsgBack, &lv_font_montserrat_24, 0);

  divUsage = lv_obj_create(scr_usage);
  lv_obj_set_size(divUsage, 480, 2);
  lv_obj_set_pos(divUsage, 0, 61);
  lv_obj_set_style_bg_color(divUsage, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divUsage, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(divUsage, 0, 0);
  lv_obj_set_style_pad_all(divUsage, 0, 0);

  /* Rows at y 72 + 30 n (72 .. 222), montserrat_18: key at x 21, value right-aligned to x 459 —
     the same 21 px margins as the tile grid. The last row ends near y 243; the button is at 258. */
  static const char *const KEY[USAGE_ROWS] = { "Tracking since", "Battery age", "Powered on", "On battery", "Charges", "Modelled use" };
  for (uint8_t r = 0; r < USAGE_ROWS; r++) {
    lblUsageKey[r] = lv_label_create(scr_usage);
    lv_label_set_text(lblUsageKey[r], KEY[r]);
    lv_obj_set_pos(lblUsageKey[r], 21, 72 + 30 * r);
    lv_obj_set_style_text_font(lblUsageKey[r], &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lblUsageKey[r], lv_color_hex(0x1A2A6C), 0);
    lblUsageVal[r] = lv_label_create(scr_usage);
    lv_label_set_text(lblUsageVal[r], "");
    lv_obj_set_size(lblUsageVal[r], 219, 24);
    lv_obj_set_pos(lblUsageVal[r], 240, 72 + 30 * r);
    lv_obj_set_style_text_font(lblUsageVal[r], &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_align(lblUsageVal[r], LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_color(lblUsageVal[r], lv_color_hex(0x1A2A6C), 0);
  }

  /* v1.5.0-35-M9N CHANGE 2 — REPLACE BATTERY lived here, beside the history it clears, and not as a
     POWER tile: it is rare, it is destructive, and on the POWER row it would sit one tile from
     CHARGED, which is pressed routinely.
     v1.7.0-35-M9N CHANGE 1 — the battery is not for the owner to replace, so this is BATTERY SERVICE: it
     clears nothing itself and is no longer red. The reset is behind the service code. */
  btnUsageReplace = makeBtn(scr_usage, 100, 258, 280, 50, open_batsvc_cb);
  lv_obj_t *lblUsgRep = makeBtnLabel(btnUsageReplace);
  lv_label_set_text(lblUsgRep, "BATTERY SERVICE");
  lv_obj_set_style_text_font(lblUsgRep, &lv_font_montserrat_22, 0);
}

void open_usage_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_usage, buildUsageUI);
  usageRefresh();
  lv_screen_load_anim(scr_usage, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}

/* ============================================================================
   v1.7.0-35-M9N CHANGE 1 — BATTERY SERVICE and SERVICE CODE.
   USAGE > BATTERY SERVICE says who replaces the battery and how to reach them; SERVICE CODE on it
   opens a keypad; the right code raises the REPLACE BATTERY confirm that USAGE used to raise
   directly. The rules (three tries, five minutes, where the code is kept) are in service_code.h.
   USAGE stays built underneath; the two screens here replace each other, so only one of them is
   ever in memory. ========================================================== */
static const char *svcUnitName() {
#ifdef ALTURA_GPX_LOGGER
  return gpxApSsid(); /* the hotspot name: the one name the owner has already seen */
#else
  static char n[16] = { 0 };
  if (!n[0]) {
    uint64_t m = ESP.getEfuseMac(); /* byte 0 is the first of the address */
    snprintf(n, sizeof n, "ALTURA-%02X%02X", (unsigned)((m >> 32) & 0xFF), (unsigned)(((m >> 40) + 1) & 0xFF)); /* + 1: the hotspot address, so both builds give one unit one name */
  }
  return n;
#endif
}
void svcSerialCmd(const char *arg) { svcSerial(arg, svcUnitName()); } /* serial "K" command; called by gpxLoggerLoop() */

static char svcEntry[SVC_DIGITS + 1] = { 0 };
static uint8_t svcEntryN = 0;
static bool svcSaidWrong = false;
static bool svcWaitShown = false; /* the keypad is showing the countdown */
static lv_timer_t *svcTimer = nullptr;

static lv_obj_t *svcLabel(lv_obj_t *scr, const lv_font_t *font, int32_t x, int32_t y, int32_t w, lv_text_align_t align, const char *txt) {
  lv_obj_t *l = lv_label_create(scr);
  lv_label_set_text(l, txt);
  lv_obj_set_width(l, w);
  lv_obj_set_pos(l, x, y);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_align(l, align, 0);
  return l;
}

/* Title, BACK and divider, as on USAGE. applyTheme() colours them. */
static lv_obj_t *svcScreen(const char *title, lv_event_cb_t backCb, lv_obj_t **lblTitle, lv_obj_t **btnBack, lv_obj_t **divider) {
  lv_obj_t *s = lv_obj_create(NULL);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
  lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
  *lblTitle = svcLabel(s, &lv_font_montserrat_22, 15, 16, 300, LV_TEXT_ALIGN_LEFT, title);
  *btnBack = makeBtn(s, 321, 5, 150, 48, backCb);
  lv_obj_t *l = makeBtnLabel(*btnBack);
  lv_label_set_text(l, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(l, &lv_font_montserrat_24, 0);
  lv_obj_t *d = lv_obj_create(s);
  lv_obj_set_size(d, 480, 2);
  lv_obj_set_pos(d, 0, 61);
  lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(d, 0, 0);
  lv_obj_set_style_radius(d, 0, 0);
  lv_obj_set_style_pad_all(d, 0, 0);
  *divider = d;
  return s;
}

static void back_to_usage_cb(lv_event_t *e) {
  (void)e;
  goBack(scr_usage ? scr_usage : scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS);
}
static void svcPopDone() { back_to_usage_cb(nullptr); } /* CONFIRM or CANCEL on the REPLACE BATTERY confirm */

/* The boxes, the message and which keys answer. */
static void svcRefresh() {
  if (!scr_svccode) return;
  const Theme &t = THEMES[themeIdx];
  bool light = isLight(t.bg);
  uint32_t left = svcWaitLeftS();
  bool open = svcIsSet() && left == 0;
  svcWaitShown = left != 0;
  for (uint8_t i = 0; i < SVC_DIGITS; i++) {
    lv_obj_set_style_bg_color(svcBox[i], light ? lv_color_white() : lv_color_black(), 0);
    lv_obj_set_style_border_color(svcBox[i], lv_color_hex(t.fg), 0);
    lv_obj_set_style_border_width(svcBox[i], open && i == svcEntryN ? 4 : 2, 0); /* the next digit goes here */
    lv_obj_set_style_bg_color(svcDot[i], lv_color_hex(t.fg), 0);
    if (i < svcEntryN) lv_obj_clear_flag(svcDot[i], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(svcDot[i], LV_OBJ_FLAG_HIDDEN);
  }
  char b[72];
  b[0] = 0;
  if (!svcIsSet()) snprintf(b, sizeof b, "This unit has no code\nyet. Please contact us.");
  else if (left) snprintf(b, sizeof b, "Please wait %lu:%02lu\nbefore trying again.", (unsigned long)(left / 60u), (unsigned long)(left % 60u));
  else if (svcSaidWrong) snprintf(b, sizeof b, "That code was not\nrecognized.\n%u %s left.", (unsigned)svcTriesLeft(), svcTriesLeft() == 1 ? "try" : "tries");
  lv_label_set_text(lblScMsg, b);
  lv_obj_set_style_text_color(lblScMsg, lv_color_hex(light ? 0x8B0000 : 0xFF6B6B), 0);
  for (uint8_t i = 0; i < SVC_KEYS; i++) {
    bool ok = i == SVC_KEYS - 1;
    bool on = open && (!ok || svcEntryN == SVC_DIGITS);
    lv_obj_set_style_bg_color(svcKey[i], lv_color_hex(ok && on ? t.tile : t.btn), 0);
    lv_obj_set_style_opa(svcKey[i], on ? LV_OPA_COVER : LV_OPA_40, 0);
    if (on) lv_obj_add_flag(svcKey[i], LV_OBJ_FLAG_CLICKABLE);
    else lv_obj_clear_flag(svcKey[i], LV_OBJ_FLAG_CLICKABLE);
  }
}

static void svcEntryClear() {
  memset(svcEntry, 0, sizeof svcEntry);
  svcEntryN = 0;
}

/* Twice a second while the keypad exists: runs the countdown and wakes the keys when it ends. */
static void svc_tick_cb(lv_timer_t *t) {
  (void)t;
  if (!svcWaitShown) return;
  if (svcWaitLeftS() == 0) svcSaidWrong = false; /* the wait is over: start clean, no old message */
  svcRefresh();
}

/* Keys 0..8 are 1..9, then delete, 0 and the check mark. */
static void svc_key_cb(lv_event_t *e) {
  uint8_t k = (uint8_t)(uintptr_t)lv_obj_get_user_data((lv_obj_t *)lv_event_get_target(e));
  if (k == SVC_KEYS - 1) {
    if (svcEntryN != SVC_DIGITS) return;
    uint8_t res = svcTry(svcEntry);
    svcEntryClear();
    svcSaidWrong = res == SVC_WRONG;
    svcRefresh();
    if (res == SVC_OK) {
      childReady(&scr_freset, buildFResetUI); /* the confirm pop-up's objects; idempotent, as in open_power_cb() */
      showFresetPopup(POP_REPLACE);
    }
    return;
  }
  svcSaidWrong = false;
  if (k == 9) {
    if (svcEntryN) svcEntry[--svcEntryN] = 0;
  } else if (svcEntryN < SVC_DIGITS) {
    svcEntry[svcEntryN++] = k == 10 ? '0' : (char)('1' + k);
  }
  svcRefresh();
}

static void svc_gone_cb(lv_event_t *e) {
  (void)e;
  if (svcTimer) lv_timer_delete(svcTimer);
  svcTimer = nullptr;
  svcEntryClear();
}

static void back_to_batsvc_cb(lv_event_t *e);
void buildSvcCodeUI() {
  scr_svccode = svcScreen("SERVICE CODE", back_to_batsvc_cb, &lblScTitle, &btnScBack, &divSc);
  lblScTxt = svcLabel(scr_svccode, &lv_font_montserrat_18, 21, 74, 222, LV_TEXT_ALIGN_LEFT, "For authorized repair\nafter a new battery\nhas been fitted.");
  for (uint8_t i = 0; i < SVC_DIGITS; i++) {
    lv_obj_t *b = lv_obj_create(scr_svccode);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, 31, 40);
    lv_obj_set_pos(b, 21 + i * 36, 150);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_t *d = lv_obj_create(b);
    lv_obj_remove_style_all(d);
    lv_obj_set_size(d, 12, 12);
    lv_obj_center(d);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    svcBox[i] = b;
    svcDot[i] = d;
  }
  lblScMsg = svcLabel(scr_svccode, &lv_font_montserrat_18, 21, 202, 222, LV_TEXT_ALIGN_LEFT, "");
  char u[32];
  snprintf(u, sizeof u, "Unit %s", svcUnitName());
  lblScUnit = svcLabel(scr_svccode, &lv_font_montserrat_18, 21, 284, 222, LV_TEXT_ALIGN_LEFT, u);
  static const char *const K[SVC_KEYS] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", LV_SYMBOL_BACKSPACE, "0", LV_SYMBOL_OK };
  for (uint8_t i = 0; i < SVC_KEYS; i++) {
    svcKey[i] = makeBtn(scr_svccode, 252 + (i % 3) * 74, 70 + (i / 3) * 61, 68, 55, svc_key_cb);
    lv_obj_set_user_data(svcKey[i], (void *)(uintptr_t)i);
    lv_obj_t *l = makeBtnLabel(svcKey[i]);
    lv_label_set_text(l, K[i]);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_24, 0);
  }
  svcEntryClear();
  svcSaidWrong = false;
  if (!svcTimer) svcTimer = lv_timer_create(svc_tick_cb, 500, NULL);
  lv_obj_add_event_cb(scr_svccode, svc_gone_cb, LV_EVENT_DELETE, NULL);
}

static void open_svccode_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_svccode, buildSvcCodeUI);
  goBack(scr_svccode, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS); /* frees BATTERY SERVICE; BACK builds it again */
}

void buildBatSvcUI() {
  scr_batsvc = svcScreen("BATTERY SERVICE", back_to_usage_cb, &lblBsTitle, &btnBsBack, &divBs);
  lblBsTxt[0] = svcLabel(scr_batsvc, &lv_font_montserrat_18, 21, 76, 440, LV_TEXT_ALIGN_LEFT, "The battery is built in and is not designed to be\nreplaced by the user.");
  lblBsTxt[1] = svcLabel(scr_batsvc, &lv_font_montserrat_18, 21, 130, 440, LV_TEXT_ALIGN_LEFT, "If your battery needs replacement, please\ncontact us. We will be happy to help.");
  lblBsTxt[2] = svcLabel(scr_batsvc, &lv_font_montserrat_24, 21, 186, 438, LV_TEXT_ALIGN_CENTER, "support@alturarally.com");
  char u[32];
  snprintf(u, sizeof u, "Unit %s", svcUnitName());
  lblBsTxt[3] = svcLabel(scr_batsvc, &lv_font_montserrat_18, 21, 220, 438, LV_TEXT_ALIGN_CENTER, u);
  btnBsCode = makeBtn(scr_batsvc, 100, 258, 280, 50, open_svccode_cb);
  lv_obj_t *l = makeBtnLabel(btnBsCode);
  lv_label_set_text(l, "SERVICE CODE");
  lv_obj_set_style_text_font(l, &lv_font_montserrat_22, 0);
}

static void back_to_batsvc_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_batsvc, buildBatSvcUI);
  goBack(scr_batsvc, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS);
}

void open_batsvc_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_batsvc, buildBatSvcUI);
  lv_screen_load_anim(scr_batsvc, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false); /* USAGE stays built, as POWER does under USAGE */
}

void buildPowerUI() {
  scr_power = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_power, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_power, LV_OPA_COVER, 0);

  lblPowerTitle = lv_label_create(scr_power);
  lv_label_set_text(lblPowerTitle, "POWER");
  lv_obj_set_pos(lblPowerTitle, 15, 16);
  lv_obj_set_style_text_font(lblPowerTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(lblPowerTitle, lv_color_hex(0x1A2A6C), 0);

  btnPowerBack = makeBtn(scr_power, 321, 5, 150, 48, back_to_menu_cb);
  lv_obj_t *lblPwrBack = makeBtnLabel(btnPowerBack);
  lv_label_set_text(lblPwrBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblPwrBack, &lv_font_montserrat_24, 0);

  divPower = lv_obj_create(scr_power);
  lv_obj_set_size(divPower, 480, 2);
  lv_obj_set_pos(divPower, 0, 61);
  lv_obj_set_style_bg_color(divPower, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divPower, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(divPower, 0, 0);
  lv_obj_set_style_pad_all(divPower, 0, 0);

  /* v1.3.2-35-M9N CHANGE 4 — the house 4-across grid, was two centred 132 px tiles over two rows.
     MENU and DISPLAY both use 102 x 107 at HGAP 10 from x 21 (4*102 + 3*10 = 438, 21 px margins),
     and the 4.3" DISPLAY was given the same shape in v1.0.33-DD43-M9N, so POWER was the only screen
     with a tile size of its own. One row of four also puts every POWER action at the same tap size
     as the MENU tiles the crew already use. SERVICE LIFE goes at (PX0, PY1) in a later revision,
     which is how MENU fills its second row. */
  const int32_t TW = 102, TH = 107, HGAP = 10;
  const int32_t PX0 = 21, PX1 = PX0 + TW + HGAP, PX2 = PX1 + TW + HGAP, PX3 = PX2 + TW + HGAP, PY0 = 68;

  lv_obj_t *tPwrSrc = makeTile(scr_power, PX0, PY0, TW, TH, pwrSrc_cb);
  iconPwrSrc = lv_label_create(tPwrSrc); /* v1.3.2-35-M9N CHANGE 3 — kept, so powerRefresh() can swap it */
  lv_obj_set_style_text_font(iconPwrSrc, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(iconPwrSrc, lv_color_hex(0xD9D9D9), 0);
  capPwrSrc = lv_label_create(tPwrSrc);
  lv_obj_set_style_text_font(capPwrSrc, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(capPwrSrc, lv_color_hex(0xD9D9D9), 0);
  powerRefresh();

  lv_obj_t *tCharged = makeTile(scr_power, PX1, PY0, TW, TH, pwrCharged_cb);
  lv_obj_t *iCharged = lv_label_create(tCharged);
  lv_label_set_text(iCharged, LV_SYMBOL_BATTERY_FULL);
  lv_obj_set_style_text_font(iCharged, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(iCharged, lv_color_hex(0xD9D9D9), 0);
  lv_obj_t *cCharged = lv_label_create(tCharged);
  lv_label_set_text(cCharged, "CHARGED");
  lv_obj_set_style_text_font(cCharged, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(cCharged, lv_color_hex(0xD9D9D9), 0);

  /* v1.3.2-35-M9N CHANGE 2 — F RESET and REBOOT are their own tiles, replacing the single
     F RST/RBT tile that opened scr_freset. They are different actions with different consequences,
     and one of them is irreversible; a shared tile made the caller pick twice and left row 2 with a
     single tile sitting off to the left. Each now raises its own confirm directly, which is only
     possible because CHANGE 1 moved that pop-up to the top layer. They keep the colours of their own
     CONFIRM buttons: red for the destructive reset, amber for the recoverable restart. */
  lv_obj_t *tFr = makeTile(scr_power, PX2, PY0, TW, TH, ask_freset_cb); /* v1.3.2-35-M9N CHANGE 4 — row 1, slot 3 */
  lv_obj_set_style_bg_color(tFr, lv_color_hex(0x8B0000), 0);
  lv_obj_set_style_bg_color(tFr, lv_color_hex(0x5A0000), LV_STATE_PRESSED);
  lv_obj_t *iFr = lv_label_create(tFr);
  lv_label_set_text(iFr, LV_SYMBOL_WARNING);
  lv_obj_set_style_text_font(iFr, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(iFr, lv_color_hex(0xD9D9D9), 0);
  lv_obj_t *cFr = lv_label_create(tFr);
  lv_label_set_text(cFr, "F RESET");
  lv_obj_set_style_text_font(cFr, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(cFr, lv_color_hex(0xD9D9D9), 0);

  lv_obj_t *tRb = makeTile(scr_power, PX3, PY0, TW, TH, reboot_freset_cb); /* v1.3.2-35-M9N CHANGE 4 — row 1, slot 4 */
  lv_obj_set_style_bg_color(tRb, lv_color_hex(0xB36B00), 0);
  lv_obj_set_style_bg_color(tRb, lv_color_hex(0x8A5200), LV_STATE_PRESSED);
  lv_obj_t *iRb = lv_label_create(tRb);
  lv_label_set_text(iRb, LV_SYMBOL_REFRESH);
  lv_obj_set_style_text_font(iRb, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(iRb, lv_color_hex(0xD9D9D9), 0);
  lv_obj_t *cRb = lv_label_create(tRb);
  lv_label_set_text(cRb, "REBOOT");
  lv_obj_set_style_text_font(cRb, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(cRb, lv_color_hex(0xD9D9D9), 0);

  /* v1.5.0-35-M9N CHANGE 1 — USAGE at row 2, slot 1 (PX0, PY1), the slot v1.3.2 CHANGE 4 left for
     it. PY1 = PY0 + TH + VGAP 13 = 188, the house grid's second row. */
  const int32_t PY1 = PY0 + TH + 13;
  lv_obj_t *tUse = makeTile(scr_power, PX0, PY1, TW, TH, open_usage_cb);
  lv_obj_t *iUse = lv_label_create(tUse);
  lv_label_set_text(iUse, LV_SYMBOL_LIST);
  lv_obj_set_style_text_font(iUse, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(iUse, lv_color_hex(0xD9D9D9), 0);
  lv_obj_t *cUse = lv_label_create(tUse);
  lv_label_set_text(cUse, "USAGE");
  lv_obj_set_style_text_font(cUse, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(cUse, lv_color_hex(0xD9D9D9), 0);
}

void open_power_cb(lv_event_t *e) {
  childReady(&scr_power, buildPowerUI);
  /* v1.3.2-35-M9N CHANGE 2 — the F RESET / REBOOT confirm objects are created by buildFResetUI().
     POWER's two tiles raise that pop-up directly without ever navigating to scr_freset, so the
     screen has to be built once for the pop-up to exist. childReady() is idempotent. */
  childReady(&scr_freset, buildFResetUI);
  powerRefresh(); /* the flag can have changed from the scr_main pop-up since this screen was built */
  lv_screen_load_anim(scr_power, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
}

void buildDisplayUI() {
  scr_display = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_display, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_display, LV_OPA_COVER, 0);

  lblDisplayTitle = lv_label_create(scr_display);
  lv_label_set_text(lblDisplayTitle, "DISPLAY");
  lv_obj_set_pos(lblDisplayTitle, 15, 16);
  lv_obj_set_style_text_font(lblDisplayTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(lblDisplayTitle, lv_color_hex(0x1A2A6C), 0);

  btnDisplayBack = makeBtn(scr_display, 321, 5, 150, 48, back_to_menu_cb);
  lv_obj_t *lblBack = makeBtnLabel(btnDisplayBack);
  lv_label_set_text(lblBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblBack, &lv_font_montserrat_24, 0);

  divDisplay = lv_obj_create(scr_display);
  lv_obj_set_size(divDisplay, 480, 2);
  lv_obj_set_pos(divDisplay, 0, 61);
  lv_obj_set_style_bg_color(divDisplay, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divDisplay, LV_OPA_COVER, 0); /* v1.0.33-M9N-35 BUG FIX 1 — was unset (transparent with the default theme off) */
  lv_obj_set_style_border_width(divDisplay, 0, 0);
  lv_obj_set_style_pad_all(divDisplay, 0, 0);

  /* v1.1.17-M9N-35 CHANGE 1 — four tiles in ONE row at 102 px instead of three at 132 px with
     LAYOUT alone underneath: 4*102 + 3*10 = 438 -> 21 px margins. Same geometry as the logger
     MENU above, so DISPLAY and MENU now use one tile size, and the 4.3" DISPLAY was given the
     same shape in v1.0.33-DD43-M9N. 102 x 107 px is about 15.7 x 16.5 mm on this panel
     (0.154 mm/px) — identical to the MENU tiles already tapped on this unit. */
  const int32_t TW = 102, TH = 107, HGAP = 10;
  const int32_t X0 = 21, X1 = X0 + TW + HGAP, X2 = X1 + TW + HGAP, X3 = X2 + TW + HGAP, Y0 = 68;

  // Brightness tile — tap +10 %, hold repeats (hold_repeat_cb / blStep)
  tileBright = makeTile(scr_display, X0, Y0, TW, TH, hold_repeat_cb);
  lv_obj_add_event_cb(tileBright, hold_repeat_cb, LV_EVENT_ALL, NULL);
  lv_obj_set_user_data(tileBright, reinterpret_cast<void *>(&blStep));
  iconBright = lv_label_create(tileBright);
  lv_label_set_text(iconBright, FA_CIRCLE_HALF_SYMBOL);          /* v1.0.31-NeoGPS CHANGE 1 — FA circle-half U+F042 */
  lv_obj_set_style_text_font(iconBright, &fa_circle_half_48, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* v1.0.31-NeoGPS CHANGE 1 */
  lv_obj_set_style_text_color(iconBright, lv_color_hex(0xD9D9D9), 0);
  lblBrightPct = lv_label_create(tileBright);
  lv_label_set_text_fmt(lblBrightPct, "LVL\n%d%%", (int)blPct); /* v1.0.11-M9N-35 CHANGE 1 — percent */
  lv_obj_set_style_text_font(lblBrightPct, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblBrightPct, lv_color_hex(0xD9D9D9), 0);
  lv_obj_set_style_text_align(lblBrightPct, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_width(lblBrightPct, TW);
  capBright = NULL; /* brightness tile has no separate caption label */

  // Theme tile — opens theme picker screen
  tileTheme = makeTile(scr_display, X1, Y0, TW, TH, open_theme_cb);
  iconTheme = lv_label_create(tileTheme);
  lv_label_set_text(iconTheme, LV_SYMBOL_EYE_OPEN);
  lv_obj_set_style_text_font(iconTheme, &lv_font_montserrat_48, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(iconTheme, lv_color_hex(0xD9D9D9), 0);
  capTheme = lv_label_create(tileTheme);
  lv_label_set_text(capTheme, "THEME");
  lv_obj_set_style_text_font(capTheme, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(capTheme, lv_color_hex(0xD9D9D9), 0);
  lblThemeName = lv_label_create(tileTheme);
  lv_label_set_text(lblThemeName, THEME_NAMES[themeIdx]);
  lv_obj_set_style_text_font(lblThemeName, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblThemeName, lv_color_hex(0xD9D9D9), 0);

  // Font tile
  tileFont = makeTile(scr_display, X2, Y0, TW, TH, open_font_cb);
  iconFont = lv_label_create(tileFont);
  lv_label_set_text(iconFont, FA_FONT_SYMBOL);          /* v1.0.31-NeoGPS CHANGE 1 — FA font U+F031 */
  lv_obj_set_style_text_font(iconFont, &fa_font_48, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* v1.0.31-NeoGPS CHANGE 1 */
  lv_obj_set_style_text_color(iconFont, lv_color_hex(0xD9D9D9), 0);
  capFont = lv_label_create(tileFont);
  lv_label_set_text(capFont, "FONT");
  lv_obj_set_style_text_font(capFont, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(capFont, lv_color_hex(0xD9D9D9), 0);
  lblFontName = lv_label_create(tileFont);
  lv_label_set_text(lblFontName, FONT_NAMES[fontIdx]);
  lv_obj_set_style_text_font(lblFontName, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblFontName, lv_color_hex(0xD9D9D9), 0);

  /* v1.0.17-M9N-35 CHANGE 1 — LAYOUT tile (second row, left): tap switches ROWS / COLUMNS */
  tileLayout = makeTile(scr_display, X3, Y0, TW, TH, layout_toggle_cb); /* v1.1.17-M9N-35 CHANGE 1 — was X0 on a second row at y 187 */
  iconLayout = lv_label_create(tileLayout);
  lv_label_set_text(iconLayout, LV_SYMBOL_LIST);
  lv_obj_set_style_text_font(iconLayout, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(iconLayout, lv_color_hex(0xD9D9D9), 0);
  capLayout = lv_label_create(tileLayout);
  lv_label_set_text(capLayout, "LAYOUT");
  lv_obj_set_style_text_font(capLayout, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(capLayout, lv_color_hex(0xD9D9D9), 0);
  lblLayoutName = lv_label_create(tileLayout);
  lv_label_set_text(lblLayoutName, LAYOUT_NAME());
  lv_obj_set_style_text_font(lblLayoutName, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lblLayoutName, lv_color_hex(0xD9D9D9), 0);
}

// --- GENERAL screen (v1.0.11-M9N-35 CHANGE 2) ---
// Five rows: SHOW SPEED, SPEED UNITS, DISTANCE UNITS (two-state toggles),
// TOTAL HOLD, TRIP HOLD (- value +, hold repeats). CONFIRM commits, BACK discards.
void buildGeneralUI() {
  scr_general = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_general, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_general, LV_OPA_COVER, 0);

  lblGeneralTitle = lv_label_create(scr_general);
  lv_label_set_text(lblGeneralTitle, "GENERAL");
  lv_obj_set_pos(lblGeneralTitle, 15, 16);
  lv_obj_set_style_text_font(lblGeneralTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(lblGeneralTitle, lv_color_hex(0x1A2A6C), 0);

  btnGeneralConfirm = makeBtn(scr_general, 135, 5, 180, 48, confirm_general_cb);
  lv_obj_t *lblConf = makeBtnLabel(btnGeneralConfirm);
  lv_label_set_text(lblConf, LV_SYMBOL_OK " CONFIRM");
  lv_obj_set_style_text_font(lblConf, &lv_font_montserrat_24, 0);

  btnGeneralBack = makeBtn(scr_general, 321, 5, 150, 48, back_general_cb);
  lv_obj_t *lblBack = makeBtnLabel(btnGeneralBack);
  lv_label_set_text(lblBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblBack, &lv_font_montserrat_24, 0);

  divGeneral = lv_obj_create(scr_general);
  lv_obj_set_size(divGeneral, 480, 2);
  lv_obj_set_pos(divGeneral, 0, 61);
  lv_obj_set_style_bg_color(divGeneral, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divGeneral, LV_OPA_COVER, 0); /* v1.0.33-M9N-35 BUG FIX 1 — was unset (transparent with the default theme off) */
  lv_obj_set_style_border_width(divGeneral, 0, 0);
  lv_obj_set_style_pad_all(divGeneral, 0, 0);

  /* v1.0.27-M9N-35 CHANGE 3 — rows in a scrolling list below the divider (was placed on the screen at y 70-262) */
  /* v1.0.29-M9N-35 CHANGE 1 — genList holds two pages of 4 rows above the page bar (was a
     480 x 257 scrolling list); it and the pages do not scroll. */
  genList = lv_obj_create(scr_general);
  lv_obj_remove_style_all(genList);
  lv_obj_set_pos(genList, 0, 63);
  lv_obj_set_size(genList, 480, PAGER_Y - 63); /* y 63-273 */
  lv_obj_clear_flag(genList, LV_OBJ_FLAG_SCROLLABLE);
  for (uint8_t p = 0; p < 2; p++) {
    genPg[p] = lv_obj_create(genList);
    lv_obj_remove_style_all(genPg[p]);
    lv_obj_set_pos(genPg[p], 0, 0);
    lv_obj_set_size(genPg[p], 480, PAGER_Y - 63);
    lv_obj_clear_flag(genPg[p], LV_OBJ_FLAG_SCROLLABLE);
  }
  static const char *const ROWS[8] = { "SHOW SPEED", "SPEED UNITS", "DISTANCE UNITS", "RECCE UNITS", "TOTAL PRESS TIME", "TRIP PRESS TIME", "MIN SPEED MPH", "LOST FIX" }; /* v1.0.28-M9N-35 CHANGE 1 — + RECCE UNITS. v1.1.38-35-M9N CHANGE 1 / CHANGE 2 — rows 4 and 5 were "TOTAL HOLD" / "TRIP HOLD"; label text only, cfgHoldTot / cfgHoldTrip and genHoldLabel() unchanged. Row 6 stays the build-time placeholder: genRefresh() rewrites it per pendSpdUnit. */
  static const int32_t RY[8] = { 7, 55, 103, 151, 7, 55, 103, 151 }; /* in its page (row i on genPg[i / 4]); v1.0.29-M9N-35 CHANGE 1 — was 7 ... 343 in genList */
  static const char *const TOG[3][2] = { { "YES", "NO" }, { "MPH", "KM/H" }, { "MI", "KM" } };
  for (uint8_t i = 0; i < 8; i++) {
    lblGenRow[i] = lv_label_create(genPg[i / 4]); /* v1.0.29-M9N-35 CHANGE 1 — was genList */
    lv_label_set_text(lblGenRow[i], ROWS[i]);
    lv_obj_set_pos(lblGenRow[i], 15, RY[i] + 9);
    lv_obj_set_width(lblGenRow[i], 260);
    lv_obj_set_style_text_font(lblGenRow[i], &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(lblGenRow[i], lv_color_hex(0x1A2A6C), 0);
  }
  for (uint8_t i = 0; i < 3; i++) {
    genTog[i][0] = makeTog(genPg[0], 280, RY[i] + 2, 86, 40, TOG[i][0], gen_tog_cb, (uint32_t)(i << 1));
    genTog[i][1] = makeTog(genPg[0], 374, RY[i] + 2, 86, 40, TOG[i][1], gen_tog_cb, (uint32_t)((i << 1) | 1u));
  }
  genTog[4][0] = makeTog(genPg[0], 280, RY[3] + 2, 86, 40, "YD", gen_tog_cb, (uint32_t)(4u << 1));        /* v1.0.28-M9N-35 CHANGE 1 — RECCE UNITS */
  genTog[4][1] = makeTog(genPg[0], 374, RY[3] + 2, 86, 40, "M", gen_tog_cb, (uint32_t)((4u << 1) | 1u));
  static const holdAction_t MINUS[3] = { genTotMinus, genTripMinus, genMinSpdMinus }; /* v1.0.27-M9N-35 CHANGE 1 — + MIN SPEED */
  static const holdAction_t PLUS[3] = { genTotPlus, genTripPlus, genMinSpdPlus };
  for (uint8_t i = 0; i < 3; i++) {
    btnGenMinus[i] = makeHoldBtn(genPg[1], 280, RY[4 + i] + 2, 56, 40, MINUS[i]); /* v1.0.28-M9N-35 CHANGE 1 — rows 4-6 (was 3-5) */
    lv_obj_t *lm = makeBtnLabel(btnGenMinus[i]);
    lv_label_set_text(lm, LV_SYMBOL_MINUS);
    lv_obj_set_style_text_font(lm, &lv_font_montserrat_24, 0);
    btnGenPlus[i] = makeHoldBtn(genPg[1], 404, RY[4 + i] + 2, 56, 40, PLUS[i]); /* v1.0.28-M9N-35 CHANGE 1 — rows 4-6 (was 3-5) */
    lv_obj_t *lp = makeBtnLabel(btnGenPlus[i]);
    lv_label_set_text(lp, LV_SYMBOL_PLUS);
    lv_obj_set_style_text_font(lp, &lv_font_montserrat_24, 0);
    lblGenVal[i] = lv_label_create(genPg[1]);
    lv_label_set_text(lblGenVal[i], "OFF");
    lv_obj_set_pos(lblGenVal[i], 336, RY[4 + i] + 9); /* v1.0.28-M9N-35 CHANGE 1 — rows 4-6 (was 3-5) */
    lv_obj_set_width(lblGenVal[i], 68);
    lv_obj_set_style_text_font(lblGenVal[i], &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(lblGenVal[i], lv_color_hex(0x1A2A6C), 0);
    lv_obj_set_style_text_align(lblGenVal[i], LV_TEXT_ALIGN_CENTER, 0);
  }
  /* v1.0.27-M9N-35 CHANGE 2 — LOST FIX: FREEZE / CATCH-UP, 100 px toggles, 16 px text so CATCH-UP fits */
  static const char *const LF[2] = { "FREEZE", "CATCH-UP" };
  for (uint8_t k = 0; k < 2; k++) {
    genTog[3][k] = makeTog(genPg[1], k ? 366 : 262, RY[7] + 2, /* v1.0.28-M9N-35 CHANGE 1 — row 7 (was 6) */ 100, 40, LF[k], gen_tog_cb, (uint32_t)((3u << 1) | k));
    lv_obj_set_style_text_font(lv_obj_get_child(genTog[3][k], 0), &lv_font_montserrat_16, 0);
  }
  /* v1.0.29-M9N-35 CHANGE 1 — page bar (was genPad, the bottom margin of the scrolling list) */
  lblGenPage = makePager(scr_general, gen_prev_cb, gen_next_cb, &btnGenPrev, &btnGenNext);
  genShowPage(0);
  genRefresh();
}

// --- ADJUST screen (v1.0.11-M9N-35 CHANGE 7) ---
// Opened by a 2 s hold on the TOTAL or TRIP number. Value with the staged
// change, footer, STEP toggles, big - / + with hold-to-repeat.
void buildAdjustUI() {
  scr_adjust = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_adjust, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_adjust, LV_OPA_COVER, 0);

  lblAdjTitle = lv_label_create(scr_adjust);
  lv_label_set_text(lblAdjTitle, "ADJ TOTAL");
  lv_obj_set_pos(lblAdjTitle, 12, 18);
  lv_obj_set_style_text_font(lblAdjTitle, &lv_font_montserrat_18, 0); /* 18, not 22: "ADJ TOTAL" / "ADJ RECCE" must end before CONFIRM at x 135 */
  lv_obj_set_style_text_color(lblAdjTitle, lv_color_hex(0x1A2A6C), 0);

  btnAdjConfirm = makeBtn(scr_adjust, 135, 5, 180, 48, confirm_adjust_cb);
  lv_obj_t *lblConf = makeBtnLabel(btnAdjConfirm);
  lv_label_set_text(lblConf, LV_SYMBOL_OK " CONFIRM");
  lv_obj_set_style_text_font(lblConf, &lv_font_montserrat_24, 0);

  btnAdjBack = makeBtn(scr_adjust, 321, 5, 150, 48, back_adjust_cb);
  lv_obj_t *lblBack = makeBtnLabel(btnAdjBack);
  lv_label_set_text(lblBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblBack, &lv_font_montserrat_24, 0);

  divAdjust = lv_obj_create(scr_adjust);
  lv_obj_set_size(divAdjust, 480, 2);
  lv_obj_set_pos(divAdjust, 0, 61);
  lv_obj_set_style_bg_color(divAdjust, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divAdjust, LV_OPA_COVER, 0); /* v1.0.33-M9N-35 BUG FIX 1 — was unset (transparent with the default theme off) */
  lv_obj_set_style_border_width(divAdjust, 0, 0);
  lv_obj_set_style_pad_all(divAdjust, 0, 0);

  lblAdjValue = lv_label_create(scr_adjust);
  lv_label_set_text(lblAdjValue, "0.00");
  lv_label_set_long_mode(lblAdjValue, LV_LABEL_LONG_CLIP);
  lv_obj_set_size(lblAdjValue, 480, 76);
  lv_obj_set_pos(lblAdjValue, 0, 68);
  lv_obj_set_style_text_font(lblAdjValue, &montserrat_56, 0); /* applyFont() sets the selected family */
  lv_obj_set_style_text_color(lblAdjValue, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(lblAdjValue, LV_TEXT_ALIGN_CENTER, 0);

  lblAdjFoot = lv_label_create(scr_adjust);
  lv_label_set_text(lblAdjFoot, "");
  lv_label_set_long_mode(lblAdjFoot, LV_LABEL_LONG_CLIP);
  lv_obj_set_size(lblAdjFoot, 480, 20);
  lv_obj_set_pos(lblAdjFoot, 0, 146);
  lv_obj_set_style_text_font(lblAdjFoot, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lblAdjFoot, lv_color_hex(0x555577), 0);
  lv_obj_set_style_text_align(lblAdjFoot, LV_TEXT_ALIGN_CENTER, 0);

  lblAdjStep = lv_label_create(scr_adjust);
  lv_label_set_text(lblAdjStep, "STEP");
  lv_obj_set_pos(lblAdjStep, 20, 185);
  lv_obj_set_style_text_font(lblAdjStep, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(lblAdjStep, lv_color_hex(0x1A2A6C), 0);

  static const char *const STEPS[3] = { "0.01", "0.10", "1.00" };
  for (uint8_t i = 0; i < 3; i++) adjTog[i] = makeTog(scr_adjust, 120 + 110 * i, 176, 100, 44, STEPS[i], adj_tog_cb, i);

  btnAdjstMinus = makeHoldBtn(scr_adjust, 20, 232, 210, 76, adjMinus);
  lv_obj_t *lm = makeBtnLabel(btnAdjstMinus);
  lv_label_set_text(lm, LV_SYMBOL_MINUS);
  lv_obj_set_style_text_font(lm, &lv_font_montserrat_48, 0);
  btnAdjstPlus = makeHoldBtn(scr_adjust, 250, 232, 210, 76, adjPlus);
  lv_obj_t *lp = makeBtnLabel(btnAdjstPlus);
  lv_label_set_text(lp, LV_SYMBOL_PLUS);
  lv_obj_set_style_text_font(lp, &lv_font_montserrat_48, 0);
}

// --- BUTTON screen (v1.0.11-M9N-35 CHANGE 8) ---
// Six status rows (Montserrat 18, 28 px), PAIR / FORGET, and the pairing /
// forget pop-up (same panel as the REBOOT / F RESET pop-up).
void buildButtonUI() {
  scr_button = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_button, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_button, LV_OPA_COVER, 0);

  lblButtonTitle = lv_label_create(scr_button);
  lv_label_set_text(lblButtonTitle, "BUTTON");
  lv_obj_set_pos(lblButtonTitle, 15, 16);
  lv_obj_set_style_text_font(lblButtonTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(lblButtonTitle, lv_color_hex(0x1A2A6C), 0);

  btnButtonBack = makeBtn(scr_button, 321, 5, 150, 48, back_button_cb);
  lv_obj_t *lblBack = makeBtnLabel(btnButtonBack);
  lv_label_set_text(lblBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblBack, &lv_font_montserrat_24, 0);

  divButton = lv_obj_create(scr_button);
  lv_obj_set_size(divButton, 480, 2);
  lv_obj_set_pos(divButton, 0, 61);
  lv_obj_set_style_bg_color(divButton, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divButton, LV_OPA_COVER, 0); /* v1.0.33-M9N-35 BUG FIX 1 — was unset (transparent with the default theme off) */
  lv_obj_set_style_border_width(divButton, 0, 0);
  lv_obj_set_style_pad_all(divButton, 0, 0);

  /* v1.0.40-M9N-35 CHANGE 1 — mode row, y 66-106: what a press of the Bluetooth button resets */
  lblBtnMode = lv_label_create(scr_button);
  lv_label_set_text(lblBtnMode, "PRESS RESETS");
  lv_obj_set_pos(lblBtnMode, 12, 74);
  lv_obj_set_style_text_font(lblBtnMode, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(lblBtnMode, lv_color_hex(0x1A2A6C), 0);
  static const char *const MODES[2] = { "DRIVER", "CO-DRIVER" };
  for (uint8_t k = 0; k < 2; k++) {
    btnModeTog[k] = makeTog(scr_button, k ? 362 : 244, 66, 110, 40, MODES[k], btn_mode_cb, (uint32_t)k);
    lv_obj_set_style_text_font(lv_obj_get_child(btnModeTog[k], 0), &lv_font_montserrat_16, 0);
  }
  /* v1.0.40-M9N-35 CHANGE 2 — 6 rows of 23 px from y 110 (were 8 from y 63); value (text or number), unit, second number, second unit */
  static const char *const KEYS[BTN_ROWS] = { "STATUS:", "BEACON:", "BATTERY:", "SIGNAL:", "HEARD:", "PRESSES:" };
  for (uint8_t i = 0; i < BTN_ROWS; i++) {
    int32_t y = 110 + 23 * i;
    btnRowBg[i] = lv_obj_create(scr_button);
    lv_obj_set_size(btnRowBg[i], 480, 23);
    lv_obj_set_pos(btnRowBg[i], 0, y);
    lv_obj_set_style_bg_opa(btnRowBg[i], LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnRowBg[i], 0, 0);
    lv_obj_set_style_radius(btnRowBg[i], 0, 0);
    lv_obj_set_style_pad_all(btnRowBg[i], 0, 0);
    lv_obj_clear_flag(btnRowBg[i], LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(btnRowBg[i], LV_OBJ_FLAG_CLICKABLE);
    lblBtnKey[i] = lv_label_create(scr_button);
    lv_label_set_text(lblBtnKey[i], KEYS[i]);
    lv_obj_set_pos(lblBtnKey[i], 12, y + 1);
    lv_obj_set_style_text_font(lblBtnKey[i], &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lblBtnKey[i], lv_color_hex(0x1A2A6C), 0);
    lblBtnVal[i] = lv_label_create(scr_button);
    lv_label_set_text(lblBtnVal[i], "---");
    lv_label_set_long_mode(lblBtnVal[i], LV_LABEL_LONG_CLIP);
    lv_obj_set_pos(lblBtnVal[i], 212, y + 1);
    lv_obj_set_width(lblBtnVal[i], 260);
    lv_obj_set_style_text_font(lblBtnVal[i], &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lblBtnVal[i], lv_color_hex(0x1A2A6C), 0);
    btnRowModeNow[i] = 0;
    lv_obj_t **extra[3] = { &lblBtnUnit[i], &lblBtnVal2[i], &lblBtnUnit2[i] };
    for (uint8_t k = 0; k < 3; k++) {
      lv_obj_t *l = lv_label_create(scr_button);
      lv_label_set_text(l, "");
      lv_obj_set_pos(l, BTN_ROW_X, y + 1); /* v1.0.39-M9N-35 BUG FIX 2 — x set by btnRowNum() */
      btnRowXs[i][k] = BTN_ROW_X;
      lv_obj_set_style_text_font(l, &lv_font_montserrat_18, 0);
      lv_obj_set_style_text_color(l, lv_color_hex(0x1A2A6C), 0);
      *extra[k] = l;
    }
  }

  /* v1.1.20-M9N-35 CHANGE 4 — three buttons of 152 x 67 px (23.4 x 10.3 mm at 0.154 mm/px) at
     x 6 / 164 / 322, were two of 225 at x 8 / 248. RADIO is leftmost so the two benign controls
     sit together and FORGET keeps the far edge. */
  btnRadio = makeBtn(scr_button, 6, 248, 152, 67, btn_radio_cb);
  lv_obj_set_style_pad_all(btnRadio, 0, 0);
  lv_obj_set_style_bg_color(btnRadio, lv_color_hex(0xB0B0B0), LV_STATE_DISABLED); /* grey when the stack failed */
  lv_obj_set_style_bg_opa(btnRadio, LV_OPA_COVER, LV_STATE_DISABLED);
  lblRadioTxt = makeBtnLabel(btnRadio);
  lv_label_set_text(lblRadioTxt, LV_SYMBOL_BLUETOOTH " ON");
  lv_obj_set_style_text_font(lblRadioTxt, &lv_font_montserrat_32, 0);

  btnPair = makeBtn(scr_button, 164, 248, 152, 67, pair_cb);
  lv_obj_set_style_bg_color(btnPair, lv_color_hex(0xB0B0B0), LV_STATE_DISABLED); /* v1.1.20-M9N-35 CHANGE 7 */
  lv_obj_set_style_bg_opa(btnPair, LV_OPA_COVER, LV_STATE_DISABLED);
  lblPairTxt = makeBtnLabel(btnPair); /* v1.0.38-M9N-35 CHANGE 1 — kept: text and colour follow the pairing state (was a local lblPair) */
  lv_label_set_text(lblPairTxt, "PAIR");
  lv_obj_set_style_text_font(lblPairTxt, &lv_font_montserrat_32, 0);

  btnForget = makeBtn(scr_button, 322, 248, 152, 67, forget_ask_cb);
  applyDangerStyle(btnForget); /* v1.0.39-M9N-35 BUG FIX 1 — shows now that applyDangerStyle() sets local styles */
  lv_obj_set_style_bg_color(btnForget, lv_color_hex(0xB0B0B0), LV_STATE_DISABLED); /* grey until a button is paired */
  lv_obj_set_style_bg_opa(btnForget, LV_OPA_COVER, LV_STATE_DISABLED);
  lblForgetTxt = makeBtnLabel(btnForget); /* v1.0.38-M9N-35 CHANGE 1 — was a local lblForget */
  lv_label_set_text(lblForgetTxt, "FORGET");
  lv_obj_set_style_text_font(lblForgetTxt, &lv_font_montserrat_32, 0); /* v1.1.20-M9N-35 CHANGE 5 — was 40 */
  lv_obj_add_state(btnForget, LV_STATE_DISABLED);
  btnStyleState = -1;

  /* pop-up — created last so it is on top; hidden until PAIR / FORGET */
  btnPopBackdrop = lv_obj_create(scr_button);
  lv_obj_set_size(btnPopBackdrop, 480, 320);
  lv_obj_set_pos(btnPopBackdrop, 0, 0);
  lv_obj_set_style_bg_color(btnPopBackdrop, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(btnPopBackdrop, LV_OPA_50, 0);
  lv_obj_set_style_border_width(btnPopBackdrop, 0, 0);
  lv_obj_set_style_radius(btnPopBackdrop, 0, 0);
  lv_obj_set_style_pad_all(btnPopBackdrop, 0, 0);
  lv_obj_clear_flag(btnPopBackdrop, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(btnPopBackdrop, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(btnPopBackdrop, LV_OBJ_FLAG_HIDDEN);

  btnPopPanel = lv_obj_create(btnPopBackdrop);
  lv_obj_set_size(btnPopPanel, 440, 210);
  lv_obj_set_pos(btnPopPanel, 20, 55);
  lv_obj_set_style_bg_color(btnPopPanel, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(btnPopPanel, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(btnPopPanel, 2, 0);
  lv_obj_set_style_border_color(btnPopPanel, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_radius(btnPopPanel, 12, 0);
  lv_obj_set_style_pad_all(btnPopPanel, 0, 0);
  lv_obj_clear_flag(btnPopPanel, LV_OBJ_FLAG_SCROLLABLE);

  btnPopTitle = lv_label_create(btnPopPanel);
  lv_label_set_text(btnPopTitle, "PAIR BUTTON");
  lv_obj_set_size(btnPopTitle, 436, 28);
  lv_obj_set_pos(btnPopTitle, 0, 12);
  lv_obj_set_style_text_font(btnPopTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(btnPopTitle, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(btnPopTitle, LV_TEXT_ALIGN_CENTER, 0);

  btnPopMsg = lv_label_create(btnPopPanel);
  lv_label_set_text(btnPopMsg, "");
  lv_obj_set_size(btnPopMsg, 436, 52);
  lv_obj_set_pos(btnPopMsg, 0, 48);
  lv_obj_set_style_text_font(btnPopMsg, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_color(btnPopMsg, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(btnPopMsg, LV_TEXT_ALIGN_CENTER, 0);

  btnPopCount = lv_label_create(btnPopPanel);
  lv_label_set_text(btnPopCount, "");
  lv_obj_set_size(btnPopCount, 436, 30);
  lv_obj_set_pos(btnPopCount, 0, 104);
  lv_obj_set_style_text_font(btnPopCount, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(btnPopCount, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(btnPopCount, LV_TEXT_ALIGN_CENTER, 0);

  btnPopCancel = makeBtn(btnPopPanel, 120, 145, 200, 50, btn_pop_cancel_cb);
  lv_obj_t *lblPopCancel = makeBtnLabel(btnPopCancel);
  lv_label_set_text(lblPopCancel, LV_SYMBOL_CLOSE " CANCEL");
  lv_obj_set_style_text_font(lblPopCancel, &lv_font_montserrat_24, 0);

  btnPopConfirm = makeBtn(btnPopPanel, 224, 145, 200, 50, btn_pop_forget_cb);
  applyDangerStyle(btnPopConfirm); /* v1.0.39-M9N-35 BUG FIX 1 — shows now that applyDangerStyle() sets local styles */
  lv_obj_t *lblPopConfirm = makeBtnLabel(btnPopConfirm);
  lv_label_set_text(lblPopConfirm, LV_SYMBOL_WARNING " CONFIRM");
  lv_obj_set_style_text_font(lblPopConfirm, &lv_font_montserrat_24, 0);
  lv_obj_add_flag(btnPopConfirm, LV_OBJ_FLAG_HIDDEN);
}

#ifdef ALTURA_GPX_LOGGER
/* ============================================================================================
   v1.0.49-M9N-35 CHANGE 2 — GPX-logger variant screens (PLAN.md phases 3 and 4): TIMER and WI-FI.
   Built on demand like the other child screens; themed by gpxUiTheme() from applyTheme().
   ============================================================================================ */
#define TIMER_ROWS 6
#define GPX_RECENT_N_UI 8 /* v1.0.91-M9N-35 CHANGE 3 — rows the LAST RUNS overlay can show (8 x 28 px under the header) */
static lv_obj_t *lblTimerTitle, *btnTimerBack, *divTimer, *lblTimerStatus, *lblTimerHdrLast, *lblTimerHdrBest;
static lv_obj_t *lblTimerKey[TIMER_ROWS], *lblTimerLast[TIMER_ROWS], *lblTimerBest[TIMER_ROWS];
static lv_obj_t *btnTimerClear, *lblTimerRuns;
static lv_obj_t *timerPopBackdrop, *timerPopPanel, *timerPopTitle, *timerPopMsg, *timerPopCancel, *timerPopConfirm;
static char timerCache[2 + 3 * TIMER_ROWS][40];

static void timerSet(uint8_t slot, lv_obj_t *lbl, const char *txt) { /* write a label only when its text changes */
  if (strncmp(timerCache[slot], txt, sizeof timerCache[slot]) == 0) return;
  strncpy(timerCache[slot], txt, sizeof timerCache[slot] - 1);
  timerCache[slot][sizeof timerCache[slot] - 1] = '\0';
  lv_label_set_text(lbl, txt);
}

static void timerRefresh() {
  gpx_acc_view_t v;
  gpxAccelView(&v);
  const float k = v.mph ? 1.0f / 1.609344f : 1.0f;
  const char *u = v.mph ? "mph" : "km/h";
  char b[48];
  if (!v.fix_ok) snprintf(b, sizeof b, "NO GPS FIX");
  else if (v.phase == 0) snprintf(b, sizeof b, "STAND STILL TO ARM");
  else if (v.phase == 1) snprintf(b, sizeof b, "READY  -  GO");
  else if (v.phase == 2) snprintf(b, sizeof b, "RUNNING  %.1f s   %.0f %s", (double)v.elapsed_s, (double)(v.speed_kmh * k), u);
  else if (v.aborted) snprintf(b, sizeof b, "ABORTED (GPS)  max %.0f %s", (double)(v.vmax_kmh * k), u);
  else if (v.grade_valid) snprintf(b, sizeof b, "DONE  max %.0f %s  grade %+.1f %%", (double)(v.vmax_kmh * k), u, (double)v.grade_pct);
  else snprintf(b, sizeof b, "DONE  max %.0f %s", (double)(v.vmax_kmh * k), u);
  timerSet(0, lblTimerStatus, b);
  for (uint8_t i = 0; i < TIMER_ROWS; i++) {
    timerSet(2 + i * 3, lblTimerKey[i], v.label[i]);
    bool dist = (i >= 4); /* both target sets: rows 4 and 5 are distances */
    if (!v.has_last || v.last[i] < 0.0f) snprintf(b, sizeof b, "---");
    else if (dist) snprintf(b, sizeof b, "%.2f  @ %.0f", (double)v.last[i], (double)(v.v_at[i] * k));
    else snprintf(b, sizeof b, "%.2f", (double)v.last[i]);
    timerSet(3 + i * 3, lblTimerLast[i], b);
    if (v.best[i] < 0.0f) snprintf(b, sizeof b, "---"); else snprintf(b, sizeof b, "%.2f", (double)v.best[i]);
    timerSet(4 + i * 3, lblTimerBest[i], b);
  }
  snprintf(b, sizeof b, LV_SYMBOL_LIST " RUNS %lu%s", (unsigned long)v.runs, v.low_rate && v.has_last ? "  LOW RATE" : ""); /* v1.0.91-M9N-35 CHANGE 3 — list symbol: tap for the last runs */
  timerSet(1, lblTimerRuns, b);
}

/* v1.0.91-M9N-35 CHANGE 3 — LAST RUNS: the runs finished since power-on, on the unit itself (from cyd-gps's
   run-list overlay). Built on lv_layer_top() when RUNS is tapped, so it costs no LVGL memory while hidden.
   Session only: the full history with every run's trace is on the phone page.
   v1.1.27-M9N-35 CHANGE 1 — rebuilt as a list and a detail card. WAS one table: eight columns of 58 px (UTC,
   six targets, MAX) by up to eight rows at 14 and 16 px, a title line that also carried the units and
   "tap to close", and a tap anywhere to leave. NOW the five newest runs are listed on the left (time and top
   speed, or "abort"), the selected run's six results are on the right at 32 px, and the screen has the same
   title, divider and BACK button as every other screen. The newest run is selected on opening. */
#define TIMER_RUNS_ROWS 5 /* v1.1.27-M9N-35 CHANGE 1 — runs listed: 5 rows of 44 px under the header (was 8 rows of 28 px) */
static lv_obj_t *timerRunsPanel = nullptr;
static lv_obj_t *timerRunsRow[TIMER_RUNS_ROWS], *timerRunsRowTime[TIMER_RUNS_ROWS], *timerRunsRowMax[TIMER_RUNS_ROWS];
static lv_obj_t *timerRunsHdr, *timerRunsMax, *timerRunsKey[TIMER_ROWS], *timerRunsVal[TIMER_ROWS];
static gpx_acc_run_t timerRunsData[TIMER_RUNS_ROWS]; /* the listed runs, newest first, copied when the screen opens */
static uint8_t timerRunsN = 0;
static void timerRunsClose() { if (timerRunsPanel) { lv_obj_delete_async(timerRunsPanel); timerRunsPanel = nullptr; } }
static void timer_runs_close_cb(lv_event_t *) { timerRunsClose(); }
/* Marks one run in the list and puts its results on the card. A run keeps the labels and the speed unit of the
   target set it was timed with, so a run from before a units change still reads correctly. */
static void timerRunsSelect(uint8_t sel) {
  if (!timerRunsPanel || sel >= timerRunsN) return;
  const Theme &t = THEMES[themeIdx];
  for (uint8_t r = 0; r < timerRunsN; r++) {
    const bool on = (r == sel);
    lv_obj_set_style_bg_opa(timerRunsRow[r], on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(timerRunsRow[r], on ? 6 : 0, 0);
    lv_obj_set_style_border_width(timerRunsRow[r], on ? 0 : 1, 0);
    lv_obj_set_style_text_color(timerRunsRowTime[r], lv_color_hex(on ? 0xFFFFFF : t.fg), 0);
    lv_obj_set_style_text_color(timerRunsRowMax[r], lv_color_hex(timerRunsData[r].aborted ? (on ? 0xFF9A93 : 0xB3261E) : (on ? 0xD9D9D9 : t.gps)), 0);
  }
  const gpx_acc_run_t &q = timerRunsData[sel];
  char b[32];
  if (q.has_time) snprintf(b, sizeof b, "%02u:%02u:%02u UTC", (unsigned)q.hh, (unsigned)q.mm, (unsigned)q.ss);
  else snprintf(b, sizeof b, "--:--:-- UTC");
  lv_label_set_text(timerRunsHdr, b);
  if (q.aborted) snprintf(b, sizeof b, "ABORTED");
  else snprintf(b, sizeof b, "MAX %.0f %s%s", (double)(q.vmax_kmh * (q.mph ? 1.0f / 1.609344f : 1.0f)), q.mph ? "mph" : "km/h", q.low_rate ? " *" : "");
  lv_label_set_text(timerRunsMax, b);
  lv_obj_set_style_text_color(timerRunsMax, lv_color_hex(q.aborted ? 0xB3261E : t.fg), 0);
  for (uint8_t i = 0; i < TIMER_ROWS; i++) {
    lv_label_set_text(timerRunsKey[i], gpxAccelLabel(q.mph, i));
    if (q.t[i] < 0.0f) snprintf(b, sizeof b, "---"); else snprintf(b, sizeof b, "%.2f", (double)q.t[i]);
    lv_label_set_text(timerRunsVal[i], b);
  }
}
static void timer_runs_row_cb(lv_event_t *e) { timerRunsSelect((uint8_t)(uintptr_t)lv_event_get_user_data(e)); }
static void timer_runs_open_cb(lv_event_t *) {
  if (timerRunsPanel) return;
  timerRunsN = gpxAccelRecent(timerRunsData, TIMER_RUNS_ROWS);
  gpx_acc_view_t v; gpxAccelView(&v);
  const Theme &t = THEMES[themeIdx];
  timerRunsPanel = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(timerRunsPanel);
  lv_obj_set_size(timerRunsPanel, 480, 320);
  lv_obj_set_pos(timerRunsPanel, 0, 0);
  lv_obj_set_style_bg_color(timerRunsPanel, lv_color_hex(t.bg), 0);
  lv_obj_set_style_bg_opa(timerRunsPanel, LV_OPA_COVER, 0);
  lv_obj_clear_flag(timerRunsPanel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(timerRunsPanel, LV_OBJ_FLAG_CLICKABLE); /* takes the touches so the TIMER screen underneath does not; v1.1.27-M9N-35 CHANGE 1 — no longer closes on a tap, BACK does */
  lv_obj_t *title = lv_label_create(timerRunsPanel);
  lv_label_set_text(title, "LAST RUNS");
  lv_obj_set_pos(title, 15, 16);
  lv_obj_set_style_text_font(title, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(title, lv_color_hex(t.fg), 0);
  lv_obj_t *unit = lv_label_create(timerRunsPanel);
  lv_label_set_text_fmt(unit, "seconds, %s", v.mph ? "mph" : "km/h");
  lv_obj_set_pos(unit, 160, 22);
  lv_obj_set_style_text_font(unit, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(unit, lv_color_hex(t.gps), 0);
  lv_obj_t *back = makeBtn(timerRunsPanel, 321, 5, 150, 48, timer_runs_close_cb);
  lv_obj_set_style_bg_color(back, lv_color_hex(t.btn), 0);
  lv_obj_set_style_bg_color(back, lv_color_hex(darken(t.btn, 20)), LV_STATE_PRESSED);
  lv_obj_t *lb = makeBtnLabel(back);
  lv_label_set_text(lb, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lb, &lv_font_montserrat_24, 0);
  lv_obj_t *div = lv_obj_create(timerRunsPanel);
  lv_obj_remove_style_all(div);
  lv_obj_set_size(div, 480, 2);
  lv_obj_set_pos(div, 0, 61);
  lv_obj_set_style_bg_color(div, lv_color_hex(t.fg), 0);
  lv_obj_set_style_bg_opa(div, LV_OPA_COVER, 0);
  if (!timerRunsN) {
    const char *msg[3] = { "NO RUNS YET", "Stand still, then drive off.", "Shows runs since power-on." };
    const lv_font_t *fnt[3] = { &lv_font_montserrat_32, &lv_font_montserrat_22, &lv_font_montserrat_16 };
    const int32_t my[3] = { 128, 180, 218 };
    for (uint8_t i = 0; i < 3; i++) {
      lv_obj_t *l = lv_label_create(timerRunsPanel);
      lv_label_set_text(l, msg[i]);
      lv_obj_set_style_text_font(l, fnt[i], 0);
      lv_obj_set_style_text_color(l, lv_color_hex(i == 2 ? t.gps : t.fg), 0);
      lv_obj_align(l, LV_ALIGN_TOP_MID, 0, my[i]);
    }
    return;
  }
  char b[20];
  for (uint8_t r = 0; r < timerRunsN; r++) {
    const gpx_acc_run_t &q = timerRunsData[r];
    lv_obj_t *row = lv_obj_create(timerRunsPanel);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, 142, 40);
    lv_obj_set_pos(row, 6, 70 + 44 * r);
    lv_obj_set_style_bg_color(row, lv_color_hex(t.btn), 0);
    lv_obj_set_style_border_color(row, lv_color_hex(t.gps), 0);
    lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(row, timer_runs_row_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)r);
    timerRunsRow[r] = row;
    if (q.has_time) snprintf(b, sizeof b, "%02u:%02u", (unsigned)q.hh, (unsigned)q.mm); else snprintf(b, sizeof b, "--:--");
    lv_obj_t *lt = lv_label_create(row);
    lv_label_set_text(lt, b);
    lv_obj_set_style_text_font(lt, &lv_font_montserrat_22, 0);
    lv_obj_align(lt, LV_ALIGN_LEFT_MID, 10, 0);
    timerRunsRowTime[r] = lt;
    if (q.aborted) snprintf(b, sizeof b, "abort");
    else snprintf(b, sizeof b, "%.0f", (double)(q.vmax_kmh * (q.mph ? 1.0f / 1.609344f : 1.0f)));
    lv_obj_t *lm = lv_label_create(row);
    lv_label_set_text(lm, b);
    lv_obj_set_style_text_font(lm, &lv_font_montserrat_16, 0);
    lv_obj_align(lm, LV_ALIGN_RIGHT_MID, -8, 0);
    timerRunsRowMax[r] = lm;
  }
  lv_obj_t *card = lv_obj_create(timerRunsPanel);
  lv_obj_remove_style_all(card);
  lv_obj_set_size(card, 318, 244);
  lv_obj_set_pos(card, 156, 70);
  lv_obj_set_style_radius(card, 6, 0);
  lv_obj_set_style_bg_color(card, lv_color_mix(lv_color_white(), lv_color_hex(t.bg), isLight(t.bg) ? 150 : 20), 0); /* a step lighter than the screen in every theme */
  lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  timerRunsHdr = lv_label_create(card);
  lv_label_set_text(timerRunsHdr, "");
  lv_obj_set_pos(timerRunsHdr, 16, 10);
  lv_obj_set_style_text_font(timerRunsHdr, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_color(timerRunsHdr, lv_color_hex(t.fg), 0);
  timerRunsMax = lv_label_create(card);
  lv_label_set_text(timerRunsMax, "");
  lv_obj_set_style_text_font(timerRunsMax, &lv_font_montserrat_18, 0);
  lv_obj_align(timerRunsMax, LV_ALIGN_TOP_RIGHT, -14, 10);
  lv_obj_t *rule = lv_obj_create(card);
  lv_obj_remove_style_all(rule);
  lv_obj_set_size(rule, 288, 1);
  lv_obj_set_pos(rule, 16, 38);
  lv_obj_set_style_bg_color(rule, lv_color_hex(t.gps), 0);
  lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, 0);
  for (uint8_t i = 0; i < TIMER_ROWS; i++) {
    const int32_t x = 16 + 154 * (i % 2), y = 46 + 66 * (i / 2);
    timerRunsKey[i] = lv_label_create(card);
    lv_label_set_text(timerRunsKey[i], "");
    lv_obj_set_pos(timerRunsKey[i], x, y);
    lv_obj_set_style_text_font(timerRunsKey[i], &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(timerRunsKey[i], lv_color_hex(t.gps), 0);
    timerRunsVal[i] = lv_label_create(card);
    lv_label_set_text(timerRunsVal[i], "---");
    lv_obj_set_pos(timerRunsVal[i], x, y + 20);
    lv_obj_set_style_text_font(timerRunsVal[i], &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(timerRunsVal[i], lv_color_hex(t.fg), 0);
  }
  timerRunsSelect(0);
}
static void timerPopHide() { if (scr_timer) lv_obj_add_flag(timerPopBackdrop, LV_OBJ_FLAG_HIDDEN); }
static void timer_clear_cb(lv_event_t *) { lv_obj_clear_flag(timerPopBackdrop, LV_OBJ_FLAG_HIDDEN); }
static void timer_pop_cancel_cb(lv_event_t *) { timerPopHide(); }
static void timer_pop_confirm_cb(lv_event_t *) { gpxAccelClearBest(); timerPopHide(); }

static void buildTimerUI() {
  scr_timer = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_timer, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_timer, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scr_timer, LV_OBJ_FLAG_SCROLLABLE);
  lblTimerTitle = lv_label_create(scr_timer);
  lv_label_set_text(lblTimerTitle, "TIMER");
  lv_obj_set_pos(lblTimerTitle, 15, 16);
  lv_obj_set_style_text_font(lblTimerTitle, &lv_font_montserrat_22, 0);
  btnTimerBack = makeBtn(scr_timer, 321, 5, 150, 48, back_timer_cb);
  lv_obj_t *lb = makeBtnLabel(btnTimerBack);
  lv_label_set_text(lb, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lb, &lv_font_montserrat_24, 0);
  divTimer = lv_obj_create(scr_timer);
  lv_obj_set_size(divTimer, 480, 2);
  lv_obj_set_pos(divTimer, 0, 61);
  lv_obj_set_style_bg_opa(divTimer, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(divTimer, 0, 0);
  lv_obj_set_style_pad_all(divTimer, 0, 0);
  lblTimerStatus = lv_label_create(scr_timer);
  lv_label_set_long_mode(lblTimerStatus, LV_LABEL_LONG_CLIP);
  lv_obj_set_pos(lblTimerStatus, 12, 70);
  lv_obj_set_width(lblTimerStatus, 456);
  lv_obj_set_style_text_font(lblTimerStatus, &lv_font_montserrat_22, 0);
  lblTimerHdrLast = lv_label_create(scr_timer);
  lv_label_set_text(lblTimerHdrLast, "LAST  s");
  lv_obj_set_pos(lblTimerHdrLast, 170, 102);
  lv_obj_set_style_text_font(lblTimerHdrLast, &lv_font_montserrat_16, 0);
  lblTimerHdrBest = lv_label_create(scr_timer);
  lv_label_set_text(lblTimerHdrBest, "BEST  s");
  lv_obj_set_pos(lblTimerHdrBest, 350, 102);
  lv_obj_set_style_text_font(lblTimerHdrBest, &lv_font_montserrat_16, 0);
  for (uint8_t i = 0; i < TIMER_ROWS; i++) {
    int32_t y = 122 + 26 * i;
    lv_obj_t **col[3] = { &lblTimerKey[i], &lblTimerLast[i], &lblTimerBest[i] };
    const int32_t xs[3] = { 12, 170, 350 };
    for (uint8_t c = 0; c < 3; c++) {
      lv_obj_t *l = lv_label_create(scr_timer);
      lv_label_set_text(l, "---");
      lv_obj_set_pos(l, xs[c], y);
      lv_obj_set_style_text_font(l, &lv_font_montserrat_22, 0);
      *col[c] = l;
    }
  }
  btnTimerClear = makeBtn(scr_timer, 12, 280, 200, 36, timer_clear_cb);
  applyDangerStyle(btnTimerClear);
  lv_obj_t *lc = makeBtnLabel(btnTimerClear);
  lv_label_set_text(lc, LV_SYMBOL_TRASH " CLEAR BEST");
  lv_obj_set_style_text_font(lc, &lv_font_montserrat_18, 0);
  lblTimerRuns = lv_label_create(scr_timer);
  lv_label_set_text(lblTimerRuns, "");
  lv_obj_set_pos(lblTimerRuns, 230, 288);
  lv_obj_set_style_text_font(lblTimerRuns, &lv_font_montserrat_18, 0);
  /* v1.0.91-M9N-35 CHANGE 3 — the RUNS line is the button for the LAST RUNS overlay: a wide touch target */
  lv_obj_set_size(lblTimerRuns, 240, 32);
  lv_obj_set_style_pad_top(lblTimerRuns, 6, 0);
  lv_obj_add_flag(lblTimerRuns, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(lblTimerRuns, timer_runs_open_cb, LV_EVENT_CLICKED, NULL);

  timerPopBackdrop = lv_obj_create(scr_timer);
  lv_obj_set_size(timerPopBackdrop, 480, 320);
  lv_obj_set_pos(timerPopBackdrop, 0, 0);
  lv_obj_set_style_bg_color(timerPopBackdrop, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(timerPopBackdrop, LV_OPA_50, 0);
  lv_obj_set_style_border_width(timerPopBackdrop, 0, 0);
  lv_obj_set_style_radius(timerPopBackdrop, 0, 0);
  lv_obj_set_style_pad_all(timerPopBackdrop, 0, 0);
  lv_obj_clear_flag(timerPopBackdrop, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(timerPopBackdrop, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(timerPopBackdrop, LV_OBJ_FLAG_HIDDEN);
  timerPopPanel = lv_obj_create(timerPopBackdrop);
  lv_obj_set_size(timerPopPanel, 440, 210);
  lv_obj_set_pos(timerPopPanel, 20, 55);
  lv_obj_set_style_bg_opa(timerPopPanel, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(timerPopPanel, 2, 0);
  lv_obj_set_style_radius(timerPopPanel, 12, 0);
  lv_obj_set_style_pad_all(timerPopPanel, 0, 0);
  lv_obj_clear_flag(timerPopPanel, LV_OBJ_FLAG_SCROLLABLE);
  timerPopTitle = lv_label_create(timerPopPanel);
  lv_label_set_text(timerPopTitle, "CLEAR BEST TIMES");
  lv_obj_set_size(timerPopTitle, 436, 28);
  lv_obj_set_pos(timerPopTitle, 0, 12);
  lv_obj_set_style_text_font(timerPopTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_align(timerPopTitle, LV_TEXT_ALIGN_CENTER, 0);
  timerPopMsg = lv_label_create(timerPopPanel);
  lv_label_set_text(timerPopMsg, "Best times in mph and km/h are deleted.\nRuns saved on the card stay.");
  lv_obj_set_size(timerPopMsg, 436, 52);
  lv_obj_set_pos(timerPopMsg, 0, 56);
  lv_obj_set_style_text_font(timerPopMsg, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_align(timerPopMsg, LV_TEXT_ALIGN_CENTER, 0);
  timerPopCancel = makeBtn(timerPopPanel, 16, 145, 200, 50, timer_pop_cancel_cb);
  lv_obj_t *l1 = makeBtnLabel(timerPopCancel);
  lv_label_set_text(l1, LV_SYMBOL_CLOSE " CANCEL");
  lv_obj_set_style_text_font(l1, &lv_font_montserrat_24, 0);
  timerPopConfirm = makeBtn(timerPopPanel, 224, 145, 200, 50, timer_pop_confirm_cb);
  applyDangerStyle(timerPopConfirm);
  lv_obj_t *l2 = makeBtnLabel(timerPopConfirm);
  lv_label_set_text(l2, LV_SYMBOL_WARNING " CONFIRM");
  lv_obj_set_style_text_font(l2, &lv_font_montserrat_24, 0);
  for (uint8_t i = 0; i < sizeof timerCache / sizeof timerCache[0]; i++) timerCache[i][0] = '\0';
}

static void open_timer_cb(lv_event_t *) {
  childReady(&scr_timer, buildTimerUI);
  lv_screen_load_anim(scr_timer, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
  timerRefresh();
}
static void back_timer_cb(lv_event_t *) {
  timerRunsClose(); /* v1.0.91-M9N-35 CHANGE 3 */
  timerPopHide();
  goBack(scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS);
}

/* ---- WI-FI screen ---- */
static void gpxLockCheck(); /* v1.0.56-M9N-35 CHANGE 1 */
static void wifi_log_cb(lv_event_t *); /* v1.0.64-M9N-35 CHANGE 2 */
static void buildWifiUI(); /* v1.0.56-M9N-35 CHANGE 1 — used by gpxLockCheck() */
#define WIFI_ROWS 6 /* v1.1.21-M9N-35 CHANGE 1 — was 7: LOGGING left the row block for a band row of its
                       own; v1.0.64-M9N-35 CHANGE 2 — was 6: LOGGING row added; v1.0.57-M9N-35 CHANGE 2 — CARD */
static int8_t wifiNoteKey = -1; /* v1.0.57-M9N-35 CHANGE 1 — note shown: hotspot on * 2 + card present */
static lv_obj_t *lblWifiTitle, *btnWifiBack, *divWifi, *lblWifiMode, *wifiTog[2], *lblWifiNote;
static lv_obj_t *lblWifiLogMode; /* v1.1.21-M9N-35 CHANGE 1 — LOGGING band-row label, twin of lblWifiMode */
static lv_obj_t *lblWifiKey[WIFI_ROWS], *lblWifiVal[WIFI_ROWS];
static char wifiCache[WIFI_ROWS][40];
static int8_t wifiTogShown = -1;
static lv_obj_t *logTog[2]; /* v1.0.65-M9N-35 CHANGE 1 — LOGGING OFF / ON pair, as HOTSPOT */
static int8_t logTogShown = -1; /* v1.0.65-M9N-35 CHANGE 1 — 0 off, 1 on, 2 no card */
/* v1.0.52-M9N-35 CHANGE 1 — join QR ("WIFI:T:WPA;S:<ssid>;P:<password>;;"), drawn from the module bitmap
   in a draw event: no canvas buffer, no object per module. 4 px modules, 2-module quiet zone. */
#define WIFI_QR_PX 4
#define WIFI_QR_X 340
/* v1.1.21-M9N-35 CHANGE 2 — was 108, which the LOGGING band row (y 110-150) now occupies. The side is
   computed, (modules + 4) * WIFI_QR_PX, and is 132 for the present SSID / password lengths: 152 + 132 =
   284, two pixels clear of the note at y 286. A longer credential would push the code to a higher QR
   version and a bigger side, so re-check this budget if the credential format changes. */
#define WIFI_QR_Y 152
static lv_obj_t *wifiQrObj = nullptr;
static uint8_t wifiQr[altqr_BUFFER_LEN_FOR_VERSION(5)];
static bool wifiQrOk = false;
static void wifiQrBuild() {
  uint8_t tmp[altqr_BUFFER_LEN_FOR_VERSION(5)];
  char txt[96];
  snprintf(txt, sizeof txt, "WIFI:T:WPA;S:%s;P:%s;;", gpxApSsid(), gpxApPass());
  wifiQrOk = altqr_encodeText(txt, tmp, wifiQr, altqr_Ecc_MEDIUM, 1, 5, altqr_Mask_AUTO, true);
}
static void wifi_qr_draw_cb(lv_event_t *e) {
  if (!wifiQrOk) return;
  lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
  lv_layer_t *layer = lv_event_get_layer(e);
  lv_area_t c;
  lv_obj_get_coords(o, &c);
  int n = altqr_getSize(wifiQr);
  int32_t x0 = c.x1 + 2 * WIFI_QR_PX, y0 = c.y1 + 2 * WIFI_QR_PX;
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = lv_color_hex(0x000000);
  d.bg_opa = LV_OPA_COVER;
  d.radius = 0;
  d.border_width = 0;
  for (int y = 0; y < n; y++) {
    int x = 0;
    while (x < n) {
      if (!altqr_getModule(wifiQr, x, y)) { x++; continue; }
      int x1 = x;
      while (x < n && altqr_getModule(wifiQr, x, y)) x++; /* one rectangle per run of dark modules */
      lv_area_t a = { x0 + x1 * WIFI_QR_PX, y0 + y * WIFI_QR_PX, x0 + x * WIFI_QR_PX - 1, y0 + (y + 1) * WIFI_QR_PX - 1 };
      lv_draw_rect(layer, &d, &a);
    }
  }
}

/* v1.0.65-M9N-35 CHANGE 1 — LOGGING pair: 0 = off, 1 = on, 2 = no card (OFF selected, ON dimmed and dead).
   The CARD row above already reads NO CARD, so nothing here repeats it. */
static void styleLogTog(int8_t k) {
  if (!logTog[0] || !logTog[1]) return;
  styleToggle(logTog[0], k != 1);
  styleToggle(logTog[1], k == 1);
  lv_obj_t *l = lv_obj_get_child(logTog[1], 0);
  if (k == 2) {
    lv_obj_clear_flag(logTog[1], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_opa(logTog[1], LV_OPA_30, 0);
    lv_obj_set_style_bg_opa(logTog[1], LV_OPA_TRANSP, LV_STATE_PRESSED);
    if (l) lv_obj_set_style_text_opa(l, LV_OPA_30, 0);
  } else {
    lv_obj_add_flag(logTog[1], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_opa(logTog[1], LV_OPA_COVER, 0);
    if (l) lv_obj_set_style_text_opa(l, LV_OPA_COVER, 0);
  }
}

static void wifiRefresh(bool force) {
  bool on = gpxHotspotOn();
  if (force || wifiTogShown != (on ? 1 : 0)) {
    styleToggle(wifiTog[0], !on);
    styleToggle(wifiTog[1], on);
    wifiTogShown = on ? 1 : 0;
  }
  uint32_t cardFree = 0, cardTot = 0;
  bool card = gpxCardInfo(&cardFree, &cardTot); /* v1.0.57-M9N-35 CHANGE 1 / 2 */
  int8_t nk = (int8_t)((on ? 2 : 0) + (card ? 1 : 0));
  if (force || nk != wifiNoteKey) { /* v1.0.56-M9N-35 CHANGE 2 — note for hotspot off / on; v1.0.57-M9N-35 CHANGE 1 — and for no card */
    /* v1.0.62-M9N-35 CHANGE 1 — each line fits the 456 px label (14 px font, ~61 characters); the old first lines were
       longer, so the label wrapped them and the forced break left one or two words on a line of their own */
    static const char *const NOTES[4] = {
      "NO SD CARD: rides and runs unavailable.\nTurn on for firmware updates and the restart log.",
      "Turn on to download GPX rides and timer runs on your device.", /* v1.0.63-M9N-35 CHANGE 1 — was "phone" */
      "NO SD CARD. Hotspot on: unit locked to this screen.\nOFF restarts to MAIN; Bluetooth returns to its last setting.",
      "Hotspot on: unit locked to this screen.\nOFF restarts to MAIN; Bluetooth returns to its last setting." }; /* v1.1.21-M9N-35 CHANGE 3 — was "the Bluetooth button is on", which stopped being true in v1.1.20: ble_off is persisted, so the restart restores whatever the user set; v1.0.62-M9N-35 CHANGE 1 — "Bluetooth button" (was "the button") */
    lv_label_set_text(lblWifiNote, NOTES[nk]);
    wifiNoteKey = nk;
  }
  char v[WIFI_ROWS][40];
  snprintf(v[0], sizeof v[0], "%s", gpxApSsid());
  snprintf(v[1], sizeof v[1], "%s", gpxApPass());
  snprintf(v[2], sizeof v[2], "%s", on ? "http://192.168.4.1" : "---");
  snprintf(v[3], sizeof v[3], "%u", on ? (unsigned)gpxApClients() : 0u);
  /* v1.0.57-M9N-35 CHANGE 2 — CARD: free / total as counted by the writer task */
  if (!card) snprintf(v[4], sizeof v[4], "NO CARD");
  else if (!cardTot) snprintf(v[4], sizeof v[4], "counting...");
  else if (cardTot >= 1024) snprintf(v[4], sizeof v[4], "%s%.1f/%.1f GB free", gpxCardIsFull() ? "FULL " : "", cardFree / 1024.0, cardTot / 1024.0); /* v1.0.88-M9N-35 CHANGE 3 — FULL: logging stopped, delete rides on the page */
  else snprintf(v[4], sizeof v[4], "%s%lu/%lu MB free", gpxCardIsFull() ? "FULL " : "", (unsigned long)cardFree, (unsigned long)cardTot);
  /* v1.1.21-M9N-35 CHANGE 3 — bleRadioOff ahead of btnPaired. Without it a unit whose radio the user
     switched off in v1.1.20 reported "on" here as long as a button was remembered. */
  snprintf(v[5], sizeof v[5], "%s", on ? "off (hotspot on)" : bleRadioOff ? "radio off" : (btnPaired ? "on" : "not paired"));
  int8_t lk = (int8_t)(!card ? 2 : (gpxLoggingOn() ? 1 : 0)); /* v1.0.65-M9N-35 CHANGE 1 */
  if (force || lk != logTogShown) {
    styleLogTog(lk);
    logTogShown = lk;
  }
  for (uint8_t i = 0; i < WIFI_ROWS; i++) {
    if (!lblWifiVal[i]) continue; /* v1.0.65-M9N-35 CHANGE 1 — LOGGING row */
    if (!force && strncmp(wifiCache[i], v[i], sizeof wifiCache[i]) == 0) continue;
    strncpy(wifiCache[i], v[i], sizeof wifiCache[i] - 1);
    wifiCache[i][sizeof wifiCache[i] - 1] = '\0';
    lv_label_set_text(lblWifiVal[i], v[i]);
  }
  if (wifiQrObj) { /* v1.0.52-M9N-35 CHANGE 1 */
    if (on && lv_obj_has_flag(wifiQrObj, LV_OBJ_FLAG_HIDDEN)) lv_obj_clear_flag(wifiQrObj, LV_OBJ_FLAG_HIDDEN);
    else if (!on && !lv_obj_has_flag(wifiQrObj, LV_OBJ_FLAG_HIDDEN)) lv_obj_add_flag(wifiQrObj, LV_OBJ_FLAG_HIDDEN);
  }
}

/* v1.0.65-M9N-35 CHANGE 1 — LOGGING OFF / ON tapped (was one value that flipped on a tap). Without a card
   ON is not clickable and OFF is already the state, so nothing happens either way. */
static void wifi_log_cb(lv_event_t *e) {
  bool want = (uintptr_t)lv_obj_get_user_data((lv_obj_t *)lv_event_get_target(e)) == 1;
  uint32_t fr = 0, tot = 0;
  if (!gpxCardInfo(&fr, &tot)) return;
  if (want == gpxLoggingOn()) return;
  gpxLoggingSet(want);
  wifiRefresh(true);
}

static void wifi_tog_cb(lv_event_t *e) {
  bool on = (uintptr_t)lv_obj_get_user_data((lv_obj_t *)lv_event_get_target(e)) == 1;
  if (on == gpxHotspotOn()) return;
  if (!on) { /* v1.0.50-M9N-35 CHANGE 2 — off = saved off + restart (Wi-Fi does not give all its RAM back) */
    lv_label_set_text(lblWifiNote, "Restarting to turn the hotspot off...");
    lv_refr_now(NULL);
  }
  gpxHotspotSet(on); /* off does not return */
  /* v1.0.92-M9N-35 CHANGE 5 — gpxWifiSettingSave(true) removed: nothing read "wifi_on" */
  wifiRefresh(true);
  gpxLockCheck(); /* v1.0.56-M9N-35 CHANGE 1 */
}

/* v1.0.56-M9N-35 CHANGE 1 — hotspot mode is its own locked screen (found 2026-11-28: with a phone on
   the page there is no room for the settings screens; THEME crashed v1.0.55). Once the hotspot is up
   (ON tile, or serial H1) the GPX LOG screen is shown, its BACK is hidden and MENU is deleted; MAIN
   stays built but is not shown. Only OFF leaves, by restarting. Polled from ui_update() and called
   after the ON tap. */
static bool gpxLocked = false;
static void gpxLockCheck() {
  if (gpxLocked || !gpxHotspotOn()) return;
  gpxLocked = true;
  timerRunsClose(); /* v1.0.91-M9N-35 CHANGE 3 — the overlay lives on the top layer, not on the screen being replaced */
  childReady(&scr_wifi, buildWifiUI);
  lv_obj_t *cur = lv_screen_active();
  if (cur != scr_wifi) {
    rptObj = nullptr;
    lv_screen_load_anim(scr_wifi, LV_SCR_LOAD_ANIM_NONE, 0, 0, false);
    if (forgetChild(cur)) lv_obj_delete_async(cur); /* a settings screen that was open (serial H1) */
  }
  /* v1.5.1-35-M9N BUG FIX 4 — the POWER family goes too. The block above frees only the screen that
     was showing, and three screens can be built without showing:
       scr_freset  since v1.3.2 open_power_cb() builds it for its confirm pop-up and nothing frees it,
                   because nobody navigates to it any more — so after one visit to POWER it, and the
                   pop-up it put on the top layer, stayed allocated for the whole hotspot session;
       scr_power   stays built underneath USAGE;
       scr_usage   new in v1.5.0.
     From the ON tile only scr_freset can be left over (BACK has already freed the other two); the
     serial H1 route can catch any of them. The pop-up is a child of lv_layer_top(), not of
     scr_freset, so it is deleted by name; a running REBOOT countdown writes to its label, so the
     countdown is stopped first. Every frPop* pointer is nulled: applyTheme() is gated on scr_freset
     and batTouchPoll() tests frPopBackdrop. The hotspot only ends by restarting, so nothing here has
     to be rebuilt. */
  stopRebootCountdown();
  {
    lv_obj_t **fam[] = { &scr_batsvc, &scr_svccode, /* v1.7.0-35-M9N CHANGE 1 */ &scr_usage, &scr_power, &scr_freset };
    for (lv_obj_t **f : fam) {
      if (!*f) continue; /* not built, or it was the screen showing and the block above has freed it */
      lv_obj_t *o = *f;
      *f = nullptr;
      lv_obj_delete_async(o);
    }
    if (frPopBackdrop) {
      lv_obj_t *o = frPopBackdrop;
      frPopBackdrop = frPopPanel = frPopTitle = frPopMsg = nullptr;
      frPopCancel = frPopResetConfirm = frPopRebootConfirm = nullptr;
      lv_obj_delete_async(o);
    }
  }
  lv_obj_add_flag(btnWifiBack, LV_OBJ_FLAG_HIDDEN);
  if (scr_menu) {
    lv_obj_t *m = scr_menu;
    scr_menu = nullptr; /* applyTheme() skips MENU while it is null */
    lblMenuTitle = lblMenuVersion = divMenu = btnMenuBack = nullptr;
    tileGeneral = iconGeneral = capGeneral = tileGpsMenu = iconGps = capGps = nullptr;
    tileClock = iconClk = capClk = tileDisplay = iconDisplay = capDisplay = nullptr;
    tileButton = iconButton = capButton = tilePower = iconPower = capPower = nullptr;
    tileTimer = iconTimer = capTimer = tileWifi = iconWifi = capWifi = nullptr;
    lv_obj_delete_async(m);
  }
  wifiRefresh(true);
  Serial.println("[GPX] hotspot lock: GPX LOG screen, MENU deleted");
}
/* v1.0.92-M9N-35 CHANGE 5 — gpxWifiSettingSave() removed with NVS "wifi_on": the only reader was
   commented out in v1.0.56-M9N-35 CHANGE 3 (power-on always starts with the hotspot off), so every
   hotspot toggle wrote a flash key nothing ever read. */
/* v1.0.58-M9N-35 CHANGE 4 — name of the screen shown, for the low-memory note. Loop task. */
const char *gpxScreenName(void) {
  uint8_t id = altScrId(lv_screen_active());
  return id < (sizeof(ALT_SCR_NAMES) / sizeof(ALT_SCR_NAMES[0])) ? ALT_SCR_NAMES[id] : "?";
}

/* v1.0.54-M9N-35 CHANGE 1 — smaller draw buffer while the hotspot is up. Called by gpxHotspotSet(true)
   from the loop task (WI-FI toggle, saved setting at boot, serial H1), never during a render. Frees the
   30,720 B buffer and takes a 7,680 B one (1/40 screen, 8 rows) from the same space; hotspot OFF
   restarts the unit, which brings the 1/10 buffer back.
   v1.0.96-M9N-35 CHANGE 1 — 1/40, was 1/20 (15,360 B). Measured on the bench 2026-12-04 with
   v1.0.95-M9N-35 on core 4.0.0: a phone joined and the STATUS page served took the low-water mark to
   15,324 B, still finding new lows as the page refreshed. Core 4.0.0's default Wi-Fi buffer counts
   cost 6,516 B more than the v1.0.53-M9N-35 CHANGE 2 tuning it will no longer allow (v1.0.95-M9N-35
   BUG FIX 1), and this hands back 7,680 B for one constant. The only cost is more flush passes, and
   v1.0.56-M9N-35 CHANGE 1 locks the unit to the static GPX LOG screen the whole time this buffer is
   in use, so there is nothing animating to pay it. 8 rows of 480 px is eight times LVGL's one-line
   floor. The 1/10 buffer is unaffected: it is what the unit runs on with the hotspot off. */
#define DRAW_BUF_SIZE_HOTSPOT (SCREEN_WIDTH * SCREEN_HEIGHT / 40 * (LV_COLOR_DEPTH / 8))
void gpxDrawBufSmall(void) {
  lv_display_t *d = lv_display_get_default();
  if (!d || drawBufBytes <= DRAW_BUF_SIZE_HOTSPOT) return;
  heap_caps_free(draw_buf1);
  draw_buf1 = (lv_color_t *)heap_caps_malloc(DRAW_BUF_SIZE_HOTSPOT, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (!draw_buf1) esp_restart(); /* cannot happen: 30,720 B were just freed; as the boot allocation failure */
  drawBufBytes = DRAW_BUF_SIZE_HOTSPOT;
  lv_display_set_buffers(d, draw_buf1, NULL, drawBufBytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_obj_invalidate(lv_screen_active());
  Serial.printf("[GPX] draw buffer %lu B (hotspot)\n", (unsigned long)drawBufBytes);
}

static void buildWifiUI() {
  scr_wifi = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_wifi, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_wifi, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scr_wifi, LV_OBJ_FLAG_SCROLLABLE);
  lblWifiTitle = lv_label_create(scr_wifi);
  lv_label_set_text(lblWifiTitle, "GPX LOG"); /* v1.0.56-M9N-35 CHANGE 2 — was "WI-FI" */
  lv_obj_set_pos(lblWifiTitle, 15, 16);
  lv_obj_set_style_text_font(lblWifiTitle, &lv_font_montserrat_22, 0);
  btnWifiBack = makeBtn(scr_wifi, 321, 5, 150, 48, back_wifi_cb);
  lv_obj_t *lb = makeBtnLabel(btnWifiBack);
  lv_label_set_text(lb, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lb, &lv_font_montserrat_24, 0);
  divWifi = lv_obj_create(scr_wifi);
  lv_obj_set_size(divWifi, 480, 2);
  lv_obj_set_pos(divWifi, 0, 61);
  lv_obj_set_style_bg_opa(divWifi, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(divWifi, 0, 0);
  lv_obj_set_style_pad_all(divWifi, 0, 0);
  lblWifiMode = lv_label_create(scr_wifi);
  lv_label_set_text(lblWifiMode, "HOTSPOT");
  lv_obj_set_pos(lblWifiMode, 12, 74);
  lv_obj_set_style_text_font(lblWifiMode, &lv_font_montserrat_22, 0);
  static const char *const MODES[2] = { "OFF", "ON" };
  for (uint8_t k = 0; k < 2; k++) {
    wifiTog[k] = makeTog(scr_wifi, k ? 362 : 244, 66, 110, 40, MODES[k], wifi_tog_cb, (uint32_t)k);
    lv_obj_set_style_text_font(lv_obj_get_child(wifiTog[k], 0), &lv_font_montserrat_16, 0);
  }
  /* v1.1.21-M9N-35 CHANGE 1 — LOGGING gets a band row of its own, identical to HOTSPOT's: same label font,
     same 110 x 40 pair at the same x. It was a 90 x 26 pair inline on a 23 px row, 13.9 x 4.0 mm against
     HOTSPOT's 16.9 x 6.2 — the same control drawn two different ways, and the smallest target on the unit. */
  lblWifiLogMode = lv_label_create(scr_wifi);
  lv_label_set_text(lblWifiLogMode, "LOGGING");
  lv_obj_set_pos(lblWifiLogMode, 12, 118);
  lv_obj_set_style_text_font(lblWifiLogMode, &lv_font_montserrat_22, 0);
  static const char *const KEYS[WIFI_ROWS] = { "NAME:", "PASSWORD:", "ADDRESS:", "DEVICES:", "CARD:", "BT BUTTON:" }; /* v1.1.21-M9N-35 CHANGE 1 — LOGGING removed; v1.0.57-M9N-35 CHANGE 2 — CARD; v1.0.61-M9N-35 CHANGE 2 — was PHONES: / BUTTON: */
  for (uint8_t i = 0; i < WIFI_ROWS; i++) {
    /* v1.1.21-M9N-35 CHANGE 2 — 158 + 21 * i, was 112 + 23 * i. The second band row ends at 150, and the
       old 2 px gap left the first key crowding the LOGGING buttons. 21 px is montserrat_18's exact line
       height, so nothing clips; the six rows end at 284 and the note follows at 286. */
    int32_t y = 158 + 21 * i;
    lblWifiKey[i] = lv_label_create(scr_wifi);
    lv_label_set_text(lblWifiKey[i], KEYS[i]);
    lv_obj_set_pos(lblWifiKey[i], 12, y);
    lv_obj_set_style_text_font(lblWifiKey[i], &lv_font_montserrat_18, 0);
    wifiCache[i][0] = '\0';
    /* v1.1.21-M9N-35 CHANGE 1 — the LOGGING special case is gone with the row; every key now has a value */
    lblWifiVal[i] = lv_label_create(scr_wifi);
    lv_label_set_text(lblWifiVal[i], "---");
    lv_label_set_long_mode(lblWifiVal[i], LV_LABEL_LONG_CLIP);
    lv_obj_set_pos(lblWifiVal[i], 150, y);
    lv_obj_set_width(lblWifiVal[i], 185); /* v1.0.52-M9N-35 CHANGE 1 — was 320: the QR is to the right */
    lv_obj_set_style_text_font(lblWifiVal[i], &lv_font_montserrat_18, 0);
  }
  wifiQrBuild(); /* v1.0.52-M9N-35 CHANGE 1 */
  if (wifiQrOk) {
    int32_t side = (altqr_getSize(wifiQr) + 4) * WIFI_QR_PX;
    wifiQrObj = lv_obj_create(scr_wifi);
    lv_obj_set_size(wifiQrObj, side, side);
    lv_obj_set_pos(wifiQrObj, WIFI_QR_X, WIFI_QR_Y);
    lv_obj_set_style_bg_color(wifiQrObj, lv_color_hex(0xFFFFFF), 0); /* always white behind the code, whatever the theme */
    lv_obj_set_style_bg_opa(wifiQrObj, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(wifiQrObj, 0, 0);
    lv_obj_set_style_radius(wifiQrObj, 0, 0);
    lv_obj_set_style_pad_all(wifiQrObj, 0, 0);
    lv_obj_clear_flag(wifiQrObj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(wifiQrObj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(wifiQrObj, wifi_qr_draw_cb, LV_EVENT_DRAW_MAIN_END, NULL);
    lv_obj_add_flag(wifiQrObj, LV_OBJ_FLAG_HIDDEN);
  }
  /* v1.0.65-M9N-35 CHANGE 1 — LOGGING is an OFF / ON pair, as HOTSPOT (was one value that flipped on a tap):
     90 x 26 at x 150 and x 245, so the pair ends at 335 and clears the QR at 340. Filled = the state it is in,
     outlined = the one a tap selects. */
  {
    static const char *const LOGM[2] = { "OFF", "ON" };
    for (uint8_t k = 0; k < 2; k++) { /* v1.1.21-M9N-35 CHANGE 1 — 110 x 40 at x 244 / 362 y 110, matching HOTSPOT exactly (was 90 x 26 at x 150 / 245 on the last row) */
      logTog[k] = makeTog(scr_wifi, k ? 362 : 244, 110, 110, 40, LOGM[k], wifi_log_cb, (uint32_t)k);
      lv_obj_set_style_text_font(lv_obj_get_child(logTog[k], 0), &lv_font_montserrat_16, 0);
    }
  }
  lblWifiNote = lv_label_create(scr_wifi);
  lv_label_set_text(lblWifiNote, ""); /* v1.0.56-M9N-35 CHANGE 2 — set by wifiRefresh() for hotspot off / on; v1.0.53-M9N-35 CHANGE 1 — was 3 lines */
  lv_obj_set_pos(lblWifiNote, 12, 286); /* v1.1.21-M9N-35 CHANGE 2 — was 276; montserrat_14 line height 16, so two lines end at 318 */
  lv_obj_set_width(lblWifiNote, 456);
  lv_obj_set_style_text_font(lblWifiNote, &lv_font_montserrat_14, 0);
  wifiTogShown = -1;
  logTogShown = -1; /* v1.0.65-M9N-35 CHANGE 1 */
  wifiNoteKey = -1; /* v1.0.57-M9N-35 CHANGE 1 */
}

static void open_wifi_cb(lv_event_t *) {
  gpxCardWatchNudge(); /* v1.0.97-M9N-35 CHANGE 1 — was gpxSdRetry(), which blocked the LVGL task ~1 s on every open with no card */
  childReady(&scr_wifi, buildWifiUI);
  lv_screen_load_anim(scr_wifi, ALTURA_ANIM_LEFT, ALTURA_ANIM_SLIDE_MS, 0, false);
  wifiRefresh(true);
}
static void back_wifi_cb(lv_event_t *) {
  wifiQrObj = nullptr; /* v1.0.52-M9N-35 CHANGE 1 — deleted with the screen */
  logTog[0] = logTog[1] = nullptr; /* v1.0.65-M9N-35 CHANGE 1 — deleted with the screen */
  goBack(scr_menu, ALTURA_ANIM_RIGHT, ALTURA_ANIM_SLIDE_MS);
}

/* Theme colours for the variant screens and MENU tiles; called at the end of applyTheme(). */
static void gpxUiTheme() {
  const Theme &t = THEMES[themeIdx];
  uint32_t btnPr = darken(t.btn, 20), tilePr = darken(t.tile, 30);
  uint32_t tileText = isLight(t.tile) ? 0x101010 : 0xD9D9D9;
  lv_obj_t *tiles[2] = { tileTimer, tileWifi };
  for (lv_obj_t *tl : tiles) {
    if (!tl) continue;
    lv_obj_set_style_bg_color(tl, lv_color_hex(t.tile), 0);
    lv_obj_set_style_bg_color(tl, lv_color_hex(tilePr), LV_STATE_PRESSED);
  }
  lv_obj_t *tileLbls[4] = { iconTimer, capTimer, iconWifi, capWifi };
  for (lv_obj_t *l : tileLbls) if (l) lv_obj_set_style_text_color(l, lv_color_hex(tileText), 0);
  if (scr_timer) {
    lv_obj_set_style_bg_color(scr_timer, lv_color_hex(t.bg), 0);
    lv_obj_set_style_text_color(lblTimerTitle, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(divTimer, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(btnTimerBack, lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnTimerBack, lv_color_hex(btnPr), LV_STATE_PRESSED);
    lv_obj_t *fgs[4] = { lblTimerStatus, lblTimerHdrLast, lblTimerHdrBest, lblTimerRuns };
    for (lv_obj_t *l : fgs) lv_obj_set_style_text_color(l, lv_color_hex(t.fg), 0);
    for (uint8_t i = 0; i < TIMER_ROWS; i++) {
      lv_obj_set_style_text_color(lblTimerKey[i], lv_color_hex(t.fg), 0);
      lv_obj_set_style_text_color(lblTimerLast[i], lv_color_hex(t.fg), 0);
      lv_obj_set_style_text_color(lblTimerBest[i], lv_color_hex(t.fg), 0);
    }
    lv_obj_set_style_bg_color(timerPopPanel, lv_color_hex(t.bg), 0);
    lv_obj_set_style_border_color(timerPopPanel, lv_color_hex(t.fg), 0);
    lv_obj_set_style_text_color(timerPopTitle, lv_color_hex(t.fg), 0);
    lv_obj_set_style_text_color(timerPopMsg, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(timerPopCancel, lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(timerPopCancel, lv_color_hex(btnPr), LV_STATE_PRESSED);
  }
  if (scr_wifi) {
    lv_obj_set_style_bg_color(scr_wifi, lv_color_hex(t.bg), 0);
    lv_obj_set_style_text_color(lblWifiTitle, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(divWifi, lv_color_hex(t.fg), 0);
    lv_obj_set_style_bg_color(btnWifiBack, lv_color_hex(t.btn), 0);
    lv_obj_set_style_bg_color(btnWifiBack, lv_color_hex(btnPr), LV_STATE_PRESSED);
    lv_obj_set_style_text_color(lblWifiMode, lv_color_hex(t.fg), 0);
    lv_obj_set_style_text_color(lblWifiLogMode, lv_color_hex(t.fg), 0); /* v1.1.21-M9N-35 CHANGE 1 */
    lv_obj_set_style_text_color(lblWifiNote, lv_color_hex(t.fg), 0);
    for (uint8_t i = 0; i < WIFI_ROWS; i++) {
      lv_obj_set_style_text_color(lblWifiKey[i], lv_color_hex(t.fg), 0);
      if (lblWifiVal[i]) lv_obj_set_style_text_color(lblWifiVal[i], lv_color_hex(t.fg), 0); /* v1.0.65-M9N-35 CHANGE 1 */
    }
    wifiTogShown = -1; /* toggles re-styled on the next refresh */
    if (wifiTog[0]) { bool on = gpxHotspotOn(); styleToggle(wifiTog[0], !on); styleToggle(wifiTog[1], on); wifiTogShown = on ? 1 : 0; }
    logTogShown = -1; /* v1.0.65-M9N-35 CHANGE 1 */
    if (logTog[0]) { uint32_t fr = 0, tot = 0; int8_t lk = (int8_t)(!gpxCardInfo(&fr, &tot) ? 2 : (gpxLoggingOn() ? 1 : 0)); styleLogTog(lk); logTogShown = lk; }
  }
}
#endif /* ALTURA_GPX_LOGGER */

/* Forward declaration — defined after buildGpsUI().
   Required because PlatformIO compiles as C++ with strict forward-declaration
   rules, unlike the Arduino IDE which pre-scans function signatures. */
static void applyScrollbarStyle(lv_obj_t *list); /* v4.9.5: used in buildGpsUI() */

// ── GPS table user_data packing (v1.0.21-NeoGPS CHANGE 1) ──────────────────
// gpsTable user_data encodes three independent 2-bit band fields in one word:
//   bits 0–1  HDOP band:    0=no-fix/green (no highlight), 1=amber, 2=red
//   bits 2–3  REJ STP band: 0=none, 1=amber (≥1), 2=red (≥5)
//   bits 4–5  REJ SAN band: 0=none, 1=amber (≥1), 2=red (≥5)
// ui_update() packs all three into a single GPS_UD_PACK call each tick.
// gps_table_draw_cb unpacks the relevant field per row via GPS_UD_GET.
#define GPS_UD_BAND_MASK 0x3u
#define GPS_UD_HDOP_SHIFT 0u
#define GPS_UD_REJ_SHIFT 2u
#define GPS_UD_SAN_SHIFT 4u
/* v1.0.10-M9N-35 CHANGE 1 — five more 2-bit bands: FIX, H ACC, S ACC, CFG, RF */
#define GPS_UD_FIX_SHIFT 6u
#define GPS_UD_HACC_SHIFT 8u
#define GPS_UD_SACC_SHIFT 10u
#define GPS_UD_CFG_SHIFT 12u
#define GPS_UD_RF_SHIFT 14u
#define GPS_UD_PACK(hdop, rej, san) \
  (((uint32_t)(hdop)&GPS_UD_BAND_MASK) | (((uint32_t)(rej)&GPS_UD_BAND_MASK) << GPS_UD_REJ_SHIFT) | (((uint32_t)(san)&GPS_UD_BAND_MASK) << GPS_UD_SAN_SHIFT))
#define GPS_UD_PACK8(hdop, rej, san, fx, ha, sa, cfg, rf) /* v1.0.10-M9N-35 CHANGE 1 */ \
  (GPS_UD_PACK(hdop, rej, san) | (((uint32_t)(fx)&GPS_UD_BAND_MASK) << GPS_UD_FIX_SHIFT) | (((uint32_t)(ha)&GPS_UD_BAND_MASK) << GPS_UD_HACC_SHIFT) | \
   (((uint32_t)(sa)&GPS_UD_BAND_MASK) << GPS_UD_SACC_SHIFT) | (((uint32_t)(cfg)&GPS_UD_BAND_MASK) << GPS_UD_CFG_SHIFT) | (((uint32_t)(rf)&GPS_UD_BAND_MASK) << GPS_UD_RF_SHIFT))
#define GPS_UD_GET(word, shift) \
  (((uint32_t)(uintptr_t)(word) >> (shift)) & GPS_UD_BAND_MASK)

// gps_table_draw_cb — LV_EVENT_DRAW_TASK_ADDED callback on gpsTable.
// Intercepts fill draw tasks for GPS_ROW_HDOP and GPS_ROW_REJECTS
// and overrides the row background colour based on band fields packed in
// user_data by ui_update() each 100 ms tick.
//
// Colour scheme (shared across all three rows):
//   band 1 (amber): 0xCC8800 at LV_OPA_30 — noteworthy, not critical
//   band 2 (red):   0xCC2200 at LV_OPA_40 — action warranted
//   band 0 (none):  no override (theme bg shows through)
//
// v1.0.21-NeoGPS CHANGE 2.
static void gps_table_draw_cb(lv_event_t *e) {
  lv_obj_t *obj = (lv_obj_t *)lv_event_get_target(e);
  lv_draw_task_t *draw_task = lv_event_get_draw_task(e);
  lv_draw_dsc_base_t *base = (lv_draw_dsc_base_t *)lv_draw_task_get_draw_dsc(draw_task);

  if (base->part != LV_PART_ITEMS) return;

  uint32_t row = base->id1;
  uint32_t col = base->id2; /* v1.0.10-M9N-35 CHANGE 1 — lv_table sets id2 = column; the tint applies to one label / value pair */
  void *ud = lv_obj_get_user_data(obj);
  uint32_t band = 0;
  uint32_t field = (col >= 2u) ? (row + GPS_NUM_ROWS) : row; /* v1.0.10-M9N-35 CHANGE 1 — field index of this cell pair */

  switch (field) {
    case GPS_ROW_HDOP:
      band = GPS_UD_GET(ud, GPS_UD_HDOP_SHIFT);
      break;
    case GPS_ROW_REJECTS: /* v1.1.0-M9N-35 CHANGE 1 — the worse of the step and sanity bands */
      band = GPS_UD_GET(ud, GPS_UD_REJ_SHIFT);
      break;
    case GPS_ROW_FIX:  band = GPS_UD_GET(ud, GPS_UD_FIX_SHIFT);  break; /* v1.0.10-M9N-35 CHANGE 1 */
    case GPS_ROW_HACC: band = GPS_UD_GET(ud, GPS_UD_HACC_SHIFT); break; /* v1.0.10-M9N-35 CHANGE 1 */
    case GPS_ROW_SACC: band = GPS_UD_GET(ud, GPS_UD_SACC_SHIFT); break; /* v1.0.10-M9N-35 CHANGE 1 */
    case GPS_ROW_CFG:  band = GPS_UD_GET(ud, GPS_UD_CFG_SHIFT);  break; /* v1.0.10-M9N-35 CHANGE 1 */
    case GPS_ROW_RF:   band = GPS_UD_GET(ud, GPS_UD_RF_SHIFT);   break; /* v1.0.10-M9N-35 CHANGE 1 */
    default:
      return; /* all other cells — no highlight */
  }

  if (band == 0) return; /* no highlight for this row this tick */

  lv_color_t hilite_col = (band == 1) ? lv_color_hex(0xCC8800)
                                      : lv_color_hex(0xCC2200);
  lv_opa_t hilite_opa = (band == 1) ? LV_OPA_30 : LV_OPA_40;

  lv_draw_fill_dsc_t *fill = lv_draw_task_get_fill_dsc(draw_task);
  if (fill) {
    fill->color = hilite_col;
    fill->opa = hilite_opa;
  }
}

// --- GPS child screen ---
// v1.0.20-NeoGPS: replaced gpsScrollList flex container + 9 row/label pairs with
// a single lv_table (gpsTable). Two columns: col-0 = field name, col-1 = value.
// Self-layouts rows; trivially extensible. HDOP row is colour-coded via draw event.
// lv_conf.h: LV_USE_TABLE must be 1.
void buildGpsUI() {
  scr_gps = lv_obj_create(NULL);
  gpsBuildGen++; /* v1.0.11-M9N-35 CHANGE 9 */
  lv_obj_set_style_bg_color(scr_gps, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_gps, LV_OPA_COVER, 0);

  /* Title — anchored left */
  lblGpsTitle = lv_label_create(scr_gps);
  lv_label_set_text(lblGpsTitle, "GPS LIVE DATA");  /* v1.0.74-NeoGPS CHANGE 8 */
  lv_obj_set_pos(lblGpsTitle, 15, 16); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblGpsTitle, &lv_font_montserrat_22, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblGpsTitle, lv_color_hex(0x1A2A6C), 0);

  /* BACK — header bar, anchored right */
  btnGpsBack = makeBtn(scr_gps, 321, 5, 150, 48, back_to_menu_cb); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_t *lblBack = makeBtnLabel(btnGpsBack);
  lv_label_set_text(lblBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblBack, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px; v1.2.0-NeoGPS-35 CHANGE 1 */

  divGps = lv_obj_create(scr_gps);
  lv_obj_set_size(divGps, 480, 2); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(divGps, 0, 61); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_bg_color(divGps, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divGps, LV_OPA_COVER, 0); /* v1.0.33-M9N-35 BUG FIX 1 — was unset (transparent with the default theme off) */
  lv_obj_set_style_border_width(divGps, 0, 0);
  lv_obj_set_style_pad_all(divGps, 0, 0);

  /* lv_table — 2 columns, GPS_NUM_ROWS rows.
       Positioned at y=50, sized 320×190 to match the former gpsScrollList geometry.
       Horizontal scroll disabled — lv_table enables it by default.
       Vertical scroll only: content height (9 rows × ~26px = 234px) exceeds
       the 190px viewport, scrollbar activates automatically. */
  gpsTable = lv_table_create(scr_gps);
  lv_obj_set_size(gpsTable, 480, 254); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(gpsTable, 0, 66); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_scroll_dir(gpsTable, LV_DIR_VER); /* vertical scroll only */

  /* Column widths must account for per-cell pad_left (8) + pad_right (4) = 12px
       overhead per column. Total available: 320px.
       v1.0.74-NeoGPS CHANGE 9 — col-0 widened 100→160 to accommodate "FIX QUALITY:".
       col-0 content: 148px + 12px overhead = 160px.
       col-1 content: 124px + 12px overhead = 136px.
       Total: 296px — LVGL stretches last column to fill remaining space. */
  /* v1.0.10-M9N-35 CHANGE 1 — four columns: label, value, label, value; two fields per row. */
  lv_table_set_column_count(gpsTable, 4);
  lv_table_set_column_width(gpsTable, 0, 120); /* v1.0.10-M9N-35 CHANGE 1 — was 240 (2 columns) */
  lv_table_set_column_width(gpsTable, 1, 120); /* v1.0.10-M9N-35 CHANGE 1 — was 204 */
  lv_table_set_column_width(gpsTable, 2, 120); /* v1.0.10-M9N-35 CHANGE 1 */
  lv_table_set_column_width(gpsTable, 3, 120); /* v1.0.10-M9N-35 CHANGE 1 */

  /* Table background — no border, transparent between cells */
  lv_obj_set_style_bg_color(gpsTable, lv_color_hex(0xDDDDE8), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(gpsTable, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_border_width(gpsTable, 0, LV_PART_MAIN);
  lv_obj_set_style_pad_all(gpsTable, 0, LV_PART_MAIN);

  /* Cell style — montserrat_14, theme fg colour, no cell borders, row height 26 px */
  lv_obj_set_style_text_font(gpsTable, &lv_font_montserrat_16, LV_PART_ITEMS); /* v1.0.10-M9N-35 CHANGE 1 — was 18: 10 rows of 25 px in the 254 px table; v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(gpsTable, lv_color_hex(0x1A2A6C), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(gpsTable, lv_color_hex(0xDDDDE8), LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(gpsTable, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_border_width(gpsTable, 0, LV_PART_ITEMS);
  lv_obj_set_style_pad_top(gpsTable, 3, LV_PART_ITEMS); /* v1.0.10-M9N-35 CHANGE 1 — was 5 */
  lv_obj_set_style_pad_bottom(gpsTable, 3, LV_PART_ITEMS); /* v1.0.10-M9N-35 CHANGE 1 — was 5 */
  lv_obj_set_style_pad_left(gpsTable, 8, LV_PART_ITEMS); /* v1.0.10-M9N-35 CHANGE 1 — was 12 */
  lv_obj_set_style_pad_right(gpsTable, 4, LV_PART_ITEMS); /* v1.0.10-M9N-35 CHANGE 1 — was 6 */

  /* v1.0.11-M9N-35 CHANGE 10 — no scrollbar and no scrolling: the 10 rows fit the
     254 px table since the two-column layout. Was applyScrollbarStyle(gpsTable). */
  lv_obj_set_scrollbar_mode(gpsTable, LV_SCROLLBAR_MODE_OFF);
  lv_obj_clear_flag(gpsTable, LV_OBJ_FLAG_SCROLLABLE);

  /* Populate column-0 header strings (static — never change) */
  /* v1.0.10-M9N-35 CHANGE 1 — one header per field; left column 0-9, right column 10-18. */
  static const char *const GPS_HEADERS[GPS_NUM_FIELDS] = {
    "LAT:", "LONG:", "ALT:", "FIX:", "HDOP:", "H ACC:", "S ACC:", "HEADING:", "SATS USD:", "RF / JAM:",
    "UTC TIME:", "UTC DATE:", "POLL RATE:", "GPS / GAL:", "BDS / GLO:", "CFG:", "REJECTS:", "AGC:", "NOISE:"
#ifdef ALTURA_GPX_LOGGER
    , "LOG:" /* v1.0.48-M9N-35 CHANGE 1 */
#endif
  };
  lv_table_set_row_count(gpsTable, GPS_NUM_ROWS);
  for (uint32_t f = 0; f < GPS_NUM_FIELDS; f++) {
    lv_table_set_cell_value(gpsTable, GPS_FIELD_ROW(f), GPS_FIELD_COL(f) - 1u, GPS_HEADERS[f]);
    lv_table_set_cell_value(gpsTable, GPS_FIELD_ROW(f), GPS_FIELD_COL(f), "---");
  }
#ifndef ALTURA_GPX_LOGGER /* v1.0.48-M9N-35 CHANGE 1 — the variant uses this slot for LOG: */
  lv_table_set_cell_value(gpsTable, GPS_NUM_ROWS - 1u, 2, ""); /* row 9 right is blank */
  lv_table_set_cell_value(gpsTable, GPS_NUM_ROWS - 1u, 3, "");
#endif

  /* user_data encodes the current HDOP band index (0-3) for the draw callback.
       0 = no fix, 1 = green, 2 = amber, 3 = red. Initialised to 0 (no fix). */
  lv_obj_set_user_data(gpsTable, (void *)(uintptr_t)0u);

  /* Draw event — colours the HDOP row based on band index in user_data */
  lv_obj_add_event_cb(gpsTable, gps_table_draw_cb, LV_EVENT_DRAW_TASK_ADDED, NULL);
  lv_obj_add_flag(gpsTable, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
}

// --- Clock child screen ---
// Shows HH:MM:SS (UTC-adjusted), UTC offset, and – / + buttons.
void buildClockUI() {
  scr_clock = lv_obj_create(NULL);
  clkBuildGen++; /* v1.0.11-M9N-35 CHANGE 9 */
  lv_obj_set_style_bg_color(scr_clock, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_clock, LV_OPA_COVER, 0);

  lblClockTitle = lv_label_create(scr_clock);
  lv_label_set_text(lblClockTitle, "CLOCK");
  lv_obj_set_pos(lblClockTitle, 15, 16); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblClockTitle, &lv_font_montserrat_22, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblClockTitle, lv_color_hex(0x1A2A6C), 0);

  // v1.0.23-NeoGPS CHANGE 3 — CONFIRM button added to header bar.
  // v1.0.11-M9N-35 CHANGE 6 — disabled (half opacity) without GPS time; green when
  // an offset is staged, like the other CONFIRM buttons (CHANGE 10: label back to CONFIRM).
  btnClockConfirm = makeBtn(scr_clock, 135, 5, 180, 48, confirm_clock_cb); /* v1.3.10-NeoGPS-35 CHANGE 1 — was (162, 5, 153, 48); v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_opa(btnClockConfirm, LV_OPA_50, LV_STATE_DISABLED);
  lv_obj_t *lblConf = makeBtnLabel(btnClockConfirm);
  lv_label_set_text(lblConf, LV_SYMBOL_OK " CONFIRM");
  lv_obj_set_style_text_font(lblConf, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 16 px; v1.2.0-NeoGPS-35 CHANGE 1 */

  btnClockBack = makeBtn(scr_clock, 321, 5, 150, 48, back_clock_cb); /* v1.1.0-NeoGPS-35 CHANGE 1 */ /* v1.0.23-NeoGPS CHANGE 6 */
  lv_obj_t *lblBack = makeBtnLabel(btnClockBack);
  lv_label_set_text(lblBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblBack, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px; v1.2.0-NeoGPS-35 CHANGE 1 */

  divClock = lv_obj_create(scr_clock);
  lv_obj_set_size(divClock, 480, 2); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(divClock, 0, 61); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_bg_color(divClock, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divClock, LV_OPA_COVER, 0); /* v1.0.33-M9N-35 BUG FIX 1 — was unset (transparent with the default theme off) */
  lv_obj_set_style_border_width(divClock, 0, 0);
  lv_obj_set_style_pad_all(divClock, 0, 0);

  /* v1.0.11-M9N-35 CHANGE 6 — ▲ over hours / minutes / seconds, the time, ▼ under;
     hold repeats (hold_repeat_cb). Was: UTC ± row and RALLY ± row. */
  static const holdAction_t UP[3] = { clkHourUp, clkMinUp, clkSecUp };
  static const holdAction_t DOWN[3] = { clkHourDown, clkMinDown, clkSecDown };
  static const int32_t CX[3] = { 45, 185, 325 };
  for (uint8_t i = 0; i < 3; i++) {
    btnClkUp[i] = makeHoldBtn(scr_clock, CX[i], 70, 110, 52, UP[i]);
    lv_obj_t *lu = makeBtnLabel(btnClkUp[i]);
    lv_label_set_text(lu, LV_SYMBOL_UP);
    lv_obj_set_style_text_font(lu, &lv_font_montserrat_24, 0);
    btnClkDown[i] = makeHoldBtn(scr_clock, CX[i], 212, 110, 52, DOWN[i]);
    lv_obj_t *ld = makeBtnLabel(btnClkDown[i]);
    lv_label_set_text(ld, LV_SYMBOL_DOWN);
    lv_obj_set_style_text_font(ld, &lv_font_montserrat_24, 0);
  }

  /* v1.1.39-35-M9N CHANGE 1 — HH / MM / SS as three fixed-width centred labels, one per arrow
     column, with the two ':' separators in the gaps. Was a single 480-wide centred label holding
     "HH:MM:SS".

     Why — the arrows are fixed at CX = { 45, 185, 325 }, so their centres are 100 / 240 / 380. In
     one centred label the position of each digit pair follows the selected font's metrics, which
     f56 lets the user change: under montserrat_56 the pairs centre near 162 / 240 / 318, so MM
     lined up and HH and SS sat about 60 px out, and the error moved with every font. Aligning the
     arrows to the text instead was the wrong trade: the pairs are only 78 px apart, so three
     110 px buttons cannot centre on them without shrinking to ~76 px, and the buttons are that
     wide to stay usable with gloves in a moving car. Moving the text to the arrows keeps the
     touch targets and holds the alignment under every font.

     Sizing is from the glyph tables of the eight selectable 56 px faces. Widest digit advance is
     45.7 px (dseg7_56, dseg14_56), so a pair is at most 91.4 px and clears a 110 px box with 9.3 px
     each side. Widest ':' is 30.2 px (sharetechmono_56), so the separators get 34 px. At those
     extremes a pair reaches x 145.7 and the separator starts at 154.9 — 9.2 px apart, no collision.
     The separator boxes overlap the segment boxes by 2 px, which is harmless: labels draw
     transparently and the glyphs are centred well inside.

     The segment labels reuse CX, the same array the arrow buttons were positioned from, so the
     two cannot drift apart if the columns are ever moved. */
  static const int32_t CLK_SEG_W = 110, CLK_COL_W = 34, CLK_Y = 128, CLK_H = 78;
  for (uint8_t i = 0; i < 3; i++) {
    lblClockSeg[i] = lv_label_create(scr_clock);
    lv_label_set_text(lblClockSeg[i], "--"); /* v1.0.61-NeoGPS — safe placeholder under any user-selected font */
    lv_label_set_long_mode(lblClockSeg[i], LV_LABEL_LONG_CLIP);
    lv_obj_set_size(lblClockSeg[i], CLK_SEG_W, CLK_H);
    lv_obj_set_pos(lblClockSeg[i], CX[i], CLK_Y);
    lv_obj_set_style_text_font(lblClockSeg[i], &montserrat_56, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
    lv_obj_set_style_text_color(lblClockSeg[i], lv_color_hex(0x1A2A6C), 0);
    lv_obj_set_style_text_align(lblClockSeg[i], LV_TEXT_ALIGN_CENTER, 0);
    if (i >= 2) continue;
    lblClockColon[i] = lv_label_create(scr_clock);
    lv_label_set_text(lblClockColon[i], ":");
    lv_label_set_long_mode(lblClockColon[i], LV_LABEL_LONG_CLIP);
    lv_obj_set_size(lblClockColon[i], CLK_COL_W, CLK_H);
    lv_obj_set_pos(lblClockColon[i], CX[i] + CLK_SEG_W - 2, CLK_Y);
    lv_obj_set_style_text_font(lblClockColon[i], &montserrat_56, 0);
    lv_obj_set_style_text_color(lblClockColon[i], lv_color_hex(0x1A2A6C), 0);
    lv_obj_set_style_text_align(lblClockColon[i], LV_TEXT_ALIGN_CENTER, 0);
  }

/* v1.1.39-35-M9N CHANGE 2 — the footer is seven fixed-position labels, not one.

     v1.1.38-35-M9N CHANGE 3 left-aligned the single label at x 92, which pinned the start of the
     string but not the rest of it: on the bench video the "GPS UTC" prefix held still while the
     bullet and the whole offset field still slid about once a second. lv_font_montserrat_16 is
     proportional and its digits differ sharply — '1' advances 5.94 px against 10.69 px for '0' —
     so the eight-character time field ranges from 42.88 px ("11:11:11") to 68.38 px, a 25 px
     swing. Inside one label everything after the time inherits all of it.

     Splitting the line fixes it at the source: the prefix is static, each GPS UTC digit pair gets
     its own 22 px box (widest pair is "00" at 21.38 px) with the ':' separators pinned between
     them at 6 px (':' is 3.62 px), and the offset tail is left-aligned at a fixed x. The tail's
     own width still varies with its digits, but nothing follows it on the line, so nothing moves.

     Geometry, all from the real montserrat_16 advances: "GPS UTC" is 71.75 px, so the prefix gets
     76 px from x 77; pairs at 153 / 181 / 209 and separators at 175 / 203; the time field ends at
     231 and the tail starts at 241. The line spans 77 to roughly 403, centred on 240 as before. */
  static const int32_t FT_Y = 280, FT_H = 24, FT_PAIR_W = 22, FT_COL_W = 6;
  static const int32_t FT_SEG_X[3] = { 153, 181, 209 };
  static const int32_t FT_COL_X[2] = { 175, 203 };
  lblClockFootPre = lv_label_create(scr_clock);
  lv_label_set_text(lblClockFootPre, "GPS UTC");
  lv_label_set_long_mode(lblClockFootPre, LV_LABEL_LONG_CLIP);
  lv_obj_set_size(lblClockFootPre, 76, FT_H);
  lv_obj_set_pos(lblClockFootPre, 77, FT_Y);
  lv_obj_set_style_text_align(lblClockFootPre, LV_TEXT_ALIGN_LEFT, 0);
  lblClockFootTail = lv_label_create(scr_clock);
  lv_label_set_text(lblClockFootTail, "");
  lv_label_set_long_mode(lblClockFootTail, LV_LABEL_LONG_CLIP);
  lv_obj_set_size(lblClockFootTail, 239, FT_H);
  lv_obj_set_pos(lblClockFootTail, 241, FT_Y);
  lv_obj_set_style_text_align(lblClockFootTail, LV_TEXT_ALIGN_LEFT, 0);
  for (uint8_t i = 0; i < 3; i++) {
    lblClockFootSeg[i] = lv_label_create(scr_clock);
    lv_label_set_text(lblClockFootSeg[i], "--");
    lv_label_set_long_mode(lblClockFootSeg[i], LV_LABEL_LONG_CLIP);
    lv_obj_set_size(lblClockFootSeg[i], FT_PAIR_W, FT_H);
    lv_obj_set_pos(lblClockFootSeg[i], FT_SEG_X[i], FT_Y);
    lv_obj_set_style_text_align(lblClockFootSeg[i], LV_TEXT_ALIGN_CENTER, 0);
    if (i >= 2) continue;
    lblClockFootCol[i] = lv_label_create(scr_clock);
    lv_label_set_text(lblClockFootCol[i], ":");
    lv_label_set_long_mode(lblClockFootCol[i], LV_LABEL_LONG_CLIP);
    lv_obj_set_size(lblClockFootCol[i], FT_COL_W, FT_H);
    lv_obj_set_pos(lblClockFootCol[i], FT_COL_X[i], FT_Y);
    lv_obj_set_style_text_align(lblClockFootCol[i], LV_TEXT_ALIGN_CENTER, 0);
  }
  {
    lv_obj_t *const ft[7] = { lblClockFootPre, lblClockFootTail, lblClockFootSeg[0], lblClockFootSeg[1],
                              lblClockFootSeg[2], lblClockFootCol[0], lblClockFootCol[1] };
    for (uint8_t i = 0; i < 7; i++) {
      lv_obj_set_style_text_font(ft[i], &lv_font_montserrat_16, 0);
      lv_obj_set_style_text_color(ft[i], lv_color_hex(0x555577), 0);
    }
  }
}

// --- Theme picker child screen ---
// applyScrollbarStyle — applies shared scrollbar style to a scrollable list.
// Called by buildThemeUI() and buildFontUI(). Initialised once on first call.
// 4px navy scrollbar, always visible, theme-neutral across all 17 themes.
static void applyScrollbarStyle(lv_obj_t *list) {
  if (!scrollbarStyleInit) {
    lv_style_init(&scrollbarStyle);
    lv_style_set_width(&scrollbarStyle, 10); /* v1.2.1-NeoGPS-35 CHANGE 1 */ /* was 4 */
    lv_style_set_pad_right(&scrollbarStyle, 3); /* v1.2.1-NeoGPS-35 CHANGE 1 */ /* was 2 */
    lv_style_set_pad_top(&scrollbarStyle, 5); /* v1.2.1-NeoGPS-35 CHANGE 1 */ /* was 4 */
    lv_style_set_pad_bottom(&scrollbarStyle, 5); /* v1.2.1-NeoGPS-35 CHANGE 1 */ /* was 4 */
    lv_style_set_radius(&scrollbarStyle, 5); /* v1.2.1-NeoGPS-35 CHANGE 1 */ /* was 2 */
    lv_style_set_bg_opa(&scrollbarStyle, LV_OPA_50);
    lv_style_set_bg_color(&scrollbarStyle, lv_color_hex(0x1A2A6C));
    lv_style_set_border_width(&scrollbarStyle, 0);
    scrollbarStyleInit = true;
  }
  lv_obj_remove_style(list, NULL, LV_PART_SCROLLBAR | LV_STATE_ANY);
  lv_obj_add_style(list, &scrollbarStyle, LV_PART_SCROLLBAR);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ON);
}

// Scrollable container of all 17 themes.  Each row is an lv_btn with a 20×20
// colour swatch and the theme name label.  Tapping a row stages pendingThemeIdx.
// CONFIRM commits and returns to scr_menu.  BACK discards and returns to scr_menu.
// Uses plain lv_obj scroll container — no LV_USE_LIST dependency.
void buildThemeUI() {
  scr_theme = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_theme, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_theme, LV_OPA_COVER, 0);

  // Title
  lblThemeTitle = lv_label_create(scr_theme);
  lv_label_set_text(lblThemeTitle, "THEME");
  lv_obj_set_pos(lblThemeTitle, 15, 16); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblThemeTitle, &lv_font_montserrat_22, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblThemeTitle, lv_color_hex(0x1A2A6C), 0);

  // CONFIRM button — header bar, between title and BACK (v4.6.0)
  // Moved from bottom (y=234, off-screen) to header bar to match
  // the RECALIB GPS pattern on scr_gps.
  btnThemeConfirm = makeBtn(scr_theme, 135, 5, 180, 48, confirm_theme_cb); /* v1.3.10-NeoGPS-35 CHANGE 1 — was (162, 5, 153, 48); v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_t *lblConf = makeBtnLabel(btnThemeConfirm);
  lv_label_set_text(lblConf, LV_SYMBOL_OK " CONFIRM");
  lv_obj_set_style_text_font(lblConf, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 16 px; v1.2.0-NeoGPS-35 CHANGE 1 */

  // BACK button — top-right, unchanged
  btnThemeBack = makeBtn(scr_theme, 321, 5, 150, 48, back_theme_cb); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_t *lblTBack = makeBtnLabel(btnThemeBack);
  lv_label_set_text(lblTBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblTBack, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px; v1.2.0-NeoGPS-35 CHANGE 1 */

  // Divider
  divTheme = lv_obj_create(scr_theme);
  lv_obj_set_size(divTheme, 480, 2); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(divTheme, 0, 61); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_bg_color(divTheme, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divTheme, LV_OPA_COVER, 0); /* v1.0.33-M9N-35 BUG FIX 1 — was unset (transparent with the default theme off) */
  lv_obj_set_style_border_width(divTheme, 0, 0);
  lv_obj_set_style_pad_all(divTheme, 0, 0);

  /* v1.0.29-M9N-35 CHANGE 1 — tiles 142 x 62, 3 x 3 a page, and the page bar (was a
     scrolling list of 474 x 45 rows). themeList holds only the tiles, in theme
     order, so its child index is the theme index. Each tile: name (child 0),
     button / tile / GPS chips (children 1-3), check mark (child 4, last). */
  themeList = lv_obj_create(scr_theme);
  lv_obj_set_size(themeList, 480, PAGER_Y - 63); /* y 63-273 */
  lv_obj_set_pos(themeList, 0, 63);
  lv_obj_set_style_bg_color(themeList, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(themeList, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(themeList, 0, 0);
  lv_obj_set_style_radius(themeList, 0, 0);
  lv_obj_set_style_pad_all(themeList, 0, 0);
  lv_obj_clear_flag(themeList, LV_OBJ_FLAG_SCROLLABLE);

  lblThemePage = makePager(scr_theme, theme_prev_cb, theme_next_cb, &btnThemePrev, &btnThemeNext);
  themeShowPage((uint8_t)(pendingThemeIdx / 9)); /* v1.1.32-M9N-35 CHANGE 1 — builds the page's tiles; was themeShowPage(0) after the tile loop below */
}

/* v1.1.32-M9N-35 CHANGE 1 — the tiles of page p, replacing whatever page was built before.
   Measured on the bench at v1.1.31: building all eighteen took the free internal heap from
   49,884 to 15,052 B, the lowest point of the whole session; nine is about half of that. */
static void themeBuildTiles(uint8_t p) {
  lv_obj_clean(themeList); /* the previous page's tiles; safe here — the caller is the pager, never a tile */
  const uint8_t first = (uint8_t)(p * 9);
  const uint8_t last = (uint8_t)((first + 9u > NUM_THEMES) ? NUM_THEMES : first + 9u);
  const int32_t rowH = (PAGER_Y - 6 - 70 - 12) / 3; /* 62 */
  for (uint8_t i = first; i < last; i++) {
    uint8_t k = (uint8_t)(i % 9); /* place on its page */
    lv_obj_t *tile = lv_btn_create(themeList);
    lv_obj_set_size(tile, 142, rowH);
    lv_obj_set_pos(tile, 15 + (k % 3) * 154, 7 + (k / 3) * (rowH + 6)); /* screen y 70 / 138 / 206 */
    lv_obj_set_style_bg_color(tile, lv_color_hex(THEMES[i].bg), 0);
    lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(tile, 6, 0);
    lv_obj_set_style_border_width(tile, 1, 0);
    lv_obj_set_style_border_color(tile, lv_color_hex(0x1A2A6C), 0);
    lv_obj_set_style_outline_width(tile, 0, 0);
    lv_obj_set_style_outline_pad(tile, 2, 0);
    lv_obj_set_style_outline_color(tile, lv_color_hex(0x1A2A6C), 0);
    lv_obj_set_style_shadow_width(tile, 0, 0);
    lv_obj_set_style_pad_all(tile, 0, 0);
    lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *lbl = lv_label_create(tile); /* theme name in its own text colour */
    lv_label_set_text(lbl, THEME_NAMES[i]);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(THEMES[i].fg), 0);
    lv_obj_set_pos(lbl, 8, 5);

    const uint32_t chipColours[3] = { THEMES[i].btn, THEMES[i].tile, THEMES[i].gps };
    for (uint8_t c = 0; c < 3; c++) {
      lv_obj_t *ch = lv_obj_create(tile);
      lv_obj_remove_style_all(ch);
      lv_obj_set_size(ch, 22, 10);
      lv_obj_set_pos(ch, 8 + c * 26, rowH - 16);
      lv_obj_set_style_bg_opa(ch, LV_OPA_COVER, 0);
      lv_obj_set_style_bg_color(ch, lv_color_hex(chipColours[c]), 0);
      lv_obj_set_style_border_color(ch, lv_color_hex(THEMES[i].fg), 0);
      lv_obj_set_style_border_width(ch, 1, 0);
      lv_obj_set_style_radius(ch, 2, 0);
      lv_obj_clear_flag(ch, LV_OBJ_FLAG_CLICKABLE);
    }

    lv_obj_t *ok = lv_label_create(tile); /* check mark, shown on the picked tile */
    lv_label_set_text(ok, LV_SYMBOL_OK);
    lv_obj_set_style_text_font(ok, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_color(ok, lv_color_hex(THEMES[i].fg), 0);
    lv_obj_align(ok, LV_ALIGN_RIGHT_MID, -8, 4);
    lv_obj_add_flag(ok, LV_OBJ_FLAG_HIDDEN);

    // Store theme index in user_data; callback reads it
    lv_obj_set_user_data(tile, (void *)(uintptr_t)i);
    lv_obj_add_event_cb(
      tile, [](lv_event_t *e) {
        lv_obj_t *btn = (lv_obj_t *)lv_event_get_target(e);
        pendingThemeIdx = (uint8_t)(uintptr_t)lv_obj_get_user_data(btn);
        picker_highlight_row(lv_obj_get_parent(btn), pendingThemeIdx);
        updateConfirmBtnDirty(btnThemeConfirm, pendingThemeIdx != themeIdx); /* v1.0.58-NeoGPS */
      },
      LV_EVENT_CLICKED, NULL);
  }
}

// --- Font picker child screen ---
// Scrollable container of all 10 fonts. Each row renders FONTNAME 420 69 in that
// font's own 36pt face. Tapping a row stages pendingFontIdx. CONFIRM saves to NVS,
// calls applyFont(), updates the FONT tile label, returns to scr_menu.
// BACK discards and returns to scr_menu.
//
// Helper: returns the 24pt lv_font_t pointer for a given font index.
// Used exclusively by scr_font preview rows.
static const lv_font_t *fontPtr32(uint8_t idx) { /* v1.2.0-NeoGPS-35 CHANGE 1 — was fontPtr24 */
  switch (idx) {
    case 1: return FONT_B612_32;
    case 2: return FONT_DIN1451_32;
    case 3: return FONT_DSEG14_32;
    case 4: return FONT_DSEG7_32;
    case 5: return FONT_LCD_32;
    case 6: return FONT_SEGMENT7_32;
    case 7: return FONT_SHARETECHMONO_32;
    default: return &lv_font_montserrat_32;
  }
}

void buildFontUI() {
  scr_font = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_font, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_font, LV_OPA_COVER, 0);

  // Title
  lblFontTitle = lv_label_create(scr_font);
  lv_label_set_text(lblFontTitle, "FONT");
  lv_obj_set_pos(lblFontTitle, 15, 16); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblFontTitle, &lv_font_montserrat_22, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblFontTitle, lv_color_hex(0x1A2A6C), 0);

  // CONFIRM button — header bar, between title and BACK (v4.6.0)
  // Moved from bottom (y=210, off-screen) to header bar, same pattern as
  // THEME screen CONFIRM and scr_gps RECALIB GPS.
  btnFontConfirm = makeBtn(scr_font, 135, 5, 180, 48, confirm_font_cb); /* v1.3.10-NeoGPS-35 CHANGE 1 — was (162, 5, 153, 48); v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_t *lblConf = makeBtnLabel(btnFontConfirm);
  lv_label_set_text(lblConf, LV_SYMBOL_OK " CONFIRM");
  lv_obj_set_style_text_font(lblConf, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 16 px; v1.2.0-NeoGPS-35 CHANGE 1 */

  // BACK button — top-right, unchanged
  btnFontBack = makeBtn(scr_font, 321, 5, 150, 48, back_font_cb); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_t *lblFBack = makeBtnLabel(btnFontBack);
  lv_label_set_text(lblFBack, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_set_style_text_font(lblFBack, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px; v1.2.0-NeoGPS-35 CHANGE 1 */

  // Divider
  divFontScr = lv_obj_create(scr_font);
  lv_obj_set_size(divFontScr, 480, 2); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(divFontScr, 0, 61); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_bg_color(divFontScr, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divFontScr, LV_OPA_COVER, 0); /* v1.0.33-M9N-35 BUG FIX 1 — was unset (transparent with the default theme off) */
  lv_obj_set_style_border_width(divFontScr, 0, 0);
  lv_obj_set_style_pad_all(divFontScr, 0, 0);

  /* v1.0.29-M9N-35 CHANGE 1 — tiles 222 x 56, 2 x 4 on one page (was a scrolling list of
     474 x 48 rows "NAME 420 69"). Each tile: "420" in the font (child 0) and
     the font name (child 1). */
  fontList = lv_obj_create(scr_font);
  lv_obj_set_size(fontList, 480, 254); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(fontList, 0, 66); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_bg_color(fontList, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(fontList, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(fontList, 0, 0);
  lv_obj_set_style_radius(fontList, 0, 0);
  lv_obj_set_style_pad_all(fontList, 0, 0);
  lv_obj_clear_flag(fontList, LV_OBJ_FLAG_SCROLLABLE);

  const int32_t rowH = (320 - 6 - 70 - 18) / 4; /* 56 */
  /* v1.1.4-M9N-35 CHANGE 1 — both lists now read "Tech Mono", so the DISPLAY tile and the
     picker no longer need different spellings of the same name */
  /* v1.1.3-M9N-35 CHANGE 1 — labels only, matching FONT_NAMES[]. */
  static const char *const TILE_NAMES[8] = { "Montserrat", "Cockpit", "DIN1451", "Seg 14", "Seg 7", "LCD", "Calc", "Tech Mono" };
  for (uint8_t i = 0; i < NUM_FONTS; i++) {
    lv_obj_t *tile = lv_btn_create(fontList);
    lv_obj_set_size(tile, 222, rowH);
    lv_obj_set_pos(tile, 15 + (i % 2) * 228, 4 + (i / 2) * (rowH + 6)); /* screen y 70 / 132 / 194 / 256 */
    lv_obj_set_style_bg_color(tile, lv_color_hex(0xDDDDE8), 0);
    lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(tile, 6, 0);
    lv_obj_set_style_border_width(tile, 2, 0);
    lv_obj_set_style_border_color(tile, lv_color_hex(0x1A2A6C), 0);
    lv_obj_set_style_shadow_width(tile, 0, 0);
    lv_obj_set_style_pad_all(tile, 0, 0);
    lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *smp = lv_label_create(tile); /* "420" in that font's 32 px face */
    lv_label_set_text(smp, "420");
    lv_obj_set_style_text_font(smp, fontPtr32(i), 0);
    lv_obj_set_style_text_color(smp, lv_color_hex(0x1A2A6C), 0);
    lv_obj_align(smp, LV_ALIGN_LEFT_MID, 8, 0);

    lv_obj_t *nm = lv_label_create(tile); /* font name */
    lv_label_set_text(nm, TILE_NAMES[i]);
    lv_obj_set_style_text_font(nm, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(nm, lv_color_hex(0x1A2A6C), 0);
    lv_obj_set_width(nm, 112);
    lv_label_set_long_mode(nm, LV_LABEL_LONG_WRAP);
    lv_obj_align(nm, LV_ALIGN_RIGHT_MID, -6, 0);

    // Store font index; callback stages pendingFontIdx
    lv_obj_set_user_data(tile, (void *)(uintptr_t)i);
    lv_obj_add_event_cb(
      tile, [](lv_event_t *e) {
        lv_obj_t *btn = (lv_obj_t *)lv_event_get_target(e);
        pendingFontIdx = (uint8_t)(uintptr_t)lv_obj_get_user_data(btn);
        picker_highlight_row(lv_obj_get_parent(btn), pendingFontIdx);
        updateConfirmBtnDirty(btnFontConfirm, pendingFontIdx != fontIdx); /* v1.0.58-NeoGPS */
      },
      LV_EVENT_CLICKED, NULL);
  }
}

// applyDangerStyle — initialises dangerBtnStyle/dangerBtnPressedStyle once and
// attaches them to the given button. Called from buildFResetUI().
// Theme-independent: dark red is the danger signal across all 17 themes.
// File-scope statics declared near the scrollbar style vars above.
// v1.0.19-NeoGPS CHANGE 4.
static void applyDangerStyle(lv_obj_t *btn) {
  if (!dangerBtnStyleInit) {
    lv_style_init(&dangerBtnStyle);
    lv_style_set_bg_color(&dangerBtnStyle, lv_color_hex(0x8B0000));
    lv_style_set_bg_opa(&dangerBtnStyle, LV_OPA_COVER);

    lv_style_init(&dangerBtnPressedStyle);
    lv_style_set_bg_color(&dangerBtnPressedStyle, lv_color_hex(0x5A0000));
    lv_style_set_bg_opa(&dangerBtnPressedStyle, LV_OPA_COVER);

    dangerBtnStyleInit = true;
  }
  /* v1.0.39-M9N-35 BUG FIX 1 — local styles (was lv_obj_add_style() of the two styles above,
     which makeBtn()'s local background colour overrode) */
  lv_obj_set_style_bg_color(btn, lv_color_hex(0x8B0000), 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(btn, lv_color_hex(0x5A0000), LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_STATE_PRESSED);
}

// --- Factory reset confirm screen ---
// Presents a warning message and three buttons: CANCEL, REBOOT and F RESET
// (v1.3.6-NeoGPS-35 CHANGE 1 — was CANCEL and RESET).
// REBOOT restarts the unit after a 5 s countdown (reboot_freset_cb;
// v1.3.7-NeoGPS-35 CHANGE 1 — was immediately).
// F RESET executes the full factory reset, shows "RESET COMPLETE" for 1 second,
// then navigates to scr_main.
// v1.3.9-NeoGPS-35 CHANGE 1 — REBOOT and F RESET first open a confirmation
// pop-up (CANCEL / CONFIRM); the reboot countdown runs inside it.
void buildFResetUI() {
  scr_freset = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_freset, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_freset, LV_OPA_COVER, 0);
  lv_obj_add_event_cb(scr_freset, freset_unload_cb, LV_EVENT_SCREEN_UNLOAD_START, NULL); /* v1.3.7-NeoGPS-35 CHANGE 1 */

  // Title
  lblFresetTitle = lv_label_create(scr_freset);
  lv_label_set_text(lblFresetTitle, "RESET / REBOOT"); /* v1.3.6-NeoGPS-35 CHANGE 1 — was "FACTORY RESET" */
  lv_obj_set_pos(lblFresetTitle, 15, 16); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblFresetTitle, &lv_font_montserrat_22, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblFresetTitle, lv_color_hex(0x1A2A6C), 0);

  // Divider
  divFreset = lv_obj_create(scr_freset);
  lv_obj_set_size(divFreset, 480, 2); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(divFreset, 0, 61); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_bg_color(divFreset, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divFreset, LV_OPA_COVER, 0); /* v1.0.33-M9N-35 BUG FIX 1 — was unset (transparent with the default theme off) */
  lv_obj_set_style_border_width(divFreset, 0, 0);
  lv_obj_set_style_pad_all(divFreset, 0, 0);

  // Warning message
  lblFresetWarning = lv_label_create(scr_freset);
  lv_label_set_text(lblFresetWarning,
                    "REBOOT restarts the unit (like RST).\nF RESET erases all saved data.\nThis cannot be undone."); /* v1.3.6-NeoGPS-35 CHANGE 1 — was "All saved data will be erased.\nThis cannot be undone." */
  lv_obj_set_size(lblFresetWarning, 450, 80); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(lblFresetWarning, 15, 80); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblFresetWarning, &lv_font_montserrat_18, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblFresetWarning, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(lblFresetWarning, LV_TEXT_ALIGN_CENTER, 0);

  // Status label — shows "RESET COMPLETE" after confirm, empty otherwise
  lblFresetStatus = lv_label_create(scr_freset);
  lv_label_set_text(lblFresetStatus, "");
  lv_obj_set_size(lblFresetStatus, 450, 32); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(lblFresetStatus, 15, 171); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_font(lblFresetStatus, &lv_font_montserrat_22, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lblFresetStatus, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(lblFresetStatus, LV_TEXT_ALIGN_CENTER, 0);

  // BACK button — top-right, like the other screens (v1.3.10-NeoGPS-35 CHANGE 1 —
  // was "CANCEL" at bottom left (15, 224, 140, 59); same action: back to the menu)
  btnFresetCancel = makeBtn(scr_freset, 321, 5, 150, 48, cancel_freset_cb); /* v1.3.10-NeoGPS-35 CHANGE 1 — was (15, 224, 140, 59); v1.3.6-NeoGPS-35 CHANGE 1 — was (30, 224, 180, 59); v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_t *lblCancel = makeBtnLabel(btnFresetCancel);
  lv_label_set_text(lblCancel, LV_SYMBOL_NEW_LINE " BACK"); /* v1.3.10-NeoGPS-35 CHANGE 1 — was LV_SYMBOL_CLOSE " CANCEL" */
  lv_obj_set_style_text_font(lblCancel, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px; v1.2.0-NeoGPS-35 CHANGE 1 */

  // REBOOT button — bottom left (v1.3.6-NeoGPS-35 CHANGE 1; v1.3.10-NeoGPS-35 CHANGE 1 — was centre)
  btnFresetReboot = makeBtn(scr_freset, 15, 224, 215, 59, reboot_freset_cb); /* v1.3.10-NeoGPS-35 CHANGE 1 — was (170, 224, 140, 59) */
  lv_obj_t *lblReboot = makeBtnLabel(btnFresetReboot);
  lv_label_set_text(lblReboot, LV_SYMBOL_REFRESH " REBOOT");
  lv_obj_set_style_text_font(lblReboot, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px */

  // F RESET button — bottom right, dark red
  // v1.0.19-NeoGPS CHANGE 4 — static lv_style_t danger styles replace inline
  // lv_obj_set_style_bg_color calls. applyTheme() no longer overrides this button.
  btnFresetConfirm = makeBtn(scr_freset, 250, 224, 215, 59, ask_freset_cb); /* v1.3.10-NeoGPS-35 CHANGE 1 — was (325, 224, 140, 59); v1.3.9-NeoGPS-35 CHANGE 1 — opens the pop-up (was confirm_freset_cb); v1.3.6-NeoGPS-35 CHANGE 1 — was (270, 224, 180, 59); v1.1.0-NeoGPS-35 CHANGE 1 */
  applyDangerStyle(btnFresetConfirm);
  lv_obj_t *lblReset = makeBtnLabel(btnFresetConfirm);
  lv_label_set_text(lblReset, LV_SYMBOL_WARNING " F RESET"); /* v1.3.6-NeoGPS-35 CHANGE 1 — was " RESET" */
  lv_obj_set_style_text_font(lblReset, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px; v1.2.0-NeoGPS-35 CHANGE 1 */

  /* v1.3.9-NeoGPS-35 CHANGE 1 — confirmation pop-up. Created last so it is on
     top; hidden until F RESET or REBOOT is tapped. The backdrop covers the
     whole screen and is clickable, so it takes every tap behind the panel. */
  /* v1.3.2-35-M9N CHANGE 1 — lv_layer_top(), was scr_freset, so the F RESET / REBOOT confirm can be
     raised from the POWER screen's own tiles (CHANGE 2) and not only from scr_freset. */
  frPopBackdrop = lv_obj_create(lv_layer_top());
  lv_obj_set_size(frPopBackdrop, 480, 320);
  lv_obj_set_pos(frPopBackdrop, 0, 0);
  lv_obj_set_style_bg_color(frPopBackdrop, lv_color_hex(0x000000), 0);
  lv_obj_set_style_bg_opa(frPopBackdrop, LV_OPA_50, 0);
  lv_obj_set_style_border_width(frPopBackdrop, 0, 0);
  lv_obj_set_style_radius(frPopBackdrop, 0, 0);
  lv_obj_set_style_pad_all(frPopBackdrop, 0, 0);
  lv_obj_clear_flag(frPopBackdrop, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(frPopBackdrop, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(frPopBackdrop, LV_OBJ_FLAG_HIDDEN);

  frPopPanel = lv_obj_create(frPopBackdrop);
  lv_obj_set_size(frPopPanel, 440, 210); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 400 x 210 */
  lv_obj_set_pos(frPopPanel, 20, 55);    /* v1.3.10-NeoGPS-35 CHANGE 1 — was (40, 55) */
  lv_obj_set_style_bg_color(frPopPanel, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(frPopPanel, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(frPopPanel, 2, 0);
  lv_obj_set_style_border_color(frPopPanel, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_radius(frPopPanel, 12, 0);
  lv_obj_set_style_pad_all(frPopPanel, 0, 0);
  lv_obj_clear_flag(frPopPanel, LV_OBJ_FLAG_SCROLLABLE);

  frPopTitle = lv_label_create(frPopPanel);
  lv_label_set_text(frPopTitle, "");
  lv_obj_set_size(frPopTitle, 436, 28); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 396 wide */
  lv_obj_set_pos(frPopTitle, 0, 14);
  lv_obj_set_style_text_font(frPopTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_color(frPopTitle, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(frPopTitle, LV_TEXT_ALIGN_CENTER, 0);

  frPopMsg = lv_label_create(frPopPanel);
  lv_label_set_text(frPopMsg, "");
  lv_obj_set_size(frPopMsg, 436, 70); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 396 wide */
  lv_obj_set_pos(frPopMsg, 0, 56);
  lv_obj_set_style_text_font(frPopMsg, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_color(frPopMsg, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(frPopMsg, LV_TEXT_ALIGN_CENTER, 0);

  frPopCancel = makeBtn(frPopPanel, 12, 137, 200, 55, pop_cancel_cb); /* v1.3.10-NeoGPS-35 CHANGE 1 — was (18, 137, 170, 55) */
  lv_obj_t *lblPopCancel = makeBtnLabel(frPopCancel);
  lv_label_set_text(lblPopCancel, LV_SYMBOL_CLOSE " CANCEL");
  lv_obj_set_style_text_font(lblPopCancel, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px */

  frPopResetConfirm = makeBtn(frPopPanel, 224, 137, 200, 55, confirm_freset_cb); /* v1.3.10-NeoGPS-35 CHANGE 1 — was (208, 137, 170, 55) */
  applyDangerStyle(frPopResetConfirm);
  lv_obj_t *lblPopReset = makeBtnLabel(frPopResetConfirm);
  lv_label_set_text(lblPopReset, LV_SYMBOL_WARNING " CONFIRM");
  lv_obj_set_style_text_font(lblPopReset, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px */

  frPopRebootConfirm = makeBtn(frPopPanel, 224, 137, 200, 55, pop_reboot_confirm_cb); /* v1.3.10-NeoGPS-35 CHANGE 1 — was (208, 137, 170, 55) */
  lv_obj_t *lblPopReboot = makeBtnLabel(frPopRebootConfirm);
  lv_label_set_text(lblPopReboot, LV_SYMBOL_REFRESH " CONFIRM");
  lv_obj_set_style_text_font(lblPopReboot, &lv_font_montserrat_24, 0); /* v1.3.10-NeoGPS-35 CHANGE 1 — was 18 px */
}

// =====================
// ====== UI UPDATE ====
// =====================
/* v1.2.1-NeoGPS-35 CHANGE 1 — change-gated scr_gps table writes.
   lv_table_set_cell_value() re-measures the row and invalidates the table even
   when the text is identical; at 10 rows x 10 Hz that kept the 480x254 table in
   a permanent full redraw on the 3.5" and made touch-scroll lag. Each value cell
   is now written only when its text changes. The cache starts empty so the first
   tick after boot writes every row; nothing else writes column 1. */
static char gpsCellCache[GPS_NUM_FIELDS][32] = { { 0 } }; /* v1.0.10-M9N-35 CHANGE 1 — one entry per field (was per row) */
static uint32_t gpsUdCache = 0xFFFFFFFFu; /* forces the first band write */
static void gpsCellSet(uint32_t row, const char *txt) { /* "row" is a field index since v1.0.10-M9N-35 CHANGE 1 */
  if (row >= GPS_NUM_FIELDS) return;
  if (strncmp(gpsCellCache[row], txt, sizeof(gpsCellCache[row])) == 0) return;
  strncpy(gpsCellCache[row], txt, sizeof(gpsCellCache[row]) - 1);
  gpsCellCache[row][sizeof(gpsCellCache[row]) - 1] = '\0';
  lv_table_set_cell_value(gpsTable, GPS_FIELD_ROW(row), GPS_FIELD_COL(row), txt); /* v1.0.10-M9N-35 CHANGE 1 — field -> row, value column */
}
static void gpsCellFmt(uint32_t row, const char *fmt, ...) {
  char buf[32];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  gpsCellSet(row, buf);
}

/* v1.0.1-M9N-35 CHANGE 1 — speed readout dead band (display only).
   The shown whole-mph value changes only when mph is more than
   0.5 + SPEED_DEADBAND_MPH from it; 0 is shown at once in both directions. */
#define SPEED_DEADBAND_MPH 0.3
static int32_t speedDeadband(double mph) {
  static int32_t shown = -1;
  int32_t r = (int32_t)(mph + 0.5);
  if (shown < 0 || r == 0 || shown == 0) {
    shown = r;
  } else if (mph >= (double)shown + 0.5 + SPEED_DEADBAND_MPH ||
             mph <= (double)shown - 0.5 - SPEED_DEADBAND_MPH) {
    shown = r;
  }
  return shown;
}

/* v1.0.2-M9N-35 CHANGE 1 — set by gpsTask (core 0) after each epoch,
   cleared by loop() (core 1), which then draws at once. */
static volatile bool gpsNew = false;

void ui_update(lv_timer_t *t) {
  /* v1.2.0-35-M9N CHANGE 2 — StageTrigger tick-timer lifecycle, owned by this thread. gpsTask
     may have latched ARMED -> RUNNING since the last tick but cannot call lv_* itself, so the
     100 ms timer is created and destroyed here. Worst case the first tenths repaint waits one
     200 ms tick; no elapsed time is lost, because it is measured from stStartMs. The timer
     exists only while RUNNING, the same way holdBlinkTimer / gpsBlinkTimer / satsBlinkTimer
     exist only while their own state is active. */
  if (stMode == ST_RUNNING) {
    if (!stTickTimer) { stTickTimer = lv_timer_create(st_tick_cb, 100, NULL); stApplyPillStyle(); }
  } else if (stTickTimer) {
    lv_timer_del(stTickTimer);
    stTickTimer = nullptr;
  }
  /* Snapshot shared state under mutex. */
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  double s = rally.currentSpeed;
  double o = rally.totalTrip;     /* v1.0.8-NeoGPS CHANGE 1: natively miles — MILE_MULTIPLIER removed */
  double iv = rally.intervalTrip; /* v1.0.8-NeoGPS CHANGE 1: natively miles — MILE_MULTIPLIER removed */
  double h = rally.hdop;
  int32_t sat = rally.satellites;
  double alt = cfgDistUnit ? rally.altMeters : rally.altMeters * METERS_TO_FEET; /* v1.1.32-M9N-35 BUG FIX 3 — was always feet */
  double lat = rally.latitude;
  double lon = rally.longitude;
  uint8_t gH = rally.gpsHour;
  uint8_t gM = rally.gpsMinute;
  uint8_t gS = rally.gpsSecond;
  bool tV = rally.timeValid;
  bool locValidSnap = rally.locValid;        /* v4.9.8 CHANGE 3: thread-safe snapshot */
  uint32_t rejSnap = rally.rejectedSteps;    /* v1.0.0-NeoGPS CHANGE 3 */
  uint32_t sanSnap = rally.sanityRejections; /* v1.0.0-NeoGPS CHANGE 3 */
  uint32_t llfSnap = rally.lastLocFalse;     /* v1.0.2-NeoGPS CHANGE 1 */
  uint32_t capSnap = rally.speedBoundRejections; /* v1.1.35-M9N-35 CHANGE 1 */
  uint32_t hzSnap  = rally.observedHz;       /* v1.0.77-NeoGPS CHANGE 1 */
  /* v1.0.10-M9N-35 CHANGE 1 — GPS LIVE DATA extended fields */
  uint8_t fixTypeSnap = rally.fixType;
  bool diffSnap = rally.diffSoln; int8_t sbasSysSnap = rally.sbasSys; /* v1.1.8-M9N-35 CHANGE 5 */
  double hAccSnap = rally.hAccM, sAccSnap = rally.sAccMph;
  bool accSnap = rally.accValid;
  double hdgSnap = rally.headingDeg;
  bool hdgValidSnap = rally.headingValid;
  uint8_t gDay = rally.gpsDay, gMon = rally.gpsMonth, gYr = rally.gpsYear;
  bool dV = rally.dateValid;
  uint8_t sGps = rally.satGps, sGal = rally.satGal, sBds = rally.satBds, sGlo = rally.satGlo;
  uint8_t sOth = rally.satOth; /* v1.1.38-35-M9N CHANGE 4 */
  bool satCntSnap = rally.satCountValid;
  uint8_t rfState = rally.rfJamState, rfInd = rally.rfJamInd;
  uint16_t rfNoise = rally.rfNoise, rfAgc = rally.rfAgc; /* v1.1.0-M9N-35 CHANGE 1 */
  bool rfSnap = rally.rfValid;
  double avgSpd = rally.avgSpeed;            /* v1.0.10-NeoGPS CHANGE 4 */
  double maxSpd = rally.maxSpeed;            /* v1.0.10-NeoGPS CHANGE 4 */
  uint32_t movMsSnap = rally.movingTimeMs;   /* v1.0.36-M9N-35 CHANGE 1 */
  double avgBaseSnap = rally.avgDistBase;    /* v1.0.36-M9N-35 CHANGE 1 */
  xSemaphoreGive(dataMutex);
  rtcOdoStore(o, iv, avgSpd, maxSpd, avgBaseSnap, movMsSnap); /* v1.0.36-M9N-35 CHANGE 1 — RTC backup, every tick */
  crumbTick();                                                /* v1.0.36-M9N-35 CHANGE 2 */
  /* v1.0.11-M9N-35 CHANGE 3 — readouts in the GENERAL units. Speeds x SPD_FAC();
     TOTAL shown as oDisp (o itself stays in miles for the NVS save threshold
     below); TRIP as ivDisp; the RECCE modes convert iv to yards or metres.
     Was: #ifdef ALTURA_RICHO fixed km/h + km. */
  const double spdFac = SPD_FAC();
  s *= spdFac; avgSpd *= spdFac; maxSpd *= spdFac;
  /* v1.0.88-M9N-35 CHANGE 6 — oDisp / ivDisp are gone: distHundredths() below does the unit factor, the
     999.99 wrap (KM: 999.99 then back to 0.00 like the mile odometer) and the truncation in one place */

  /* Speed / odo / interval labels — cache-gated. */
  char sBuf[24], oBuf[24], iBuf[24];
  /* v1.0.10-NeoGPS CHANGE 4 — select display value and unit label by speedViewIdx.
       0 = current speed ("mph"), 1 = avg speed ("avg"), 2 = max speed ("max"). */
  double sDisp;
  const char *sUnit;
  switch (speedViewIdx) {
    case 1:
      sDisp = avgSpd;
      sUnit = cfgSpdUnit ? "avg km/h" : "avg mph"; /* v1.0.11-M9N-35 CHANGE 3 — was "avg" */
      break;
    case 2:
      sDisp = maxSpd;
      sUnit = cfgSpdUnit ? "max km/h" : "max mph"; /* v1.0.11-M9N-35 CHANGE 3 — was "max" */
      break;
    default:
      sDisp = s;
      sUnit = cfgSpdUnit ? "km/h" : "mph"; /* v1.0.11-M9N-35 CHANGE 3 — was #ifdef ALTURA_RICHO */
      break;
  }
  int32_t sDb = speedDeadband(s); /* v1.0.1-M9N-35 CHANGE 1 — every tick, so it tracks while avg / max is shown */
  int32_t s_int = (speedViewIdx == 0) ? sDb : (int32_t)(sDisp + 0.5); /* v1.0.1-M9N-35 CHANGE 1 — was (int32_t)(sDisp + 0.5) for all views */
  /* v1.0.88-M9N-35 CHANGE 6 — through distHundredths(), the same truncation the adjust screen now uses;
     was (int32_t)oDisp and (int32_t)((oDisp - o_int) * 100), which also lost a digit on exact hundredths */
  long oH = distHundredths(o), iH = distHundredths(iv);
  int32_t o_int = (int32_t)(oH / 100); /* v1.0.9-M9N-35 CHANGE 2 — was o */
  int32_t o_dec = (int32_t)(oH % 100);
  int32_t i_int = (int32_t)(iH / 100); /* v1.0.11-M9N-35 CHANGE 3 — was iv */
  int32_t i_dec = (int32_t)(iH % 100);
  snprintf(sBuf, sizeof(sBuf), "%d", s_int);
  snprintf(oBuf, sizeof(oBuf), "%d.%02d", o_int, o_dec);
  /* v1.0.74-NeoGPS CHANGE 10 — iBuf format branches on intDisplayMode.
       v1.0.85-NeoGPS CHANGE 1 — extended to three states.
       TRIP:     miles with 2 decimal places (unchanged).
       RECCE:    whole-number meters; miles × 1609.344, rounded to nearest 1 m.
       RECCE10:  meters rounded to nearest 10 m; round(m / 10.0) * 10. */
  const double ivToM = RECCE_FAC(); /* v1.0.11-M9N-35 CHANGE 3 — yards (MI) or metres (KM) per mile; was #ifdef ALTURA_RICHO 1000 / 1609.344 */
  if (intDisplayMode == INT_MODE_RECCE) {
    int32_t meters = (int32_t)(iv * ivToM + 0.5); /* v1.0.9-M9N-35 CHANGE 2 — was 1609.344 */
    snprintf(iBuf, sizeof(iBuf), "%d", meters);
  } else if (intDisplayMode == INT_MODE_RECCE10) {
    double meters_d = iv * ivToM; /* v1.0.9-M9N-35 CHANGE 2 — was 1609.344 */
    int32_t meters10 = (int32_t)(round(meters_d / 10.0) * 10.0);  /* v1.0.85-NeoGPS CHANGE 1 */
    snprintf(iBuf, sizeof(iBuf), "%d", meters10);
  } else {
    snprintf(iBuf, sizeof(iBuf), "%d.%02d", i_int, i_dec);
  }

  if (!holdDisplay) {  /* v1.0.74-NeoGPS CHANGE 5 — 60 s auto-timeout removed; HOLD persists until manually toggled */
    /* Update speed value — refresh on numeric change OR view change (v1.0.10-NeoGPS CHANGE 4) */
    if (s_int != uiCacheSpeed || (int32_t)speedViewIdx != uiCacheSpeedViewIdx) {
      lv_label_set_text(lblSpeed, sBuf);
      centreSpeed35(); /* v1.3.8-NeoGPS-35 CHANGE 1 — re-centre (moves only when the digit count changes) */
      uiCacheSpeed = s_int;
    }
    /* Update unit label when view changes (v1.0.10-NeoGPS CHANGE 4) */
    if ((int32_t)speedViewIdx != uiCacheSpeedViewIdx) {
      lv_label_set_text(lblSpeedUnit, sUnit);
      uiCacheSpeedViewIdx = (int32_t)speedViewIdx;
    }
    /* v1.0.17-NeoGPS CHANGE 5 — span text update replaces lv_label_set_text. */
    if (strncmp(oBuf, uiCacheOdo, sizeof(uiCacheOdo)) != 0) {
      lv_span_set_text(spanOdoNum, oBuf);
      distPlace(false); /* v1.0.14-M9N-35 CHANGE 1 — font tier / position when the character count changes */
      lv_spangroup_refr_mode(spanOdo);
      strncpy(uiCacheOdo, oBuf, sizeof(uiCacheOdo) - 1);
    }
    /* v1.0.74-NeoGPS CHANGE 10 — also gates on uiCacheIntMode so a mode switch
         forces an immediate spanInt refresh even when the distance value is unchanged.
         v1.0.85-NeoGPS CHANGE 1 — uiCacheRecceMode → uiCacheIntMode (uint8_t). */
    if (strncmp(iBuf, uiCacheInt, sizeof(uiCacheInt)) != 0 ||
        intDisplayMode != uiCacheIntMode) {
      lv_span_set_text(spanIntNum, iBuf);
      distPlace(false); /* v1.0.14-M9N-35 CHANGE 1 */
      lv_spangroup_refr_mode(spanInt);
      strncpy(uiCacheInt, iBuf, sizeof(uiCacheInt) - 1);
      uiCacheIntMode = intDisplayMode;
    }
  }

  /* ── GPS fix LED (v1.0.11-NeoGPS CHANGE 1) ──────────────────────────
       Three states driven by sat count and HDOP:
         No fix    (sat < GPS_MIN_SATS):                     red spinner, ledGps hidden.
         Acquiring (sat >= GPS_MIN_SATS, h > GPS_MAX_HDOP):  amber blink 800 ms, spinner hidden.
         Locked    (sat >= GPS_MIN_SATS, h <= GPS_MAX_HDOP): green steady, spinner hidden.
       v1.0.24-NeoGPS CHANGE 5: no-fix → red spinner; acquiring → amber 800 ms.
       Cache: uiCacheSigSat + uiCacheSigTxt gate LED updates identically to
       the former signal label update.                                       */
  {
    const char *sigText = "NO FIX";
    if (sat >= GPS_MIN_SATS) {
      if (h < GPS_MAX_HDOP * 0.6f) sigText = "EXCL";
      else if (h < GPS_MAX_HDOP) sigText = "GOOD";
      else sigText = "POOR";
    }
    if (sat != uiCacheSigSat || strncmp(sigText, uiCacheSigTxt, sizeof(uiCacheSigTxt)) != 0) {

      if (sat < GPS_MIN_SATS) {
        /* No fix — stop blink, hide LED, show spinner. */
        stopGpsBlink();
        lv_obj_add_flag(ledGps, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(spinnerGps, LV_OBJ_FLAG_HIDDEN);
      } else if (h > (double)GPS_MAX_HDOP) {
        /* Acquiring — amber blink 800 ms, hide spinner. */
        lv_obj_clear_flag(ledGps, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(spinnerGps, LV_OBJ_FLAG_HIDDEN);
        lv_led_on(ledGps);
        lv_led_set_color(ledGps, lv_color_hex(0xCC8800));
        if (gpsBlinkPeriod != 800u) {
          stopGpsBlink();
          gpsBlinkTimer = lv_timer_create(gps_blink_cb, 800, NULL);
          gpsBlinkPeriod = 800u;
        }
      } else {
        /* Locked — stop blink, steady green, hide spinner. */
        stopGpsBlink();
        lv_obj_clear_flag(ledGps, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(spinnerGps, LV_OBJ_FLAG_HIDDEN);
        lv_led_on(ledGps);
        lv_led_set_color(ledGps, lv_color_hex(0x66CC33));  /* v1.0.74-NeoGPS CHANGE 1 — 0x228B22 → 0x66CC33 */
      }
      uiCacheSigSat = sat;
      strncpy(uiCacheSigTxt, sigText, sizeof(uiCacheSigTxt) - 1);
    }
  }

  /* ── SATS fix-type LED (v1.0.11-NeoGPS CHANGE 2) ────────────────────
       Three states driven by sat count:
         NA  (sat < 3):  red   0xCC2200, blink 250 ms. (v1.0.24-NeoGPS CHANGE 6)
         2D  (sat == 3): amber 0xCC8800, blink 800 ms.
         3D  (sat >= 4): green 0x228B22, steady.                              */
  {
    uint32_t reqSatsPeriod;
    if (sat < 3) {
      reqSatsPeriod = 250u;
    } else if (sat == 3) {
      reqSatsPeriod = 800u;
    } else {
      reqSatsPeriod = 0xFFFFFFFFu; /* sentinel: 3D steady */
    }

    if (reqSatsPeriod != satsBlinkPeriod) {
      stopSatsBlink();
      if (sat < 3) {
        /* NA — red blink 250 ms. (v1.0.24-NeoGPS CHANGE 6) */
        satsBlinkCol = 0xCC2200;
        lv_led_on(ledSats);
        lv_led_set_color(ledSats, lv_color_hex(0xCC2200));
        satsBlinkTimer = lv_timer_create(sats_blink_cb, 250, NULL);
        satsBlinkPeriod = 250u;
      } else if (sat == 3) {
        /* 2D — amber blink 800 ms. */
        satsBlinkCol = 0xCC8800;
        lv_led_on(ledSats);
        lv_led_set_color(ledSats, lv_color_hex(0xCC8800));
        satsBlinkTimer = lv_timer_create(sats_blink_cb, 800, NULL);
        satsBlinkPeriod = 800u;
      } else {
        /* 3D — green steady. */
        lv_led_on(ledSats);
        lv_led_set_color(ledSats, lv_color_hex(0x66CC33));  /* v1.0.74-NeoGPS CHANGE 1 — 0x228B22 → 0x66CC33 */
        satsBlinkPeriod = 0xFFFFFFFFu;
      }
    }
  }

  /* ── HDOP LED (v1.0.11-NeoGPS CHANGE 3) ────────────────────────────
       Replaces lblHdop text-blink block. Three active bands plus no-fix:
         No fix  (h >= 99.0):             red spinner, ledHdop hidden. (v1.0.24-NeoGPS CHANGE 7)
         Green   (h <= GPS_MAX_HDOP):     green 0x228B22, on,   steady.
         Amber   (h <= GPS_MAX_HDOP_ODO): amber 0xCC8800, on,   blink 800 ms.
         Red     (h >  GPS_MAX_HDOP_ODO): red   0xCC2200, on,   blink 250 ms.
       Operators mirror gpsTask() gates exactly (<=/>).                     */
  {
    const uint32_t HDOP_BLINK_PERIOD_AMBER = 800u;
    const uint32_t HDOP_BLINK_PERIOD_RED = 250u;

    uint32_t reqPeriod;
    uint32_t reqCol;

    if (h >= GPS_HDOP_NO_FIX) {
      reqPeriod = 0xFFFFFFFEu; /* sentinel: no-fix spinner. Distinct from boot (0),
                                         green (0xFFFFFFFFu), amber (800), red (250) so the
                                         gate fires on first tick. (v1.0.25-NeoGPS BUG FIX) */
      reqCol = 0xCC2200;       /* colour unused in no-fix — spinner shown instead */
    } else if (h <= (double)GPS_MAX_HDOP) {
      reqPeriod = 0xFFFFFFFFu; /* sentinel: green steady */
      reqCol = 0x228B22;
    } else if (h <= (double)GPS_MAX_HDOP_ODO) {
      reqPeriod = HDOP_BLINK_PERIOD_AMBER;
      reqCol = 0xCC8800;
    } else {
      reqPeriod = HDOP_BLINK_PERIOD_RED;
      reqCol = 0xCC2200;
    }

    if (reqPeriod != hdopBlinkPeriod) {
      stopHdopBlink();
      hdopBlinkCol = reqCol;
      if (h >= GPS_HDOP_NO_FIX) {
        /* No fix — hide LED, show spinner. (v1.0.24-NeoGPS CHANGE 7) */
        lv_obj_add_flag(ledHdop, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(spinnerHdop, LV_OBJ_FLAG_HIDDEN);
        hdopBlinkPeriod = 0xFFFFFFFEu; /* match reqPeriod sentinel (v1.0.25-NeoGPS BUG FIX) */
      } else if (reqPeriod == 0xFFFFFFFFu) {
        /* Green band — show LED, hide spinner, steady on. */
        lv_obj_clear_flag(ledHdop, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(spinnerHdop, LV_OBJ_FLAG_HIDDEN);
        lv_led_on(ledHdop);
        lv_led_set_color(ledHdop, lv_color_hex(0x66CC33));  /* v1.0.74-NeoGPS CHANGE 1 — 0x228B22 → 0x66CC33 */
        hdopBlinkPeriod = 0xFFFFFFFFu;
      } else {
        /* Amber or red — show LED, hide spinner, show colour then start blink. */
        lv_obj_clear_flag(ledHdop, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(spinnerHdop, LV_OBJ_FLAG_HIDDEN);
        lv_led_on(ledHdop);
        lv_led_set_color(ledHdop, lv_color_hex(reqCol));
        hdopBlinkTimer = lv_timer_create(hdop_blink_cb, reqPeriod, NULL);
        hdopBlinkPeriod = reqPeriod;
      }
    }
  }

  /* Clock labels — skip update when second unchanged.
       lblClockSeg[] on scr_clock shows the time adjusted by pendingUtcOffset so
       the user sees a live preview of the new offset before confirming.
       lblClock on scr_main always uses the committed utcOffset.
       v1.0.23-NeoGPS CHANGE 3: pendingUtcOffset used for lblClockSeg[] preview. */
  char timeBuf[12];
  bool onClockScreen = scr_clock && (lv_screen_active() == scr_clock); /* v1.0.11-M9N-35 CHANGE 9 */
  int32_t displayOff = onClockScreen ? pendingClkOff : clkOffSec; /* v1.0.11-M9N-35 CHANGE 6 — one offset in seconds */
  if (tV) {
    /* v1.3.2-NeoGPS-35 CHANGE 1 — seconds of day = GPS UTC + offset, wrapped over
       midnight. v1.0.11-M9N-35 CHANGE 6 — offset is clkOffSec (was hours + rally s). */
    int32_t tod = (int32_t)gH * 3600 + (int32_t)gM * 60 + (int32_t)gS + displayOff;
    tod %= 86400;
    if (tod < 0) tod += 86400;
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", (int)(tod / 3600), (int)((tod / 60) % 60), (int)(tod % 60));
  } else {
    snprintf(timeBuf, sizeof(timeBuf), "--:--:--"); /* v1.0.61-NeoGPS — safe placeholder for DSEG7 glyph coverage */
  }
#ifdef ALTURA_TOUCH_DIAG
  /* v1.1.0-NeoGPS-35 CHANGE 2 — while the glass is pressed, the main-screen clock
     pill shows the raw XPT2046 reading ("x y") so the map() constants can be
     measured without any working touch target. Cache is invalidated so the clock
     repaints on release. Removed with ALTURA_TOUCH_DIAG. */
  if (touchDiagRawX >= 0) {
    static char tdBuf[16];
    snprintf(tdBuf, sizeof(tdBuf), "%d %d", (int)touchDiagRawX, (int)touchDiagRawY);
    lv_label_set_text(lblClock, tdBuf);
    uiCacheSecond = 0xFF;
    uiCacheTimeStr[0] = '\0';
  } else
#endif
  if (gS != uiCacheSecond || strncmp(timeBuf, uiCacheTimeStr, sizeof(uiCacheTimeStr)) != 0) {
    /* v1.0.74-NeoGPS CHANGE 6 — lblClock (scr_main) held while HOLD active.
         lblClockSeg[] (scr_clock) always updates so the UTC-offset preview stays live.
         Cache variables always update so unfreezing causes an immediate refresh
         on the first tick that the time actually changes. */
    /* v1.2.0-35-M9N CHANGE 2 — the pill belongs to StageTrigger whenever it is not OFF; its
       text is written by stRenderText() and st_tick_cb() instead. HOLD still freezes the pill
       as it always did, and the stopwatch keeps counting underneath because the elapsed is
       derived from stStartMs rather than accumulated here. */
    if (!holdDisplay && stMode == ST_OFF) {
      lv_label_set_text(lblClock, timeBuf);
    }
    if (onClockScreen && strlen(timeBuf) == 8) { /* v1.1.39-35-M9N CHANGE 1 — timeBuf is "HH:MM:SS" from
         both branches above (tod is reduced modulo 86400, so %02d never widens), split across the three
         segment labels; the separators are static. The length test is belt and braces: a short buffer
         skips the update rather than reading past it.
         v1.2.2-NeoGPS-35 CHANGE 3 — only while scr_clock is showing; open_clock_cb forces a refresh */
      char seg[3] = { 0, 0, 0 };
      for (uint8_t i = 0; i < 3; i++) {
        seg[0] = timeBuf[i * 3];
        seg[1] = timeBuf[i * 3 + 1];
        lv_label_set_text(lblClockSeg[i], seg);
      }
    }
    uiCacheSecond = gS;
    strncpy(uiCacheTimeStr, timeBuf, sizeof(uiCacheTimeStr) - 1);
  }

  /* v1.0.11-M9N-35 CHANGE 6 — clock footer "GPS UTC hh:mm:ss • offset ±h:mm:ss"
     and the SET button state (disabled without GPS time). Was the UTC offset
     label block. */
  if (onClockScreen) {
    /* v1.1.39-35-M9N CHANGE 2 — the time goes to three pinned boxes and the offset to the tail
       label; each is written only when its own text changes, as the single label was. */
    static char footCache[32] = { 0 };
    static char segCache[3][3] = { { 0 }, { 0 }, { 0 } };
    static uint32_t clkGenSeen = 0; /* v1.0.11-M9N-35 CHANGE 9 — new footer labels: write them */
    if (clkGenSeen != clkBuildGen) {
      footCache[0] = '\0';
      segCache[0][0] = segCache[1][0] = segCache[2][0] = '\0';
      clkGenSeen = clkBuildGen;
    }
    char seg[3][3];
    if (tV) {
      snprintf(seg[0], sizeof(seg[0]), "%02u", (unsigned)gH);
      snprintf(seg[1], sizeof(seg[1]), "%02u", (unsigned)gM);
      snprintf(seg[2], sizeof(seg[2]), "%02u", (unsigned)gS);
    } else {
      strcpy(seg[0], "--"); strcpy(seg[1], "--"); strcpy(seg[2], "--");
    }
    for (uint8_t i = 0; i < 3; i++) {
      if (strcmp(seg[i], segCache[i]) != 0) {
        lv_label_set_text(lblClockFootSeg[i], seg[i]);
        strcpy(segCache[i], seg[i]);
      }
    }
    char foot[32];
    int32_t a = (displayOff < 0) ? -displayOff : displayOff;
    /* v1.1.38-35-M9N CHANGE 3 — %02ld on the offset hours (was %ld). */
    snprintf(foot, sizeof(foot), "\xE2\x80\xA2  offset %c%02ld:%02ld:%02ld",
             (displayOff < 0) ? '-' : '+', (long)(a / 3600), (long)((a / 60) % 60), (long)(a % 60));
    if (strcmp(foot, footCache) != 0) {
      lv_label_set_text(lblClockFootTail, foot);
      strncpy(footCache, foot, sizeof(footCache) - 1);
    }
    if (tV) lv_obj_clear_state(btnClockConfirm, LV_STATE_DISABLED);
    else lv_obj_add_state(btnClockConfirm, LV_STATE_DISABLED);
  }

  /* v1.0.11-M9N-35 CHANGE 7 / 8 — ADJUST value follows the live odometer; BUTTON rows at 1 Hz */
  if (lv_screen_active() == scr_adjust) adjRefresh();
  if (lv_screen_active() == scr_button) btnRowsRefresh(false);
#ifdef ALTURA_GPX_LOGGER
  /* v1.0.49-M9N-35 CHANGE 2 — TIMER at the UI rate (labels written only on change), WI-FI at 1 Hz */
  gpxLockCheck(); /* v1.0.56-M9N-35 CHANGE 1 — serial H1 lands here */
  if (scr_timer && lv_screen_active() == scr_timer) timerRefresh();
  /* v1.0.94-M9N-35 CHANGE 1 — one second by the clock, not by a count of ui_update() calls.
     The counter divided this function's calls by 25, which is a second only while it is called
     every 40 ms. v1.0.93-M9N-35 CHANGE 2 made the lv_timer a 200 ms fallback, so with no epochs
     arriving — the WI-FI screen's own case, as the hotspot is used parked and often indoors —
     25 calls took 5 s, and CLIENTS and the CARD free figure went stale that long on a screen the
     hotspot locks the unit to. millis() holds it at a second whatever the call rate becomes. */
  { static uint32_t wifiMs = 0;
    uint32_t nowMs = millis();
    if (scr_wifi && lv_screen_active() == scr_wifi && (uint32_t)(nowMs - wifiMs) >= 1000u) { wifiMs = nowMs; wifiRefresh(false); } }
#endif

  /* ── scr_gps table ───────────────────────────────────────────────────
       v4.3.0 CHANGE 4: guard the entire GPS diagnostic block with an
       active-screen check so all table writes are skipped when scr_gps is
       not visible — no LVGL processing, no heap activity during a stage.
       v1.0.20-NeoGPS: lv_label_set_text → lv_table_set_cell_value.
       HDOP band index (0=no-fix, 1=green, 2=amber, 3=red) written to
       gpsTable user_data every tick so the draw callback can colour the row
       even when the band changes without a cell-value change.              */
  if (scr_gps && lv_screen_active() == scr_gps) {
    static uint32_t gpsGenSeen = 0; /* v1.0.11-M9N-35 CHANGE 9 — new table: empty caches */
    if (gpsGenSeen != gpsBuildGen) {
      memset(gpsCellCache, 0, sizeof(gpsCellCache));
      gpsUdCache = 0xFFFFFFFFu;
      gpsGenSeen = gpsBuildGen;
    }
    /* v1.0.10-M9N-35 CHANGE 1 — FIX is the NAV-PVT fix type (was the HDOP grade EXCL / GOOD / POOR). */
    const char *fixText = "NONE";
    if (fixTypeSnap == 3) fixText = "3D";
    else if (fixTypeSnap == 2) fixText = "2D";
    /* v1.1.8-M9N-35 CHANGE 5 — append the augmentation system when corrections are actually being
       applied, so the crew can see SBAS working rather than infer it. The GPS table is full at 20
       fields across two columns of ten and the one attempt at an eleventh row was reverted as a bug
       in v1.3.5-NeoGPS-35, so this shares the FIX cell: "3D EGNOS" is eight characters in a 120 px
       cell at roughly 8 px per character in montserrat_16. Naming the system rather than the PRN
       means the reading is the same answer in Europe, North America or Japan. */
    char fixBuf[20];
    if (fixTypeSnap != 0 && diffSnap) {
      const char *sysName = (sbasSysSnap == 0) ? "WAAS" : (sbasSysSnap == 1) ? "EGNOS"
                          : (sbasSysSnap == 2) ? "MSAS" : (sbasSysSnap == 3) ? "GAGAN" : "SBAS";
      snprintf(fixBuf, sizeof(fixBuf), "%s %s", fixText, sysName);
      fixText = fixBuf;
    }
    /* BUG FIX (v4.9.4): LVGL 9.x lv_snprintf does not correctly handle
           double arguments to %f/%Nf format specifiers on ESP32 — all such
           values are routed through standard C library snprintf() into stack
           buffers, then written via lv_table_set_cell_value(). */
    char gpsBuf[32];
    if (locValidSnap) {
      /* v1.1.38-35-M9N CHANGE 4 — "(+n)" names the used satellites that no row below breaks out
         (SBAS, QZSS). Suppressed at n = 0, which is the normal North American case. */
      if (sOth) gpsCellFmt(GPS_ROW_SATS, "%d (+%u)", sat, (unsigned)sOth);
      else      gpsCellFmt(GPS_ROW_SATS, "%d", sat);
      gpsCellSet(GPS_ROW_FIX, fixText);
      snprintf(gpsBuf, sizeof(gpsBuf), "%.1f", h);
      gpsCellSet(GPS_ROW_HDOP, gpsBuf);
      snprintf(gpsBuf, sizeof(gpsBuf), "%.0f %s", alt, cfgDistUnit ? "m" : "ft"); /* v1.1.32-M9N-35 BUG FIX 3 */
      gpsCellSet(GPS_ROW_ALT, gpsBuf);
      snprintf(gpsBuf, sizeof(gpsBuf), "%.6f", lat);
      gpsCellSet(GPS_ROW_LAT, gpsBuf);
      snprintf(gpsBuf, sizeof(gpsBuf), "%.6f", lon);
      gpsCellSet(GPS_ROW_LON, gpsBuf);
    } else {
      gpsCellSet(GPS_ROW_SATS, "---");
      gpsCellSet(GPS_ROW_FIX, fixText); /* v1.0.10-M9N-35 CHANGE 1 — NONE (or the fix type the receiver reports without a usable location) */
      gpsCellSet(GPS_ROW_HDOP, "---");
      gpsCellSet(GPS_ROW_ALT, "---");
      gpsCellSet(GPS_ROW_LAT, "---");
      gpsCellSet(GPS_ROW_LON, "---");
    }
    /* v1.0.10-M9N-35 CHANGE 1 — accuracy, heading, time, date, constellations, CFG, RF */
    if (accSnap) {
      snprintf(gpsBuf, sizeof(gpsBuf), "%.1f m", hAccSnap);
      gpsCellSet(GPS_ROW_HACC, gpsBuf);
      /* v1.1.32-M9N-35 BUG FIX 3 — was always mph. Converted here, not in sAccSnap: the colour
         band below judges it against thresholds in mph. */
      snprintf(gpsBuf, sizeof(gpsBuf), "%.1f %s", cfgSpdUnit ? sAccSnap * 1.609344 : sAccSnap, cfgSpdUnit ? "km/h" : "mph");
      gpsCellSet(GPS_ROW_SACC, gpsBuf);
    } else {
      gpsCellSet(GPS_ROW_HACC, "---");
      gpsCellSet(GPS_ROW_SACC, "---");
    }
    if (hdgValidSnap) {
      snprintf(gpsBuf, sizeof(gpsBuf), "%03.0f\xC2\xB0", hdgSnap); /* U+00B0 degree sign, in Montserrat 16 */
      gpsCellSet(GPS_ROW_HDG, gpsBuf);
    } else {
      gpsCellSet(GPS_ROW_HDG, "---");
    }
    if (tV) gpsCellFmt(GPS_ROW_UTC, "%02u:%02u:%02u", (unsigned)gH, (unsigned)gM, (unsigned)gS);
    else gpsCellSet(GPS_ROW_UTC, "--:--:--");
    if (dV) gpsCellFmt(GPS_ROW_DATE, "%02u/%02u/%02u", (unsigned)gDay, (unsigned)gMon, (unsigned)gYr);
    else gpsCellSet(GPS_ROW_DATE, "--/--/--");
    if (satCntSnap) {
      gpsCellFmt(GPS_ROW_GPSGAL, "%u / %u", (unsigned)sGps, (unsigned)sGal);
      gpsCellFmt(GPS_ROW_BDSGLO, "%u / %u", (unsigned)sBds, (unsigned)sGlo);
    } else {
      gpsCellSet(GPS_ROW_GPSGAL, "---");
      gpsCellSet(GPS_ROW_BDSGLO, "---");
    }
    if (gpsCfgFails == 0 && gpsRecoverN == 0) gpsCellSet(GPS_ROW_CFG, "OK");
    else if (gpsCfgFails == 0) gpsCellFmt(GPS_ROW_CFG, "OK  R%lu", (unsigned long)gpsRecoverN); /* v1.0.91-M9N-35 CHANGE 1 — configured again R times */
    else gpsCellFmt(GPS_ROW_CFG, "FAIL %u  R%lu", (unsigned)gpsCfgFails, (unsigned long)gpsRecoverN);
    if (rfSnap) {
      static const char *const RF_STATE[4] = { "?", "OK", "WARN", "CRIT" };
      gpsCellFmt(GPS_ROW_RF, "%s %u", RF_STATE[rfState & 3u], (unsigned)rfInd);
    } else {
      gpsCellSet(GPS_ROW_RF, "---");
    }
    /* Rejection counters */
    /* v1.1.0-M9N-35 CHANGE 1 — one cell: step / sanity / blackout. All three reset with the ODO.
       v1.1.35-M9N-35 CHANGE 1 — a fourth figure, the speed-bound count, appended rather than placed
       beside the sanity count: step / sanity / blackout is the order printed in ARC-UM-01 and the
       order the driver reads. The value cell is 120 px wide less 8 + 4 px of padding = 108 px of
       Montserrat 16; "2/4/1/7" needs about 51 px, and only four-digit counts on all four figures
       would overflow. */
    gpsCellFmt(GPS_ROW_REJECTS, "%lu/%lu/%lu/%lu", (unsigned long)rejSnap, (unsigned long)sanSnap,
               (unsigned long)llfSnap, (unsigned long)capSnap);
    if (rfSnap) { /* v1.1.0-M9N-35 CHANGE 1 — agcCnt reads better as a percentage than as 0..8191 */
      gpsCellFmt(GPS_ROW_AGC, "%lu%%", (unsigned long)(((uint32_t)rfAgc * 100u + 4095u) / 8191u));
      gpsCellFmt(GPS_ROW_NOISE, "%u", (unsigned)rfNoise);
    } else {
      gpsCellSet(GPS_ROW_AGC, "---");
      gpsCellSet(GPS_ROW_NOISE, "---");
    }
#ifdef ALTURA_GPX_LOGGER
    { char gpxSt[16]; gpxLoggerStatus(gpxSt, sizeof gpxSt); gpsCellSet(GPS_ROW_LOG, gpxSt); } /* v1.0.48-M9N-35 CHANGE 1 */
#endif
#ifdef ALTURA_TOUCH_DIAG
    /* v1.0.0-NeoGPS-35 CHANGE 5 — last raw touch reading while calibrating. v1.1.0-M9N-35 CHANGE 1 —
       moved off the LLF cell, which is now REJECTS, onto NOISE: a calibration build has no use for it,
       and the blackout count still shows as the third REJECTS figure. Written after NOISE above. */
    gpsCellFmt(GPS_ROW_NOISE, "raw %d,%d", (int)touchDiagRawX, (int)touchDiagRawY);
#endif
    /* v1.0.78-NeoGPS CHANGE 1 — poll rate row: observed Hz only */
    gpsCellFmt(GPS_ROW_HZ, "%lu Hz", (unsigned long)hzSnap);
    /* v1.3.5-NeoGPS-35 CHANGE 1 — ANTENNA cell removed. */

    /* Row colour bands → packed user_data for the draw-event callback.
           v1.0.21-NeoGPS CHANGE 3.
           HDOP:    0=no-fix/green (no highlight), 1=amber (≤GPS_MAX_HDOP_ODO),
                    2=red (>GPS_MAX_HDOP_ODO). Bands 0+1 from v1.0.20 collapsed:
                    green and no-fix both map to 0 (no row highlight needed).
           REJ STP: 0=clean, 1=amber (≥1 rejection), 2=red (≥5 rejections).
           REJ SAN: same thresholds as REJ STP.
           LLF intentionally not colour-coded — non-zero counts are expected
           in canopy-heavy stages and would produce constant false alarms.     */
    uint32_t hdopBand;
    if (h >= GPS_HDOP_NO_FIX || h <= (double)GPS_MAX_HDOP) hdopBand = 0; /* no highlight */
    else if (h <= (double)GPS_MAX_HDOP_ODO) hdopBand = 1;                /* amber */
    else hdopBand = 2;                                                   /* red */

    uint32_t rejBand = (rejSnap == 0) ? 0u : (rejSnap < 5u) ? 1u
                                                            : 2u;
    uint32_t sanBand = (sanSnap == 0) ? 0u : (sanSnap < 5u) ? 1u
                                                            : 2u;
    /* v1.1.0-M9N-35 CHANGE 1 — one row now, so it takes the worse of the two. Both used the same
       thresholds, so nothing is lost. The freed slot stays zero: AGC gets no band until real
       readings establish what a healthy value is. */
    if (sanBand > rejBand) rejBand = sanBand;
    sanBand = 0u;
    /* v1.0.10-M9N-35 CHANGE 1 — bands for the new fields: 0 none, 1 amber, 2 red */
    uint32_t fixBand = (fixTypeSnap == 3) ? 0u : (fixTypeSnap == 2) ? 1u : 2u;
    uint32_t haccBand = !accSnap ? 0u : (hAccSnap > 15.0) ? 2u : (hAccSnap > 5.0) ? 1u : 0u;
    uint32_t saccBand = !accSnap ? 0u : (sAccSnap > 5.0) ? 2u : (sAccSnap > 2.0) ? 1u : 0u;
    uint32_t cfgBand = (gpsCfgFails == 0) ? 0u : 1u;
    uint32_t rfBand = !rfSnap ? 0u : ((rfState & 3u) == 3u) ? 2u : (((rfState & 3u) == 2u || rfInd >= 128u) ? 1u : 0u);

    /* v1.2.1-NeoGPS-35 CHANGE 1 — repaint only when a row band actually changes.
       The unconditional invalidate forced a full 480x254 table redraw (~70 ms of
       18-bit SPI) every 100 ms tick, starving touch-scroll of frames. */
    uint32_t ud = GPS_UD_PACK8(hdopBand, rejBand, sanBand, fixBand, haccBand, saccBand, cfgBand, rfBand); /* v1.0.10-M9N-35 CHANGE 1 — was GPS_UD_PACK(hdopBand, rejBand, sanBand) */
    if (ud != gpsUdCache) {
      lv_obj_set_user_data(gpsTable, (void *)(uintptr_t)ud);
      lv_obj_invalidate(gpsTable);
      gpsUdCache = ud;
    }
  }

  /* Threshold-gated NVS odometer save. */
  /* v1.3.2-NeoGPS-35 CHANGE 2 — wrap-aware: after a TOTAL rollover (999.99 -> 0)
     o is below lastSavedOdo; add ODO_ROLLOVER_MI back. Was: o - lastSavedOdo. */
  double sinceSave = o - lastSavedOdo;
  if (sinceSave < 0.0) sinceSave += ODO_ROLL(); /* v1.0.26-M9N-35 BUG FIX 1 — was ODO_ROLLOVER_MI */
  if (sinceSave >= ODO_SAVE_INTERVAL_MI) {
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    double tripToSave      = rally.totalTrip;
    double intervalToSave  = rally.intervalTrip;  /* v1.0.84-NeoGPS CHANGE 1 */
    double avgSpdToSave    = rally.avgSpeed;       /* v1.0.86-NeoGPS CHANGE 1 */
    double maxSpdToSave    = rally.maxSpeed;       /* v1.0.86-NeoGPS CHANGE 1 */
    xSemaphoreGive(dataMutex);
    prefs.putDouble("odo",     tripToSave);
    prefs.putDouble("trip",    intervalToSave);    /* v1.0.84-NeoGPS CHANGE 1 — persist TRIP odo */
    prefs.putDouble("avg_spd", avgSpdToSave);      /* v1.0.86-NeoGPS CHANGE 1 — persist avg speed */
    prefs.putDouble("max_spd", maxSpdToSave);      /* v1.0.86-NeoGPS CHANGE 1 — persist max speed */
    /* Use mutex-fresh value; totalTrip is natively miles. */
    lastSavedOdo = tripToSave;
  }
}

// ========================
// ====== SPLASH SCREEN ===
// ========================

#define SPLASH_DURATION_MS 3500

// loon_argb8888: 109x37 pixels, ARGB8888 BGRA, stored in flash (PROGMEM)
// BG pixels fully transparent. Rendered from original SVG path at scale=0.1996.
// 16132 bytes in flash, zero DRAM cost.
/* v1.0.42-M9N-35 CHANGE 1 — pixel data in loon_argb8888.h (was 16134 lines here, one byte per line) */
#include "loon_argb8888.h"

static void splash_timer_cb(lv_timer_t *timer) {
  // v1.0.55-NeoGPS — always load scr_main. The v1.0.43 `if (!calValid)`
  // branch to scr_cal was removed with the calibration subsystem.
#ifdef ALTURA_GPX_LOGGER
  /* v1.0.56-M9N-35 CHANGE 4 — the splash is not used again: delete it (~0.7 KB) */
  lv_obj_t *sp = scr_splash;
  scr_splash = nullptr;
  if (ALTURA_ANIM_FADE_MS == 0) {
    lv_screen_load_anim(scr_main, ALTURA_ANIM_FADE, 0, 0, false);
    lv_obj_delete_async(sp);
  } else {
    lv_screen_load_anim(scr_main, ALTURA_ANIM_FADE, ALTURA_ANIM_FADE_MS, 0, true); /* LVGL deletes it when the fade ends */
  }
#else
  lv_screen_load_anim(scr_main, ALTURA_ANIM_FADE, ALTURA_ANIM_FADE_MS, 0, false);
#endif
}

void buildSplashUI() {
  scr_splash = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scr_splash, lv_color_hex(0xDDDDE8), 0);
  lv_obj_set_style_bg_opa(scr_splash, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scr_splash, LV_OBJ_FLAG_SCROLLABLE);
#ifdef ALTURA_ARGONAUT
  /* v1.0.15-M9N-35 CHANGE 1 — Argonaut Motor Club boot screen */
  lv_obj_set_style_bg_color(scr_splash, lv_color_hex(0x1A2636), 0);
  static const lv_image_dsc_t argo_dsc = {
    .header = {
      .cf = LV_COLOR_FORMAT_ARGB8888,
      .w = ARGONAUT_LOGO_W,
      .h = ARGONAUT_LOGO_H,
    },
    .data_size = ARGONAUT_LOGO_W * ARGONAUT_LOGO_H * 4,
    .data = argonaut_argb8888,
  };
  lv_obj_t *argo_img = lv_image_create(scr_splash);
  lv_image_set_src(argo_img, &argo_dsc);
  lv_obj_set_pos(argo_img, (480 - ARGONAUT_LOGO_W) / 2, 49);
  lv_obj_t *divider = lv_obj_create(scr_splash);
  lv_obj_set_size(divider, 426, 1);
  lv_obj_set_pos(divider, 27, 189);
  lv_obj_set_style_bg_color(divider, lv_color_hex(0xFFFFFF), 0);
  lv_obj_set_style_bg_opa(divider, LV_OPA_20, 0);
  lv_obj_set_style_border_width(divider, 0, 0);
  lv_obj_set_style_radius(divider, 0, 0);
  lv_obj_set_style_pad_all(divider, 0, 0);
  lv_obj_clear_flag(divider, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *lbl_sub = lv_label_create(scr_splash);
  lv_label_set_text(lbl_sub, "RALLY COMPUTER");
  lv_obj_set_style_text_font(lbl_sub, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lbl_sub, lv_color_hex(0xC9CFDA), 0);
  lv_obj_set_style_text_letter_space(lbl_sub, 5, 0);
  lv_obj_set_width(lbl_sub, 426);
  lv_obj_set_pos(lbl_sub, 27, 200);
  lv_obj_set_style_text_align(lbl_sub, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t *lbl_ver = lv_label_create(scr_splash);
  lv_label_set_text(lbl_ver, FIRMWARE_VERSION);
  lv_obj_set_style_text_font(lbl_ver, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lbl_ver, lv_color_hex(0x7F8A9C), 0);
  lv_obj_set_style_text_letter_space(lbl_ver, 2, 0);
  lv_obj_set_width(lbl_ver, 426);
  lv_obj_set_pos(lbl_ver, 27, 293);
  lv_obj_set_style_text_align(lbl_ver, LV_TEXT_ALIGN_CENTER, 0);
#else

  // ------------------------------------------------------------------
  // Loon silhouette — lv_img widget backed by PROGMEM RGB565 array.
  // loon_argb8888 lives entirely in flash: zero DRAM cost, no canvas needed.
  // lv_img_dsc_t is a small stack struct; LVGL reads pixel data via
  // pgm_read_byte() on AVR or direct flash access on ESP32 (flash is
  // memory-mapped, so PROGMEM on ESP32 is a no-op but keeps the intent clear).
  // LV_USE_CANVAS is not required for this approach.
  // ------------------------------------------------------------------
  static const lv_img_dsc_t loon_dsc = {
    .header = {
      .cf = LV_COLOR_FORMAT_ARGB8888,
      .w = 109,
      .h = 37,
    },
    .data_size = 109 * 37 * 4,
    .data = loon_argb8888,
  };
  lv_obj_t *loon_img = lv_img_create(scr_splash);
  lv_img_set_src(loon_img, &loon_dsc);
  lv_image_set_pivot(loon_img, 0, 0); /* v1.1.0-NeoGPS-35 CHANGE 1 */ /* scale about top-left */
  lv_image_set_scale(loon_img, 384); /* v1.1.0-NeoGPS-35 CHANGE 1 */ /* 109x37 → 164x56 (1.5x) from the same PROGMEM bitmap */
  lv_obj_set_pos(loon_img, 311, 124); /* v1.1.0-NeoGPS-35 CHANGE 1 */

  // ------------------------------------------------------------------
  // Wordmark: ".altura" — Montserrat 48 (closest to SVG 52px)
  // SVG baseline y=130 → LVGL top y ≈ 82
  // ------------------------------------------------------------------
  lv_obj_t *lbl_wordmark = lv_label_create(scr_splash);
  lv_label_set_text(lbl_wordmark, ".altura");
  lv_obj_set_style_text_font(lbl_wordmark, &montserrat_64, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lbl_wordmark, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_letter_space(lbl_wordmark, -1, 0);
  lv_obj_set_pos(lbl_wordmark, 27, 109); /* v1.1.0-NeoGPS-35 CHANGE 1 */

  // ------------------------------------------------------------------
  // Divider — x=18, y=142, w=284, h=1, ~20% opacity
  // ------------------------------------------------------------------
  lv_obj_t *divider = lv_obj_create(scr_splash);
  lv_obj_set_size(divider, 426, 1); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(divider, 27, 189); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_bg_color(divider, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divider, LV_OPA_20, 0);
  lv_obj_set_style_border_width(divider, 0, 0);
  lv_obj_set_style_pad_all(divider, 0, 0);
  lv_obj_clear_flag(divider, LV_OBJ_FLAG_SCROLLABLE);

  // ------------------------------------------------------------------
  // Subtitle: "RALLY COMPUTER" — Montserrat 12, centred, letter-spaced
  // ------------------------------------------------------------------
  lv_obj_t *lbl_sub = lv_label_create(scr_splash);
  lv_label_set_text(lbl_sub, "RALLY COMPUTER");
  lv_obj_set_style_text_font(lbl_sub, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_color(lbl_sub, lv_color_hex(0x555577), 0);
  lv_obj_set_style_text_letter_space(lbl_sub, 5, 0);
  lv_obj_set_width(lbl_sub, 426); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(lbl_sub, 27, 200); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_align(lbl_sub, LV_TEXT_ALIGN_CENTER, 0);

  // ------------------------------------------------------------------
  // Version — Montserrat 8, centred
  // (LV_FONT_MONTSERRAT_8 must be 1 in lv_conf.h)
  // ------------------------------------------------------------------
  lv_obj_t *lbl_ver = lv_label_create(scr_splash);
  lv_label_set_text(lbl_ver, FIRMWARE_VERSION);
  lv_obj_set_style_text_font(lbl_ver, &lv_font_montserrat_16, 0); /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* v1.2.0-NeoGPS-35 CHANGE 1 */ /* was 8 */
  lv_obj_set_style_text_color(lbl_ver, lv_color_hex(0x8A8A8A), 0);
  lv_obj_set_style_text_letter_space(lbl_ver, 2, 0);
  lv_obj_set_width(lbl_ver, 426); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_pos(lbl_ver, 27, 293); /* v1.1.0-NeoGPS-35 CHANGE 1 */
  lv_obj_set_style_text_align(lbl_ver, LV_TEXT_ALIGN_CENTER, 0);
#endif

  // ------------------------------------------------------------------
  // One-shot timer → fade to scr_main after SPLASH_DURATION_MS
  // ------------------------------------------------------------------
  lv_timer_t *splash_timer = lv_timer_create(splash_timer_cb, SPLASH_DURATION_MS, NULL);
  lv_timer_set_repeat_count(splash_timer, 1);
}


// =====================
// ====== GPS TASK ====
// =====================
// GPS accumulation logic — NeoGPS implementation (v1.0.0-NeoGPS CHANGE 1).
// Functionally identical to the TinyGPSPlus implementation in v1.0.4-aw.
// All rally logic (speed gate, sanity gate, first-fix, haversine accumulation,
// anchor advance, GPS_MAX_STEP_M spike cap) is preserved 1:1.
//
// Source logic (gpsHandler in gps.ino) as implemented here:
//
//   SANITY GATE  — abs(fix.speed_kph() - speed) < 200.0
//     Rejects fixes where speed changed > 200 km/h since last accepted fix.
//     Implemented as: fabsf(currentSpeedKmh - prevSpeedKmh) < GPS_SPEED_SANITY_KMPH
//     prevSpeedKmh is a task-private static, initialised to 0.0.
//     On failure: rally.sanityRejections incremented (CHANGE 4).
//
//   LOCATION VALID — fix.valid.location
//     NeoGPS sets this only when the coordinate parses cleanly from a
//     checksum-valid sentence. No sentinel-coordinate leak path exists.
//
//   FIRST FIX — source: if(firstFix == true) { ... firstFix = false; }
//     Implemented via gpsHasFix: first valid fix sets anchor, no accumulation.
//
//   SPEED GATE — fix.speed_kph() > GPS_MIN_SPEED_KMH (3.0)
//
//   ACCUMULATION — haversineM() returns metres (same formula as
//     TinyGPSPlus::distanceBetween; Earth radius 6372795.0 m, double precision).
//     rally.intervalTrip += d  (source: partDist)
//     rally.totalTrip    += d  (source: totalDist)
//     Guarded by GPS_MAX_STEP_M (30.0 m). On rejection: rally.rejectedSteps
//     incremented (CHANGE 4).
//
//   ANCHOR UPDATE — unconditional on every valid location fix.
//
//   SPEED WRITE — fix.speed_mph() → rally.currentSpeed (mph).
//     When speed gate fails: rally.currentSpeed = 0.0.
//
//   NeoGPS drain loop replaces TinyGPSPlus byte-by-byte encode():
//     while (gps.available(GNSS)) processes complete sentence-sets only.
//     Each iteration yields one coherent fix where location, speed, hdop,
//     and time all belong to the same epoch (NMEAGPS_ACCUMULATE_FIX).
//
// Thread safety: all shared rally.* writes under dataMutex (single section).
// prevSpeedKmh is task-private — no mutex required.
// gps and fix are file-scope statics accessed only by gpsTask() (Core 0).

// v1.0.8-NeoGPS CHANGE 1: haversineM() removed — replaced by
// NeoGPS::Location_t::DistanceMiles() at the call site in gpsTask().

#ifdef ALTURA_SPEED_LINK
/* v1.3.0-NeoGPS-35 CHANGE 1 — send one $ASPD line to the 4.3" driver display.
   Format: $ASPD,<mph 000.0-999.9>,<fix 0|1>*<XOR checksum hex>\r\n
   Integer tenths (no float printf). An 18-byte line fits the 128-byte UART
   hardware FIFO, so the call does not block at 10 Hz. */
static void speedLinkSend(double mph, bool fix) {
  /* v1.0.11-M9N-35 CHANGE 3 — speed in the selected unit plus a unit letter:
     $ASPD,<spd>,<fix>,<M|K>*HH (was $ASPD,<mph>,<fix>*HH). */
  double spd = mph * SPD_FAC();
  if (!fix || !(spd > 0.0)) spd = 0.0;
  if (spd > 999.9) spd = 999.9;
  uint32_t tenths = (uint32_t)(spd * 10.0 + 0.5);
  char line[32];
  int n = snprintf(line, sizeof(line), "$ASPD,%03lu.%01lu,%d,%c*",
                   (unsigned long)(tenths / 10u), (unsigned long)(tenths % 10u), fix ? 1 : 0, cfgSpdUnit ? 'K' : 'M');
  if (n <= 0 || n > (int)sizeof(line) - 5) return;
  uint8_t cs = 0;
  for (int i = 1; i < n - 1; i++) cs ^= (uint8_t)line[i]; /* between '$' and '*' */
  n += snprintf(line + n, sizeof(line) - (size_t)n, "%02X\r\n", cs);
  LINK_WRITE(line, n); /* v1.0.49-M9N-35 CHANGE 3 — was Serial.write() */
}

/* v1.3.11-NeoGPS-35 CHANGE 1 — send one $ADST line (running distance, metres)
   to the 4.3": $ADST,<metres>*<XOR checksum hex>\r\n. Called right after
   speedLinkSend(); gpsTask only. */
static void distLinkSend() {
  uint32_t metres = (uint32_t)(linkDistMi * 1609.344 + 0.5);
  char line[32];
  int n = snprintf(line, sizeof(line), "$ADST,%lu*", (unsigned long)metres);
  if (n <= 0 || n > (int)sizeof(line) - 5) return;
  uint8_t cs = 0;
  for (int i = 1; i < n - 1; i++) cs ^= (uint8_t)line[i]; /* between '$' and '*' */
  n += snprintf(line + n, sizeof(line) - (size_t)n, "%02X\r\n", cs);
  LINK_WRITE(line, n); /* v1.0.49-M9N-35 CHANGE 3 — was Serial.write() */
}

/* v1.0.9-M9N-35 CHANGE 1 — send one $AHDG line (heading of motion) to the 4.3":
   $AHDG,<ddd.dd>,<v>*<XOR checksum hex>\r\n. Called right after
   distLinkSend(); gpsTask only. v = 1 only when the location is valid and the
   car is moving (above the GPS_MIN_SPEED_MPH gate). */
static void headLinkSend(double deg, bool valid) {
  if (!valid || deg < 0.0 || deg >= 360.0) deg = 0.0;
  uint32_t hund = (uint32_t)(deg * 100.0 + 0.5);
  if (hund >= 36000u) hund = 0;
  char line[32];
  int n = snprintf(line, sizeof(line), "$AHDG,%03lu.%02lu,%d*",
                   (unsigned long)(hund / 100u), (unsigned long)(hund % 100u), valid ? 1 : 0);
  if (n <= 0 || n > (int)sizeof(line) - 5) return;
  uint8_t cs = 0;
  for (int i = 1; i < n - 1; i++) cs ^= (uint8_t)line[i]; /* between '$' and '*' */
  n += snprintf(line + n, sizeof(line) - (size_t)n, "%02X\r\n", cs);
  LINK_WRITE(line, n); /* v1.0.49-M9N-35 CHANGE 3 — was Serial.write() */
}

/* v1.5.4-35-M9N CHANGE 2 — one "$ADAT,YYYYMMDD*HH" a second: the receiver's UTC date, so the 4.3"
   can date its own USAGE ledger. That unit has no receiver, and until now the link carried speed,
   distance, heading and button presses but no date, which is why its USAGE screen had no "Tracking
   since" or "Battery age" row.
   Once a second, not once an epoch: the date changes once a day, and the four sentences above
   already put about 1.8 kB/s on a 115200 wire (roughly 16 % of it) at 25 Hz. 17 bytes a second more
   is nothing, and nothing on the 4.3" side waits on it.
   Fields are fixed-width so the 4.3" can reject a short line outright. Read without the mutex, as
   speedLinkSend() reads rally.currentSpeed: gpsTask is the only writer of these and the only caller
   of this. */
static void dateLinkSend(uint32_t nowMs) {
  static uint32_t lastMs = 0;
  if (!rally.dateValid) return;
  if (lastMs != 0 && (uint32_t)(nowMs - lastMs) < 1000u) return; /* wrap-safe at 49 days */
  lastMs = nowMs;
  char line[32];
  int n = snprintf(line, sizeof(line), "$ADAT,%04u%02u%02u*",
                   (unsigned)(2000u + (unsigned)rally.gpsYear), (unsigned)rally.gpsMonth, (unsigned)rally.gpsDay);
  if (n <= 0 || n > (int)sizeof(line) - 5) return;
  uint8_t cs = 0;
  for (int i = 1; i < n - 1; i++) cs ^= (uint8_t)line[i]; /* between '$' and '*' */
  n += snprintf(line + n, sizeof(line) - (size_t)n, "%02X\r\n", cs);
  LINK_WRITE(line, n);
}
#endif

/* v1.3.5-NeoGPS-35 CHANGE 1 — ubxSniff() and GnssSniffStream removed (ANTENNA row). */

void gpsTask(void *arg) {
  esp_task_wdt_add(NULL);

  /* Last accepted speed (mph) — sanity gate reference. */
  static float prevSpeedMph = 0.0f;
  /* v1.0.18-M9N-35 BUG FIX 1 — false until a fix has set prevSpeedMph since boot / the last
     blackout / the last data stall; the first fix then seeds it (see below). */
  static bool speedRefValid = false;
  /* v1.0.20-M9N-35 BUG FIX 1 — sanity rejections in a row; at GPS_SANITY_RESEED_RUN the reference
     speed is dropped and the next fix re-seeds it. */
#define GPS_SANITY_RESEED_RUN 5u
  static uint8_t sanityRejRun = 0;

  /* Guards accumulation on blackout recovery — first post-blackout fix resets anchor only. */
  static bool lastLocOK = false;
  /* v1.0.27-M9N-35 CHANGE 2 — CATCH-UP state: cuArmed while a lost fix may be caught up;
     cuLoc / cuLostMs / cuLostMph = last anchor, its time and speed;
     cuHaveRegain once the first fix after the loss is taken (cuRegain*);
     cuGood counts the confirming fixes after it. */
  static bool cuArmed = false, cuHaveRegain = false;
  static NeoGPS::Location_t cuLoc, cuRegainLoc;
  static uint32_t cuLostMs = 0, cuRegainMs = 0;
  static float cuLostMph = 0.0f, cuRegainMph = 0.0f;
  static uint8_t cuGood = 0;

  /* v1.0.81-NeoGPS BUG FIX 1 — inter-fix delta anchor for movingTimeMs.
       Seeded to millis() in the first-fix block so the first accumulation
       tick has a correct one-interval delta rather than the full boot time. */
  static uint32_t lastFixMs = 0;

  /* v1.0.77-NeoGPS CHANGE 1 — observed Hz measurement.
       fixCount: complete sentence-sets received since hzWindowStart.
       hzWindowStart: millis() timestamp of the current 1-second window.
       On window expiry, rally.observedHz = fixCount, fixCount reset to 0,
       hzWindowStart advanced by 1000 ms (not rebased to millis(), so drift
       does not accumulate over successive windows). */
  static uint32_t fixCount = 0;
  static uint32_t hzWindowStart = 0;

  /* v1.2.3-NeoGPS-35 BUG FIX 2 — speed (mph) of the previous accepted fix for
       the two-consecutive-fix max-speed rule. -1 = no previous fix in the pair. */
  static float maxCandPrevMph = -1.0f;
  static float maxCandPrev2Mph = -1.0f; /* v1.0.0-M9N-35 CHANGE 1 — speed of the fix before that (three-fix rule at 25 Hz) */

  /* v1.2.3-NeoGPS-35 BUG FIX 3 — true while fixes have no valid location, so
       LLF counts each blackout once instead of every invalid tick. */
  static bool inBlackout = false;

  /* v1.0.3-M9N-35 BUG FIX 2 — GPS data stall detection.
       lastSetMs: millis() of the last epoch received.
       gpsSeen: at least one epoch has been received since boot.
       gpsStalled: the stall block has run for the current gap (runs once). */
  static uint32_t lastSetMs = 0;
  static bool gpsSeen = false;
  static bool gpsStalled = false;

  while (true) {
    esp_task_wdt_reset();
    altWdtFedGps = millis(); /* v1.0.70-M9N-35 CHANGE 1 */

    /* Drain UART — returns true only when a complete RMC+GGA set is ready. */
    //
    while (ubxPoll()) { /* v1.0.0-M9N-35 CHANGE 1 — one complete UBX epoch (NAV-EOE seen); was gps.available(GNSS) / gps.read() */

      ubxFillFix();
      lastSetMs = millis(); /* v1.0.3-M9N-35 BUG FIX 2 — an epoch arrived */
#ifdef ALTURA_GPX_LOGGER
      /* v1.0.49-M9N-35 CHANGE 1 — every epoch to the acceleration timer, GNSS time of week as the clock */
      /* v1.0.64-M9N-35 CHANGE 7 — a few km/h with a large sAcc is multipath at a standstill, not a creep:
         the timer sees 0 so it cannot arm and launch on garage noise (the run would be discarded anyway). */
      float accSpd = fix.valid.speed ? fix.speed_kph() : 0.0f;
      {
        float sa = rally.accValid ? (float)(ubxSAccMph * 1.609344) : -1.0f;
        if (accSpd < 5.0f && sa > 0.0f && accSpd < 3.0f * sa) accSpd = 0.0f;
      }
      gpxAccelFeed(ubxItow, accSpd,
                   fix.valid.location && fix.valid.speed && fix.satellites >= 4 && ubxHdopValid && ubxHdop <= 4.0,
                   (float)rally.observedHz, fix.valid.altitude ? fix.altitude() : 0.0f, fix.valid.altitude,
                   (fix.valid.date && fix.valid.time) ? (uint16_t)(2000u + fix.dateTime.year) : 0, fix.dateTime.month, fix.dateTime.date,
                   fix.dateTime.hours, fix.dateTime.minutes, fix.dateTime.seconds, ubxNano);
#endif
      gpsSeen = true;
      gpsStalled = false;

      // ── NO-LOCATION PATH ─────────────────────────────────────────
      //
      // When fix.valid.location is false (e.g. a time-only fix, or
      // a sentence-set that arrived before the first position lock),
      // update display-only fields under mutex then skip accumulation.
      // Mirrors ciprian.ino: the inner if(gps.location.isUpdated())
      // block was simply not entered on ticks without a position update.
      //
      if (!fix.valid.location) {
        xSemaphoreTake(dataMutex, portMAX_DELAY);
        rally.currentSpeed = 0.0; /* v1.0.3-M9N-35 BUG FIX 1 — no position: the readout shows 0, as the link already sends */
        if (ubxHdopValid) { /* v1.0.0-M9N-35 CHANGE 1 — NAV-DOP hDOP (was fix.valid.hdop / fix.hdop / 1000.0) */
          rally.hdop = ubxHdop;
        }
        if (fix.valid.satellites) {
          rally.satellites = (int32_t)fix.satellites;
        }
        if (fix.valid.altitude) {
          rally.altMeters = (double)fix.altitude();
        }
        if (fix.valid.time) {
          rally.gpsHour = fix.dateTime.hours;
          rally.gpsMinute = fix.dateTime.minutes;
          rally.gpsSecond = fix.dateTime.seconds;
          rally.timeValid = true;
        }
        /* v1.0.10-M9N-35 CHANGE 1 — GPS LIVE DATA extended fields: no usable location */
        rally.fixType = ubxFixType;
        rally.diffSoln = ubxDiffSoln; rally.sbasSys = ubxSbasSys; /* v1.1.8-M9N-35 CHANGE 4 */
        rally.accValid = false;
        rally.headingValid = false;
        if (fix.valid.date) { rally.gpsDay = fix.dateTime.date; rally.gpsMonth = fix.dateTime.month; rally.gpsYear = fix.dateTime.year; rally.dateValid = true; }
        if (ubxSatOk) { rally.satGps = ubxSatGps; rally.satGal = ubxSatGal; rally.satBds = ubxSatBds; rally.satGlo = ubxSatGlo; rally.satOth = ubxSatOth; /* v1.1.38-35-M9N CHANGE 4 */ rally.satCountValid = true; }
        if (ubxRfOk) { rally.rfJamState = ubxRfState; rally.rfJamInd = ubxRfInd;
                       rally.rfNoise = ubxRfNoise; rally.rfAgc = ubxRfAgc; /* v1.1.0-M9N-35 CHANGE 1 */
                       rally.rfValid = true; }
        rally.locValid = false;
        if (cuCancelReq) { cuCancelReq = false; cuArmed = false; cuHaveRegain = false; } /* v1.0.27-M9N-35 CHANGE 2 */
        if (cfgLostFix && lastLocOK && !cuArmed) { /* v1.0.27-M9N-35 CHANGE 2 — CATCH-UP: keep the last anchor */
          cuArmed = true;
          cuLoc = gpsLastLoc;
          cuLostMs = lastFixMs;
          cuLostMph = prevSpeedMph;
        }
        cuHaveRegain = false; /* lost again before the confirmation: wait for the next regain */
        /* Clear lastLocOK — next valid fix re-establishes anchor without stale accumulation. */
        lastLocOK = false;
        speedRefValid = false; /* v1.0.18-M9N-35 BUG FIX 1 — the next located fix re-seeds the sanity reference */
        /* Count blackout/invalid-location events — displayed as LLF on scr_gps.
           v1.2.3-NeoGPS-35 BUG FIX 3 — counted once per blackout (valid → invalid
           transition), not once per invalid tick. */
        if (!inBlackout) {
          rally.lastLocFalse++;
          inBlackout = true;
        }
        xSemaphoreGive(dataMutex);
        maxCandPrevMph = -1.0f; maxCandPrev2Mph = -1.0f; /* v1.0.0-M9N-35 CHANGE 1 — both; v1.2.3-NeoGPS-35 BUG FIX 2 — blackout breaks the consecutive-fix pair */
#ifdef ALTURA_SPEED_LINK
        speedLinkSend(0.0, false); /* v1.3.0-NeoGPS-35 CHANGE 1 — no location: $ASPD,000.0,0 */
        distLinkSend();            /* v1.3.11-NeoGPS-35 CHANGE 1 — distance unchanged during the blackout */
        headLinkSend(0.0, false);  /* v1.0.9-M9N-35 CHANGE 1 — no location: $AHDG,000.00,0 */
        btnLinkSend();             /* v1.0.11-M9N-35 CHANGE 8 — $ABTN press count */
        dateLinkSend(millis()); /* v1.5.4-35-M9N CHANGE 2 — at most one a second */
#endif
        fixCount++; /* v1.0.77-NeoGPS CHANGE 1 — count sentence-set for observed Hz */
        gpsNew = true; /* v1.0.2-M9N-35 CHANGE 1 — update on arrival (no-location path) */
        continue; /* next sentence-set — skip all accumulation */
      }

      inBlackout = false; /* v1.2.3-NeoGPS-35 BUG FIX 3 — valid location ends the blackout event */

      // ── SANITY GATE ───────────────────────────────────────────────
      //
      // Source (gpsHandler): if (abs(fix.speed_kph() - speed) < 200.0)
      // v1.0.9-NeoGPS CHANGE 1: converted to mph for unit consistency
      // with the native miles pipeline. fix.speed_mph() replaces
      // fix.speed_kph(); GPS_SPEED_SANITY_MPH (124 mph) replaces
      // GPS_SPEED_SANITY_KMPH (200 km/h) — equivalent threshold.
      //
      // On failure: rally.sanityRejections incremented inside mutex
      // (CHANGE 4) and prevSpeedMph left unchanged — a rejected spike
      // does not corrupt the reference value.
      //
      float currentSpeedMph = fix.speed_mph();
      /* v1.0.18-M9N-35 BUG FIX 1 — first located fix with a speed since boot / blackout / stall:
         take its speed as the reference instead of testing it against a stale
         one (was: always tested against prevSpeedMph, 0 at boot). */
      /* v1.1.34-M9N-35 CHANGE 1 — is this fix's speed believable on its own, before it is
         compared with anything? Both the seeding below and the gate require it, so neither an
         impossible speed nor one the receiver distrusts can become the reference. NaN fails the
         comparison, so a NaN speed is untrusted too. fix.valid.location is true here (the
         no-location path continues earlier); the test is kept so sAcc is only consulted when it
         belongs to this fix. */
      const bool spdTrust = (currentSpeedMph <= GPS_MAX_SPEED_MPH) &&
                            (!fix.valid.location || ubxSAccMph <= (double)GPS_MAX_SACC_MPH);

      if (!speedRefValid && fix.valid.speed && spdTrust) { /* v1.1.34-M9N-35 CHANGE 1 — spdTrust added:
                                                              v1.1.33 would seed the reference from a
                                                              spike, so a reseed could land on one. */
        sanityRejRun = 0; /* v1.0.20-M9N-35 BUG FIX 1 — a new reference starts a new run */
        prevSpeedMph = currentSpeedMph;
        speedRefValid = true;
      }

      if (spdTrust && fabsf(currentSpeedMph - prevSpeedMph) < GPS_SPEED_SANITY_MPH) { /* v1.1.34-M9N-35 CHANGE 1 — spdTrust && added */

        xSemaphoreTake(dataMutex, portMAX_DELAY);
        /* v1.1.29-M9N-35 BUG FIX 1 — this fix's hDOP before the gates below read it. The odometer step
           gate and the catch-up confirm gate both test rally.hdop, which was only updated further down,
           after the step had been decided: each step was judged on the previous fix's hDOP, so the first
           good fix after a poor patch was dropped and the first poor one after a good patch was counted.
           The later assignment is kept; it now writes the same value. */
        if (ubxHdopValid) rally.hdop = ubxHdop;

        /* fix.valid.location is always true here — confirmed above.
                   Inner check retained verbatim from ciprian.ino for structural
                   parity and readability. */
        if (fix.valid.location) {

          // ── FIRST FIX ─────────────────────────────────────────
          //
          // Source: if(firstFix == true) { lastLoc = fix.location;
          //             firstFix = false; return; }
          // Unchanged from ciprian.ino.
          //
          if (!gpsHasFix) {

            gpsLastLoc = fix.location;
            gpsHasFix = true;
            rally.currentSpeed = 0.0;
            maxCandPrevMph = -1.0f; maxCandPrev2Mph = -1.0f; /* v1.0.0-M9N-35 CHANGE 1 — both; v1.2.3-NeoGPS-35 BUG FIX 2 — new anchor starts a new consecutive-fix pair */
            /* v1.0.81-NeoGPS BUG FIX 1 — seed lastFixMs so the first
                           accumulation tick computes a correct one-interval delta.
                           avgSpeedStartMs / avgSpeedTimerStarted removed (wall-clock
                           denominator replaced by movingTimeMs accumulator). */
            lastFixMs = millis();
          } else {

            // ── SPEED GATE ────────────────────────────────────
            //
            // Source: fix.speed_kph() > MINIMUM_SPEED (3 km/h)
            //         && lastLocOK && firstFix == false
            // v1.0.1-NeoGPS CHANGE 1: lastLocOK added.
            // v1.0.9-NeoGPS CHANGE 1: converted to mph —
            //   currentSpeedMph > GPS_MIN_SPEED_MPH (1.864 mph).
            //
            const bool reAnchor = !lastLocOK; /* v1.0.27-M9N-35 CHANGE 2 — first accepted fix after a loss */
            /* v1.1.7-M9N-35 BUG FIX 2 — read the HOLD flag once per fix. v1.1.6 read it at three
               points in this block; a tap landing between two of them could count a step into
               distance but not into moving time, or the reverse. One fix interval is numerically
               nothing, but keeping those two in step is the whole point of v1.1.6 CHANGE 3. */
            const bool held = holdDisplay;
            /* v1.2.0-35-M9N CHANGE 3 — StageTrigger AutoStart, observed at the odometer's own
               motion gate. Read-only with respect to the odometer: nothing below is altered.

               Deliberately WITHOUT the rally.hdop term the distance gate carries. HDOP measures
               position geometry, which a stopwatch does not use, and failing it costs the
               odometer one 40 ms step but would cost the stopwatch the whole start — under tree
               cover at a forest stage start the clock would simply never begin, with nothing on
               screen to say why. Speed comes from Doppler and stays good when geometry is poor,
               and it already has a quality gate of its own: this block only runs when spdTrust
               held, i.e. sAcc <= GPS_MAX_SACC_MPH.

               stSeenStopped is the armed-while-already-moving guard. Arming during a transit
               would otherwise start the clock on the very next epoch, and with taps ignored in
               ARMED the only way out would be to hold out and back in while stopped. Requiring
               one sub-threshold epoch since arming makes ARMED mean genuinely waiting.

               This is the only place gpsTask writes stMode, and only for ARMED -> RUNNING. The
               v1.2.0 note at the declarations argued that made contention impossible, because the
               UI never writes stMode while ARMED. That holds for a tap, which ARMED ignores, but
               NOT for the 2 s hold: clock_pill_hold_cb() exits from any state, ARMED included. The
               write below is therefore made under stMux — see v1.5.4 BUG FIX 2. Do not drop that
               critical section. No lv_* call is made from here. */
            {
              const bool stGate = lastLocOK && (currentSpeedMph > (double)cfgMinSpdMph);
#if defined(ALTURA_GPX_LOGGER) && !defined(ALTURA_SIM)
              /* v1.5.5-35-M9N CHANGE 1 — the same gate, handed to the logger every epoch it is
                 evaluated, so the GPX file records the instant the car first passed it after
                 standing (gpx_marks.h). It is this epoch's fix the logger stamps it with:
                 gpxLoggerFix() is called further down this same pass. Sets a flag, nothing else.
                 Not in the simulator build, where the route task feeds the logger and makes this
                 call itself — two tasks must not both drive the one gate history. */
              gpxLoggerGate(stGate);
#endif
              /* v1.5.4-35-M9N BUG FIX 2 — read and write the mode word under stMux, so a 2 s hold
                 landing in this instant cannot be overwritten by the latch below. */
              portENTER_CRITICAL(&stMux);
              if (!stGate) {
                stSeenStopped = true;
              } else if (stMode == ST_ARMED && stSeenStopped) {
                stStartMs = millis();
                stMode = ST_RUNNING;
#if defined(ALTURA_GPX_LOGGER) && !defined(ALTURA_SIM)
                gpxLoggerSwStart(); /* v1.5.5-35-M9N CHANGE 1 — the stopwatch started on this fix; one volatile store, safe in here */
#endif
              }
              portEXIT_CRITICAL(&stMux);
            }
			if (lastLocOK && currentSpeedMph > (double)cfgMinSpdMph && rally.hdop < (double)GPS_MAX_HDOP_ODO) { /* v1.0.27-M9N-35 CHANGE 1 — was GPS_MIN_SPEED_MPH. v1.0.92-M9N-35 CHANGE 6 — rally.hdop here is the PREVIOUS epoch's: this epoch's NAV-DOP is written below, after the accumulation block. 40 ms stale at 25 Hz, which is why it is left as it is. */
              // ── DISTANCE ACCUMULATION ────────────────────
              //
              // v1.0.8-NeoGPS CHANGE 1: NeoGPS Location_t::DistanceMiles()
              //   replaces haversineM(). Operates on native NeoGPS integer-
              //   scaled coordinates — no float conversion round-trip.
              //   Returns miles; d is now natively in miles.
              //
              double d = fix.location.DistanceMiles(gpsLastLoc);

              // ── SPIKE CAP — GPS_MAX_STEP_MI ───────────────
              //
              // Hard cap on DistanceMiles() per tick (miles).
              // See GPS_MAX_STEP_MI define for full rationale.
              // On rejection: rally.rejectedSteps incremented
              // (CHANGE 3). Anchor still advances below so a
              // corrupt coordinate is not carried forward.
              //
              if (d <= (double)GPS_MAX_STEP_MI) {
                /* v1.1.6-M9N-35 CHANGE 2 — HOLD stops the odometer, it does not bank it. The step is
                   discarded, not deferred: miles driven while held are gone for good, which is the
                   point when backing up to a missed junction. The anchor advances below either way
                   (it always has), so the fix after RES measures one interval and not the whole
                   held leg — without that the first step back would be dumped in whole or struck
                   out by the GPS_MAX_STEP_MI cap. rejectedSteps is left outside this guard: a spike
                   is a data-quality fact and stays countable while held. */
                if (!held) { /* v1.1.7-M9N-35 BUG FIX 2 — was holdDisplay */
                  rally.intervalTrip += d; /* source: partDist  */
                  rally.totalTrip += d;    /* source: totalDist */
                  linkDistMi += d;         /* v1.3.11-NeoGPS-35 CHANGE 1 — same step, for the 4.3" Recce distance */
                  /* v1.3.2-NeoGPS-35 CHANGE 2 — RaliTripp-style rollover: 999.99 -> 0.00. */
                  const double roll = ODO_ROLL(); /* v1.0.26-M9N-35 BUG FIX 1 — was ODO_ROLLOVER_MI (1000 mi in KM too) */
                  if (rally.intervalTrip >= roll) rally.intervalTrip -= roll;
                  if (rally.totalTrip >= roll) {
                    rally.totalTrip -= roll;
                    rally.avgDistBase -= roll; /* keeps AVG = (totalTrip - avgDistBase) / movingHours continuous */
                  }
                }
              } else {
                /* Spike cap fired — count rejection. */
                rally.rejectedSteps++;
              }

              /* Write display speed. */
              rally.currentSpeed = (double)currentSpeedMph;

              /* v1.0.10-NeoGPS CHANGE 3 — update session max speed
                 v1.2.3-NeoGPS-35 BUG FIX 2 — max only rises to a speed held across two
                 consecutive accepted fixes: candidate = min(this fix, previous fix).
                 A single-fix glitch cannot set it. */
              /* v1.0.0-M9N-35 CHANGE 1 — three consecutive accepted fixes (was two):
                 candidate = min(this, previous, the one before). */
              if (maxCandPrevMph >= 0.0f && maxCandPrev2Mph >= 0.0f) {
                float sustainedMph = (currentSpeedMph < maxCandPrevMph) ? currentSpeedMph : maxCandPrevMph;
                if (maxCandPrev2Mph < sustainedMph) sustainedMph = maxCandPrev2Mph;
                if ((double)sustainedMph > rally.maxSpeed) {
                  rally.maxSpeed = (double)sustainedMph;
                }
              }
              maxCandPrev2Mph = maxCandPrevMph;
              maxCandPrevMph = currentSpeedMph;

              /* v1.0.81-NeoGPS BUG FIX 1 — compute avg speed over moving time only.
                               dtMs: elapsed ms since last valid-location fix.
                               Accumulated into movingTimeMs only when speed gate passes.
                               avgSpeed = totalTrip (miles) ÷ movingTimeMs converted to hours.
                               Guard: movingTimeMs > 0 prevents divide-by-zero on first tick. */
              {
                uint32_t dtMs = millis() - lastFixMs;
                /* v1.1.6-M9N-35 CHANGE 3 — the AVG denominator freezes with the numerator. Held
                   time is not moving time: let dtMs accumulate while distance does not and AVG
                   decays for the length of the hold, reading low ever after. */
                if (!held) { /* v1.1.7-M9N-35 BUG FIX 2 — was holdDisplay */
                  rally.movingTimeMs += dtMs;
                  if (rally.movingTimeMs > 0) {
                    double movingHours = (double)rally.movingTimeMs / 3600000.0;
                    rally.avgSpeed = (rally.totalTrip - rally.avgDistBase) / movingHours; /* v1.2.3-NeoGPS-35 BUG FIX 1 — was rally.totalTrip / movingHours; avgDistBase is 0 except after an unusable avg_spd restore */
                  }
                } /* v1.1.6-M9N-35 CHANGE 3 */
              }

            } else {
              /* Speed below gate or blackout recovery — zero display speed. */
              rally.currentSpeed = 0.0;
              maxCandPrevMph = -1.0f; maxCandPrev2Mph = -1.0f; /* v1.0.0-M9N-35 CHANGE 1 — both; v1.2.3-NeoGPS-35 BUG FIX 2 — gate fail breaks the consecutive-fix pair */
            }

            /* Advance anchor unconditionally on every valid fix. */
            gpsLastLoc = fix.location;
            /* v1.0.81-NeoGPS BUG FIX 1 — update lastFixMs on every valid-location tick
                         (both gate-pass and gate-fail) so dtMs always spans one inter-fix interval. */
            lastFixMs = millis();
            /* Next tick eligible for accumulation. */
            lastLocOK = true;
            /* v1.0.27-M9N-35 CHANGE 2 — CATCH-UP: regain point, then CATCHUP_CONFIRM_FIXES good
               fixes, then add the straight-line distance anchor -> regain if
               the gap and distance are believable (else nothing: freeze). */
            if (cuCancelReq || !cfgLostFix) { cuCancelReq = false; cuArmed = false; cuHaveRegain = false; }
            if (cuArmed) {
              if (reAnchor || !cuHaveRegain) {
                cuRegainLoc = fix.location;
                cuRegainMs = millis();
                cuRegainMph = currentSpeedMph;
                cuGood = 0;
                cuHaveRegain = true;
              } else if (rally.hdop < (double)GPS_MAX_HDOP_ODO && ++cuGood >= CATCHUP_CONFIRM_FIXES) {
                cuArmed = false;
                cuHaveRegain = false;
                uint32_t gapMs = cuRegainMs - cuLostMs;
                double dc = cuRegainLoc.DistanceMiles(cuLoc);
                float vRef = cuLostMph;
                if (cuRegainMph > vRef) vRef = cuRegainMph;
                if (cfgMinSpdMph > vRef) vRef = cfgMinSpdMph;
                double dMax = (double)vRef * CATCHUP_SPEED_MARGIN * (double)gapMs / 3600000.0 + CATCHUP_SLACK_MI;
                /* v1.1.6-M9N-35 CHANGE 4 — and a catch-up may not hand back what the hold refused.
                   Lose and regain a fix mid-hold and this path would otherwise restore the whole
                   blackout leg in one step on RES. The arming state is cleared above regardless, so
                   the pending catch-up is spent rather than held over. */
                if (gapMs <= CATCHUP_MAX_GAP_MS && dc <= dMax && !held) { /* v1.1.7-M9N-35 BUG FIX 2 — was holdDisplay */
                  rally.intervalTrip += dc;
                  rally.totalTrip += dc;
                  linkDistMi += dc;
                  const double roll = ODO_ROLL();
                  if (rally.intervalTrip >= roll) rally.intervalTrip -= roll;
                  if (rally.totalTrip >= roll) {
                    rally.totalTrip -= roll;
                    rally.avgDistBase -= roll;
                  }
                  rally.movingTimeMs += gapMs; /* AVG: the gap counts as moving time with its distance */
                }
              }
            }
          }
        }

        // ── DISPLAY FIELDS ────────────────────────────────────────
        //
        // Not accumulation gates — written for ui_update() only.
        //
        // HDOP: fix.hdop is uint16_t scaled ×1000.
        //   CHANGE 3: pure double division — no float intermediate.
        //
        if (ubxHdopValid) { /* v1.0.0-M9N-35 CHANGE 1 — NAV-DOP hDOP (was fix.valid.hdop / fix.hdop / 1000.0) */
          rally.hdop = ubxHdop;
        }
        if (fix.valid.satellites) {
          rally.satellites = (int32_t)fix.satellites;
        }
        /* Altitude — display only. */
        if (fix.valid.altitude) {
          rally.altMeters = (double)fix.altitude();
        }

        if (fix.valid.time) {
          rally.gpsHour = fix.dateTime.hours;
          rally.gpsMinute = fix.dateTime.minutes;
          rally.gpsSecond = fix.dateTime.seconds;
          rally.timeValid = true;
        }

        rally.locValid = true;
        /* Lat/lon — display only. */
        rally.latitude = fix.latitude();
        rally.longitude = fix.longitude();
        /* v1.0.10-M9N-35 CHANGE 1 — GPS LIVE DATA extended fields (display only) */
        rally.fixType = ubxFixType;
        rally.diffSoln = ubxDiffSoln; rally.sbasSys = ubxSbasSys; /* v1.1.8-M9N-35 CHANGE 4 */
        rally.hAccM = ubxHAccM;
        rally.sAccMph = ubxSAccMph;
        rally.accValid = true;
        rally.headingDeg = ubxHeadDeg;
        rally.headingValid = (rally.currentSpeed > (double)GPS_MIN_SPEED_MPH);
        if (fix.valid.date) { rally.gpsDay = fix.dateTime.date; rally.gpsMonth = fix.dateTime.month; rally.gpsYear = fix.dateTime.year; rally.dateValid = true; }
        if (ubxSatOk) { rally.satGps = ubxSatGps; rally.satGal = ubxSatGal; rally.satBds = ubxSatBds; rally.satGlo = ubxSatGlo; rally.satOth = ubxSatOth; /* v1.1.38-35-M9N CHANGE 4 */ rally.satCountValid = true; }
        if (ubxRfOk) { rally.rfJamState = ubxRfState; rally.rfJamInd = ubxRfInd;
                       rally.rfNoise = ubxRfNoise; rally.rfAgc = ubxRfAgc; /* v1.1.0-M9N-35 CHANGE 1 */
                       rally.rfValid = true; }
#ifdef ALTURA_GPX_LOGGER
        double gpxTripMi = rally.intervalTrip, gpxTotalMi = rally.totalTrip; /* v1.0.48-M9N-35 CHANGE 1 — read under the mutex, logged after it */
#endif

        xSemaphoreGive(dataMutex);

#if defined(ALTURA_GPX_LOGGER) && !defined(ALTURA_SIM) /* v1.0.69-M9N-35 CHANGE 1 — in the sim the route task feeds the logger */
        { /* v1.0.48-M9N-35 CHANGE 1 — every accepted fix goes to the logger; it decides what becomes a track point */
          gpxLoggerFix(fix.latitudeL(), fix.longitudeL(), fix.valid.altitude ? fix.altitude() : 0.0f,
                       currentSpeedMph * 1.609344f, (float)ubxHeadDeg, (float)ubxHeadAccDeg /* v1.1.14-M9N-35 CHANGE 2 */, fix.satellites, ubxHdopValid ? (float)ubxHdop : 99.0f,
                       ubxFixType, ubxHdopValid ? (float)ubxVdop : 99.0f, ubxHdopValid ? (float)ubxPdop : 99.0f, /* v1.6.0-35-M9N GPX1.1-STD — fixType (0/2/3) + NAV-DOP vDOP/pDOP; vDOP/pDOP share hDOP's validity */
                       rally.accValid ? (float)(ubxSAccMph * 1.609344) : -1.0f, /* v1.0.64-M9N-35 CHANGE 1 — NAV-PVT sAcc, km/h */
                       (fix.valid.date && fix.valid.time) ? (uint16_t)(2000u + fix.dateTime.year) : 0, fix.dateTime.month, fix.dateTime.date,
                       fix.dateTime.hours, fix.dateTime.minutes, fix.dateTime.seconds, ubxNano,
                       gpxTripMi * 1.609344, gpxTotalMi * 1.609344, millis());
        }
#endif

        /* Update reference speed — only when sanity gate passes. */
        prevSpeedMph = currentSpeedMph;
        sanityRejRun = 0; /* v1.0.20-M9N-35 BUG FIX 1 — accepted fix ends the run of rejections */

      } else {
        /* CHANGE 3 — sanity gate fired; count rejection under mutex. */
        /* v1.1.35-M9N-35 CHANGE 1 — which of the two bounds fired. !spdTrust means this fix's own
           speed was impossible or its sAcc too poor to trust; otherwise the step from the accepted
           reference was too large. Counted apart so REJ SAN means the step test alone again, as the
           manual has always described it, and a canopy-heavy stage with poor sAcc no longer inflates
           it. Everything below is unchanged: the run counter, the reseed, the catch-up disarm and
           the max-speed candidate reset treat both kinds alike, because either kind means the fix
           was not usable. */
        xSemaphoreTake(dataMutex, portMAX_DELAY);
        if (!spdTrust) rally.speedBoundRejections++;
        else           rally.sanityRejections++;
        if (cuHaveRegain) { cuArmed = false; cuHaveRegain = false; } /* v1.0.27-M9N-35 CHANGE 2 — a rejection during the confirmation: no catch-up */
        xSemaphoreGive(dataMutex);
        /* v1.0.20-M9N-35 BUG FIX 1 — GPS_SANITY_RESEED_RUN rejections in a row: the reference is the
           wrong one. Drop it; the next fix re-seeds it and, with lastLocOK
           cleared, re-anchors the position without adding distance. */
        if (++sanityRejRun >= GPS_SANITY_RESEED_RUN) {
          sanityRejRun = 0;
          speedRefValid = false;
          lastLocOK = false;
        }
        maxCandPrevMph = -1.0f; maxCandPrev2Mph = -1.0f; /* v1.0.0-M9N-35 CHANGE 1 — both; v1.2.3-NeoGPS-35 BUG FIX 2 — rejected spike breaks the consecutive-fix pair */
        /* prevSpeedMph not updated — preserves reference against future spikes. */
        /* lastFixMs intentionally NOT updated here: when the next sanity-passing
           fix lands, dtMs (millis() - lastFixMs) must span the full elapsed time
           since the last accepted fix so that the contribution to movingTimeMs
           matches the distance increment (which is computed against gpsLastLoc,
           also not advanced on sanity-fail). Updating lastFixMs here would
           undercount movingTimeMs and bias avgSpeed upward — see v1.0.83-NeoGPS
           CHANGE 1 changelog for the regression analysis. */
      }

#ifdef ALTURA_SPEED_LINK
      /* v1.3.0-NeoGPS-35 CHANGE 1 — valid location: send the speed the main readout shows.
         gpsTask is the only writer of rally.currentSpeed / rally.locValid, so no mutex. */
      speedLinkSend(rally.currentSpeed, rally.locValid);
      distLinkSend(); /* v1.3.11-NeoGPS-35 CHANGE 1 — running distance for the 4.3" Recce mode */
      headLinkSend(ubxHeadDeg, rally.locValid && rally.currentSpeed > (double)GPS_MIN_SPEED_MPH); /* v1.0.9-M9N-35 CHANGE 1 */
      btnLinkSend(); /* v1.0.11-M9N-35 CHANGE 8 — $ABTN press count */
      dateLinkSend(millis()); /* v1.5.4-35-M9N CHANGE 2 — at most one a second */
#endif
      fixCount++; /* v1.0.77-NeoGPS CHANGE 1 — count sentence-set for observed Hz (valid-location path) */
      gpsNew = true; /* v1.0.2-M9N-35 CHANGE 1 — update on arrival (valid-location path) */

    } /* end while (ubxPoll()) — v1.0.0-M9N-35 CHANGE 1 */

    /* v1.0.3-M9N-35 BUG FIX 2 — no epoch for GPS_STALL_MS: clear the speed and
       fix state once, as a blackout would, so the readout, LEDs, GPS screen
       and clock stop showing stale values. Nothing is sent on the link (the
       4.3" shows NO SIGNAL from its own timeout). */
    if (gpsSeen && !gpsStalled && (uint32_t)(millis() - lastSetMs) >= GPS_STALL_MS) {
      gpsStalled = true;
      speedRefValid = false; /* v1.0.18-M9N-35 BUG FIX 1 — the next located fix re-seeds the sanity reference */
      xSemaphoreTake(dataMutex, portMAX_DELAY);
      rally.currentSpeed = 0.0;
      rally.locValid = false;
      rally.satellites = 0;
      rally.hdop = GPS_HDOP_NO_FIX_VALUE;
      rally.timeValid = false;
      rally.fixType = 0; rally.accValid = false; rally.headingValid = false; rally.dateValid = false; /* v1.0.10-M9N-35 CHANGE 1 — stalled: no fix type, accuracy, heading or date */
      if (!inBlackout) {
        rally.lastLocFalse++;
        inBlackout = true;
      }
      xSemaphoreGive(dataMutex);
      if (cuCancelReq) { cuCancelReq = false; cuArmed = false; cuHaveRegain = false; } /* v1.0.27-M9N-35 CHANGE 2 */
      if (cfgLostFix && lastLocOK && !cuArmed) { /* v1.0.27-M9N-35 CHANGE 2 — CATCH-UP: keep the last anchor */
        cuArmed = true;
        cuLoc = gpsLastLoc;
        cuLostMs = lastFixMs;
        cuLostMph = prevSpeedMph;
      }
      cuHaveRegain = false; /* lost again before the confirmation: wait for the next regain */
      lastLocOK = false;        /* next valid fix re-anchors without accumulating */
      maxCandPrevMph = -1.0f; maxCandPrev2Mph = -1.0f; /* stall breaks the consecutive-fix triple */
      gpsNew = true;            /* redraw now (v1.0.2 update on arrival) */
    }
    /* v1.0.91-M9N-35 CHANGE 1 — module reset recovery. A stall of GPS_RECOVER_MS means the module is silent or
       talking at the wrong rate: run the boot sequence again (probe three rates, set 115200, VALSETs) with the
       watchdog fed inside its waits. lastSetMs restarts the clock, so a module that stays silent is retried every
       GPS_RECOVER_MS; gpsStalled stays true until an epoch arrives, so nothing on the screen changes meanwhile.
       v1.1.36-M9N-35 BUG FIX 1 — "|| !gpsSeen" added. gpsStalled can only become true in the block above, which
       requires gpsSeen, and gpsSeen only becomes true when an epoch arrives. A module that has NEVER spoken
       therefore never armed the recovery: the one probe in setup() was the only one for the whole power cycle,
       and a receiver that boots a moment late, or a connector that seats on the second try, stayed dead until
       someone power-cycled the unit — with nothing on screen but CFG FAIL and no R count. Both flags track
       "the module talked", not "the module has a fix" (lastSetMs and gpsSeen are set together on every epoch,
       before the no-location path), so a receiver that is talking while it acquires keeps lastSetMs fresh and
       cannot trigger this. */
    if ((gpsStalled || !gpsSeen) && (uint32_t)(millis() - lastSetMs) >= GPS_RECOVER_MS) {
      gpsRecoverN++;
      Serial.printf("[GPS] no data for %lu s: probing and configuring the module again (%lu)\n", (unsigned long)((millis() - lastSetMs) / 1000u), (unsigned long)gpsRecoverN);
      gpsFeedWdt = true;
      GNSS.end(); gpsTxIdleHigh(); /* the port is open here, unlike at boot: close it so gpsConfigure() starts from the same state both times */
      gpsConfigure(false);
      gpsFeedWdt = false;
      ubxParserReset(); /* parser clean after the UART was re-opened */
      lastSetMs = millis();
    }

    /* v1.0.77-NeoGPS CHANGE 1 — 1-second observed Hz window.
         Evaluated once per outer loop iteration (after all available fixes are drained).
         hzWindowStart initialised to 0; millis() >= 1000 on first expiry fires correctly.
         Window advances by exactly 1000 ms to avoid drift over successive seconds. */
    {
      uint32_t now = (uint32_t)millis();
      if (now - hzWindowStart >= 1000u) {
        xSemaphoreTake(dataMutex, portMAX_DELAY);
        rally.observedHz = fixCount;
        xSemaphoreGive(dataMutex);
        fixCount = 0;
        hzWindowStart += 1000u;
        /* Bootstrap: if hzWindowStart is still 0 or badly stale (e.g. first run),
               anchor to current time so next window fires 1 second from now. */
        if (hzWindowStart == 0u || (now - hzWindowStart) >= 2000u) {
          hzWindowStart = now;
        }
      }
    }

    /* 1 ms yield — matches source (Task_Data in esp32_tripmeter_cyd.ino).
           GPS output rate (5 Hz / 200 ms) provides natural pacing; tight polling
           ensures each fix is processed within 1 ms of arrival. */
    vTaskDelay(pdMS_TO_TICKS(1));
  }
}

// -----------------------------------------------------------------
// v1.0.0-M9N-35 CHANGE 1 — UBX epoch parser (gpsTask only).
// Frame: B5 62 | class | id | len LE16 | payload | CK_A CK_B (Fletcher-8
// over class..payload). Keeps the latest NAV-PVT and NAV-DOP of the epoch;
// NAV-EOE closes it. Interface description UBX-21022436: NAV-PVT 3.15.11,
// NAV-DOP 3.15.4, NAV-EOE 3.15.5.
// -----------------------------------------------------------------
static uint8_t ubxSt = 0, ubxCls = 0, ubxId = 0, ubxCkA = 0, ubxCkB = 0;
static uint16_t ubxLen = 0, ubxIdx = 0;
static uint8_t ubxPay[608];    /* v1.0.10-M9N-35 CHANGE 1 — was 96: NAV-SAT is 8 + 12 x numSvs (584 at 48); NAV-PVT 92 */
static uint8_t ubxPvt[92];     /* latest NAV-PVT payload of the epoch */
static bool ubxPvtOk = false;  /* a NAV-PVT arrived since the last EOE */
static uint16_t ubxDopH = 9999; /* latest NAV-DOP hDOP x 100 */
static uint16_t ubxDopV = 9999, ubxDopP = 9999; /* v1.6.0-35-M9N GPX1.1-STD — latest NAV-DOP vDOP/pDOP x 100 */
static bool ubxDopOk = false;
static uint32_t ubxFrames = 0, ubxBadCk = 0; /* diagnostics */

static void ubxParserReset() { ubxSt = 0; ubxPvtOk = false; ubxDopOk = false; } /* v1.0.91-M9N-35 CHANGE 1 */
static inline uint16_t ubxU2(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static inline uint32_t ubxU4(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static inline int32_t ubxI4(const uint8_t *p) { return (int32_t)ubxU4(p); }

/* Feed GNSS bytes to the frame parser. Returns true as soon as a NAV-EOE
   completes an epoch (remaining bytes stay in the UART buffer for the next
   call); false when the buffer runs dry first. */
static bool ubxPoll() {
  while (GNSS.available()) {
    int r = GNSS.read();
    if (r < 0) break;
    uint8_t c = (uint8_t)r;
    switch (ubxSt) {
      case 0: if (c == 0xB5) ubxSt = 1; break;
      case 1: ubxSt = (c == 0x62) ? 2 : ((c == 0xB5) ? 1 : 0); break;
      case 2: ubxCls = c; ubxCkA = c; ubxCkB = ubxCkA; ubxSt = 3; break;
      case 3: ubxId = c; ubxCkA += c; ubxCkB += ubxCkA; ubxSt = 4; break;
      case 4: ubxLen = c; ubxCkA += c; ubxCkB += ubxCkA; ubxSt = 5; break;
      case 5:
        ubxLen |= (uint16_t)c << 8; ubxCkA += c; ubxCkB += ubxCkA; ubxIdx = 0;
        ubxSt = (ubxLen > 1024) ? 0 : ((ubxLen == 0) ? 7 : 6);
        break;
      case 6:
        if (ubxIdx < sizeof(ubxPay)) ubxPay[ubxIdx] = c;
        ubxIdx++; ubxCkA += c; ubxCkB += ubxCkA;
        if (ubxIdx >= ubxLen) ubxSt = 7;
        break;
      case 7: ubxSt = (c == ubxCkA) ? 8 : 0; if (ubxSt == 0) ubxBadCk++; break;
      case 8:
        ubxSt = 0;
        if (c != ubxCkB) { ubxBadCk++; break; }
        ubxFrames++;
        if (ubxCls == 0x01 && ubxId == 0x07 && ubxLen == 92) {
          memcpy(ubxPvt, ubxPay, 92);
          ubxPvtOk = true;
        } else if (ubxCls == 0x01 && ubxId == 0x04 && ubxLen == 18) {
          ubxDopP = ubxU2(&ubxPay[6]);   /* v1.6.0-35-M9N GPX1.1-STD — NAV-DOP pDOP x100 (interface description 3.15.4, pDOP at offset 6) */
          ubxDopV = ubxU2(&ubxPay[10]);  /* v1.6.0-35-M9N GPX1.1-STD — NAV-DOP vDOP x100 (offset 10) */
          ubxDopH = ubxU2(&ubxPay[12]);
          ubxDopOk = true;
        } else if (ubxCls == 0x01 && ubxId == 0x61) {
          if (ubxPvtOk) return true; /* epoch complete */
          ubxDopOk = false;          /* EOE without a PVT: nothing to apply */
        } else if (ubxCls == 0x01 && ubxId == 0x35 && ubxLen >= 8 && ubxLen <= sizeof(ubxPay) && ubxLen == 8u + 12u * (uint16_t)ubxPay[5]) {
          /* v1.0.10-M9N-35 CHANGE 1 — NAV-SAT (interface description 3.15.13): numSvs at 5, then 12 bytes
             per satellite from 8: gnssId +0, flags U4 +8 (bit 3 svUsed). Counted per
             system. v1.1.38-35-M9N CHANGE 4 — SBAS (1) and QZSS (5) used to fall into default: and were
             counted nowhere, so SATS USD (NAV-PVT numSV) could exceed GPS/GAL + BDS/GLO with nothing on
             screen to explain the difference. They now go to ubxSatOth and surface as a (+n) suffix.
             gnssId 4 is unused and 7 (NavIC) is off in CFG-SIGNAL, so both stay in default:. */
          uint8_t g = 0, e = 0, b = 0, r = 0, x = 0;
          for (uint16_t i = 0; i < ubxPay[5]; i++) {
            const uint8_t *sv = &ubxPay[8 + 12 * i];
            if (!(sv[8] & 0x08)) continue; /* svUsed */
            switch (sv[0]) { case 0: g++; break; case 2: e++; break; case 3: b++; break; case 6: r++; break;
                             case 1: case 5: x++; break; /* v1.1.38-35-M9N CHANGE 4 — SBAS, QZSS */
                             default: break; }
          }
          ubxSatGps = g; ubxSatGal = e; ubxSatBds = b; ubxSatGlo = r; ubxSatOth = x; /* v1.1.38-35-M9N CHANGE 4 */
          ubxSatOk = true;
        } else if (ubxCls == 0x01 && ubxId == 0x32 && ubxLen >= 12 && ubxLen <= sizeof(ubxPay) && ubxLen == 12u + 12u * (uint16_t)ubxPay[8]) {
          /* v1.1.8-M9N-35 CHANGE 4 — NAV-SBAS (interface description 3.15.14): geo PRN at +4,
             sys I1 at +6 (0 WAAS, 1 EGNOS, 2 MSAS, 3 GAGAN, 16 GPS, -1 unknown), cnt at +8.
             sys is what reaches the screen: it names the system without the crew decoding a PRN. */
          ubxSbasSys = (int8_t)ubxPay[6];
        } else if (ubxCls == 0x0A && ubxId == 0x38 && ubxLen >= 28 && ubxLen <= sizeof(ubxPay)) {
          /* v1.0.10-M9N-35 CHANGE 1 — MON-RF (3.14.7): nBlocks at 1; block 0 from 4: flags +1 (bits 0-1
             jammingState: 0 unknown, 1 OK, 2 WARN, 3 CRIT), jamInd +16 (0-255). */
          ubxRfState = ubxPay[4 + 1] & 0x03;
          ubxRfInd = ubxPay[4 + 16];
          /* v1.1.0-M9N-35 CHANGE 1 — NEO-M9N interface description 3.14.9: noisePerMS at payload 16 + n*24
             and agcCnt at 18 + n*24, so block 0 sits at +12 and +14. agcCnt is 0..8191. */
          ubxRfNoise = ubxU2(&ubxPay[4 + 12]);
          ubxRfAgc = ubxU2(&ubxPay[4 + 14]);
          ubxRfOk = true;
        }
        break;
    }
  }
  return false;
}

/* Fill "fix" (NeoGPS gps_fix) from the epoch just closed by ubxPoll(), so the
   v1.3.11 rally logic reads it exactly as it read gps.read(). Clears the
   epoch flags. */
static void ubxFillFix() {
  const uint8_t *p = ubxPvt;
  fix.init();
  uint8_t fixType = p[20];
  uint8_t flags = p[21];
  /* v1.1.8-M9N-35 CHANGE 4 — bit 1 of this same byte is diffSoln, "differential corrections were
     applied" (interface description 3.15.12). The byte was already read for gnssFixOK at bit 0;
     until now bit 1 was discarded, so there was no way to tell whether SBAS was doing anything. */
  ubxDiffSoln = (flags & 0x02) != 0;
  uint16_t flags3 = ubxU2(&p[78]);
  bool locOk = (fixType == 2 || fixType == 3) && (flags & 0x01) && !(flags3 & 0x0001);
  ubxFixType = (fixType == 2 || fixType == 3) ? fixType : 0; /* v1.0.10-M9N-35 CHANGE 1 — shown on the GPS screen as 3D / 2D / NONE */
  ubxHAccM = (double)ubxU4(&p[40]) / 1000.0;              /* v1.0.10-M9N-35 CHANGE 1 — hAcc mm -> m */
  ubxSAccMph = (double)ubxU4(&p[68]) * 0.002236936;       /* v1.0.10-M9N-35 CHANGE 1 — sAcc mm/s -> mph */
  fix.valid.status = true;
  fix.status = locOk ? gps_fix::STATUS_STD : gps_fix::STATUS_NONE;
  if (locOk) {
    fix.location.lat(ubxI4(&p[28])); /* 1e-7 deg, the Location_t scale */
    fix.location.lon(ubxI4(&p[24]));
    fix.valid.location = true;
    /* gSpeed mm/s -> knots x 1000 (NeoGPS spd.whole / spd.frac): 1 m/s = 1.943844 kn */
    int32_t mmps = ubxI4(&p[60]);
    ubxHeadDeg = (double)ubxI4(&p[64]) * 1e-5; /* v1.0.9-M9N-35 CHANGE 1 — headMot, 1e-5 deg */
    ubxHeadAccDeg = (double)ubxU4(&p[72]) * 1e-5; /* v1.1.14-M9N-35 CHANGE 2 — headAcc (U4, 1e-5 deg), interface description 3.15.14 */
    if (mmps < 0) mmps = 0;
    uint32_t mkn = (uint32_t)((double)mmps * 1.943844 + 0.5);
    fix.spd.whole = (int16_t)(mkn / 1000u);
    fix.spd.frac = (int16_t)(mkn % 1000u);
    fix.valid.speed = true;
    int32_t hCm = ubxI4(&p[36]) / 10; /* hMSL mm -> cm */
    fix.alt.whole = (int16_t)(hCm / 100);
    fix.alt.frac = (int16_t)(hCm % 100);
    fix.valid.altitude = true;
  }
  fix.satellites = p[23];
  fix.valid.satellites = true;
  uint8_t tv = p[11];
  if (tv & 0x02) { /* validTime */
    fix.dateTime.hours = p[8];
    fix.dateTime.minutes = p[9];
    fix.dateTime.seconds = p[10];
    fix.valid.time = true;
  }
  if (tv & 0x01) { /* validDate */
    uint16_t y = ubxU2(&p[4]);
    fix.dateTime.year = (uint8_t)((y >= 2000) ? (y - 2000) : 0);
    fix.dateTime.month = p[6];
    fix.dateTime.date = p[7];
    fix.valid.date = true;
  }
  ubxHdopValid = ubxDopOk;
#ifdef ALTURA_GPX_LOGGER
  ubxNano = ubxI4(&p[16]); /* v1.0.48-M9N-35 CHANGE 1 */
  ubxItow = ubxU4(&p[0]);
#endif
  if (ubxDopOk) { ubxHdop = (double)ubxDopH / 100.0; ubxVdop = (double)ubxDopV / 100.0; ubxPdop = (double)ubxDopP / 100.0; } /* v1.6.0-35-M9N GPX1.1-STD — vDOP/pDOP converted alongside hDOP */
  ubxPvtOk = false;
  ubxDopOk = false;
}

/* v1.3.1-NeoGPS-35 BUG FIX 1 — hold the GPS module's RX line (GPS_TX_PIN) at
   the UART idle level (high) whenever the GPS UART is not attached to it. */
static void gpsTxIdleHigh() {
  pinMode(GPS_TX_PIN, OUTPUT);
  digitalWrite(GPS_TX_PIN, HIGH);
}

#define ALTURA_GPS_DIAG
/* v1.0.92-M9N-35 CHANGE 1 — the 3 s wait for the IDE Serial Monitor is its own switch, off by
   default. It ran on every power-on because ALTURA_GPS_DIAG is always on, so a unit in a car
   spent three seconds waiting for a Serial Monitor that was not there. Uncomment while working
   with the IDE. The [GPS DIAG] output itself is unchanged and still on. */
//#define ALTURA_BOOT_SERIAL_WAIT

/* v1.0.0-M9N-35 CHANGE 2 — listen at one baud rate for ms milliseconds.
   Returns true for clean NMEA (>= 2 '$' and >= 90 % printable) OR >= 2 UBX
   sync pairs (B5 62). Opens and closes GNSS itself. Replaces gpsDiagProbe()
   (NMEA only), because after an ESP32-only reset the M9N is already at
   115200 sending UBX and no NMEA. */
static bool gpsProbe(uint32_t baud, uint32_t ms) {
  GNSS.begin(baud, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  uint32_t bytes = 0, dollars = 0, printable = 0, syncs = 0;
  uint8_t prev = 0;
  char text[73];
  size_t tn = 0;
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    if (gpsFeedWdt) { esp_task_wdt_reset(); altWdtFedGps = millis(); } /* v1.0.91-M9N-35 CHANGE 1 */
    while (GNSS.available()) {
      int c = GNSS.read();
      if (c < 0) break;
      bytes++;
      if (c == '$') dollars++;
      if (prev == 0xB5 && c == 0x62) syncs++;
      prev = (uint8_t)c;
      if ((c >= 0x20 && c <= 0x7E) || c == '\r' || c == '\n') printable++;
      if ((tn > 0 || c == '$') && tn < sizeof(text) - 1 && c >= 0x20 && c <= 0x7E) text[tn++] = (char)c;
    }
    delay(2);
  }
  text[tn] = '\0';
  GNSS.end();
  gpsTxIdleHigh();
  bool nmea = (dollars >= 2) && (printable * 10 >= bytes * 9);
  bool ubx = (syncs >= 2);
#ifdef ALTURA_GPS_DIAG
  Serial.printf("[GPS DIAG] %6lu baud: %5lu bytes, %4lu '$', %3lu UBX syncs -> %s\n",
                (unsigned long)baud, (unsigned long)bytes, (unsigned long)dollars, (unsigned long)syncs,
                nmea ? "NMEA" : (ubx ? "UBX" : (bytes ? "garbled / wrong baud" : "silent")));
  if (tn > 0) Serial.printf("[GPS DIAG]   text: %s\n", text);
#endif
  return nmea || ubx;
}

/* v1.0.0-M9N-35 CHANGE 2 — send one UBX frame (checksum computed here). */
static void ubxSend(uint8_t cls, uint8_t id, const uint8_t *payload, uint16_t len) {
  uint8_t hdr[6] = { 0xB5, 0x62, cls, id, (uint8_t)(len & 0xFF), (uint8_t)(len >> 8) };
  uint8_t ckA = 0, ckB = 0;
  for (int i = 2; i < 6; i++) { ckA += hdr[i]; ckB += ckA; }
  for (uint16_t i = 0; i < len; i++) { ckA += payload[i]; ckB += ckA; }
  GNSS.write(hdr, 6);
  if (len) GNSS.write(payload, len);
  GNSS.write(ckA);
  GNSS.write(ckB);
}

/* v1.0.0-M9N-35 CHANGE 2 — UBX-CFG-VALSET builder (version 0, RAM layer).
   Interface description 3.10.28: payload = version, layers, 2 reserved,
   then key (U4 LE) + value (size from key bits 28-30: 1 = 1 byte (L / U1 /
   E1 / I1), 2 = 1 byte, 3 = 2 bytes, 4 = 4 bytes). */
static uint8_t valBuf[4 + 64 * 8];
static uint16_t valLen = 0;
static void ubxValSetBegin() {
  valBuf[0] = 0x00; valBuf[1] = 0x03; valBuf[2] = 0; valBuf[3] = 0; /* version 0; v1.0.91-M9N-35 CHANGE 1 — layers RAM + BBR (was 0x01, RAM only) */
  valLen = 4;
}
static void ubxValAdd(uint32_t key, uint32_t value) {
  uint8_t size = (uint8_t)((key >> 28) & 0x07);
  /* v1.1.8-M9N-35 CHANGE 1 — size 5 is eight bytes (interface description 5.2: "0x05: eight
     bytes", U8 / I8 / X8). Without this an X8 key such as CFG-SBAS-PRNSCANMASK emitted a 4-byte
     value, the frame length did not match the key, and the whole VALSET was NAKed — taking the
     other items in the same frame down with it. value is uint32_t, so an 8-byte item is written
     zero-extended; that is exact for every value this firmware sets and would truncate only a
     key needing more than 32 bits, which none of them do. */
  uint8_t n = (size <= 2) ? 1 : ((size == 3) ? 2 : ((size == 5) ? 8 : 4));
  if (valLen + 4 + n > sizeof(valBuf)) return;
  valBuf[valLen++] = (uint8_t)(key & 0xFF);
  valBuf[valLen++] = (uint8_t)((key >> 8) & 0xFF);
  valBuf[valLen++] = (uint8_t)((key >> 16) & 0xFF);
  valBuf[valLen++] = (uint8_t)((key >> 24) & 0xFF);
  /* v1.1.9-M9N-35 BUG FIX 1 — widen before shifting. value is uint32_t, so once v1.1.8 CHANGE 1
     allowed n = 8 the last four iterations shifted it by 32, 40, 48 and 56. A shift at or beyond
     the width of the operand is undefined behaviour; xtensa-gcc happens to mask the count to five
     bits, which repeats bytes 0-3 into 4-7. For the one eight-byte item this firmware writes,
     CFG-SBAS-PRNSCANMASK = 0, that repeat is four more zero bytes and the frame on the wire is
     correct by luck. It would be silently wrong for any non-zero eight-byte value. */
  uint64_t v64 = (uint64_t)value;
  for (uint8_t i = 0; i < n; i++) valBuf[valLen++] = (uint8_t)((v64 >> (8 * i)) & 0xFF);
}
/* Send the VALSET; returns 1 ACK, 0 NAK, -1 no reply (ubxWaitAck). */
static int ubxValSetSend(uint32_t timeoutMs) {
  while (GNSS.available()) GNSS.read(); /* clean start for the ACK wait */
  ubxSend(0x06, 0x8A, valBuf, valLen);
  uint32_t rx = 0;
  return ubxWaitAck(0x06, 0x8A, timeoutMs, &rx);
}

/* v1.0.0-M9N-35 CHANGE 2 — UBX-CFG-VALGET one key from the RAM layer
   (3.10.27: request = version 0, layer 0, position U2 0, key U4; reply =
   version 1, layer, position, then key + value). Returns true and the value
   on success. */
static bool ubxValGet(uint32_t key, uint32_t *value) {
  uint8_t req[8] = { 0x00, 0x00, 0x00, 0x00,
                     (uint8_t)(key & 0xFF), (uint8_t)((key >> 8) & 0xFF),
                     (uint8_t)((key >> 16) & 0xFF), (uint8_t)((key >> 24) & 0xFF) };
  uint8_t rsp[16];
  uint8_t id = 0;
  uint32_t rx = 0;
  while (GNSS.available()) GNSS.read();
  ubxSend(0x06, 0x8B, req, sizeof(req));
  int n = ubxReadFrame(0x06, 0x8B, rsp, sizeof(rsp), millis() + 1000, &id, &rx);
  if (n < 9) return false;
  if (ubxU4(&rsp[4]) != key) return false;
  uint8_t size = (uint8_t)((key >> 28) & 0x07);
  uint8_t nb = (size <= 2) ? 1 : ((size == 3) ? 2 : 4);
  if (n < 8 + nb) return false;
  uint32_t v = 0;
  for (uint8_t i = 0; i < nb; i++) v |= (uint32_t)rsp[8 + i] << (8 * i);
  *value = v;
  return true;
}

/* v1.1.10-M9N-35 CHANGE 1 — VALGET for an eight-byte (X8 / U8 / I8) item. ubxValGet caps at four
   bytes on the read side exactly as ubxValAdd did on the write side before v1.1.8 CHANGE 1, so
   there was no way to read CFG-SBAS-PRNSCANMASK back and confirm the mask the module is actually
   holding. An ACK only says the frame was accepted; this says what the value became.
   Kept as a separate function rather than widening ubxValGet: that one has a uint32_t* out
   parameter and a dozen callers, none of which want a 64-bit value.
   The response is version + layer + position + key + value = 4 + 4 + 8 = 16 bytes, which is
   exactly the size of the existing rsp buffer. */
static bool ubxValGet64(uint32_t key, uint64_t *value) {
  uint8_t req[8] = { 0x00, 0x00, 0x00, 0x00,
                     (uint8_t)(key & 0xFF), (uint8_t)((key >> 8) & 0xFF),
                     (uint8_t)((key >> 16) & 0xFF), (uint8_t)((key >> 24) & 0xFF) };
  uint8_t rsp[16];
  uint8_t id = 0;
  uint32_t rx = 0;
  if (((key >> 28) & 0x07) != 5) return false; /* not an eight-byte item */
  while (GNSS.available()) GNSS.read();
  ubxSend(0x06, 0x8B, req, sizeof(req));
  int n = ubxReadFrame(0x06, 0x8B, rsp, sizeof(rsp), millis() + 1000, &id, &rx);
  if (n < 16) return false;
  if (ubxU4(&rsp[4]) != key) return false;
  uint64_t v = 0;
  for (uint8_t i = 0; i < 8; i++) v |= (uint64_t)rsp[8 + i] << (8 * i);
  *value = v;
  return true;
}

/* v1.0.0-M9N-35 CHANGE 2 — configuration keys (interface description 5.9). */
#define K_UART1_BAUDRATE        0x40520001u
#define K_UART1OUTPROT_UBX      0x10740001u
#define K_UART1OUTPROT_NMEA     0x10740002u
#define K_MSGOUT_NAV_PVT_UART1  0x20910007u
#define K_MSGOUT_NAV_DOP_UART1  0x20910039u
#define K_MSGOUT_NAV_EOE_UART1  0x20910160u
#define K_MSGOUT_NAV_SAT_UART1  0x20910016u /* v1.0.10-M9N-35 CHANGE 1 — CFG-MSGOUT-UBX_NAV_SAT_UART1 */
#define K_MSGOUT_MON_RF_UART1   0x2091035Au /* v1.0.10-M9N-35 CHANGE 1 — CFG-MSGOUT-UBX_MON_RF_UART1 */
#define K_ITFM_ENABLE           0x1041000Du /* v1.0.24-M9N-35 BUG FIX 1 — CFG-ITFM-ENABLE (L): interference / jamming monitor */
#define K_ITFM_ANTSETTING       0x20410010u /* v1.1.14-M9N-35 CHANGE 1 — CFG-ITFM-ANTSETTING (E1): 0 UNKNOWN, 1 PASSIVE, 2 ACTIVE */
#define K_RATE_MEAS             0x30210001u
#define K_RATE_NAV              0x30210002u
#define K_RATE_TIMEREF          0x20210003u
#define K_NAVSPG_DYNMODEL       0x20110021u
#define K_NAVSPG_INFIL_MINELEV  0x201100a4u
#define K_NAVSPG_OUTFIL_TACC    0x301100b4u
#define K_MOT_GNSSSPEED_THRS    0x20250038u
#define K_SBAS_PRNSCANMASK      0x50360006u /* v1.1.8-M9N-35 CHANGE 2 — X8, CFG-SBAS group */
#define K_MSGOUT_NAV_SBAS_UART1 0x2091006bu /* v1.1.8-M9N-35 CHANGE 3 */
#define K_SIGNAL_GPS_ENA        0x1031001fu
#define K_SIGNAL_GPS_L1CA_ENA   0x10310001u
#define K_SIGNAL_SBAS_ENA       0x10310020u
#define K_SIGNAL_SBAS_L1CA_ENA  0x10310005u
#define K_SIGNAL_GAL_ENA        0x10310021u
#define K_SIGNAL_GAL_E1_ENA     0x10310007u
#define K_SIGNAL_BDS_ENA        0x10310022u
#define K_SIGNAL_BDS_B1_ENA     0x1031000du
#define K_SIGNAL_QZSS_ENA       0x10310024u
#define K_SIGNAL_QZSS_L1CA_ENA  0x10310012u
#define K_SIGNAL_GLO_ENA        0x10310025u
#define K_SIGNAL_GLO_L1_ENA     0x10310018u
#define M9N_LINK_BAUD 115200u
#define M9N_MEAS_MS 40u /* 25 Hz */

static const char *ackName(int r) { return (r == 1) ? "ACCEPTED (ACK)" : ((r == 0) ? "REJECTED (NAK)" : "no reply"); }


/* v1.2.4-NeoGPS-35 CHANGE 2 — read GNSS until a checksum-valid UBX frame of
   class wantCls (and id wantId, or any id when wantId == 0xFF) arrives, or
   until deadlineMs (millis() value). Copies up to maxLen payload bytes.
   Returns the number of payload bytes copied, or -1 on timeout. *gotId gets
   the frame id; *rxBytes is incremented by every byte read (NMEA included). */
static int ubxReadFrame(uint8_t wantCls, uint8_t wantId, uint8_t *payload, uint16_t maxLen,
                        uint32_t deadlineMs, uint8_t *gotId, uint32_t *rxBytes) {
  uint8_t state = 0, cls = 0, id = 0, ckA = 0, ckB = 0;
  uint16_t len = 0, idx = 0;
  while ((int32_t)(millis() - deadlineMs) < 0) {
    if (gpsFeedWdt) { esp_task_wdt_reset(); altWdtFedGps = millis(); } /* v1.0.91-M9N-35 CHANGE 1 — called from gpsTask during recovery */
    if (!GNSS.available()) { delay(1); continue; }
    int r = GNSS.read();
    if (r < 0) continue;
    uint8_t c = (uint8_t)r;
    (*rxBytes)++;
    switch (state) {
      case 0: if (c == 0xB5) state = 1; break;
      case 1: state = (c == 0x62) ? 2 : ((c == 0xB5) ? 1 : 0); break;
      case 2: cls = c; ckA = c; ckB = ckA; state = 3; break;
      case 3: id = c; ckA += c; ckB += ckA; state = 4; break;
      case 4: len = c; ckA += c; ckB += ckA; state = 5; break;
      case 5:
        len |= (uint16_t)c << 8; ckA += c; ckB += ckA; idx = 0;
        state = (len > 1024) ? 0 : ((len == 0) ? 7 : 6);
        break;
      case 6:
        if (idx < maxLen) payload[idx] = c;
        idx++; ckA += c; ckB += ckA;
        if (idx >= len) state = 7;
        break;
      case 7: state = (c == ckA) ? 8 : 0; break;
      case 8:
        state = 0;
        if (c == ckB && cls == wantCls && (wantId == 0xFF || id == wantId)) {
          *gotId = id;
          return (int)((len < maxLen) ? len : maxLen);
        }
        break;
    }
  }
  return -1;
}

/* v1.2.7-NeoGPS-35 CHANGE 1 — wait for the ACK-ACK / ACK-NAK that answers
   UBX message cls/id. Returns 1 = ACK, 0 = NAK, -1 = no reply in timeoutMs.
   *rxBytes is incremented by every byte read. */
static int ubxWaitAck(uint8_t cls, uint8_t id, uint32_t timeoutMs, uint32_t *rxBytes) {
  uint8_t ackPayload[8];
  uint8_t ackId = 0;
  uint32_t deadline = millis() + timeoutMs;
  for (;;) {
    int n = ubxReadFrame(0x05, 0xFF, ackPayload, sizeof(ackPayload), deadline, &ackId, rxBytes);
    if (n < 0) return -1;
    if (n >= 2 && ackPayload[0] == cls && ackPayload[1] == id) return (int)ackId;
  }
}

// =====================
// ====== DISPLAY DRIVER (v1.3.3-NeoGPS-35 CHANGE 2) =====
// =====================
/* v1.0.92-M9N-35 CHANGE 2 — off: the DMA flush path (v1.0.34-M9N-35) is settled, and leaving this on
   cost a micros() pair and a portENTER_CRITICAL per band inside the flush path, a 150-character
   Serial line every 5 s down the same UART0 the driver display listens on, and the two or three
   full-screen redraws alturaFlushBenchmark() does at every boot. Uncomment to measure the flush
   path again; nothing outside its own #ifdef blocks reads its counters. */
//#define ALTURA_FLUSH_DIAG /* v1.3.3-NeoGPS-35 CHANGE 3 — flush timing on Serial (boot A/B + every 5 s). Comment out when done. */
#ifndef ALTURA_GPX_LOGGER /* v1.0.50-M9N-35 CHANGE 2 — the logger variant uses the burst flush: the DMA path's buffers, task and SPI driver (~11 KB) are needed for the hotspot */
#define ALTURA_DMA_FLUSH /* v1.0.34-M9N-35 CHANGE 1 — DMA flush on a Core 1 task; comment out for the v1.0.33-M9N-35 burst flush */
#endif
#ifdef ALTURA_DMA_FLUSH
#include <driver/spi_master.h> /* v1.0.34-M9N-35 CHANGE 1 — TFT_eSPI DMA is compiled out for SPI_18BIT_DRIVER */
#endif

#define ALTURA_FLUSH_CHUNK_PX 512 /* 512 px x 3 B = 1536 B = 24 x 64-byte SPI bursts */
static TFT_eSPI *alturaTft = nullptr;

/* v1.0.34-M9N-35 CHANGE 1 — DMA flush state. Declared here so batPanelSleep() and
   alturaFlushCb() can use it; the task and init are after alturaFlushCb(). */
#define ALTURA_DMA_CHUNK_PX 1024 /* 1,024 px x 3 B = 3,072 B per DMA buffer */
typedef struct {
  lv_display_t *d;
  lv_area_t area;
  uint8_t *px;     /* LVGL draw buffer; LVGL does not touch it until flush_ready */
  bool last;       /* last band of the refresh (lv_display_flush_is_last at hand-over) */
  uint32_t frameT0; /* micros() at LV_EVENT_REFR_START of the refresh that drew it */
} AlturaFlushJob;
static volatile bool alturaDmaOn = false;     /* bands go to the flush task */
static TaskHandle_t alturaFlushTaskH = NULL; /* v1.1.16-M9N-35 CHANGE 1 — stack gauge on the [GPX] line; NULL (printed 0) when the DMA fallback is in use */
static bool alturaDmaReady = false;           /* alturaDmaInit() succeeded */
static volatile uint32_t alturaDmaPending = 0; /* bands handed over and not yet sent */
static QueueHandle_t alturaFlushQ = nullptr;
#ifdef ALTURA_DMA_FLUSH
static spi_device_handle_t alturaDmaDev = nullptr;
static uint8_t *alturaDmaBuf[2] = { nullptr, nullptr };
static spi_transaction_t alturaDmaTrans[2];
#endif
static portMUX_TYPE alturaDiagMux = portMUX_INITIALIZER_UNLOCKED; /* [FLUSH] counters, flush task vs loop() */

/* Wait until every band handed to the flush task has been sent. Not for
   use inside the flush task. */
static void alturaDmaWaitIdle() {
  while (alturaDmaPending) vTaskDelay(1);
}

/* v1.0.7-M9N-35 CHANGE 1 — ILI9488 display off (0x28) and sleep in (0x10) before deep sleep. */
static void batPanelSleep() {
  if (!alturaTft) return;
  alturaDmaWaitIdle(); /* v1.0.34-M9N-35 CHANGE 1 — no command in the middle of a DMA band */
  alturaTft->writecommand(0x28);
  alturaTft->writecommand(0x10);
  delay(10);
}
static bool alturaFastFlush = true; /* false = TFT_eSPI pushColors() (the lv_tft_espi path, v1.3.2 and earlier) */
static uint8_t alturaRgb666[ALTURA_FLUSH_CHUNK_PX * 3] __attribute__((aligned(4))); /* spiWriteNL() reads 32-bit words */
#ifdef ALTURA_FLUSH_DIAG
static uint32_t flushUs = 0;    /* time spent in alturaFlushCb() since last report */
static uint32_t flushPx = 0;    /* pixels sent since last report */
static uint32_t flushCount = 0; /* flush calls since last report */
/* v1.0.31-M9N-35 CHANGE 1 — whole LVGL refreshes that sent pixels, since last report */
static uint32_t refrT0 = 0, refrFlushUs0 = 0, refrPx0 = 0; /* at LV_EVENT_REFR_START */
static uint32_t frameCount = 0, frameUs = 0, frameFlushUs = 0, frameMaxUs = 0, frameMaxPx = 0;
static void alturaRefrCb(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_REFR_START) {
    refrT0 = micros();
    refrFlushUs0 = flushUs;
    refrPx0 = flushPx;
    return;
  }
  if (alturaDmaOn) return; /* v1.0.34-M9N-35 CHANGE 1 — with DMA the flush task ends the frame */
  uint32_t px = flushPx - refrPx0; /* LV_EVENT_REFR_READY */
  if (!px) return;                 /* nothing was drawn */
  uint32_t dt = micros() - refrT0;
  frameCount++;
  frameUs += dt;
  frameFlushUs += flushUs - refrFlushUs0;
  if (dt > frameMaxUs) {
    frameMaxUs = dt;
    frameMaxPx = px;
  }
}
#endif

/* Send one rendered area to the ILI9488. RGB565 -> RGB666 bytes exactly as
   TFT_eSPI tft_Write_16() (SPI_18BIT_DRIVER): R = (c & 0xF800) >> 8,
   G = (c & 0x07E0) >> 3, B = (c & 0x001F) << 3. */
static void alturaFlushCb(lv_display_t *d, const lv_area_t *area, uint8_t *px_map) {
#ifdef ALTURA_DMA_FLUSH
  if (alturaDmaOn) { /* v1.0.34-M9N-35 CHANGE 1 — the flush task sends it; LVGL draws the next band meanwhile */
    AlturaFlushJob j;
    j.d = d;
    j.area = *area;
    j.px = px_map;
    j.last = lv_display_flush_is_last(d);
#ifdef ALTURA_FLUSH_DIAG
    j.frameT0 = refrT0;
    portENTER_CRITICAL(&alturaDiagMux);
    flushPx += (uint32_t)(area->x2 - area->x1 + 1) * (uint32_t)(area->y2 - area->y1 + 1);
    flushCount++;
    portEXIT_CRITICAL(&alturaDiagMux);
#else
    j.frameT0 = 0;
#endif
    alturaDmaPending = alturaDmaPending + 1;
    xQueueSend(alturaFlushQ, &j, portMAX_DELAY);
    return;
  }
#endif
#ifdef ALTURA_FLUSH_DIAG
  uint32_t t0 = micros();
#endif
  uint32_t w = (uint32_t)(area->x2 - area->x1 + 1);
  uint32_t h = (uint32_t)(area->y2 - area->y1 + 1);
  uint32_t n = w * h;
  alturaTft->startWrite();
  alturaTft->setAddrWindow(area->x1, area->y1, w, h);
  if (alturaFastFlush) {
    SPIClass &spi = alturaTft->getSPIinstance();
    const uint16_t *src = (const uint16_t *)px_map;
    uint32_t left = n;
    while (left) {
      uint32_t c = (left > ALTURA_FLUSH_CHUNK_PX) ? ALTURA_FLUSH_CHUNK_PX : left;
      uint8_t *dst = alturaRgb666;
      for (uint32_t i = 0; i < c; i++) {
        uint16_t px = src[i];
        dst[0] = (uint8_t)((px & 0xF800) >> 8);
        dst[1] = (uint8_t)((px & 0x07E0) >> 3);
        dst[2] = (uint8_t)((px & 0x001F) << 3);
        dst += 3;
      }
      spi.writeBytes(alturaRgb666, c * 3); /* 64-byte bursts in the core (spiWriteNL) */
      src += c;
      left -= c;
    }
  } else {
    alturaTft->pushColors((uint16_t *)px_map, n, true); /* old path: 3 x spi.transfer() per pixel */
  }
  alturaTft->endWrite();
#ifdef ALTURA_FLUSH_DIAG
  flushUs += micros() - t0;
  flushPx += n;
  flushCount++;
#endif
  lv_display_flush_ready(d);
}

#ifdef ALTURA_DMA_FLUSH
/* v1.0.34-M9N-35 CHANGE 1 — sends the bands handed over by alturaFlushCb(). Core 1,
   priority 2: it runs whenever a DMA buffer comes back, and sleeps while
   the hardware sends, which is when LVGL (priority 1) draws. */
static void alturaFlushTask(void *) {
  AlturaFlushJob j;
#ifdef ALTURA_FLUSH_DIAG
  uint32_t curSendUs = 0, curPx = 0; /* the frame being sent */
#endif
  for (;;) {
    if (xQueueReceive(alturaFlushQ, &j, portMAX_DELAY) != pdTRUE) continue;
    uint32_t w = (uint32_t)(j.area.x2 - j.area.x1 + 1);
    uint32_t h = (uint32_t)(j.area.y2 - j.area.y1 + 1);
    uint32_t n = w * h;
    alturaTft->startWrite(); /* takes the SPI HAL bus mutex: touch reads wait for the band */
#ifdef ALTURA_FLUSH_DIAG
    uint32_t t0 = micros();
#endif
    alturaTft->setAddrWindow(j.area.x1, j.area.y1, w, h);
    const uint16_t *src = (const uint16_t *)j.px;
    uint32_t left = n;
    int k = 0, inFlight = 0;
    while (left) {
      uint32_t c = (left > ALTURA_DMA_CHUNK_PX) ? ALTURA_DMA_CHUNK_PX : left;
      if (inFlight == 2) { /* buffer k is the older of the two in flight: wait for it */
        spi_transaction_t *r;
        spi_device_get_trans_result(alturaDmaDev, &r, portMAX_DELAY);
        inFlight--;
      }
      uint8_t *dst = alturaDmaBuf[k];
      for (uint32_t i = 0; i < c; i++) { /* RGB565 -> RGB666, as the burst path */
        uint16_t px = src[i];
        dst[0] = (uint8_t)((px & 0xF800) >> 8);
        dst[1] = (uint8_t)((px & 0x07E0) >> 3);
        dst[2] = (uint8_t)((px & 0x001F) << 3);
        dst += 3;
      }
      memset(&alturaDmaTrans[k], 0, sizeof(spi_transaction_t));
      alturaDmaTrans[k].length = c * 24; /* bits */
      alturaDmaTrans[k].tx_buffer = alturaDmaBuf[k];
      spi_device_queue_trans(alturaDmaDev, &alturaDmaTrans[k], portMAX_DELAY);
      inFlight++;
      src += c;
      left -= c;
      k ^= 1;
    }
    while (inFlight) {
      spi_transaction_t *r;
      spi_device_get_trans_result(alturaDmaDev, &r, portMAX_DELAY);
      inFlight--;
    }
    alturaTft->endWrite(); /* CS high, bus back to read mode, HAL mutex released */
#ifdef ALTURA_FLUSH_DIAG
    uint32_t t1 = micros();
    curSendUs += t1 - t0;
    curPx += n;
    portENTER_CRITICAL(&alturaDiagMux);
    flushUs += t1 - t0;
    if (j.last) {
      uint32_t dt = t1 - j.frameT0;
      frameCount++;
      frameUs += dt;
      frameFlushUs += curSendUs;
      if (dt > frameMaxUs) {
        frameMaxUs = dt;
        frameMaxPx = curPx;
      }
    }
    portEXIT_CRITICAL(&alturaDiagMux);
    if (j.last) curSendUs = curPx = 0;
#endif
    lv_display_flush_ready(j.d);
    alturaDmaPending = alturaDmaPending - 1;
  }
}

/* v1.0.34-M9N-35 CHANGE 1 — ESP-IDF DMA device on the TFT's HSPI bus. Call after
   alturaTft->begin() and touchscreenSPI.begin(): spi_bus_initialize()
   resets the HSPI registers, which TFT_eSPI and the touch library set again
   on every transaction. Returns false (and frees what it took) on failure. */
static bool alturaDmaInit() {
  spi_bus_config_t bc;
  memset(&bc, 0, sizeof(bc));
  bc.mosi_io_num = TFT_MOSI;
  bc.miso_io_num = TFT_MISO;
  bc.sclk_io_num = TFT_SCLK;
  bc.quadwp_io_num = -1;
  bc.quadhd_io_num = -1;
  bc.max_transfer_sz = ALTURA_DMA_CHUNK_PX * 3;
  if (spi_bus_initialize(SPI2_HOST, &bc, SPI_DMA_CH_AUTO) != ESP_OK) return false;
  spi_device_interface_config_t dc;
  memset(&dc, 0, sizeof(dc));
  dc.mode = TFT_SPI_MODE;
  dc.clock_speed_hz = SPI_FREQUENCY;
  dc.spics_io_num = -1;             /* TFT_eSPI drives TFT_CS */
  dc.flags = SPI_DEVICE_NO_DUMMY;   /* as TFT_eSPI initDMA(): write-only, GPIO-matrix pins */
  dc.queue_size = 2;
  if (spi_bus_add_device(SPI2_HOST, &dc, &alturaDmaDev) != ESP_OK) {
    spi_bus_free(SPI2_HOST);
    return false;
  }
  for (int k = 0; k < 2; k++) {
    alturaDmaBuf[k] = (uint8_t *)heap_caps_malloc(ALTURA_DMA_CHUNK_PX * 3, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  }
  alturaFlushQ = xQueueCreate(1, sizeof(AlturaFlushJob));
  if (!alturaDmaBuf[0] || !alturaDmaBuf[1] || !alturaFlushQ ||
      xTaskCreatePinnedToCore(alturaFlushTask, "FLUSH", 4096, NULL, 2, &alturaFlushTaskH, 1) != pdPASS) { /* v1.1.16-M9N-35 CHANGE 1 — handle kept */
    for (int k = 0; k < 2; k++) {
      if (alturaDmaBuf[k]) heap_caps_free(alturaDmaBuf[k]);
      alturaDmaBuf[k] = nullptr;
    }
    if (alturaFlushQ) vQueueDelete(alturaFlushQ);
    alturaFlushQ = nullptr;
    spi_bus_remove_device(alturaDmaDev);
    spi_bus_free(SPI2_HOST);
    return false;
  }
  return true;
}
#endif

/* Hardware rotation, as lv_tft_espi's resolution_changed_event_cb. */
static void alturaResolutionCb(lv_event_t *e) {
  lv_display_t *d = (lv_display_t *)lv_event_get_target(e);
  switch (lv_display_get_rotation(d)) {
    case LV_DISPLAY_ROTATION_0: alturaTft->setRotation(0); break;
    case LV_DISPLAY_ROTATION_90: alturaTft->setRotation(1); break;
    case LV_DISPLAY_ROTATION_180: alturaTft->setRotation(2); break;
    case LV_DISPLAY_ROTATION_270: alturaTft->setRotation(3); break;
  }
}

/* Replaces lv_tft_espi_create(): same TFT_eSPI init sequence, own flush. */
static lv_display_t *alturaDisplayCreate(uint32_t hor, uint32_t ver, void *buf, uint32_t bufBytes) {
  lv_display_t *d = lv_display_create(hor, ver);
  if (d == NULL) return NULL;
  alturaTft = new TFT_eSPI(hor, ver);
  alturaTft->begin();
  alturaTft->setRotation(0);
  lv_display_set_flush_cb(d, alturaFlushCb);
  lv_display_add_event_cb(d, alturaResolutionCb, LV_EVENT_RESOLUTION_CHANGED, NULL);
#ifdef ALTURA_FLUSH_DIAG
  lv_display_add_event_cb(d, alturaRefrCb, LV_EVENT_REFR_START, NULL); /* v1.0.31-M9N-35 CHANGE 1 */
  lv_display_add_event_cb(d, alturaRefrCb, LV_EVENT_REFR_READY, NULL);
#endif
  lv_display_set_buffers(d, buf, NULL, bufBytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
  return d;
}

#ifdef ALTURA_FLUSH_DIAG
/* v1.3.3-NeoGPS-35 CHANGE 3 — draw the active screen in full with each path. */
static void alturaFlushBenchmark(lv_display_t *d) {
  /* v1.0.34-M9N-35 CHANGE 1 — three paths (old, burst, DMA), each timed for the
     sending and for the whole frame (was: sending only, old and burst). */
  uint32_t ms[3] = { 0, 0, 0 }, frameMs[3] = { 0, 0, 0 };
  uint32_t px = 0;
  int passes = alturaDmaReady ? 3 : 2;
  for (int pass = 0; pass < passes; pass++) {
    alturaDmaWaitIdle();
    alturaFastFlush = (pass >= 1);
    alturaDmaOn = (pass == 2);
    portENTER_CRITICAL(&alturaDiagMux);
    flushUs = 0;
    flushPx = 0;
    flushCount = 0;
    portEXIT_CRITICAL(&alturaDiagMux);
    uint32_t t0 = micros();
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(d);
    alturaDmaWaitIdle();
    frameMs[pass] = (micros() - t0) / 1000u;
    ms[pass] = flushUs / 1000u;
    px = flushPx;
  }
  alturaFastFlush = true;
  alturaDmaOn = alturaDmaReady;
  Serial.printf("[FLUSH] full screen %lu px: send old %lu | burst %lu | DMA %lu ms; frame old %lu | burst %lu | DMA %lu ms%s\n",
                (unsigned long)px, (unsigned long)ms[0], (unsigned long)ms[1], (unsigned long)ms[2],
                (unsigned long)frameMs[0], (unsigned long)frameMs[1], (unsigned long)frameMs[2],
                alturaDmaReady ? "" : " (DMA off)");
  portENTER_CRITICAL(&alturaDiagMux);
  flushUs = 0;
  flushPx = 0;
  flushCount = 0;
  frameCount = frameUs = frameFlushUs = frameMaxUs = frameMaxPx = 0;
  portEXIT_CRITICAL(&alturaDiagMux);
}
#endif

// =====================
// ====== SETUP =======
// =====================
/* v1.0.91-M9N-35 CHANGE 1 — the M9N probe-and-configure sequence, out of setup() so gpsTask can run it again.
   From cyd-gps (its auto-baud re-scans when a locked rate stops producing sentences): if the module alone resets
   (a momentary drop on its connector under vibration while the ESP32 stays up) it comes back at 38,400 baud talking
   NMEA, this sketch saw a stall and zeroed the display, and nothing ever re-probed; GPS stayed dead until a power
   cycle. gpsTask now calls this after GPS_RECOVER_MS without an epoch (see there). The VALSETs are written to the
   RAM and BBR layers (was RAM only), so a module with backup power keeps its configuration across a short dip and
   the probe finds it at 115200 straight away. boot = called from setup(): the MON-VER poll and the readbacks run
   only then. gpsFeedWdt: set by the gpsTask caller so the blocking waits feed the task watchdog. */
static void gpsConfigure(bool boot) {
  {
    /* 115200 = this build's baud, held in the module's BBR layer across a power
       cycle whenever V_BCKP has backup power (the common case on every boot);
       38400 = SPG 4.04 power-up default, reached only on a genuinely cold module
       whose backup has drained or that has never been configured; 9600 = ROM image.
       v1.1.37-M9N-35 CHANGE 1 — 115200 moved ahead of 38400. Measured on the bench:
       the module was unplugged from the unit, moved to a USB adapter and still came
       up at 115200 with MEAS 40 ms, so BBR survives power removal on this board.
       Probing 38400 first therefore burned a full gpsProbe() timeout (700 ms) on
       every normal boot before finding the module at 115200. Reversed, the warm
       path hits on the first probe and the 700 ms is only spent on a cold module. */
    static const uint32_t probeBauds[] = { 115200, 38400, 9600 };
    uint32_t foundBaud = 0;
    for (size_t i = 0; i < sizeof(probeBauds) / sizeof(probeBauds[0]) && !foundBaud; i++) {
      if (gpsProbe(probeBauds[i], 700)) foundBaud = probeBauds[i];
    }
#ifdef ALTURA_GPS_DIAG
    if (!foundBaud) {
      Serial.println("[GPS DIAG] nothing heard at 115200 / 38400 / 9600 — check module VCC/GND (3V3) and module TX -> IO25.");
      Serial.println("[GPS DIAG] sending the 115200 baud change at all three rates anyway.");
    }
#endif
    /* CFG-UART1-BAUDRATE 115200 at the rate the module is on (or all three). */
    for (size_t i = 0; i < sizeof(probeBauds) / sizeof(probeBauds[0]); i++) {
      if (foundBaud && probeBauds[i] != foundBaud) continue;
      GNSS.begin(probeBauds[i], SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
      delay(50);
      ubxValSetBegin();
      ubxValAdd(K_UART1_BAUDRATE, M9N_LINK_BAUD);
      ubxSend(0x06, 0x8A, valBuf, valLen); /* no ACK wait: the reply comes back at the new rate */
      GNSS.flush();
      delay(100);
      GNSS.end();
      gpsTxIdleHigh();
    }
    GNSS.begin(M9N_LINK_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
    delay(200);
  }
  /* Output: UBX only, NAV-PVT + NAV-DOP + NAV-EOE every epoch.
     v1.0.3-M9N-35 BUG FIX 3 — up to 3 attempts while there is no reply, as the rate VALSET. */
  int ackOut = -1;
  uint8_t outTries = 0;
  while (outTries < 3 && ackOut == -1) {
    outTries++;
    ubxValSetBegin();
    ubxValAdd(K_UART1OUTPROT_UBX, 1);
    ubxValAdd(K_UART1OUTPROT_NMEA, 0);
    ubxValAdd(K_MSGOUT_NAV_PVT_UART1, 1);
    ubxValAdd(K_MSGOUT_NAV_DOP_UART1, 1);
    ubxValAdd(K_MSGOUT_NAV_EOE_UART1, 1);
    ubxValAdd(K_MSGOUT_NAV_SAT_UART1, 25); /* v1.0.10-M9N-35 CHANGE 1 — every 25th epoch = 1 Hz: satellites used per system */
    ubxValAdd(K_MSGOUT_MON_RF_UART1, 25);  /* v1.0.10-M9N-35 CHANGE 1 — every 25th epoch = 1 Hz: jamming state / indicator */
    ubxValAdd(K_MSGOUT_NAV_SBAS_UART1, 25); /* v1.1.8-M9N-35 CHANGE 3 — 1 Hz: which SBAS system is being used.
       12 + cnt*12 bytes, so ~56 B with three SBAS SVs against an 11.5 kB/s link already carrying ~3.9 kB/s. */
    ackOut = ubxValSetSend(1000);
  }
  /* Navigation: automotive, min elevation 10 deg, tAcc 300 m, static hold 0.40 m/s.
     v1.0.3-M9N-35 BUG FIX 3 — up to 3 attempts while there is no reply. */
  int ackNav = -1;
  uint8_t navTries = 0;
  while (navTries < 3 && ackNav == -1) {
    navTries++;
    ubxValSetBegin();
    ubxValAdd(K_NAVSPG_DYNMODEL, 4);        /* AUTOMOT */
    ubxValAdd(K_NAVSPG_INFIL_MINELEV, 10);  /* deg (I1) */
    ubxValAdd(K_NAVSPG_OUTFIL_TACC, 300);   /* m (U2) */
    ubxValAdd(K_MOT_GNSSSPEED_THRS, 40);    /* 0.01 m/s (U1) */
    /* v1.1.8-M9N-35 CHANGE 2 — search every SBAS PRN. The module default is 0x72b88, a fixed list
       of nine (123, 127, 128, 129, 131, 133, 136, 137, 138) that is wrong in both markets we sell
       into: EGNOS runs operationally on PRN 121 and 136 (123 is test mode, and USE_TESTMODE is 0
       by default so it is found and refused), and WAAS runs on 131, 133 and 135 since PRN 138 was
       decommissioned in 2022. The default therefore misses 121 in Europe and 135 in North America
       and still hunts a satellite that stopped transmitting three years ago. 0 means auto-scan
       all, which is a superset of the default: it cannot remove a satellite, only add. Chosen over
       a region-specific list because EGNOS has reshuffled its PRNs repeatedly and a hardcoded mask
       would strand a unit in the field with no indication why.
       CFG-SBAS is not CFG-SIGNAL: it does not reset the GNSS subsystem (interface description
       5.9.22 carries that warning, 5.9.20 does not), so it belongs in this block. */
    ubxValAdd(K_SBAS_PRNSCANMASK, 0);
    ackNav = ubxValSetSend(1000);
  }
  /* v1.0.24-M9N-35 BUG FIX 1 — interference monitor on, so MON-RF jammingState is OK / WARN / CRIT
     (was 0 = unknown, shown "?"). Own VALSET: a NAK here leaves the other
     settings alone. Not part of gpsCfgFails. */
  int ackItfm = -1;
  uint8_t itfmTries = 0;
  while (itfmTries < 3 && ackItfm == -1) {
    itfmTries++;
    ubxValSetBegin();
    ubxValAdd(K_ITFM_ENABLE, 1);
    ubxValAdd(K_ITFM_ANTSETTING, 2); /* v1.1.14-M9N-35 CHANGE 1 — ACTIVE: the fitted antenna has a 28 dB LNA. Left at the
                                        UNKNOWN default since the monitor was enabled in v1.0.24, so it ran with less
                                        information than it could have. Same ITFM group, same ack-checked VALSET. */
    ackItfm = ubxValSetSend(1000);
  }
  /* Constellations: read back; write only if one is off (CFG-SIGNAL writes
     reset the GNSS subsystem). */
  static const uint32_t sigKeys[] = {
    K_SIGNAL_GPS_ENA, K_SIGNAL_GPS_L1CA_ENA, K_SIGNAL_SBAS_ENA, K_SIGNAL_SBAS_L1CA_ENA,
    K_SIGNAL_GAL_ENA, K_SIGNAL_GAL_E1_ENA, K_SIGNAL_BDS_ENA, K_SIGNAL_BDS_B1_ENA,
    K_SIGNAL_QZSS_ENA, K_SIGNAL_QZSS_L1CA_ENA, K_SIGNAL_GLO_ENA, K_SIGNAL_GLO_L1_ENA
  };
  static const char *const sigNames[] = {
    "GPS", "GPS L1C/A", "SBAS", "SBAS L1C/A", "Galileo", "Galileo E1", "BeiDou", "BeiDou B1I",
    "QZSS", "QZSS L1C/A", "GLONASS", "GLONASS L1"
  };
  bool sigAllOn = true, sigReadOk = true;
  /* v1.0.91-M9N-35 CHANGE 1 — the twelve readbacks are a boot-only check (12 s against a silent module); after a
     module reset the constellation set is the module's default, which is every one of these on. */
  for (size_t i = 0; boot && i < sizeof(sigKeys) / sizeof(sigKeys[0]); i++) {
    uint32_t v = 0;
    if (!ubxValGet(sigKeys[i], &v)) { sigReadOk = false; break; }
    if (v == 0) sigAllOn = false;
#ifdef ALTURA_GPS_DIAG
    Serial.printf("[GPS DIAG] CFG-SIGNAL %-11s %s\n", sigNames[i], v ? "ON" : "off");
#endif
  }
  int ackSig = 2; /* 2 = not sent */
  if (sigReadOk && !sigAllOn) {
    ubxValSetBegin();
    for (size_t i = 0; i < sizeof(sigKeys) / sizeof(sigKeys[0]); i++) ubxValAdd(sigKeys[i], 1);
    ackSig = ubxValSetSend(1500);
    delay(500); /* interface description 5.9.22: wait 0.5 s after the ACK */
  }
  /* Rate last, after the GNSS set is settled: 40 ms, nav ratio 1, UTC aligned.
     Up to 3 attempts as the M8 did for CFG-RATE. */
  int ackRate = -1;
  uint8_t rateTries = 0;
  while (rateTries < 3 && ackRate == -1) {
    rateTries++;
    ubxValSetBegin();
    ubxValAdd(K_RATE_MEAS, M9N_MEAS_MS);
    ubxValAdd(K_RATE_NAV, 1);
    ubxValAdd(K_RATE_TIMEREF, 0); /* UTC */
    ackRate = ubxValSetSend(1000);
  }
  /* v1.0.10-M9N-35 CHANGE 1 — CFG row on the GPS screen: VALSETs that were not ACKed. */
  gpsCfgFails = (uint8_t)((ackOut != 1) + (ackNav != 1) + (ackRate != 1) + ((ackSig != 2 && ackSig != 1) ? 1 : 0));
#ifdef ALTURA_GPS_DIAG
  Serial.printf("[GPS DIAG] VALSET output (UBX only, PVT/DOP/EOE + SAT/RF at 1 Hz): %s on attempt %u\n", ackName(ackOut), (unsigned)outTries); /* v1.0.10-M9N-35 CHANGE 1 */
  Serial.printf("[GPS DIAG] CFG result for the GPS screen: %s\n", gpsCfgFails ? "FAIL" : "OK"); /* v1.0.10-M9N-35 CHANGE 1 */ /* v1.0.3-M9N-35 BUG FIX 3 — attempt count */
  Serial.printf("[GPS DIAG] VALSET nav (automotive, elev 10, tAcc 300, hold 0.40 m/s): %s on attempt %u\n", ackName(ackNav), (unsigned)navTries); /* v1.0.3-M9N-35 BUG FIX 3 — attempt count */
  Serial.printf("[GPS DIAG] VALSET interference monitor on: %s on attempt %u\n", ackName(ackItfm), (unsigned)itfmTries); /* v1.0.24-M9N-35 BUG FIX 1 */
  if (!sigReadOk) Serial.println("[GPS DIAG] CFG-SIGNAL readback: no reply");
  else if (sigAllOn) Serial.println("[GPS DIAG] CFG-SIGNAL: all constellations already on — not written");
  else Serial.printf("[GPS DIAG] VALSET CFG-SIGNAL all on: %s\n", ackName(ackSig));
  Serial.printf("[GPS DIAG] VALSET rate (40 ms = 25 Hz): %s on attempt %u\n", ackName(ackRate), (unsigned)rateTries);
  /* UBX-MON-VER poll: B5 62 0A 04 00 00 (checksum computed by ubxSend). */
  if (boot) {
    static uint8_t monVer[40 + 30 * 8];
    uint8_t mvId = 0;
    uint32_t mvBytes = 0;
    while (GNSS.available()) GNSS.read();
    ubxSend(0x0A, 0x04, NULL, 0);
    int n = ubxReadFrame(0x0A, 0x04, monVer, sizeof(monVer), millis() + 1500, &mvId, &mvBytes);
    if (n >= 40) {
      Serial.printf("[GPS DIAG] MON-VER sw: %.30s\n", (const char *)&monVer[0]);
      Serial.printf("[GPS DIAG] MON-VER hw: %.10s\n", (const char *)&monVer[30]);
      for (int off = 40; off + 30 <= n; off += 30) {
        Serial.printf("[GPS DIAG] MON-VER ext: %.30s\n", (const char *)&monVer[off]);
      }
    } else {
      Serial.println("[GPS DIAG] MON-VER: no reply in 1.5 s");
    }
  }
  /* Readback of the items this build sets. */
  if (boot) {
    uint32_t v;
    if (ubxValGet(K_RATE_MEAS, &v)) Serial.printf("[GPS DIAG] readback CFG-RATE-MEAS %lu ms -> %.1f Hz\n", (unsigned long)v, v ? 1000.0f / (float)v : 0.0f);
    else Serial.println("[GPS DIAG] readback CFG-RATE-MEAS: no reply");
    if (ubxValGet(K_NAVSPG_DYNMODEL, &v)) Serial.printf("[GPS DIAG] readback CFG-NAVSPG-DYNMODEL %lu (4 = automotive)\n", (unsigned long)v);
    if (ubxValGet(K_NAVSPG_INFIL_MINELEV, &v)) Serial.printf("[GPS DIAG] readback CFG-NAVSPG-INFIL_MINELEV %ld deg\n", (long)(int8_t)v);
    if (ubxValGet(K_MOT_GNSSSPEED_THRS, &v)) Serial.printf("[GPS DIAG] readback CFG-MOT-GNSSSPEED_THRS %lu (x 0.01 m/s)\n", (unsigned long)v);
    if (ubxValGet(K_UART1OUTPROT_NMEA, &v)) Serial.printf("[GPS DIAG] readback CFG-UART1OUTPROT-NMEA %lu\n", (unsigned long)v);
    /* v1.1.10-M9N-35 CHANGE 2 — read the SBAS PRN mask back. The ACK on the navigation VALSET says
       the frame was accepted; this says what the module is actually holding, which is the only way
       to confirm the eight-byte item landed as a value and not just as a well-formed frame.
       0 is what v1.1.8 CHANGE 2 sets: scan every SBAS PRN. 0x72b88 means the write did not take
       and the module default stands, which would leave EGNOS PRN 121 and WAAS PRN 135 unsearched.
       Printed as two 32-bit halves: %llu on this toolchain is not worth the risk for a diagnostic. */
    uint64_t m = 0;
    if (ubxValGet64(K_SBAS_PRNSCANMASK, &m))
      Serial.printf("[GPS DIAG] readback CFG-SBAS-PRNSCANMASK 0x%08lX%08lX%s\n",
                    (unsigned long)(uint32_t)(m >> 32), (unsigned long)(uint32_t)m,
                    m ? "  (NOT 0 — the write did not take)" : "  (0 = scan all SBAS PRNs)");
    else Serial.println("[GPS DIAG] readback CFG-SBAS-PRNSCANMASK: no reply");
  }
  Serial.println(boot ? "[GPS DIAG] done" : "[GPS DIAG] module configured again");
#endif
  while (GNSS.available()) GNSS.read(); /* drop whatever arrived during the readbacks; gpsTask starts clean */
  delay(100);
}

/* v1.1.18-M9N-35 CHANGE 1 — LVGL warnings and errors into Serial behind the [LVGL] prefix.
   Registered after lv_init(), which initialises the global the callback pointer lives in.
   The trailing newline is added only when LVGL has not already put one there. */
static void lvglLog_cb(lv_log_level_t level, const char *buf) {
  if (!buf) return;
  size_t n = strlen(buf);
  Serial.printf("[LVGL %s] %s", level >= LV_LOG_LEVEL_ERROR ? "ERR" : "WARN", buf);
  if (n == 0 || buf[n - 1] != '\n') Serial.println();
}

void setup() {
  gpio_hold_dis((gpio_num_t)TFT_BL);     /* v1.0.7-M9N-35 CHANGE 1 — release the backstop pin holds */
  gpio_hold_dis((gpio_num_t)GPS_TX_PIN);
  gpsTxIdleHigh(); /* v1.3.1-NeoGPS-35 BUG FIX 1 — GPS module RX line idle-high from the start of setup() (was undriven until GNSS.begin) */
  setCpuFrequencyMhz(240); /* v1.2.0-NeoGPS-35 CHANGE 2 — was 160: ILI9488 RGB565→RGB666 conversion + 2x pixels are CPU-bound; APB stays 80 MHz */

  // Disable WiFi and Bluetooth radios — not used by this firmware.
  // Reduces current draw and eliminates RF noise on the shared 3.3V rail.
#ifndef ALTURA_GPX_LOGGER /* v1.0.43-M9N-35 CHANGE 1 — the logger variant runs its hotspot */
  esp_wifi_stop();
#endif
#ifdef ALTURA_BLE_BUTTON
  /* v1.0.11-M9N-35 CHANGE 8 — give the Classic-BT half of the controller memory
     back to the heap; BLE is started on demand by bleSetScan() (hand button). */
  esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
#else
  // Guard required on IDF 5.x (Core 3.x): calling disable() when the
  // controller was never initialised logs an error or panics.
  if (esp_bt_controller_get_status() != ESP_BT_CONTROLLER_STATUS_IDLE) {
    esp_bt_controller_disable();
  }
#endif

  GPX_TRACE("setup start"); /* v1.0.45-M9N-35 CHANGE 1 */
  prefs.begin("rally", false);
  rally.totalTrip = prefs.getDouble("odo", 0.0);
  /* v4.9.8 CHANGE 7 — bounds check on restored odometer.
       NVS CRC protects against bit-flip and partial-write corruption (returns
       the default 0.0 if detected).  It does NOT protect against a value that
       was written correctly but is semantically wrong — e.g. a future firmware
       bug that accumulates without the motion gate, or a unit-conversion error.
       Negative values are impossible by construction (addedDistance ≥ 0 always).
       Any value outside [0, 999] is reset to zero and will be re-saved at the
       next ODO_SAVE_INTERVAL_MI threshold. */
  if (!isfinite(rally.totalTrip) || rally.totalTrip < 0.0 || rally.totalTrip >= ODO_ROLLOVER_MI) { /* v1.1.28-M9N-35 BUG FIX 1 — isfinite: NaN failed both comparisons and was kept; v1.3.2-NeoGPS-35 CHANGE 2 — was > 999.0 (wiped 999.0-999.99) */
    rally.totalTrip = 0.0;
  }
  rally.intervalTrip = prefs.getDouble("trip", 0.0); /* v1.0.84-NeoGPS CHANGE 1 — restore TRIP odo from NVS. */
  /* v1.0.84-NeoGPS CHANGE 1 — same semantic bounds check as totalTrip above.
     intervalTrip is always non-negative and cannot physically exceed the
     totalTrip ceiling of 999 miles within a single service session. */
  if (!isfinite(rally.intervalTrip) || rally.intervalTrip < 0.0 || rally.intervalTrip >= ODO_ROLLOVER_MI) { /* v1.1.28-M9N-35 BUG FIX 1; v1.3.2-NeoGPS-35 CHANGE 2 — was > 999.0 */
    rally.intervalTrip = 0.0;
  }
  rally.avgSpeed = prefs.getDouble("avg_spd", 0.0); /* v1.0.86-NeoGPS CHANGE 1 — restore avg speed from NVS. */
  if (!isfinite(rally.avgSpeed) || rally.avgSpeed < 0.0 || rally.avgSpeed > 300.0) { /* v1.1.28-M9N-35 BUG FIX 1 */
    rally.avgSpeed = 0.0;
  }
  rally.maxSpeed = prefs.getDouble("max_spd", 0.0); /* v1.0.86-NeoGPS CHANGE 1 — restore max speed from NVS. */
  if (!isfinite(rally.maxSpeed) || rally.maxSpeed < 0.0 || rally.maxSpeed > 300.0) { /* v1.1.28-M9N-35 BUG FIX 1 */
    rally.maxSpeed = 0.0;
  }
  /* v1.2.3-NeoGPS-35 BUG FIX 1 — rebuild the avg-speed denominator.
       movingTimeMs is not persisted; without it the first moving fix after
       boot computed avgSpeed = totalTrip / 0.1 s. "odo" and "avg_spd" are
       saved together under one mutex snapshot, so
       movingTimeMs = totalTrip / avgSpeed (hours) × 3 600 000 reproduces the
       saved state exactly. 4.0e9 ms keeps the result inside uint32_t.
       If avg_spd is unusable while totalTrip > 0, the average restarts from
       this boot's driving via avgDistBase instead. gpsTask() is created
       later in setup(), so no mutex is needed here. */
  rally.movingTimeMs = 0;
  rally.avgDistBase = 0.0;
  if (rally.totalTrip > 0.0) {
    double rebuiltMs = (rally.avgSpeed > 0.0) ? (rally.totalTrip / rally.avgSpeed) * 3600000.0 : 0.0;
    if (rebuiltMs >= 1.0 && rebuiltMs < 4.0e9) {
      rally.movingTimeMs = (uint32_t)(rebuiltMs + 0.5);
    } else {
      rally.avgSpeed = 0.0;
      rally.avgDistBase = rally.totalTrip;
    }
  } else {
    rally.avgSpeed = 0.0;
  }

  /* v1.0.36-M9N-35 CHANGE 1 — after a software, crash, watchdog or brown-out reset the
     RTC copy (written every 40 ms) replaces the NVS values (written every
     0.1 mi). Power-on, EN and flashing keep the NVS values. */
  if (altResetWarm(esp_reset_reason()) && rtcOdoValid() &&
      isfinite(altRtcOdo.tot) && altRtcOdo.tot >= 0.0 && altRtcOdo.tot < ODO_ROLLOVER_MI &&
      isfinite(altRtcOdo.trip) && altRtcOdo.trip >= 0.0 && altRtcOdo.trip < ODO_ROLLOVER_MI &&
      isfinite(altRtcOdo.avg) && altRtcOdo.avg >= 0.0 && altRtcOdo.avg <= 300.0 &&
      isfinite(altRtcOdo.mx) && altRtcOdo.mx >= 0.0 && altRtcOdo.mx <= 300.0 &&
      isfinite(altRtcOdo.avgBase)) {
    rally.totalTrip = altRtcOdo.tot;
    rally.intervalTrip = altRtcOdo.trip;
    rally.avgSpeed = altRtcOdo.avg;
    rally.maxSpeed = altRtcOdo.mx;
    rally.avgDistBase = altRtcOdo.avgBase;
    rally.movingTimeMs = altRtcOdo.movMs;
    prefs.putDouble("odo", rally.totalTrip);
    prefs.putDouble("trip", rally.intervalTrip);
    prefs.putDouble("avg_spd", rally.avgSpeed);
    prefs.putDouble("max_spd", rally.maxSpeed);
    altOdoFromRtc = true;
  }
  altCrashBoot(); /* v1.0.36-M9N-35 CHANGE 2 — record the previous run if it crashed; start this run's breadcrumbs */

  /* v1.0.11-M9N-35 CHANGE 6 — restore the clock offset (seconds). A unit coming
     from v1.0.10 has utc_offset (hours) + rt_adj (seconds) instead: combine them
     once, save clk_off, delete the old keys. Out-of-range values → default. */
  if (prefs.isKey("clk_off")) {
    clkOffSec = prefs.getInt("clk_off", CLK_OFF_DEFAULT_S);
  } else {
    int8_t u = (int8_t)prefs.getChar("utc_offset", -5);
    if (u < -14 || u > 14) u = -5;
    int16_t r = prefs.getShort("rt_adj", 0);
    if (r < -59 || r > 59) r = 0;
    clkOffSec = (int32_t)u * 3600 + r;
    prefs.putInt("clk_off", clkOffSec);
  }
  prefs.remove("utc_offset");
  prefs.remove("rt_adj");
  if (clkOffSec < CLK_OFF_MIN_S || clkOffSec >= CLK_OFF_MIN_S + 86400) clkOffSec = CLK_OFF_DEFAULT_S;
  pendingClkOff = clkOffSec;

  /* v1.0.11-M9N-35 CHANGE 1 — restore brightness as a percent. A v1.0.10 duty value
     (64 / 128 / 192 / 255, all > 100) is converted to the nearest 10 %. */
  {
    uint8_t savedBl = prefs.getUChar("brightness", 100);
    bool migrate = savedBl > 100;
    if (migrate) savedBl = (uint8_t)(((uint16_t)savedBl * 100u + 127u) / 255u);
    savedBl = (uint8_t)(((savedBl + 5u) / 10u) * 10u);
    if (savedBl < BL_PCT_MIN) savedBl = BL_PCT_MIN;
    if (savedBl > 100) savedBl = 100;
    blPct = savedBl;
    if (migrate) prefs.putUChar("brightness", blPct);
  }

  /* v1.0.11-M9N-35 CHANGE 2 — GENERAL settings */
  cfgShowSpeed = prefs.getUChar("show_spd", 1) != 0;
  cfgLayout = prefs.getUChar("layout", 0) ? 1 : 0; /* v1.0.17-M9N-35 CHANGE 1 — main screen layout, default ROWS */
  cfgSpdUnit = prefs.getUChar("spd_unit", CFG_SPD_UNIT_DEF) ? 1 : 0;
  cfgDistUnit = prefs.getUChar("dist_unit", CFG_DIST_UNIT_DEF) ? 1 : 0;
  cfgRecUnit = prefs.isKey("rec_unit") ? (prefs.getUChar("rec_unit", 0) ? 1 : 0) : cfgDistUnit; /* v1.0.28-M9N-35 CHANGE 1 — none saved yet: match DISTANCE UNITS */
  odoFold(); /* v1.0.26-M9N-35 BUG FIX 1 — TOTAL / TRIP restored above, now that the unit is known */
  cfgHoldTot = prefs.getUChar("hold_tot", CFG_HOLD_TOT_DEF);
  if (cfgHoldTot > 5) cfgHoldTot = CFG_HOLD_TOT_DEF;
  cfgHoldTrip = prefs.getUChar("hold_trip", CFG_HOLD_TRIP_DEF);
  if (cfgHoldTrip > 5) cfgHoldTrip = CFG_HOLD_TRIP_DEF;
  { /* v1.0.27-M9N-35 CHANGE 1 — MIN SPEED, out of range = default */
    float m = prefs.getFloat("min_spd", GPS_MIN_SPEED_MPH);
    cfgMinSpdMph = (m >= MIN_SPD_LO_MPH - 0.01f && m <= MIN_SPD_HI_MPH + 0.01f) ? m : GPS_MIN_SPEED_MPH;
  }
  cfgLostFix = prefs.getUChar("lost_fix", 0) ? 1 : 0; /* v1.0.27-M9N-35 CHANGE 2 — default FREEZE */
  pendShowSpeed = cfgShowSpeed;
  pendSpdUnit = cfgSpdUnit;
  pendDistUnit = cfgDistUnit;
  pendHoldTot = cfgHoldTot;
  pendHoldTrip = cfgHoldTrip;

  /* v1.0.11-M9N-35 CHANGE 8 — hand-button pairing */
  btnMode = (prefs.getUChar("btn_mode", 0) == 1) ? 1 : 0; /* v1.0.40-M9N-35 CHANGE 1 */
  bleRadioOff = (prefs.getUChar("ble_off", 0) == 1);      /* v1.1.20-M9N-35 CHANGE 1 — default 0: radio on */
  if (prefs.getBytesLength("btn_mac") == 6) {
    prefs.getBytes("btn_mac", btnMac, 6);
    btnIdx = prefs.getUChar("btn_idx", 0);
    btnIdle = prefs.getUChar("btn_val", 0);
    btnPaired = (btnIdx + 1 < BTN_ADV_MAX) && (prefs.getUChar("btn_fmt", 0) == BTN_FMT); /* v1.0.13-M9N-35 CHANGE 1 — was btnIdx < BTN_ADV_MAX */
  }

  // Restore theme
  themeIdx = prefs.getUChar("theme", THEME_DEFAULT); /* v1.0.15-M9N-35 CHANGE 1 — was 0 */
  if (themeIdx >= NUM_THEMES) themeIdx = THEME_DEFAULT; /* v1.0.77-M9N-35 BUG FIX 1 — clamp on the next line,
    not after batRestore(): an out-of-range theme from NVS was live across that call. batRestore() reads
    only battery keys and never touches THEMES[], so nothing could go wrong, but an unvalidated table
    index should not outlive the read that produced it. */
  batRestore(); /* v1.0.4-M9N-35 CHANGE 1 — battery estimate from NVS */
  usageRestore(); /* v1.5.0-35-M9N CHANGE 1 — USAGE ledger from its own NVS namespace */
  svcBegin(); /* v1.7.0-35-M9N CHANGE 1 — the service code from its own NVS namespace */

  // Restore font
  fontIdx = prefs.getUChar("font_idx", 0);
  if (fontIdx >= NUM_FONTS) fontIdx = 0;

  // v1.0.55-NeoGPS — one-time NVS migration: remove legacy cal_* keys
  // left behind by v1.0.43..v1.0.54 firmware. prefs.remove() on a
  // nonexistent key is a no-op under the ESP32 Preferences library,
  // so this is safe to execute unconditionally on every boot.
  prefs.remove("cal_valid");
  prefs.remove("cal_ax");
  prefs.remove("cal_bx");
  prefs.remove("cal_dx");
  prefs.remove("cal_ay");
  prefs.remove("cal_by");
  prefs.remove("cal_dy");
  prefs.remove("wifi_on"); /* v1.0.92-M9N-35 CHANGE 5 — dead since v1.0.56-M9N-35; clears it from units in the field */

  dataMutex = xSemaphoreCreateMutex();
  /* v4.9.8 CHANGE 5 — guard against xSemaphoreCreateMutex() returning NULL.
       On a healthy ESP32 this cannot fail here (heap is nearly empty at this
       point in setup()), but passing NULL to xSemaphoreTake() is undefined
       behaviour under FreeRTOS.  If allocation ever fails, restart immediately
       rather than proceeding to the first xSemaphoreTake with a NULL handle. */
  if (!dataMutex) { esp_restart(); }

  // -----------------------------------------------------------------
  // v1.0.0-M9N-35 CHANGE 2 — NEO-M9N bring-up: find the module's current
  // baud, move it to 115200, then configure with UBX-CFG-VALSET (RAM layer,
  // re-sent every boot). Replaces the M8 CFG-PRT / CFG-RATE / CFG-MSG /
  // CFG-SBAS / CFG-NAV5 / CFG-GNSS block.
  // -----------------------------------------------------------------
#if defined(ALTURA_SPEED_LINK) || defined(ALTURA_GPS_DIAG) || defined(ALTURA_FLUSH_DIAG) /* v1.3.3-NeoGPS-35 CHANGE 3 — || ALTURA_FLUSH_DIAG */
  Serial.begin(SPEED_LINK_BAUD); /* v1.3.0-NeoGPS-35 CHANGE 1 — UART0 for the speed link and/or diagnostics */
#endif
#ifdef ALTURA_GPS_DIAG
#ifdef ALTURA_BOOT_SERIAL_WAIT
  delay(3000); /* v1.0.92-M9N-35 CHANGE 1 — give the IDE Serial Monitor time to reattach after an upload reset */
#endif
  Serial.println();
  Serial.printf("[GPS DIAG] %s — NEO-M9N on UART2: ESP32 RX = IO%d (module TX), ESP32 TX = IO%d (module RX)\n",
                FIRMWARE_VERSION, GPS_RX_PIN, GPS_TX_PIN);
#endif
  GNSS.setRxBufferSize(4096); /* v1.0.0-M9N-35 CHANGE 2 — 25 Hz UBX (~2.9 kB/s) plus NMEA until it is switched off */
  gpsConfigure(true); /* v1.0.91-M9N-35 CHANGE 1 — the same sequence gpsTask reruns after a module reset */

  GPX_TRACE("before lv_init (GPS probed)"); /* v1.0.45-M9N-35 CHANGE 1 */
  lv_init();
  lv_log_register_print_cb(lvglLog_cb); /* v1.1.18-M9N-35 CHANGE 1 */

  // Allocate two DMA-capable draw buffers at runtime.
  // MALLOC_CAP_DMA ensures the SPI hardware can access them directly,
  // eliminating CPU stalls during 55 MHz SPI transfers to the ILI9341.
  draw_buf1 = (lv_color_t *)heap_caps_malloc(DRAW_BUF_SIZE, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
#ifdef ALTURA_GPX_LOGGER
  draw_buf2 = nullptr; /* v1.0.46-M9N-35 CHANGE 1 — logger variant: one 30,720 B buffer (the DMA flush task keeps its own 2 x 3 KB chunks) */
#else
  draw_buf2 = (lv_color_t *)heap_caps_malloc(DRAW_BUF_SIZE, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
#endif
  /* v1.0.0-NeoGPS-35 CHANGE 6 — 2 x 61,440 B requested on the 3.5"; if either
     allocation fails, free both and retry at the 1/10-screen size (2 x 30,720 B,
     the 2.8" footprint) before giving up.
     v1.0.46-M9N-35 NOTE — on the 3.5" M9N the 1/5 pair never fits: the largest free
     block is ~110 KB, so the second 61,440 B allocation fails and every boot has
     taken this fallback (2 x 30,720 B) since the 1/5 size was introduced. Measured
     2026-11-27 with the GPX_TRACE heap trace. Behaviour unchanged. */
#ifdef ALTURA_GPX_LOGGER
  if (!draw_buf1) {
#else
  if (!draw_buf1 || !draw_buf2) {
#endif
    if (draw_buf1) { heap_caps_free(draw_buf1); draw_buf1 = nullptr; }
    if (draw_buf2) { heap_caps_free(draw_buf2); draw_buf2 = nullptr; }
    drawBufBytes = DRAW_BUF_SIZE_FALLBACK;
    draw_buf1 = (lv_color_t *)heap_caps_malloc(drawBufBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
#ifndef ALTURA_GPX_LOGGER
    draw_buf2 = (lv_color_t *)heap_caps_malloc(drawBufBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
#endif
  }
#ifdef ALTURA_GPX_LOGGER
  if (!draw_buf1) {
#else
  if (!draw_buf1 || !draw_buf2) {
#endif
    /* v4.9.8 CHANGE 5 — explicit restart on DMA alloc failure.
           Prior code: while(1){delay(1000);} — relied on the WDT firing
           after WDT_TIMEOUT_S seconds to reset the board.  esp_restart()
           makes the intent immediate and unambiguous, and avoids the
           5-second hang-then-restart cycle. */
    esp_restart();
  }

  GPX_TRACE("draw buffers allocated"); /* v1.0.45-M9N-35 CHANGE 1 */
  /* v1.7.2-35-M9N CHANGE 1 — backlight off and the pin held low through the display set-up.
     TFT_eSPI::begin() drives TFT_BL high at its end, which lit the panel before anything was drawn
     (a white screen). The hold makes the pad ignore that. Not done earlier in setup(): RESTARTING
     from altRestartShield() has to stay readable until here. */
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, LOW);
  gpio_hold_en((gpio_num_t)TFT_BL);
  lv_display_t *disp = alturaDisplayCreate(SCREEN_WIDTH, SCREEN_HEIGHT, draw_buf1, drawBufBytes); /* v1.3.3-NeoGPS-35 CHANGE 2 — was lv_tft_espi_create(); v1.0.0-NeoGPS-35 CHANGE 6 — was DRAW_BUF_SIZE */
  lv_display_set_buffers(disp, draw_buf1, draw_buf2, drawBufBytes, LV_DISPLAY_RENDER_MODE_PARTIAL); /* v1.0.0-NeoGPS-35 CHANGE 6 — was DRAW_BUF_SIZE */
  lv_display_set_rotation(disp, LV_DISPLAY_ROTATION_90);
  lv_timer_set_period(lv_display_get_refr_timer(disp), 16); /* v1.0.35-M9N-35 CHANGE 1 — refresh period 33 (LVGL default) → 16 ms */

  // Backlight PWM — initialised HERE, after lv_tft_espi_create().
  // TFT_eSPI::begin() (called inside lv_tft_espi_create — alturaDisplayCreate since v1.3.3-NeoGPS-35) reconfigures
  // GPIO TFT_BL as a plain digital output, which detaches it from the
  // LEDC peripheral and breaks PWM control. Initialising LEDC after
  // lv_tft_espi_create() ensures the pin stays bound to the LEDC channel
  // and ledcWrite() changes take effect at runtime.
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  ledcAttach(TFT_BL, BL_PWM_FREQ, BL_PWM_RES); /* Core 3.x unified API */
#else
  ledcSetup(BL_PWM_CHANNEL, BL_PWM_FREQ, BL_PWM_RES);
  ledcAttachPin(TFT_BL, BL_PWM_CHANNEL); /* Core 2.x legacy API */
#endif
  /* v1.7.2-35-M9N CHANGE 1 — was applyBrightness(). Duty 0, then let go of the pin: it stays dark
     until blFadeUp(), after the splash is drawn. */
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  ledcWrite(TFT_BL, 0);
#else
  ledcWrite(BL_PWM_CHANNEL, 0);
#endif
  delay(1); /* a new duty is taken at the next PWM period, 0.2 ms at 5 kHz */
  gpio_hold_dis((gpio_num_t)TFT_BL);

  touchscreenSPI.begin(TOUCH_CLK, TOUCH_MISO, TOUCH_MOSI, TOUCH_CS);
#if defined(ALTURA_SPEED_LINK) || defined(ALTURA_GPS_DIAG) || defined(ALTURA_FLUSH_DIAG)
  altCrashPrint(); /* v1.0.36-M9N-35 CHANGE 2 — Serial only */
#endif
  touch.begin(touchscreenSPI);
#ifdef ALTURA_DMA_FLUSH
  alturaDmaReady = alturaDmaInit(); /* v1.0.34-M9N-35 CHANGE 1 — after touchscreenSPI.begin(); falls back to the burst path */
  alturaDmaOn = alturaDmaReady;
  Serial.printf("[FLUSH] DMA %s\n", alturaDmaReady ? "on (Core 1 FLUSH task, 2 x 3072 B)" : "FAILED - burst path");
#endif

  lv_indev_t *indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touch_read);
  lv_indev_set_long_press_time(indev, 2000);
  lv_timer_set_period(lv_indev_get_read_timer(indev), 20); /* v1.2.2-NeoGPS-35 CHANGE 2 — touch poll 33 ms (LV_DEF_REFR_PERIOD) → 20 ms */
  lv_indev_set_scroll_limit(indev, 6); /* v1.2.1-NeoGPS-35 CHANGE 1 */ /* px of drag before a scroll starts (LVGL default 10) */

  // Build the resident screens; the others are built when opened (v1.0.11-M9N-35 CHANGE 9)
  GPX_TRACE("display + touch ready"); /* v1.0.45-M9N-35 CHANGE 1 */
  buildMainUI();
  GPX_TRACE("main screen built");
  buildMenuUI();
  GPX_TRACE("menu screen built");
  intHdrRefresh();  /* v1.0.11-M9N-35 CHANGE 3 — header with the unit (RICHO boots in RECCE) */

  // Apply restored (or default) theme and font to all screens before first render
  applyTheme();
  layoutMain(); /* v1.0.11-M9N-35 CHANGE 4 — side-by-side or stacked; calls applyFont() */

  // Build splash last (its timer callback references scr_main)
  buildSplashUI();
  GPX_TRACE("splash built"); /* v1.0.45-M9N-35 CHANGE 1 */

  // Show splash first — auto-transitions to scr_main after SPLASH_DURATION_MS
  lv_screen_load(scr_splash);
#ifdef ALTURA_FLUSH_DIAG
  alturaFlushBenchmark(disp); /* v1.3.3-NeoGPS-35 CHANGE 3 — old vs burst full-screen time */
#endif

  /* v1.0.93-M9N-35 CHANGE 2 — 200 ms, not 40. Since v1.0.2-M9N-35 CHANGE 1 loop() calls
     ui_update() the moment an epoch lands, and epochs land every 40 ms at 25 Hz, so the
     40 ms timer was a second, unsynchronised caller: ui_update() ran about 50 times a
     second to redraw 25 epochs, and every other pass took dataMutex and re-read the whole
     rally struct to find nothing changed. The timer is now only the fallback for when no
     epoch arrives (GPS stalled or never acquired): it keeps crumbTick(), the LED state
     machines and the clock placeholder alive at 5 Hz. The blink timers and the battery
     timer are separate and unaffected. Nothing on screen updates faster than an epoch. */
  lv_timer_create(ui_update, 200, NULL);
  lv_timer_create(bleTick_cb, 20, NULL); /* v1.0.11-M9N-35 CHANGE 8 — drains the BLE advertisement ring */
  bleWanted();                           /* v1.0.11-M9N-35 CHANGE 8 — start scanning now if a button is paired */
  GPX_TRACE("ble started"); /* v1.0.45-M9N-35 CHANGE 1 */
  lv_timer_create(batTick_cb, 1000, NULL); /* v1.0.4-M9N-35 CHANGE 1 — battery estimate, 1 s */

  // Watchdog — compatible with IDF 4.x (Core 2.x) and IDF 5.x (Core 3.x)
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  /* v1.0.92-M9N-35 CHANGE 8 — the IDF already started the task watchdog before setup() runs
     (CONFIG_ESP_TASK_WDT_INIT=y in the core's sdkconfig), so esp_task_wdt_init() returned
     ESP_ERR_INVALID_STATE and did nothing. Its result was not checked, so WDT_TIMEOUT_S and
     trigger_panic were never applied; they only matched because sdkconfig happens to say 5 s and
     panic. An edit to WDT_TIMEOUT_S would have looked right and done nothing. idle_core_mask is
     now 1 << 0, not 0: sdkconfig has CHECK_IDLE_TASK_CPU0=y, so IDLE0 is subscribed today and the
     2026-11-29 record (v1.0.71-M9N-35 CHANGE 2) came from exactly that. Passing 0 here once the
     call takes effect would drop that coverage. */
  esp_task_wdt_config_t wdt_config = {
    .timeout_ms = WDT_TIMEOUT_S * 1000,
    .idle_core_mask = (1u << 0), /* keep IDLE0 watched, as sdkconfig already does */
    .trigger_panic = true
  };
  /* v1.0.96-M9N-35 CHANGE 2 — reconfigure first, init only as the fallback. The IDF logs
     "E task_wdt: esp_task_wdt_init(517): TWDT already initialized" at ERROR level from inside
     esp_task_wdt_init() before it returns ESP_ERR_INVALID_STATE, so the v1.0.92-M9N-35 CHANGE 8
     order printed an alarming line on every boot that meant nothing. With CONFIG_ESP_TASK_WDT_INIT=y
     the TWDT is always already running by the time setup() is reached, so esp_task_wdt_reconfigure()
     is the call that applies and it succeeds silently. The guard is != ESP_OK rather than the one
     error code, so any reconfigure failure still falls back to init. Behaviour is unchanged; only
     the log line goes. The [WDT] print below still reports a genuine failure of both calls. */
  esp_err_t wdtErr = esp_task_wdt_reconfigure(&wdt_config);
  if (wdtErr != ESP_OK) wdtErr = esp_task_wdt_init(&wdt_config);
#if defined(ALTURA_SPEED_LINK) || defined(ALTURA_GPS_DIAG) || defined(ALTURA_FLUSH_DIAG)
  if (wdtErr != ESP_OK) Serial.printf("[WDT] config not applied: %d\n", (int)wdtErr);
#endif
#else
  esp_task_wdt_init(WDT_TIMEOUT_S, true);
#endif

  TaskHandle_t gpsTaskH = NULL; /* v1.1.16-M9N-35 CHANGE 1 */
  xTaskCreatePinnedToCore(gpsTask, "GPS", 8192, NULL, 2, &gpsTaskH, 0);
  GPX_TRACE("gps task started"); /* v1.0.45-M9N-35 CHANGE 1 */
#if defined(ALTURA_GPX_LOGGER)
  /* v1.1.16-M9N-35 CHANGE 1 — hand the stack gauges their handles; setup() runs in loopTask */
  gpxLoggerTaskHandles(gpsTaskH, alturaFlushTaskH, xTaskGetCurrentTaskHandle());
#endif

  // v1.0.87-NeoGPS CHANGE 2 — Dual Button unit GPIO init. Active-low: LOW = pressed, HIGH = released.
  // v1.1.15-M9N-35 CHANGE 1 — comment corrected; the code has been INPUT_PULLUP since v1.0.23-M9N-35
  // BUG FIX 1. No button box is fitted to the production unit: these are the I2C header pins (21/22
  // on the 3.5"), open, and the internal pull-up is what keeps them from floating and reading as
  // presses. v1.0.87 said "INPUT (no MCU pull) is correct" because a fitted box supplies its own
  // bias — when one is, its pull-up simply sits in parallel with the internal one. Both cases need
  // INPUT_PULLUP; the one in the car today is the one that needed the fix.
  pinMode(DUAL_BTN_A_PIN, INPUT_PULLUP); /* v1.0.23-M9N-35 BUG FIX 1 — was INPUT (pin floated with no button box) */ /* Blue A — clears TOTAL */
  pinMode(DUAL_BTN_B_PIN, INPUT_PULLUP); /* v1.0.23-M9N-35 BUG FIX 1 — was INPUT */ /* Red  B — clears TRIP  */

  // Force first render after GPS task is running so the display is live
  // as quickly as possible. dataMutex protects rally struct; ui_update
  // timer has not yet fired at this point so no LVGL race condition.
  lv_refr_now(NULL);

  /* v1.7.2-35-M9N CHANGE 1 — the splash is complete, so light it. Before gpxLoggerBegin() on purpose:
     with no card SD.begin() takes about 950 ms, and the unit would look dead for that time. */
#ifdef ALTURA_DMA_FLUSH
  alturaDmaWaitIdle(); /* every band is on the panel */
#endif
  blFadeUp();

#ifdef ALTURA_GPX_LOGGER
  gpxLoggerBegin("Altura " FIRMWARE_VERSION);
#ifdef ALTURA_SIM
  simRouteBegin(); /* v1.0.69-M9N-35 CHANGE 1 — the scripted drive replaces the receiver */
#endif
  { /* v1.0.50-M9N-35 CHANGE 1 — restart log for the phone page (same data as the [CRASH] lines) */
    char rl[480];
    String last = prefs.isKey("crash_rec") ? prefs.getString("crash_rec", "") : String("none");
    snprintf(rl, sizeof rl, "this boot: reset %s, odometer from %s\ncrashes recorded: %lu\nlast: %s",
             altResetName(altBootReason), altOdoFromRtc ? "RTC" : "NVS", (unsigned long)prefs.getUInt("crash_n", 0), last.c_str());
    gpxLoggerSetRestartLog(rl);
  }
  gpxAccelSetUnit(cfgSpdUnit != 0); /* v1.0.49-M9N-35 CHANGE 1 — timer targets in the GENERAL speed unit */
  /* v1.0.56-M9N-35 CHANGE 3 — power-on always starts with the hotspot off and the button on.
     v1.0.92-M9N-35 CHANGE 5 — the quoted "wifi_on" restore line went with the key. */
#endif

  // v1.0.29-NeoGPS BUG FIX 1 — anchor lastTick to actual boot-completion
  // time. Without this, lv_tick_inc(millis() - 0) on the first loop()
  // call injects the full boot duration into LVGL's tick counter, firing
  // all timers immediately on the first frame.
#if defined(ALTURA_MEMDIAG) && defined(ALTURA_GPX_LOGGER)
  Serial.println("[MEM] DIAGNOSTIC BUILD (-DALTURA_MEMDIAG): \"X\" runs the screen cycle. Not for the car."); /* v1.1.31-M9N-35 CHANGE 2 */
#endif
  lastTick = millis();
}

/* v1.1.31-M9N-35 CHANGE 2 — screen-cycle memory diagnostic, diagnostic build only. "X" on the
   serial console opens and closes every child screen MEMCYC_ROUNDS times and prints the free
   internal heap after each round, which is what tells a leak in a build/delete path from noise.
   One step per loop() iteration, never a blocking loop: loop() is the LVGL task and the only
   thing feeding the watchdog on core 1, so blocking here would reset the unit. Each open and
   each close is followed by MEMCYC_SETTLE iterations so lv_obj_delete_async() has actually run
   before the heap is read — goBack() only queues the delete. */
#if defined(ALTURA_MEMDIAG) && defined(ALTURA_GPX_LOGGER)
#define MEMCYC_ROUNDS 20
#define MEMCYC_SETTLE 20 /* loop() iterations, about 5 ms each */
static void memCycAdjust(lv_event_t *) { openAdjust(0); } /* openAdjust takes a target, not an event */
static const struct { const char *name; void (*open)(lv_event_t *); bool runs; } MEMCYC[] = {
  { "GPS",     open_gps_cb,     false },
  { "CLOCK",   open_clock_cb,   false },
  { "DISPLAY", open_display_cb, false },
  { "GENERAL", open_general_cb, false },
  { "THEME",   open_theme_cb,   false },
  { "FONT",    open_font_cb,    false },
  { "F RESET", open_freset_cb,  false }, /* opening only; the reset needs CONFIRM */
  { "ADJUST",  memCycAdjust,    false },
  { "BUTTON",  open_button_cb,  false },
  { "TIMER",   open_timer_cb,   true  }, /* also builds and deletes the LAST RUNS top-layer overlay */
};
#define MEMCYC_N (sizeof MEMCYC / sizeof MEMCYC[0])
static uint8_t memCycPhase = 0, memCycIdx = 0, memCycWait = 0;
static uint16_t memCycRound = 0;
static uint32_t memCycBase = 0, memCycRoundStart = 0;
static uint32_t memCycFree(void) { return (uint32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
void alturaMemCycStart(void) {
  if (memCycPhase) { Serial.println("[MEM] cycle already running"); return; }
  if (!scr_menu) { Serial.println("[MEM] no MENU screen (hotspot lock?) — not starting"); return; }
  memCycRound = 0; memCycIdx = 0; memCycWait = 0;
  memCycBase = memCycRoundStart = memCycFree();
  Serial.printf("[MEM] screen cycle: %u rounds of %u screens, free %lu B at start\n",
                (unsigned)MEMCYC_ROUNDS, (unsigned)MEMCYC_N, (unsigned long)memCycBase);
  memCycPhase = 1;
}
static void memCycStep(void) {
  switch (memCycPhase) {
    case 0: return;
    case 1: /* open screen memCycIdx from MENU */
      if (lv_screen_active() != scr_menu) lv_screen_load_anim(scr_menu, LV_SCR_LOAD_ANIM_NONE, 0, 0, false);
      MEMCYC[memCycIdx].open(nullptr);
      memCycWait = MEMCYC_SETTLE; memCycPhase = 2; break;
    case 2:
      if (memCycWait) { memCycWait--; break; }
      if (MEMCYC[memCycIdx].runs) timer_runs_open_cb(nullptr);
      memCycWait = MEMCYC_SETTLE; memCycPhase = 3; break;
    case 3:
      if (memCycWait) { memCycWait--; break; }
      if (MEMCYC[memCycIdx].runs) timerRunsClose();
      memCycPhase = 4; break;
    case 4: /* leave: forgetChild() + lv_obj_delete_async() */
      goBack(scr_menu, LV_SCR_LOAD_ANIM_NONE, 0);
      memCycWait = MEMCYC_SETTLE; memCycPhase = 5; break;
    case 5:
      if (memCycWait) { memCycWait--; break; }
      if (++memCycIdx < MEMCYC_N) { memCycPhase = 1; break; }
      memCycIdx = 0;
      memCycRound++;
      {
        uint32_t f = memCycFree();
        Serial.printf("[MEM] round %u/%u: free %lu B, this round %+ld B, total %+ld B, min %lu B\n",
                      (unsigned)memCycRound, (unsigned)MEMCYC_ROUNDS, (unsigned long)f,
                      (long)f - (long)memCycRoundStart, (long)f - (long)memCycBase,
                      (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        memCycRoundStart = f;
        if (memCycRound >= MEMCYC_ROUNDS) {
          Serial.printf("[MEM] cycle done: %u rounds, free %lu -> %lu B (%+ld B, %+ld B per round)\n",
                        (unsigned)MEMCYC_ROUNDS, (unsigned long)memCycBase, (unsigned long)f,
                        (long)f - (long)memCycBase, ((long)f - (long)memCycBase) / (long)MEMCYC_ROUNDS);
          memCycPhase = 0;
        } else memCycPhase = 1;
      }
      break;
  }
}
#endif /* ALTURA_MEMDIAG && ALTURA_GPX_LOGGER */

// =====================
// ====== LOOP ========
// =====================
void loop() {
#ifdef ALTURA_GPX_LOGGER
  gpxLoggerLoop(); /* v1.0.48-M9N-35 CHANGE 1 — serial L / S commands, 10 s status line */
#else
  { /* v1.7.0-35-M9N CHANGE 1 — this build has no serial console, so it reads the "K" command itself */
    static char cmd[12];
    static uint8_t cn = 0;
    while (Serial.available()) {
      char ch = (char)Serial.read();
      if (ch == '\r') continue;
      if (ch != '\n') { if (cn < sizeof cmd - 1) cmd[cn++] = ch; continue; }
      cmd[cn] = 0;
      cn = 0;
      if (cmd[0] == 'K') svcSerialCmd(cmd + 1);
    }
  }
#endif
  /* v4.9.8 CHANGE 4 — Register loop() (Core 1) with the hardware watchdog.
       Prior to this change esp_task_wdt_add() was called only from gpsTask()
       (Core 0).  The WDT therefore monitored Core 0 exclusively: a deadlock
       or infinite spin on Core 1 (e.g. a hung xSemaphoreTake in a UI callback)
       would never trigger the watchdog because Core 0 continued resetting it
       every 200 ms via vTaskDelay.  This change extends WDT coverage to the
       LVGL / UI core.
       esp_task_wdt_add(NULL) is called once at first entry; subsequent calls
       are no-ops on IDF 4.x/5.x (the task is already subscribed).  The guard
       ensures correctness across both IDF generations without an additional
       static flag. */
  static bool wdtRegistered = false;
  if (!wdtRegistered) {
    esp_task_wdt_add(NULL);
    wdtRegistered = true;
  }
  esp_task_wdt_reset();
  altWdtFedLoop = millis(); /* v1.0.70-M9N-35 CHANGE 1 */

  // v1.0.87-NeoGPS CHANGE 2 — Dual Button unit polling (ported from M9V v2.1.8).
  // Runs on Core 1 (same core as LVGL) so direct lv_obj calls are safe.
  // Each button is independently debounced (20 ms). Edge detection on the
  // debounced stable state drives press and release actions that mirror the
  // corresponding touchscreen callbacks exactly.
  {
    static bool aLast   = HIGH; static bool aStable = HIGH; static uint32_t aDebMs = 0;
    static bool bLast   = HIGH; static bool bStable = HIGH; static uint32_t bDebMs = 0;

    bool aRaw = (bool)digitalRead(DUAL_BTN_A_PIN);
    bool bRaw = (bool)digitalRead(DUAL_BTN_B_PIN);

    // Restart debounce timer on any raw state change
    if (aRaw != aLast) { aLast = aRaw; aDebMs = millis(); }
    if (bRaw != bLast) { bLast = bRaw; bDebMs = millis(); }

    // Accept new stable state after 20 ms of no further change
    if ((millis() - aDebMs) >= 20u && aLast != aStable) {
      aStable = aLast;
      if (aStable == LOW) {
        clrOdoPress_cb(nullptr);   /* v1.0.11-M9N-35 CHANGE 5 — same hold-to-reset as the touch button; was an inline copy of the snap-to-full clear */
      } else {
        clrOdoRelease_cb(nullptr); /* v1.0.11-M9N-35 CHANGE 5 */
      }
    }

    if ((millis() - bDebMs) >= 20u && bLast != bStable) {
      bStable = bLast;
      if (bStable == LOW) {
        clrIntPress_cb(nullptr);   /* v1.0.11-M9N-35 CHANGE 5 */
      } else {
        clrIntRelease_cb(nullptr); /* v1.0.11-M9N-35 CHANGE 5 */
      }
    }
  }

  /* v4.3.0 CHANGE 2 — lv_tick_inc drift fix.
       millis() is captured exactly once per iteration into 'now'.
       lv_task_handler() is called between the capture and lv_tick_inc()
       so that the handler's own execution time is credited to the next
       tick's delta rather than discarded. This matches the canonical LVGL
       usage pattern and eliminates the ~0.5 ms/s undercount that resulted
       from calling millis() twice (once for delta, once for lastTick). */
  /* v1.0.2-M9N-35 CHANGE 1 — update on arrival: draw a new epoch at once
     instead of on the next 40 ms tick + 33 ms refresh. */
  if (gpsNew) {
    gpsNew = false;
    ui_update(NULL);
    lv_refr_now(NULL);
  }
#if defined(ALTURA_MEMDIAG) && defined(ALTURA_GPX_LOGGER)
  memCycStep(); /* v1.1.31-M9N-35 CHANGE 2 — one step, then the handler below runs it out */
#endif
  uint32_t now = millis();
  lv_task_handler();
  batTouchPoll(); /* v1.4.0-35-M9N CHANGE 4 — opens the low-battery panel after a tap has been delivered */
  lv_tick_inc(now - lastTick);
  lastTick = now;
#ifdef ALTURA_FLUSH_DIAG
  /* v1.3.3-NeoGPS-35 CHANGE 3 — time spent sending pixels, every 5 s. */
  {
    static uint32_t lastFlushRep = 0;
    if (now - lastFlushRep >= 5000u) {
      uint32_t span = now - lastFlushRep;
      lastFlushRep = now;
      /* v1.0.34-M9N-35 CHANGE 1 — copy and clear under the spinlock (the flush task updates them) */
      portENTER_CRITICAL(&alturaDiagMux);
      uint32_t cFlushUs = flushUs, cFlushPx = flushPx, cFlushCount = flushCount;
      uint32_t cFrameCount = frameCount, cFrameUs = frameUs, cFrameFlushUs = frameFlushUs;
      uint32_t cFrameMaxUs = frameMaxUs, cFrameMaxPx = frameMaxPx;
      flushUs = 0;
      flushPx = 0;
      flushCount = 0;
      frameCount = frameUs = frameFlushUs = frameMaxUs = frameMaxPx = 0; /* v1.0.31-M9N-35 CHANGE 1 */
      portEXIT_CRITICAL(&alturaDiagMux);
      Serial.printf("[FLUSH] 5 s: %lu flushes, %lu px, busy %lu ms (%lu %%)"
                    " | frames %lu: draw %lu ms + send %lu ms, avg %lu ms, longest %lu ms (%lu px)\n", /* v1.0.31-M9N-35 CHANGE 1 — frames part */
                    (unsigned long)cFlushCount, (unsigned long)cFlushPx, (unsigned long)(cFlushUs / 1000u),
                    (unsigned long)(span ? (cFlushUs / 10u) / span : 0u),
                    (unsigned long)cFrameCount, (unsigned long)((cFrameUs - cFrameFlushUs) / 1000u),
                    (unsigned long)(cFrameFlushUs / 1000u), (unsigned long)(cFrameCount ? cFrameUs / cFrameCount / 1000u : 0u),
                    (unsigned long)(cFrameMaxUs / 1000u), (unsigned long)cFrameMaxPx);
    }
  }
#endif
  vTaskDelay(pdMS_TO_TICKS(5));
}
