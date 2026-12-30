// ============================================================
// altura_driver_display_4_3_M9N.ino — Altura Driver Display (speedometer)  v1.2.0-43-M9N
//
// Change history: CHANGELOG.md in this sketch folder, newest first.
// Every change gets a block there (version, CHANGE / BUG FIX, WAS, NOW,
// Scope, Revert); the change sites keep their version-keyed comments.
// ============================================================

#include <Arduino.h>
#include <lvgl.h>
#include <Preferences.h>
#include <SPI.h>
#include <XPT2046_Touchscreen.h>
#include "esp_lcd_panel_rgb.h"
#include "esp_lcd_panel_ops.h"
#include "esp_heap_caps.h"
#include "esp_system.h" /* v1.0.8-DD43 CHANGE 2 — esp_reset_reason() */
#include "esp_sleep.h" /* v1.0.4-DD43-M9N CHANGE 1 — backstop deep sleep */
#include "driver/gpio.h" /* v1.0.4-DD43-M9N CHANGE 1 — gpio_hold_en / gpio_hold_dis */
#include "service_code.h" /* v1.2.0-43-M9N CHANGE 1 — the battery service code; the same file as in the 3.5" sketch */
#include "loon_argb8888.h"
#include "kinkon_art.h" /* v1.1.2-43-M9N CHANGE 1 — SPEED CHIME panel artwork. Unconditional,
   beside loon: argonaut_argb8888.h below sits inside #ifdef ALTURA_ARGONAUT, and putting this
   there compiled it out of every standard build. */

//#define ALTURA_RICHO /* v1.0.6-DD43-M9N CHANGE 2 — on only in the generated _RICHO folder (see the changelog) */
//#define ALTURA_ARGONAUT /* v1.0.17-DD43-M9N CHANGE 1 — on only in the generated _ARGONAUT folder (see the changelog) */
#define FIRMWARE_VERSION_BASE "v1.2.1-43-M9N" /* v1.2.1-43-M9N; v1.2.0-43-M9N; v1.1.4-43-M9N; v1.1.3-43-M9N; v1.1.2-43-M9N; v1.1.1-43-M9N; v1.1.0-43-M9N; v1.0.39-43-M9N; v1.0.38-43-M9N — v1.0.38-43-M9N CHANGE 3: version scheme is now v[VERSION]-[DISPLAY]-[GPS]; the display field drops the "DD" prefix (DD43 -> 43). Earlier entries keep the name they shipped under. v1.0.37-DD43-M9N; v1.0.36-DD43-M9N; v1.0.35-DD43-M9N; v1.0.34-DD43-M9N; v1.0.33-DD43-M9N; v1.0.32-DD43-M9N; v1.0.31-DD43-M9N; v1.0.30-DD43-M9N; v1.0.29-DD43-M9N; v1.0.28-DD43-M9N; v1.0.27-DD43-M9N; v1.0.26-DD43-M9N; v1.0.25-DD43-M9N; v1.0.24-DD43-M9N; v1.0.23-DD43-M9N; v1.0.22-DD43-M9N; v1.0.21-DD43-M9N; v1.0.20-DD43-M9N; v1.0.19-DD43-M9N; v1.0.18-DD43-M9N; v1.0.17-DD43-M9N; v1.0.16-DD43-M9N; v1.0.15-DD43-M9N; v1.0.14-DD43-M9N; v1.0.13-DD43-M9N; v1.0.12-DD43-M9N; v1.0.11-DD43-M9N; v1.0.10-DD43-M9N; v1.0.9-DD43-M9N; v1.0.8-DD43-M9N; v1.0.7-DD43-M9N; v1.0.6-DD43-M9N; v1.0.5-DD43-M9N; v1.0.4-DD43-M9N; v1.0.3-DD43-M9N; v1.0.2-DD43-M9N; v1.0.1-DD43-M9N; v1.0.0-DD43-M9N — 25 Hz build from v1.0.11-DD43; v1.0.11-DD43; v1.0.10-DD43; v1.0.9-DD43; v1.0.8-DD43; v1.0.7-DD43; v1.0.6-DD43; v1.0.5-DD43; v1.0.4-DD43; v1.0.3-DD43; v1.0.2-DD43; v1.0.1-DD43; v1.0.0-DD43 */
#ifdef ALTURA_RICHO
#define FIRMWARE_VERSION FIRMWARE_VERSION_BASE "-RICHO" /* v1.0.6-DD43-M9N CHANGE 2 */
#elif defined(ALTURA_ARGONAUT)
#define FIRMWARE_VERSION FIRMWARE_VERSION_BASE "-ARGONAUT" /* v1.0.17-DD43-M9N CHANGE 1 */
#else
#define FIRMWARE_VERSION FIRMWARE_VERSION_BASE
#endif
/* v1.0.17-DD43-M9N CHANGE 1 — MENU version text, club logo for the boot screen */
#ifdef ALTURA_ARGONAUT
#define MENU_VERSION_TEXT "Argonaut " FIRMWARE_VERSION_BASE
#include "argonaut_argb8888.h"
#else
#define MENU_VERSION_TEXT FIRMWARE_VERSION /* v1.0.38-43-M9N CHANGE 4 — was "Altura " FIRMWARE_VERSION;
   the menu line now reads the bare version, e.g. v1.0.38-43-M9N. The ALTURA_ARGONAUT branch above keeps
   its "Argonaut " prefix. lblMenuVersion is LV_LABEL_LONG_CLIP and the string only got shorter. */
#endif

// =====================
// ====== CONFIG =======
// =====================
//#define DD43_TOUCH_DIAG /* v1.0.3-DD43 CHANGE 1 — off: calibrated. Uncomment to show the calibration screen at boot + raw readout */
#define DD43_LINK_DIAG  /* $ASPD good/bad counts on USB serial every 5 s — comment out when done */

/* Display — 480x272 RGB565, esp_lcd RGB panel */
#define LCD_H_RES 480
#define LCD_V_RES 272
#define LCD_PCLK_HZ_SRAM 9000000  /* v1.0.4-DD43 CHANGE 1 — was 8 MHz; Elecrow V2.1 value. Back to 8000000 if noise/flicker appears */
#define LCD_PCLK_HZ_PSRAM 6000000 /* v1.0.4-DD43 CHANGE 5 — fallback, Elecrow ESP-IDF recipe; was 7 MHz (v1.0.3) */
#define LCD_HSYNC_PIN 39
#define LCD_VSYNC_PIN 41
#define LCD_DE_PIN 40
#define LCD_PCLK_PIN 42
#define LCD_BL_PIN 2
/* d0..d15: B0-B4, G0-G5, R0-R4 (RGB565 bit order) */
static const int LCD_DATA_PINS[16] = { 8, 3, 46, 9, 1, 5, 6, 7, 15, 16, 4, 45, 48, 47, 21, 14 };
#define DRAW_BUF_LINES_SRAM 10  /* v1.0.3-DD43 BUG FIX 1 — frame buffer uses 261 kB of internal RAM */
#define DRAW_BUF_LINES_PSRAM 30 /* v1.0.3-DD43 BUG FIX 1 — fallback (was DRAW_BUF_LINES 30, v1.0.2) */

/* Touch — XPT2046 on its own SPI host */
#define TP_SCLK_PIN 12
#define TP_MOSI_PIN 11
#define TP_MISO_PIN 13
#define TP_CS_PIN 0
#define TF_CS_PIN 10 /* TF-card CS on the same bus — held high */
/* Raw calibration window (Elecrow wiki: 100..4000 on both axes). Adjusted on hardware. */
#define TP_RAW_X_MIN 194  /* v1.0.3-DD43 CHANGE 1 — calibrated (was 100) — raw Y at screen x=0 */
#define TP_RAW_X_MAX 3891 /* v1.0.3-DD43 CHANGE 1 — calibrated (was 4000) — raw Y at screen x=479 */
#define TP_RAW_Y_MIN 335  /* v1.0.3-DD43 CHANGE 1 — calibrated (was 100) — raw X at screen y=0 */
#define TP_RAW_Y_MAX 3823 /* v1.0.3-DD43 CHANGE 1 — calibrated (was 4000) — raw X at screen y=271 */
#define TP_SWAP true      /* v1.0.3-DD43 CHANGE 1 — screen X follows raw Y */

/* Speed link — UART1 */
#define LINK_RX_PIN 18
#define LINK_TX_PIN 17 /* not wired — UART1 needs a TX pin assigned */
#define RECCE_BTN_PIN 37 /* v1.0.10-DD43 CHANGE 1 — Recce start / stop button, GPIO_D connector, to GND (internal pull-up) */
#define BUZZER_PIN 38    /* v1.0.31-DD43-M9N CHANGE 3 — M5Stack Unit Buzzer (U132) signal, the other GPIO_D pin.
                            Free in this sketch, not an S3 strapping pin, not flash/PSRAM (N4R2 = quad), and
                            Elecrow's own wiki lists GPIO_D = IO38; IO37. See buzzer.h for the module's electrics. */
#define LINK_BAUD 115200
#include "buzzer.h" /* v1.0.31-DD43-M9N CHANGE 3 */
#define LINK_TIMEOUT_MS 1000

/* Backlight PWM (boost-converter EN on IO2) */
#define BL_PWM_FREQ 1000 /* v1.0.4-DD43 CHANGE 2 — was 5000; back to 5000 if whine / uneven dimming */
#define BL_PWM_RES 8

/* Setting ranges */
#define LIMIT_MAX 200
#define LIMIT_STEP 5
#define WARN_MAX 100
#define WARN_STEP 5
#define BRIGHT_MIN 10
#define BRIGHT_MAX 100
#define BRIGHT_STEP 10
#define MODE_LIMIT 0  /* v1.0.5-DD43 CHANGE 1 — speed screen with limit controls + colour bands */
#define MODE_SPEEDO 1 /* v1.0.5-DD43 CHANGE 1 — plain speedometer, larger digits */
#define MODE_RECCE 2  /* v1.0.10-DD43 CHANGE 1 — RECCE10 distance from the 3.5" + small speed */
#define NUM_MODES 3   /* v1.0.10-DD43 CHANGE 1 — was 2; v1.0.5-DD43 CHANGE 1 */
#define BAND_HYST_MPH 1 /* v1.0.8-DD43 CHANGE 1 — mph below a band's threshold before the colour drops back */

/* Fixed semantic colours */
#define COL_WARN_YELLOW 0xFFD000
#define COL_WARN_AMBER 0xA86400 /* v1.0.7-DD43 CHANGE 2 — warning colour on light themes */
#define COL_REC_IDLE_DARK 0x2EE05A  /* v1.0.10-DD43 CHANGE 1 — Recce not counting (WAITING / STOPPED), dark themes */
#define COL_REC_IDLE_LIGHT 0x116B24 /* v1.0.10-DD43 CHANGE 1 — Recce not counting (WAITING / STOPPED), light themes */
#define COL_ALARM_RED 0xE00000
#define ALARM_BLINK_MS 250u /* v1.0.26-DD43-M9N CHANGE 1 — alarm bracket: 250 ms on / 250 ms off (2 Hz); was 500 ms digit blink (v1.0.7-DD43-M9N CHANGE 1) */
#define COL_GPS_OK 0x1E8E3E
#define COL_GPS_NO 0xC0392B
#define COL_GPS_NOLINK 0x6E6E6E /* v1.0.22-DD43-M9N CHANGE 1 — GPS pill while there is no link (white text about 5 : 1) */
#define COL_TEXT_ON_BTN 0xD9D9D9

#define SPLASH_DURATION_MS 3500

// =====================
// ====== THEMES =======
// =====================
struct Theme {
  uint32_t bg;
  uint32_t fg;
  uint32_t btn;
  uint32_t tile;
  uint32_t gps;
};

/* Copied unchanged from altura_rally_neogps_crowpanel_M8_35.ino (v1.3.0-NeoGPS-35). */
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
  // 17 Sun         — pure white bg, pure black fg, near-black btns/tiles (direct sun, no hood) — v1.0.5-DD43-M9N CHANGE 1
  { 0xFFFFFF, 0x000000, 0x202020, 0x202020, 0x000000 },
#ifdef ALTURA_ARGONAUT
  // 18 Argonaut    — near-black bg, off-white fg, navy btns / tiles, gold accent (argonautmotorclub.com) — v1.0.17-DD43-M9N CHANGE 1
  { 0x121212, 0xFAFAFA, 0x00264D, 0x001A33, 0xDDA73C },
#endif
};
static const char *THEME_NAMES[] = {
  "Altura", "Night Stage", "Day Stage", "Stealth",
  "Cobalt", "Ember", "Arctic", "Motorsport",
  "Safari", "Mono", "Racetrack", "Enduro",
  "Midnight", "Sunset", "Ice Rally", "Tarmac",
  "Parchment", "Sun" /* v1.0.5-DD43-M9N CHANGE 1 */
#ifdef ALTURA_ARGONAUT
  , "Argonaut" /* v1.0.17-DD43-M9N CHANGE 1 */
#endif
};
#ifdef ALTURA_ARGONAUT
static const uint8_t NUM_THEMES = 19; /* v1.0.17-DD43-M9N CHANGE 1 — + Argonaut */
#define THEME_DEFAULT 18             /* v1.0.17-DD43-M9N CHANGE 1 — theme of a unit with no saved theme, and after F RESET */
#else
static const uint8_t NUM_THEMES = 18; /* v1.0.8-M9N-35 / v1.0.5-DD43-M9N — was 17 */
#define THEME_DEFAULT 0
#endif

// =====================
// ====== FONTS ========
// =====================
LV_FONT_DECLARE(montserrat_64);     /* splash wordmark — same file as the 3.5" */
LV_FONT_DECLARE(spd_montserrat);    /* large digit-only speed fonts (spd_*.c) */
LV_FONT_DECLARE(spd_b612);
LV_FONT_DECLARE(spd_din1451);
LV_FONT_DECLARE(spd_dseg14);
LV_FONT_DECLARE(spd_dseg7);
LV_FONT_DECLARE(spd_lcd14);
LV_FONT_DECLARE(spd_segment7);
LV_FONT_DECLARE(spd_sharetechmono);

static const lv_font_t *const SPEED_FONTS[] = {
  &spd_montserrat, &spd_b612, &spd_din1451, &spd_dseg14,
  &spd_dseg7, &spd_lcd14, &spd_segment7, &spd_sharetechmono
};
/* v1.0.5-DD43 CHANGE 1 — Speedo-mode digits, same 8 families ~30 % larger
   (spdxl_*.c, 139-141 px tall, 3 digits <= 389 px wide). Same order as SPEED_FONTS. */
LV_FONT_DECLARE(spdxl_montserrat);
LV_FONT_DECLARE(spdxl_b612);
LV_FONT_DECLARE(spdxl_din1451);
LV_FONT_DECLARE(spdxl_dseg14);
LV_FONT_DECLARE(spdxl_dseg7);
LV_FONT_DECLARE(spdxl_lcd14);
LV_FONT_DECLARE(spdxl_segment7);
LV_FONT_DECLARE(spdxl_sharetechmono);

static const lv_font_t *const SPEED_FONTS_XL[] = {
  &spdxl_montserrat, &spdxl_b612, &spdxl_din1451, &spdxl_dseg14,
  &spdxl_dseg7, &spdxl_lcd14, &spdxl_segment7, &spdxl_sharetechmono
};
/* v1.0.10-DD43 CHANGE 1 — Recce-mode metres, same 8 families (rec_*.c,
   '8' 98-100 px tall, 5 digits <= 460 px). Same order as SPEED_FONTS. */
LV_FONT_DECLARE(rec_montserrat);
LV_FONT_DECLARE(rec_b612);
LV_FONT_DECLARE(rec_din1451);
LV_FONT_DECLARE(rec_dseg14);
LV_FONT_DECLARE(rec_dseg7);
LV_FONT_DECLARE(rec_lcd14);
LV_FONT_DECLARE(rec_segment7);
LV_FONT_DECLARE(rec_sharetechmono);

static const lv_font_t *const REC_FONTS[] = {
  &rec_montserrat, &rec_b612, &rec_din1451, &rec_dseg14,
  &rec_dseg7, &rec_lcd14, &rec_segment7, &rec_sharetechmono
};
/* v1.0.11-DD43 CHANGE 1 — Recce metres up to 4 digits (0-9,990 m) and "---",
   Speedo size: the spdxl_* fonts, except Montserrat and LCD14, whose Speedo
   size is too wide for 4 digits (recxl_*.c, '8' 126 / 131 px, 4 digits
   <= 468 px). Same order as SPEED_FONTS. */
LV_FONT_DECLARE(recxl_montserrat);
LV_FONT_DECLARE(recxl_lcd14);

static const lv_font_t *const RECXL_FONTS[] = {
  &recxl_montserrat, &spdxl_b612, &spdxl_din1451, &spdxl_dseg14,
  &spdxl_dseg7, &recxl_lcd14, &spdxl_segment7, &spdxl_sharetechmono
};
/* v1.0.28-DD43-M9N CHANGE 1, v1.0.29-DD43-M9N CHANGE 1 — labels only; same faces, same order, cfg.font still indexes them. */
static const char *FONT_NAMES[] = {
  "Montserrat", "Cockpit", "DIN1451", "Seg 14",
  "Seg 7", "LCD", "Calc", "Tech Mono"
};
static const uint8_t NUM_FONTS = 8;
/* v1.0.11-DD43-M9N CHANGE 1 — menu tile icons and font-list samples, files copied from the 3.5" sketch. */
LV_FONT_DECLARE(fa_desktop_48);
LV_FONT_DECLARE(fa_circle_half_48);
LV_FONT_DECLARE(fa_font_48);
#define FA_DESKTOP_SYMBOL "\xEF\x84\x88"     /* U+F108 */
#define FA_CIRCLE_HALF_SYMBOL "\xEF\x81\x82" /* U+F042 */
#define FA_FONT_SYMBOL "\xEF\x80\xB1"        /* U+F031 */
LV_FONT_DECLARE(fa_link_48); /* v1.0.12-DD43-M9N CHANGE 1 — LINK tile */
#define FA_LINK_SYMBOL "\xEF\x83\x81"        /* U+F0C1 */
LV_FONT_DECLARE(fa_tachometer_48); /* v1.0.13-DD43-M9N CHANGE 1 — GAUGE tile */
#define FA_TACHOMETER_SYMBOL "\xEF\x8F\xBD"  /* U+F3FD */
/* v1.0.13-DD43-M9N CHANGE 1 — gauge digits, same 8 families and order as SPEED_FONTS: gau_* for
   CLASSIC / SWEEP / TAPE (widest digit <= 70 px), gaus_* for RING (<= 40 px). */
LV_FONT_DECLARE(gau_montserrat);
LV_FONT_DECLARE(gau_b612);
LV_FONT_DECLARE(gau_din1451);
LV_FONT_DECLARE(gau_dseg14);
LV_FONT_DECLARE(gau_dseg7);
LV_FONT_DECLARE(gau_lcd14);
LV_FONT_DECLARE(gau_segment7);
LV_FONT_DECLARE(gau_sharetechmono);
LV_FONT_DECLARE(gaus_montserrat);
LV_FONT_DECLARE(gaus_b612);
LV_FONT_DECLARE(gaus_din1451);
LV_FONT_DECLARE(gaus_dseg14);
LV_FONT_DECLARE(gaus_dseg7);
LV_FONT_DECLARE(gaus_lcd14);
LV_FONT_DECLARE(gaus_segment7);
LV_FONT_DECLARE(gaus_sharetechmono);
static const lv_font_t *const GAUGE_FONTS[] = {
  &gau_montserrat, &gau_b612, &gau_din1451, &gau_dseg14,
  &gau_dseg7, &gau_lcd14, &gau_segment7, &gau_sharetechmono
};
static const lv_font_t *const GAUGE_FONTS_S[] = {
  &gaus_montserrat, &gaus_b612, &gaus_din1451, &gaus_dseg14,
  &gaus_dseg7, &gaus_lcd14, &gaus_segment7, &gaus_sharetechmono
};
LV_FONT_DECLARE(b612_32);
LV_FONT_DECLARE(din1451_32);
LV_FONT_DECLARE(dseg14_32);
LV_FONT_DECLARE(dseg7_32);
LV_FONT_DECLARE(lcd14_32);
LV_FONT_DECLARE(segment7_32);
LV_FONT_DECLARE(sharetechmono_32);
static const lv_font_t *const LIST_FONTS[] = { /* same order as SPEED_FONTS */
  &lv_font_montserrat_32, &b612_32, &din1451_32, &dseg14_32,
  &dseg7_32, &lcd14_32, &segment7_32, &sharetechmono_32
};
/* v1.0.18-DD43-M9N BUG FIX 2 — PICKER_ROW_SELECTED (0xB0B8D8) removed: the selected row is the theme's text colour, its text the background colour. */
#define COL_CONFIRM_DIRTY 0x66CC33u   /* CONFIRM with unsaved changes, as on the 3.5" */

// =====================
// ====== STATE ========
// =====================
struct Settings {
  uint8_t limit;     /* mph, 0..200 step 5; 0 = warnings off */
  uint8_t warnBelow; /* %, 0..100 step 5 */
  uint8_t warnAbove; /* %, 0..100 step 5 */
  bool showWarn;     /* show "Below/Above" warning values */
  uint8_t mode;      /* MODE_LIMIT / MODE_SPEEDO / MODE_RECCE — v1.0.5-DD43 CHANGE 1 (was bool hideMode); v1.0.10-DD43 CHANGE 1 — + MODE_RECCE */
  uint8_t theme;     /* 0..NUM_THEMES-1 */
  uint8_t font;      /* 0..NUM_FONTS-1 */
  uint8_t bright;    /* %, 10..100 step 10 */
  uint8_t recUnit;   /* REC_UNIT_M / REC_UNIT_YD — v1.0.9-DD43-M9N CHANGE 1 */
  bool recRound;     /* Recce distance to the nearest 10 (true) or as received — v1.0.11-DD43-M9N CHANGE 1 */
  uint8_t gauge;     /* GAUGE_DIGITS .. GAUGE_RING, Speedo mode — v1.0.13-DD43-M9N CHANGE 1 */
  bool recOnePress;  /* v1.0.31-DD43-M9N CHANGE 1 — Recce clear button: true = every press restarts from this
                        spot (the RICHO behaviour), false = the original freeze-then-restart two-press */
  bool audible;      /* v1.0.31-DD43-M9N CHANGE 2 — speed-limit sounds on the buzzer; visuals are never affected */
  bool kinkon;       /* v1.1.2-43-M9N CHANGE 1 — hidden kin-kon chime at 100 km/h. Default false, and
                        the screen that sets it is not in the menu tree: it is reached only by holding
                        the AUDIBLE ALARM label on LIMITS for 8.6 s. */
};
#define REC_UNIT_M 0  /* v1.0.9-DD43-M9N CHANGE 1 — Recce distance in metres */
#define REC_UNIT_YD 1 /* v1.0.9-DD43-M9N CHANGE 1 — Recce distance in yards */
#ifdef ALTURA_RICHO
#define REC_ROUND_DEF false /* v1.0.11-DD43-M9N CHANGE 1 — RICHO: as received */
#else
#define REC_ROUND_DEF true /* v1.0.11-DD43-M9N CHANGE 1 — nearest 10 */
#endif
#define GAUGE_DIGITS 0 /* v1.0.13-DD43-M9N CHANGE 1 — Speedo gauge styles */
#define GAUGE_CLASSIC 1
#define GAUGE_SWEEP 2
#define GAUGE_TAPE 3
#define GAUGE_RING 4
#define GAUGE_VINTAGE 5 /* v1.0.16-DD43-M9N CHANGE 1 */
#define NUM_GAUGES 6 /* v1.0.16-DD43-M9N CHANGE 1 — was 5 */
#define CFG_DEFAULTS { 30, 10, 10, true, MODE_LIMIT, THEME_DEFAULT, 0, 100, REC_UNIT_M, REC_ROUND_DEF, GAUGE_DIGITS, false, false, false } /* v1.1.2-43-M9N CHANGE 1 — + kinkon false; v1.0.13-DD43-M9N CHANGE 1 — + gauge; also used by F RESET. v1.0.31-DD43-M9N — + recOnePress (TWO PRESS, the existing behaviour) and audible (OFF: a unit gaining a buzzer in a firmware update must not start beeping unasked) */
static Settings cfg = CFG_DEFAULTS; /* v1.0.12-DD43-M9N CHANGE 1 — values unchanged; v1.0.5-DD43 CHANGE 1 — mode Limit (was hideMode false) */
static Settings savedCfg; /* last values written to NVS — saveSettings() writes only changes */

static Preferences prefs;

/* Link state — written and read only in loop() (Core 1), no locking needed. */
static float linkMph = 0.0f;     /* speed as sent: mph, or km/h when linkUnitK (v1.0.8-DD43-M9N CHANGE 1) */
static bool linkUnitK = false;   /* v1.0.8-DD43-M9N CHANGE 1 — $ASPD unit letter: false = M / none (mph), true = K (km/h) */
static int8_t cacheUnitK = -1;   /* v1.0.8-DD43-M9N CHANGE 1 — unit label last written (-1 = force) */
static bool abtnSeen = false;    /* v1.0.8-DD43-M9N CHANGE 2 — a $ABTN line has arrived */
static uint32_t abtnLast = 0;    /* v1.0.8-DD43-M9N CHANGE 2 — last $ABTN count */
static bool linkFix = false;
static bool linkEverSeen = false;
/* v1.1.1-43-M9N CHANGE 2 — the 3.5"'s UTC date, from "$ADAT". This unit has no receiver and no
   battery-backed clock, so it NEVER advances this itself: it caches what it was last told and
   nothing more, which means it cannot drift, only go stale. Staleness is the real hazard — a unit
   left unplugged from the co-driver for three days would otherwise still believe it was day one and
   under-report the battery age. So the date is usable only while it is being refreshed, and it is
   deliberately NOT persisted: a date read back from NVS after a power cycle would be a guess.
   On reconnection the next sentence lands within a second and the age is right again.
   LINK_DATE_FRESH_MS allows ten missed sentences, and is a separate test from linkOkNow(): that one
   follows $ASPD, which keeps flowing when the 3.5" has lost its fix and has stopped sending a date. */
#define LINK_DATE_FRESH_MS 10000u
static uint32_t linkDateYmd = 0; /* YYYYMMDD, 0 = never received */
static uint32_t linkDateMs = 0;  /* millis() of the last valid $ADAT */
/* linkDateFresh() is NOT defined here — it is with the HELPERS below, past enum StepId / enum TogId
   / typedef ScrBuild. See the note at its definition. Keep this block to declarations. */
static uint32_t lastLinkMs = 0;
static uint32_t linkGood = 0;
static uint32_t linkBad = 0;
static bool linkNew = false; /* v1.0.2-DD43-M9N CHANGE 1 — a valid $ASPD arrived since loop() last drew */

/* v1.0.10-DD43 CHANGE 1 — Recce distance from "$ADST,<metres>" lines. Written
   and read only in loop() (link parser, button, LVGL timer), no locking. */
static uint32_t distLinkM = 0;     /* latest $ADST metres (3.5" running distance) */
static bool distEverSeen = false;
static uint32_t lastDistMs = 0;
static uint32_t distGood = 0;
static uint32_t recRef = 0;        /* $ADST metres at the start of the count */
static uint32_t recBase = 0;       /* metres carried over a 3.5" restart */
#define REC_WAITING 0              /* power-up: 0, green, not counting */
#define REC_COUNTING 1             /* live metres, theme colour */
#define REC_STOPPED 2              /* frozen distance, green */
static uint8_t recState = REC_WAITING;
static uint32_t recFrozen = 0;     /* metres at the stop press (REC_STOPPED) */
static bool recStartPending = false; /* start pressed before any $ADST: zero = first $ADST */
/* v1.0.6-DD43-M9N CHANGE 1 — heading of motion from "$AHDG" lines (loop() only). */
static float hdgDeg = 0.0f;
static bool hdgValid = false;
static uint32_t lastHdgMs = 0;
#ifdef ALTURA_RICHO
/* v1.0.6-DD43-M9N CHANGE 2 — angle turned since the button press: sum of the wrapped heading
   deltas (deg, + = right / clockwise). */
static double ricAngSum = 0.0;
static float ricHdgPrev = 0.0f;      /* last valid heading */
static bool ricHdgPrevValid = false;
static bool ricHdgSeen = false;      /* a valid heading arrived since the press */
#endif

/* Display / input */
static esp_lcd_panel_handle_t panel = NULL;
static lv_display_t *disp = NULL;
static lv_indev_t *indev = NULL;
static SPIClass touchSPI(HSPI);
static XPT2046_Touchscreen ts(TP_CS_PIN);
static int16_t touchRawX = 0, touchRawY = 0;
static bool touchRawNew = false;
/* v1.0.2-DD43 CHANGE 1 — active touch mapping (raw → screen). Defaults are the
   Elecrow wiki window; the calibration screen replaces them for the session. */
static int32_t calXMin = TP_RAW_X_MIN, calXMax = TP_RAW_X_MAX;
static int32_t calYMin = TP_RAW_Y_MIN, calYMax = TP_RAW_Y_MAX;
static bool calSwap = TP_SWAP; /* true: screen X follows raw Y and screen Y follows raw X (v1.0.3-DD43 CHANGE 1 — was false) */

// =====================
// ====== OBJECTS ======
// =====================
static lv_obj_t *scr_splash, *scr_speed; /* v1.0.11-DD43-M9N CHANGE 1 — scr_opt, scr_disp removed (menu screens below) */
#ifdef DD43_TOUCH_DIAG
/* v1.0.2-DD43 CHANGE 1 — touch calibration screen */
static lv_obj_t *scr_cal, *calCrossH, *calCrossV, *calRing, *lblCalMsg, *lblCalRaw;
static const int16_t CAL_PT[4][2] = { { 30, 30 }, { 450, 30 }, { 450, 242 }, { 30, 242 } };
static int8_t calStep = -1;         /* -1 = not calibrating, 0..3 = current cross */
static int32_t calSumX = 0, calSumY = 0, calN = 0;
static int32_t calRawX[4], calRawY[4];
#endif

/* Speed screen */
static lv_obj_t *btnMenu;
static lv_obj_t *lblWarnBelow, *lblWarnAbove;
static lv_obj_t *lblSpeed, *lblUnit, *lblNoSignal;
static lv_obj_t *lblRecDist, *lblRecSpd; /* v1.0.10-DD43 CHANGE 1 — Recce metres, small speed (v1.0.11-DD43 CHANGE 1 — lblRecUnit "m" removed) */
#ifdef ALTURA_RICHO
static lv_obj_t *lblRicAng, *lblRicRad; /* v1.0.6-DD43-M9N CHANGE 2 — angle turned / average radius since the press */
#endif
static lv_obj_t *lblLimitTxt, *btnLimDn, *btnLimUp, *lblLimVal;
static lv_obj_t *pillGps, *lblGps;
#ifdef DD43_TOUCH_DIAG
static lv_obj_t *lblTouchDiag;
#endif

/* v1.0.11-DD43-M9N CHANGE 1 — menu screens (replace Options, Options - Display, Recce distance) */
static lv_obj_t *scr_menu, *scr_limits, *scr_mode, *scr_display, *scr_theme, *scr_font;
static lv_obj_t *lblMenuVersion, *tileLimits, *limRoundel, *lblLimRoundel;
static lv_obj_t *btnLimitsConfirm, *lblWbTxt, *lblWbVal, *lblWaTxt, *lblWaVal, *btnShowYes, *btnShowNo;
static lv_obj_t *btnModeConfirm, *btnModeLimit, *btnModeSpeedo, *btnModeRecce;
static lv_obj_t *btnAudOn, *btnAudOff;              /* v1.0.31-DD43-M9N CHANGE 2 — LIMITS: AUDIBLE row */
static lv_obj_t *lblClearTxt, *btnOneP, *btnTwoP;   /* v1.0.31-DD43-M9N CHANGE 1 — MODE: CLEAR BTN row */
static lv_obj_t *lblRecUnitTxt, *btnRecYd, *btnRecM, *lblRoundTxt, *btnRoundYes, *btnRoundNo;
static lv_obj_t *lblBrightPct, *lblThemeName, *lblFontName;
static lv_obj_t *btnThemeConfirm, *themeList, *btnFontConfirm, *fontList;
static lv_obj_t *btnThemePrev, *btnThemeNext, *lblThemePage; /* v1.0.24-DD43-M9N CHANGE 1 — THEME page bar */
static uint8_t themePg = 0; /* v1.0.24-DD43-M9N CHANGE 1 — THEME page shown (0-based) */
static Settings pend; /* values being edited on LIMITS / MODE / THEME / FONT; copied to cfg by CONFIRM */
/* v1.0.20-DD43-M9N CHANGE 1 — widgets recoloured by applyTheme() carry a flag (was the fixed lists
   menuScr[] / menuDiv[] / menuBtn[] / menuTile[] filled by the menu builders),
   so a freed screen leaves nothing behind. A screen pointer is NULL while
   that screen is not built. */
#define MENU_FLAG_BTN LV_OBJ_FLAG_USER_1
#define MENU_FLAG_TILE LV_OBJ_FLAG_USER_2
#define MENU_FLAG_DIV LV_OBJ_FLAG_USER_3
typedef void (*ScrBuild)(); /* v1.0.23-DD43-M9N BUG FIX 1 — on-demand screen builder (was above childBuilder(): the IDE prototype came first) */
/* v1.0.12-DD43-M9N CHANGE 1 — LINK screen */
static lv_obj_t *scr_link, *lblLinkSig, *lblLinkFix, *lblLinkSpd, *lblLinkDist, *lblLinkLines, *lblLinkBtn;
static lv_obj_t *lblLinkSpdUnit, *lblLinkBad, *lblLinkWired; /* v1.0.15-DD43-M9N CHANGE 1 — second column (x 345) */
static uint32_t wiredPressCount = 0; /* v1.0.15-DD43-M9N CHANGE 2 — wired Recce button presses since power-on */
/* v1.0.12-DD43-M9N CHANGE 1 — RESET / REBOOT screen (names as on the 3.5") */
static lv_obj_t *scr_freset, *lblFresetWarning, *lblFresetStatus, *btnFresetReboot, *btnFresetConfirm;
static lv_obj_t *frPopBackdrop, *frPopPanel, *frPopTitle, *frPopMsg, *frPopCancel;
static lv_obj_t *frPopResetConfirm;  /* CONFIRM for F RESET (dark red) */
static lv_obj_t *frPopRebootConfirm; /* CONFIRM for REBOOT (theme colours) */
/* v1.1.0-43-M9N CHANGE 2 — POWER (MENU > PWR/RST) and CHANGE 6 — USAGE (POWER > USAGE). */
static lv_obj_t *scr_power, *capPwrSrc, *iconPwrSrc;
#define USAGE_ROWS 6 /* v1.1.1-43-M9N CHANGE 2 — was 4: + Tracking since, Battery age */
static lv_obj_t *scr_usage, *lblUsageVal[USAGE_ROWS];
/* v1.2.0-43-M9N CHANGE 1 — BATTERY SERVICE (USAGE > BATTERY SERVICE) and SERVICE CODE (its keypad). */
static lv_obj_t *scr_batsvc;
#define SVC_KEYS 12
static lv_obj_t *scr_svccode, *lblScMsg, *svcBox[SVC_DIGITS], *svcDot[SVC_DIGITS], *svcKey[SVC_KEYS];
static lv_timer_t *svcTimer = NULL;
static void svcRefresh(); /* defined with buildSvcCodeScr(); called by applyTheme() */
static lv_obj_t *scr_chime, *btnChimeConfirm, *btnKkOn, *btnKkOff; /* v1.1.2-43-M9N CHANGE 1 */
/* v1.0.13-DD43-M9N CHANGE 1 — GAUGE screen and the gauge on the speed screen */
static lv_obj_t *scr_gauge, *btnGaugeConfirm, *gaugeTile[NUM_GAUGES], *gaugeObj = NULL;

/* Speed-screen display cache — write a widget only when its value changes. */
static int cacheSpeed = -1;
static uint32_t cacheSpeedCol = 0xFFFFFFFF;
static int8_t cacheLinkOk = -1;
static int32_t cacheRecDist = -2; /* v1.0.10-DD43 CHANGE 1 — last shown Recce metres (-1 = "---", -2 = force) */
#ifdef ALTURA_RICHO
static int32_t cacheRicAng = -9999; /* v1.0.6-DD43-M9N CHANGE 2 — last shown angle (-1000 = "---", -9999 = force) */
static int32_t cacheRicRad = -2;    /* v1.0.6-DD43-M9N CHANGE 2 — last shown radius (-1 = "---", 1000 = "999+", -2 = force) */
static uint32_t cacheRicCol = 0xFFFFFFFF;
#endif
static int cacheRecSpd = -1;      /* v1.0.10-DD43 CHANGE 1 — last shown Recce-mode speed */
static uint32_t cacheRecCol = 0xFFFFFFFF; /* v1.0.10-DD43 CHANGE 1 — last Recce metres colour (force = 0xFFFFFFFF) */
static int8_t cacheFix = -1;

/* Step-button IDs (passed as event user_data) */
enum StepId : intptr_t {
  STEP_LIMIT_DN = 1, STEP_LIMIT_UP,
  STEP_WB_DN, STEP_WB_UP,
  STEP_WA_DN, STEP_WA_UP /* v1.0.11-DD43-M9N CHANGE 1 — STEP_TH / STEP_FN / STEP_BR removed (THEME / FONT lists, BRIGHT tile) */
};

/* Toggle-button IDs (passed as event user_data) — v1.0.34-DD43-M9N CHANGE 1 */
enum TogId : intptr_t {
  TOG_SHOW_YES = 1, TOG_SHOW_NO,
  TOG_MODE_LIMIT, TOG_MODE_SPEEDO, TOG_MODE_RECCE,
  TOG_REC_YD, TOG_REC_M,
  TOG_ROUND_YES, TOG_ROUND_NO,
  TOG_AUD_ON, TOG_AUD_OFF,
  TOG_ONE_PRESS, TOG_TWO_PRESS,
  TOG_KK_ON, TOG_KK_OFF /* v1.1.2-43-M9N CHANGE 1 */
};

// =====================
// ====== HELPERS ======
// =====================
/* v1.1.1-43-M9N CHANGE 2 — this lives here, apart from linkDateYmd / linkDateMs which it reads,
   because of how the Arduino IDE builds a sketch: it generates a prototype for every function and
   inserts them all immediately before the FIRST function definition in the .ino. Defined up beside
   its variables, this became that first definition, which pushed every generated prototype above
   typedef ScrBuild (line ~461), enum StepId (~493) and enum TogId (~500) — so each later signature
   naming one of those types failed with "'StepId' has not been declared" and the build stopped.
   v1.1.0 was safe only because darken() happened to be the first definition and sits below them.
   Rule for this file: no function definition above the enum block. First use is usageTick(). */
static bool linkDateFresh() {
  return linkDateYmd != 0 && (uint32_t)(millis() - linkDateMs) <= LINK_DATE_FRESH_MS;
}

static uint32_t darken(uint32_t c, uint8_t pct) {
  uint8_t r = (c >> 16) & 0xFF;
  uint8_t g = (c >> 8) & 0xFF;
  uint8_t b = c & 0xFF;
  r = (uint8_t)((uint16_t)r * (100 - pct) / 100);
  g = (uint8_t)((uint16_t)g * (100 - pct) / 100);
  b = (uint8_t)((uint16_t)b * (100 - pct) / 100);
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
}

static bool isLight(uint32_t c) {
  uint8_t r = (c >> 16) & 0xFF;
  uint8_t g = (c >> 8) & 0xFF;
  uint8_t b = c & 0xFF;
  uint32_t luma = (uint32_t)r * 299 + (uint32_t)g * 587 + (uint32_t)b * 114;
  return (luma > 128000UL);
}

/* v1.0.7-DD43 CHANGE 2 — warning (lower band) colour for the current theme:
   dark amber on light backgrounds, yellow on dark ones. */
static uint32_t warnColour() {
  return isLight(THEMES[cfg.theme].bg) ? COL_WARN_AMBER : COL_WARN_YELLOW;
}

static lv_obj_t *makeScreen() {
  lv_obj_t *s = lv_obj_create(NULL);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
  lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(s, LV_OBJ_FLAG_PRESS_LOCK); /* v1.0.7-DD43 BUG FIX 2 — a press that starts on the screen cannot slide onto a button */
  return s;
}

static lv_obj_t *makeLabel(lv_obj_t *parent, const lv_font_t *font, int32_t x, int32_t y, const char *txt) {
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, font, 0);
  lv_label_set_text(l, txt);
  lv_obj_set_pos(l, x, y);
  return l;
}

/* Same look as the 3.5" makeBtn: flat, radius 8, no border. */
static lv_obj_t *makeBtn(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h) {
  lv_obj_t *btn = lv_button_create(parent);
  lv_obj_set_size(btn, w, h);
  lv_obj_set_pos(btn, x, y);
  lv_obj_set_style_bg_color(btn, lv_color_hex(0x8A8A8A), 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(btn, 0, 0);
  lv_obj_set_style_shadow_width(btn, 0, 0);
  lv_obj_set_style_radius(btn, 8, 0);
  lv_obj_set_style_pad_all(btn, 0, 0);
  return btn;
}

static lv_obj_t *makeBtnLabel(lv_obj_t *btn, const lv_font_t *font, const char *txt) {
  lv_obj_t *lbl = lv_label_create(btn);
  lv_obj_set_style_text_font(lbl, font, 0);
  lv_obj_set_style_text_color(lbl, lv_color_hex(COL_TEXT_ON_BTN), 0);
  lv_label_set_text(lbl, txt);
  lv_obj_center(lbl);
  return lbl;
}

static void step_cb(lv_event_t *e);
static void step_release_cb(lv_event_t *e);

/* Arrow button; saves settings on release (or when the touch slides off).
   repeat = true: press-and-hold auto-repeat. repeat = false: one step per tap
   (v1.0.4-DD43 CHANGE 4 — Theme and Speed font). */
static lv_obj_t *makeStepBtn(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                             bool up, StepId id, bool repeat) { /* no default argument — Arduino prototype generation */
  lv_obj_t *btn = makeBtn(parent, x, y, w, h);
  makeBtnLabel(btn, &lv_font_montserrat_24, up ? LV_SYMBOL_UP : LV_SYMBOL_DOWN);
  if (repeat) {
    lv_obj_add_event_cb(btn, step_cb, LV_EVENT_SHORT_CLICKED, (void *)id);
    lv_obj_add_event_cb(btn, step_cb, LV_EVENT_LONG_PRESSED, (void *)id);
    lv_obj_add_event_cb(btn, step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)id);
  } else {
    lv_obj_add_event_cb(btn, step_cb, LV_EVENT_CLICKED, (void *)id); /* v1.0.4-DD43 CHANGE 4 */
  }
  lv_obj_add_event_cb(btn, step_release_cb, LV_EVENT_RELEASED, (void *)id);
  lv_obj_add_event_cb(btn, step_release_cb, LV_EVENT_PRESS_LOST, (void *)id); /* v1.0.4-DD43 BUG FIX 1 */
  lv_obj_add_event_cb(btn, step_release_cb, LV_EVENT_CLICKED, (void *)id); /* v1.0.7-DD43 BUG FIX 1 — save after the tap's change (RELEASED comes before the click); registered after step_cb */
  return btn;
}

/* Wrap within [0, max] in steps (circular, as on the RaliTripp-S). */
static uint8_t wrapStep(uint8_t v, int step, uint8_t max) {
  int n = (int)v + step;
  if (n > (int)max) n = 0;
  if (n < 0) n = max;
  return (uint8_t)n;
}

static uint8_t lowerWarn() {
  return (uint8_t)(((uint32_t)cfg.limit * (100u - cfg.warnBelow) + 50u) / 100u);
}

static uint16_t upperWarn() {
  return (uint16_t)(((uint32_t)cfg.limit * (100u + cfg.warnAbove) + 50u) / 100u);
}

// =====================
// ====== SETTINGS =====
// =====================
static void loadSettings() {
  prefs.begin("dd43", false);
  cfg.limit = prefs.getUChar("limit", cfg.limit);
  cfg.warnBelow = prefs.getUChar("wbelow", cfg.warnBelow);
  cfg.warnAbove = prefs.getUChar("wabove", cfg.warnAbove);
  cfg.showWarn = prefs.getBool("showwarn", cfg.showWarn);
  cfg.mode = prefs.getUChar("mode", cfg.mode); /* v1.0.5-DD43 CHANGE 1 — was getBool("hidemode") */
  cfg.theme = prefs.getUChar("theme", cfg.theme);
  cfg.font = prefs.getUChar("font", cfg.font);
  cfg.bright = prefs.getUChar("bright", cfg.bright);
  cfg.recUnit = prefs.getUChar("recunit", cfg.recUnit); /* v1.0.9-DD43-M9N CHANGE 1 */
  cfg.recRound = prefs.getBool("recround", cfg.recRound); /* v1.0.11-DD43-M9N CHANGE 1 */
  cfg.gauge = prefs.getUChar("gauge", cfg.gauge); /* v1.0.13-DD43-M9N CHANGE 1 */
  cfg.recOnePress = prefs.getBool("reconep", cfg.recOnePress); /* v1.0.31-DD43-M9N CHANGE 1 */
  cfg.audible = prefs.getBool("audible", cfg.audible);         /* v1.0.31-DD43-M9N CHANGE 2 */
  cfg.kinkon = prefs.getBool("kinkon", cfg.kinkon);            /* v1.1.2-43-M9N CHANGE 1 */
  if (cfg.gauge >= NUM_GAUGES) cfg.gauge = GAUGE_DIGITS;
  /* Range checks — out-of-range values fall back to defaults. */
  if (cfg.limit > LIMIT_MAX || cfg.limit % LIMIT_STEP) cfg.limit = 30;
  if (cfg.warnBelow > WARN_MAX || cfg.warnBelow % WARN_STEP) cfg.warnBelow = 10;
  if (cfg.warnAbove > WARN_MAX || cfg.warnAbove % WARN_STEP) cfg.warnAbove = 10;
  if (cfg.theme >= NUM_THEMES) cfg.theme = THEME_DEFAULT; /* v1.0.17-DD43-M9N CHANGE 1 — was 0 */
  if (cfg.font >= NUM_FONTS) cfg.font = 0;
  if (cfg.bright < BRIGHT_MIN || cfg.bright > BRIGHT_MAX || cfg.bright % BRIGHT_STEP) cfg.bright = 100;
  if (cfg.mode >= NUM_MODES) cfg.mode = MODE_LIMIT; /* v1.0.5-DD43 CHANGE 1 */
  if (cfg.recUnit > REC_UNIT_YD) cfg.recUnit = REC_UNIT_M; /* v1.0.9-DD43-M9N CHANGE 1 */
  if (prefs.isKey("hidemode")) prefs.remove("hidemode"); /* v1.0.5-DD43 CHANGE 1 — obsolete v1.0.0-v1.0.4 key */
  savedCfg = cfg;
}

/* Write only the keys whose value changed since the last save (flash wear). */

static void saveSettings() {
  if (cfg.limit != savedCfg.limit) prefs.putUChar("limit", cfg.limit);
  if (cfg.warnBelow != savedCfg.warnBelow) prefs.putUChar("wbelow", cfg.warnBelow);
  if (cfg.warnAbove != savedCfg.warnAbove) prefs.putUChar("wabove", cfg.warnAbove);
  if (cfg.showWarn != savedCfg.showWarn) prefs.putBool("showwarn", cfg.showWarn);
  if (cfg.mode != savedCfg.mode) prefs.putUChar("mode", cfg.mode); /* v1.0.5-DD43 CHANGE 1 — was putBool("hidemode") */
  if (cfg.theme != savedCfg.theme) prefs.putUChar("theme", cfg.theme);
  if (cfg.font != savedCfg.font) prefs.putUChar("font", cfg.font);
  if (cfg.bright != savedCfg.bright) prefs.putUChar("bright", cfg.bright);
  if (cfg.recUnit != savedCfg.recUnit) prefs.putUChar("recunit", cfg.recUnit); /* v1.0.9-DD43-M9N CHANGE 1 */
  if (cfg.recRound != savedCfg.recRound) prefs.putBool("recround", cfg.recRound); /* v1.0.11-DD43-M9N CHANGE 1 */
  if (cfg.gauge != savedCfg.gauge) prefs.putUChar("gauge", cfg.gauge); /* v1.0.13-DD43-M9N CHANGE 1 */
  if (cfg.recOnePress != savedCfg.recOnePress) prefs.putBool("reconep", cfg.recOnePress); /* v1.0.31-DD43-M9N CHANGE 1 */
  if (cfg.audible != savedCfg.audible) prefs.putBool("audible", cfg.audible);             /* v1.0.31-DD43-M9N CHANGE 2 */
  if (cfg.kinkon != savedCfg.kinkon) prefs.putBool("kinkon", cfg.kinkon);                 /* v1.1.2-43-M9N CHANGE 1 */
  savedCfg = cfg;
}

/* v1.0.8-DD43 CHANGE 2 — restart reason, and a count of unexpected restarts
   kept in NVS ("rstcnt", "rstlast"). */
static esp_reset_reason_t bootReason = ESP_RST_UNKNOWN;
static uint32_t rstCount = 0;
static uint8_t rstLast = (uint8_t)ESP_RST_UNKNOWN;

static const char *resetReasonName(uint8_t r) {
  switch ((esp_reset_reason_t)r) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "reset pin";
    case ESP_RST_SW: return "software restart";
    case ESP_RST_PANIC: return "crash (panic)";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog (loop stalled)";
    case ESP_RST_WDT: return "other watchdog";
    case ESP_RST_DEEPSLEEP: return "deep-sleep wake";
    case ESP_RST_BROWNOUT: return "brownout (power dip)";
    case ESP_RST_SDIO: return "SDIO";
    case ESP_RST_USB: return "USB";
    case ESP_RST_JTAG: return "JTAG";
    case ESP_RST_EFUSE: return "eFuse error";
    case ESP_RST_PWR_GLITCH: return "power glitch";
    case ESP_RST_CPU_LOCKUP: return "CPU lockup";
    default: return "unknown";
  }
}

/* Call after loadSettings() (prefs is open on "dd43"). */
static void recordResetReason() {
  bootReason = esp_reset_reason();
  rstCount = prefs.getUInt("rstcnt", 0);
  rstLast = prefs.getUChar("rstlast", (uint8_t)ESP_RST_UNKNOWN);
  bool unexpected = false;
  switch (bootReason) {
    case ESP_RST_SW:
    case ESP_RST_PANIC:
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
    case ESP_RST_BROWNOUT:
    case ESP_RST_PWR_GLITCH:
    case ESP_RST_CPU_LOCKUP:
      unexpected = true;
      break;
    default:
      break;
  }
  if (unexpected) {
    rstCount++;
    rstLast = (uint8_t)bootReason;
    prefs.putUInt("rstcnt", rstCount);
    prefs.putUChar("rstlast", rstLast);
  }
  if (rstCount > 0) {
    Serial.printf("[DD43] reset reason: %s | unexpected restarts stored: %lu (last: %s)\n",
                  resetReasonName((uint8_t)bootReason), (unsigned long)rstCount, resetReasonName(rstLast));
  } else {
    Serial.printf("[DD43] reset reason: %s | unexpected restarts stored: 0\n", resetReasonName((uint8_t)bootReason));
  }
}

// =====================
// ====== DISPLAY ======
// =====================
/* v1.0.3-DD43 BUG FIX 1 — true when the frame buffer is in internal SRAM. */
static bool lcdFbInSram = false;

/* v1.0.1-DD43-M9N CHANGE 1 — tear-free updates: VSYNC semaphore, PSRAM shadow
   buffer (LVGL DIRECT mode), the panel's SRAM frame buffer, and the areas of
   the current refresh. */
static SemaphoreHandle_t tfVsyncSem = NULL;
static uint16_t *tfShadow = NULL; /* full screen, PSRAM, LVGL renders here */
static uint16_t *tfFb = NULL;     /* panel frame buffer, internal SRAM */
static bool tfOn = false;
#define TF_MAX_AREAS 16
static lv_area_t tfAreas[TF_MAX_AREAS];
static uint8_t tfNumAreas = 0;
static bool tfFullCopy = false;   /* more areas than TF_MAX_AREAS: copy the whole screen */
/* diagnostics (reset every 5 s by the DD43_LINK_DIAG print) */
static uint32_t tfRefreshes = 0, tfWaitMaxUs = 0, tfCopyMaxUs = 0, tfCopyMaxPx = 0, tfTimeouts = 0;
static uint32_t tfLinesPerMsMin = 0xFFFFFFFFu;

static bool IRAM_ATTR tfVsyncCb(esp_lcd_panel_handle_t p, const esp_lcd_rgb_panel_event_data_t *e, void *ctx) {
  (void)p; (void)e; (void)ctx;
  BaseType_t woken = pdFALSE;
  if (tfVsyncSem) xSemaphoreGiveFromISR(tfVsyncSem, &woken);
  return woken == pdTRUE;
}

/* v1.0.3-DD43 BUG FIX 1 — build the panel config for internal-SRAM (no bounce) or
   PSRAM + bounce-buffer (v1.0.2) operation. */
static esp_err_t lcdCreate(bool fbInSram) {
  esp_lcd_rgb_panel_config_t pc = {};
  pc.clk_src = LCD_CLK_SRC_DEFAULT;
  pc.timings.pclk_hz = fbInSram ? LCD_PCLK_HZ_SRAM : LCD_PCLK_HZ_PSRAM;
  pc.timings.h_res = LCD_H_RES;
  pc.timings.v_res = LCD_V_RES;
  pc.timings.hsync_pulse_width = 4;
  pc.timings.hsync_back_porch = 43;
  pc.timings.hsync_front_porch = 8;
  pc.timings.vsync_pulse_width = 4;
  pc.timings.vsync_back_porch = 12;
  pc.timings.vsync_front_porch = 8;
  /* Elecrow settings: hsync/vsync polarity 0, pclk_active_neg 1, de/pclk idle low.
     Polarity 0 maps to *_idle_low = 1 in esp_lcd (as Arduino_GFX does). */
  pc.timings.flags.hsync_idle_low = 1;
  pc.timings.flags.vsync_idle_low = 1;
  pc.timings.flags.de_idle_high = 0;
  pc.timings.flags.pclk_active_neg = 1;
  pc.timings.flags.pclk_idle_high = 0;
  pc.data_width = 16;
  /* v1.0.30-DD43-M9N CHANGE 1 — core 4.0.0 removed bits_per_pixel from
     esp_lcd_rgb_panel_config_t and split it into an input and an output colour format. RGB565 on
     both sides is exactly what bits_per_pixel = 16 meant here: the frame buffer holds RGB565 and
     the panel accepts RGB565 with no conversion in between. data_width stays 16 — that is the
     number of data lines, a separate thing from the pixel format. */
  pc.in_color_format  = LCD_COLOR_FMT_RGB565;
  pc.out_color_format = LCD_COLOR_FMT_RGB565;
  pc.num_fbs = 1;
  /* PSRAM fallback: Elecrow ESP-IDF recipe, 8-line bounce buffers (272 = 2 x 8 x 17).
     v1.0.4-DD43 CHANGE 5 — was LCD_H_RES * 34. */
  pc.bounce_buffer_size_px = fbInSram ? 0 : LCD_H_RES * 8;
  pc.dma_burst_size = 64;
  /* v1.0.30-DD43-M9N CHANGE 2 — these fields are gpio_num_t in core 4.0.0, where they were int
     before, and the compiler refuses the implicit conversion. Not one pin number changes: the
     casts only restate the type the struct now asks for. LCD_DATA_PINS stays an int array
     because it is read elsewhere as ints. GPIO_NUM_NC is the enum's own name for -1. */
  pc.hsync_gpio_num = (gpio_num_t)LCD_HSYNC_PIN;
  pc.vsync_gpio_num = (gpio_num_t)LCD_VSYNC_PIN;
  pc.de_gpio_num    = (gpio_num_t)LCD_DE_PIN;
  pc.pclk_gpio_num  = (gpio_num_t)LCD_PCLK_PIN;
  pc.disp_gpio_num  = GPIO_NUM_NC;
  for (int i = 0; i < 16; i++) pc.data_gpio_nums[i] = (gpio_num_t)LCD_DATA_PINS[i];
  pc.flags.fb_in_psram = fbInSram ? 0 : 1;
  return esp_lcd_new_rgb_panel(&pc, &panel);
}

static void lcdInit() {
  if (lcdCreate(true) == ESP_OK) {
    lcdFbInSram = true;
  } else {
    panel = NULL;
    lcdFbInSram = false;
    ESP_ERROR_CHECK(lcdCreate(false));
  }
  ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
  ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
  /* v1.0.1-DD43-M9N CHANGE 1 — VSYNC callback (registered here, on Core 0,
     where the panel interrupt lives). SRAM frame buffer only. */
  if (lcdFbInSram) {
    tfVsyncSem = xSemaphoreCreateBinary();
    void *fb0 = NULL;
    if (tfVsyncSem && esp_lcd_rgb_panel_get_frame_buffer(panel, 1, &fb0) == ESP_OK && fb0) {
      tfFb = (uint16_t *)fb0;
      esp_lcd_rgb_panel_event_callbacks_t cbs = {};
      cbs.on_vsync = tfVsyncCb;
      if (esp_lcd_rgb_panel_register_event_callbacks(panel, &cbs, NULL) != ESP_OK) tfFb = NULL;
    }
  }
}

/* Copy the rendered area into the panel frame buffer (synchronous for RGB panels).
   v1.0.1-DD43-M9N CHANGE 1 — tear-free path: record the areas of this refresh;
   on the last one wait for VSYNC and copy them top-to-bottom from the PSRAM
   shadow into the SRAM frame buffer. */
static void lv_flush_cb(lv_display_t *d, const lv_area_t *area, uint8_t *px_map) {
  if (!tfOn) {
    esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, px_map);
    lv_display_flush_ready(d);
    return;
  }
  if (tfNumAreas < TF_MAX_AREAS) tfAreas[tfNumAreas++] = *area;
  else tfFullCopy = true;
  if (lv_display_flush_is_last(d)) {
    if (tfFullCopy) {
      tfAreas[0].x1 = 0; tfAreas[0].y1 = 0; tfAreas[0].x2 = LCD_H_RES - 1; tfAreas[0].y2 = LCD_V_RES - 1;
      tfNumAreas = 1;
    }
    /* sort by top row so the copy runs down the screen like the scan */
    for (uint8_t i = 1; i < tfNumAreas; i++) {
      lv_area_t a = tfAreas[i];
      int8_t j = (int8_t)i - 1;
      while (j >= 0 && tfAreas[j].y1 > a.y1) { tfAreas[j + 1] = tfAreas[j]; j--; }
      tfAreas[j + 1] = a;
    }
    uint32_t t0 = micros();
    xSemaphoreTake(tfVsyncSem, 0); /* drop a stale VSYNC */
    if (xSemaphoreTake(tfVsyncSem, pdMS_TO_TICKS(40)) != pdTRUE) tfTimeouts++;
    uint32_t t1 = micros();
    uint32_t px = 0, rows = 0;
    for (uint8_t i = 0; i < tfNumAreas; i++) {
      const lv_area_t &a = tfAreas[i];
      int32_t x1 = a.x1 < 0 ? 0 : a.x1, x2 = a.x2 >= LCD_H_RES ? LCD_H_RES - 1 : a.x2;
      int32_t y1 = a.y1 < 0 ? 0 : a.y1, y2 = a.y2 >= LCD_V_RES ? LCD_V_RES - 1 : a.y2;
      if (x2 < x1 || y2 < y1) continue;
      size_t w = (size_t)(x2 - x1 + 1);
      for (int32_t y = y1; y <= y2; y++) {
        memcpy(&tfFb[y * LCD_H_RES + x1], &tfShadow[y * LCD_H_RES + x1], w * sizeof(uint16_t));
      }
      px += (uint32_t)w * (uint32_t)(y2 - y1 + 1);
      rows += (uint32_t)(y2 - y1 + 1);
    }
    uint32_t t2 = micros();
    tfRefreshes++;
    if (t1 - t0 > tfWaitMaxUs) tfWaitMaxUs = t1 - t0;
    if (t2 - t1 > tfCopyMaxUs) { tfCopyMaxUs = t2 - t1; tfCopyMaxPx = px; }
    if (rows >= 20 && t2 > t1) {
      uint32_t lpm = (rows * 1000u) / (t2 - t1);
      if (lpm < tfLinesPerMsMin) tfLinesPerMsMin = lpm;
    }
    tfNumAreas = 0;
    tfFullCopy = false;
  }
  lv_display_flush_ready(d);
}

static uint32_t lv_tick_cb() {
  return millis();
}

static void applyBrightness() {
  uint32_t duty = ((uint32_t)cfg.bright * (1u << BL_PWM_RES)) / 100u; /* v1.0.1-DD43 BUG FIX 2 — 100 % = 256/256 (steady on); was ((1u << BL_PWM_RES) - 1u) */
  ledcWrite(LCD_BL_PIN, duty);
}

/* v1.2.1-43-M9N CHANGE 1 — startup fade, 0 to the saved brightness, as the 3.5" v1.7.2-35-M9N
   CHANGE 1. Called once from setup(), after the splash is drawn. Ends in applyBrightness(), so the
   final level is exactly the saved one. */
#define BL_FADE_STEPS 20
#define BL_FADE_STEP_MS 10 /* 20 x 10 ms = 200 ms */
static void blFadeUp() {
  uint32_t target = ((uint32_t)cfg.bright * (1u << BL_PWM_RES)) / 100u; /* the same sum as applyBrightness() */
  for (uint32_t i = 1; i < BL_FADE_STEPS; i++) {
    ledcWrite(LCD_BL_PIN, target * i / BL_FADE_STEPS);
    delay(BL_FADE_STEP_MS);
  }
  applyBrightness();
}

// =====================
// ====== TOUCH ========
// =====================
#ifdef DD43_TOUCH_DIAG
static void calShowStep();
static void calFinish();
#endif

static uint32_t batLastTouchMs = 0; /* v1.0.4-DD43-M9N CHANGE 1 — last press (backstop idle timer) */

#define TOUCH_RELEASE_READS 2u /* v1.0.21-DD43-M9N CHANGE 1 — polls in a row without a touch before a release */
#define TOUCH_SETTLE_READS 1u  /* v1.0.21-DD43-M9N CHANGE 2 — readings dropped at the start of a press */
static bool touchDown = false;   /* a press is being reported */
static uint8_t touchMiss = 0, touchSettle = 0;
static int32_t touchLastX = 0, touchLastY = 0;

static void touch_read(lv_indev_t *i, lv_indev_data_t *data) {
  (void)i;
#ifdef DD43_TOUCH_DIAG
  /* v1.0.2-DD43 CHANGE 1 — calibration: average raw samples while pressed,
     advance on release; never pass these touches to the UI. */
  if (calStep >= 0) {
    data->state = LV_INDEV_STATE_RELEASED;
    if (ts.touched()) {
      TS_Point p = ts.getPoint();
      if (p.z > 200) { /* ignore light contact */
        calSumX += p.x;
        calSumY += p.y;
        calN++;
        lv_label_set_text_fmt(lblCalRaw, "raw %d,%d  z %d", p.x, p.y, p.z);
      }
    } else if (calN >= 5) {
      calRawX[calStep] = calSumX / calN;
      calRawY[calStep] = calSumY / calN;
      Serial.printf("[DD43 CAL] cross %d at (%d,%d): raw avg %ld,%ld (%ld samples)\n",
                    calStep + 1, CAL_PT[calStep][0], CAL_PT[calStep][1],
                    (long)calRawX[calStep], (long)calRawY[calStep], (long)calN);
      calSumX = calSumY = calN = 0;
      calStep++;
      if (calStep < 4) calShowStep();
      else calFinish();
    }
    return;
  }
#endif
  if (ts.touched()) {
    TS_Point p = ts.getPoint();
    if (!touchDown && touchSettle < TOUCH_SETTLE_READS) { /* v1.0.21-DD43-M9N CHANGE 2 — first reading of a press not used */
      touchSettle++;
      data->state = LV_INDEV_STATE_RELEASED;
      return;
    }
    touchRawX = p.x;
    touchRawY = p.y;
    touchRawNew = true;
    int32_t rx = calSwap ? p.y : p.x; /* v1.0.2-DD43 CHANGE 1 — runtime mapping (was fixed TP_RAW_* window) */
    int32_t ry = calSwap ? p.x : p.y;
    int32_t x = map(rx, calXMin, calXMax, 0, LCD_H_RES - 1);
    int32_t y = map(ry, calYMin, calYMax, 0, LCD_V_RES - 1);
    if (x < 0) x = 0;
    if (x > LCD_H_RES - 1) x = LCD_H_RES - 1;
    if (y < 0) y = 0;
    if (y > LCD_V_RES - 1) y = LCD_V_RES - 1;
    data->point.x = x;
    data->point.y = y;
    data->state = LV_INDEV_STATE_PRESSED;
    touchDown = true; /* v1.0.21-DD43-M9N CHANGE 1 */
    touchMiss = 0;
    touchLastX = x;
    touchLastY = y;
    batLastTouchMs = millis(); /* v1.0.4-DD43-M9N CHANGE 1 */
  } else {
    touchSettle = 0;
    if (touchDown && ++touchMiss < TOUCH_RELEASE_READS) { /* v1.0.21-DD43-M9N CHANGE 1 — hold through one missed reading */
      data->point.x = touchLastX;
      data->point.y = touchLastY;
      data->state = LV_INDEV_STATE_PRESSED;
      return;
    }
    touchDown = false;
    touchMiss = 0;
    data->state = LV_INDEV_STATE_RELEASED;
  }
}

#ifdef DD43_TOUCH_DIAG
/* v1.0.2-DD43 CHANGE 1 — calibration screen helpers */
static void calShowStep() {
  int32_t x = CAL_PT[calStep][0], y = CAL_PT[calStep][1];
  lv_obj_set_pos(calCrossH, x - 15, y - 1);
  lv_obj_set_pos(calCrossV, x - 1, y - 15);
  lv_obj_set_pos(calRing, x - 10, y - 10);
  lv_label_set_text_fmt(lblCalMsg, "Touch calibration %d/4\nTap and hold the centre of the cross", calStep + 1);
}

static void calFinish() {
  /* Which raw axis follows screen X? Compare raw change from cross 1 → 2 (screen X only). */
  int32_t dxRawX = calRawX[1] - calRawX[0];
  int32_t dxRawY = calRawY[1] - calRawY[0];
  calSwap = (abs(dxRawY) > abs(dxRawX));
  int32_t ax[4], ay[4]; /* raw value on the axis that follows screen X / screen Y */
  for (int k = 0; k < 4; k++) {
    ax[k] = calSwap ? calRawY[k] : calRawX[k];
    ay[k] = calSwap ? calRawX[k] : calRawY[k];
  }
  /* Left edge crosses 1 & 4 (x=30), right edge 2 & 3 (x=450); top 1 & 2 (y=30), bottom 3 & 4 (y=242). */
  float left = (ax[0] + ax[3]) / 2.0f, right = (ax[1] + ax[2]) / 2.0f;
  float top = (ay[0] + ay[1]) / 2.0f, bottom = (ay[2] + ay[3]) / 2.0f;
  float sx = (right - left) / (450.0f - 30.0f); /* raw per pixel, may be negative */
  float sy = (bottom - top) / (242.0f - 30.0f);
  calXMin = (int32_t)lroundf(left - 30.0f * sx);
  calXMax = (int32_t)lroundf(right + (LCD_H_RES - 1 - 450) * sx);
  calYMin = (int32_t)lroundf(top - 30.0f * sy);
  calYMax = (int32_t)lroundf(bottom + (LCD_V_RES - 1 - 242) * sy);
  Serial.printf("[DD43 CAL] RESULT swap %d  X raw %ld..%ld (0..479)  Y raw %ld..%ld (0..271)\n",
                calSwap ? 1 : 0, (long)calXMin, (long)calXMax, (long)calYMin, (long)calYMax);
  calStep = -1;
  lv_screen_load(scr_speed);
}

static void buildCalUI() {
  scr_cal = makeScreen();
  lv_obj_set_style_bg_color(scr_cal, lv_color_hex(0xFFFFFF), 0);
  calRing = lv_obj_create(scr_cal);
  lv_obj_set_size(calRing, 20, 20);
  lv_obj_set_style_radius(calRing, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(calRing, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(calRing, 2, 0);
  lv_obj_set_style_border_color(calRing, lv_color_hex(0xE00000), 0);
  lv_obj_set_style_pad_all(calRing, 0, 0);
  lv_obj_clear_flag(calRing, LV_OBJ_FLAG_SCROLLABLE);
  calCrossH = lv_obj_create(scr_cal);
  lv_obj_set_size(calCrossH, 31, 3);
  calCrossV = lv_obj_create(scr_cal);
  lv_obj_set_size(calCrossV, 3, 31);
  lv_obj_t *bars[] = { calCrossH, calCrossV };
  for (lv_obj_t *b : bars) {
    lv_obj_set_style_bg_color(b, lv_color_hex(0xE00000), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_radius(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  }
  lblCalMsg = lv_label_create(scr_cal);
  lv_obj_set_style_text_font(lblCalMsg, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_color(lblCalMsg, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_align(lblCalMsg, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(lblCalMsg, LV_ALIGN_CENTER, 0, -10);
  lblCalRaw = lv_label_create(scr_cal);
  lv_obj_set_style_text_font(lblCalRaw, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lblCalRaw, lv_color_hex(0x555577), 0);
  lv_label_set_text(lblCalRaw, "raw -,-");
  lv_obj_align(lblCalRaw, LV_ALIGN_CENTER, 0, 40);
}
#endif

// =====================
// ====== LINK =========
// =====================
static int hexNibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

/* v1.0.10-DD43 CHANGE 1 — Recce distance bookkeeping (see the changelog). */
static void distApply(uint32_t m) {
  if (recState == REC_COUNTING) {
    if (recStartPending) {
      recRef = m; /* start was pressed before any $ADST: this one is the zero */
      recBase = 0;
      recStartPending = false;
    } else if (m < distLinkM) {
      recBase += distLinkM - recRef; /* the 3.5" restarted: keep what was shown, count on */
      recRef = m;
    }
  }
  distLinkM = m;
  lastDistMs = millis();
  distEverSeen = true;
  distGood++;
}

/* v1.0.10-DD43 CHANGE 1 — Recce metres for the current state: live count
   (COUNTING), the frozen figure (STOPPED) or 0 (WAITING). */
static uint32_t recceMetres() {
  if (recState == REC_COUNTING) return recStartPending ? 0 : recBase + (distLinkM - recRef);
  if (recState == REC_STOPPED) return recFrozen;
  return 0;
}

/* v1.0.10-DD43 CHANGE 1 — IO37 press, Recce mode only: COUNTING -> STOPPED
   (freeze); WAITING / STOPPED -> COUNTING from 0 at this spot. */
static void recceButtonPress() {
  if (cfg.mode != MODE_RECCE) return;
#ifdef ALTURA_RICHO
  /* v1.0.6-DD43-M9N CHANGE 2 — every press is a new start from this spot: metres, angle and
     radius zero together; no stop state. */
  recBase = 0;
  if (distEverSeen) {
    recRef = distLinkM;
    recStartPending = false;
  } else {
    recStartPending = true; /* zero = the first $ADST received */
  }
  recState = REC_COUNTING;
  ricAngSum = 0.0;
  ricHdgSeen = false;
  cacheRicAng = -9999;
  cacheRicRad = -2;
#else
  /* v1.0.31-DD43-M9N CHANGE 1 — CLEAR BTN setting. TWO PRESS (default) keeps the original pair:
     COUNTING freezes, the next press restarts from zero. ONE PRESS is the RICHO behaviour made a
     runtime choice: every press is a new start from this spot, no stop state, counting resumes at
     once — minus RICHO's angle / radius bookkeeping, which does not exist in this build. */
  if (!cfg.recOnePress && recState == REC_COUNTING) {
    recFrozen = recceMetres();
    recState = REC_STOPPED;
  } else {
    recBase = 0;
    if (distEverSeen) {
      recRef = distLinkM;
      recStartPending = false;
    } else {
      recStartPending = true; /* zero = the first $ADST received */
    }
    recState = REC_COUNTING;
  }
#endif
  cacheRecDist = -2;          /* redraw on the next UI tick */
  cacheRecCol = 0xFFFFFFFF;
}

/* v1.0.10-DD43 CHANGE 1 — leaving Recce mode: stop and go back to WAITING
   (0, green, not counting) from any state. */
static void recceToWaiting() {
  recState = REC_WAITING;
  recStartPending = false;
  recFrozen = 0;
  recBase = 0;
#ifdef ALTURA_RICHO
  ricAngSum = 0.0;            /* v1.0.6-DD43-M9N CHANGE 2 */
  ricHdgSeen = false;
  cacheRicAng = -9999;
  cacheRicRad = -2;
#endif
  cacheRecDist = -2;          /* redraw on the next UI tick */
  cacheRecCol = 0xFFFFFFFF;
}

/* v1.0.10-DD43 CHANGE 1 — Recce metres colour: theme colour while counting,
   green while not (bright on dark themes, darker on light ones). */
static uint32_t recceColour() {
  if (recState == REC_COUNTING) return THEMES[cfg.theme].fg;
  return isLight(THEMES[cfg.theme].bg) ? COL_REC_IDLE_LIGHT : COL_REC_IDLE_DARK;
}

/* v1.0.6-DD43-M9N CHANGE 1 — apply one heading sample. v1.0.6-DD43-M9N CHANGE 2 — RICHO: accumulate the wrapped
   delta into the angle since the press. */
static void hdgApply(float deg, bool valid) {
  hdgDeg = deg;
  hdgValid = valid;
  lastHdgMs = millis();
#ifdef ALTURA_RICHO
  if (valid) {
    if (ricHdgPrevValid && recState == REC_COUNTING && !recStartPending) {
      double d = (double)deg - (double)ricHdgPrev;
      if (d > 180.0) d -= 360.0;
      else if (d <= -180.0) d += 360.0;
      ricAngSum += d;
    }
    ricHdgPrev = deg;
    ricHdgPrevValid = true;
    if (recState == REC_COUNTING) ricHdgSeen = true;
  }
#endif
}

/* v1.0.6-DD43-M9N CHANGE 1 — validate and apply one "$AHDG,ddd.dd,v*HH" line. */
static void hdgParseLine(const char *line) {
  const char *star = strchr(line, '*');
  if (!star || star[1] == '\0' || star[2] == '\0') { linkBad++; return; }
  uint8_t cs = 0;
  for (const char *p = line + 1; p < star; p++) cs ^= (uint8_t)*p;
  int hi = hexNibble(star[1]), lo = hexNibble(star[2]);
  if (hi < 0 || lo < 0 || (uint8_t)((hi << 4) | lo) != cs) { linkBad++; return; }
  const char *p = line + 6;
  char *end = NULL;
  long whole = strtol(p, &end, 10);
  if (end == p || *end != '.' || whole < 0 || whole > 359) { linkBad++; return; }
  p = end + 1;
  if (p[0] < '0' || p[0] > '9' || p[1] < '0' || p[1] > '9') { linkBad++; return; }
  int hund = (p[0] - '0') * 10 + (p[1] - '0');
  p += 2;
  if (*p != ',') { linkBad++; return; }
  p++;
  if ((*p != '0' && *p != '1') || p[1] != '*') { linkBad++; return; }
  linkGood++;
  hdgApply((float)whole + (float)hund / 100.0f, *p == '1');
}

/* v1.0.10-DD43 CHANGE 1 — validate and apply one "$ADST,<metres>*HH" line. */
static void distParseLine(const char *line) {
  const char *star = strchr(line, '*');
  if (!star || star[1] == '\0' || star[2] == '\0') { linkBad++; return; }
  uint8_t cs = 0;
  for (const char *p = line + 1; p < star; p++) cs ^= (uint8_t)*p;
  int hi = hexNibble(star[1]), lo = hexNibble(star[2]);
  if (hi < 0 || lo < 0 || (uint8_t)((hi << 4) | lo) != cs) { linkBad++; return; }
  const char *p = line + 6;
  if (*p < '0' || *p > '9') { linkBad++; return; }
  char *end = NULL;
  unsigned long m = strtoul(p, &end, 10);
  if (end != star) { linkBad++; return; }
  distApply((uint32_t)m);
}

/* v1.0.8-DD43-M9N CHANGE 2 — validate and apply one "$ABTN,<count>*HH" line: a count above the
   last one is one press of the Recce button. */
static void abtnParseLine(const char *line) {
  const char *star = strchr(line, '*');
  if (!star || star[1] == '\0' || star[2] == '\0') { linkBad++; return; }
  uint8_t cs = 0;
  for (const char *p = line + 1; p < star; p++) cs ^= (uint8_t)*p;
  int hi = hexNibble(star[1]), lo = hexNibble(star[2]);
  if (hi < 0 || lo < 0 || (uint8_t)((hi << 4) | lo) != cs) { linkBad++; return; }
  const char *p = line + 6;
  if (*p < '0' || *p > '9') { linkBad++; return; }
  char *end = NULL;
  unsigned long c = strtoul(p, &end, 10);
  if (end != star) { linkBad++; return; }
  if (abtnSeen && (uint32_t)c > abtnLast) recceButtonPress();
  abtnLast = (uint32_t)c;
  abtnSeen = true;
}

/* Validate and apply one "$ASPD,ddd.d,f*HH" or "$ASPD,ddd.d,f,<M|K>*HH" line (CR/LF already stripped).
   v1.0.10-DD43 CHANGE 1 — "$ADST," lines go to distParseLine(). */
/* v1.1.1-43-M9N CHANGE 2 — one "$ADAT,YYYYMMDD*HH". Deliberately inert apart from the date: it
   does NOT touch linkMph, linkFix, lastLinkMs, linkGood or linkNew, so it cannot make a dead link
   look alive, cannot disturb the speed or distance readouts, and cannot force a redraw. Runs on the
   loop task, the same task as the LVGL timers that read it, so no lock is needed. */
static void datParseLine(const char *line) {
  const char *star = strchr(line, '*');
  if (!star || star[1] == '\0' || star[2] == '\0') { linkBad++; return; }
  uint8_t cs = 0;
  for (const char *p = line + 1; p < star; p++) cs ^= (uint8_t)*p;
  int hi = hexNibble(star[1]), lo = hexNibble(star[2]);
  if (hi < 0 || lo < 0 || (uint8_t)((hi << 4) | lo) != cs) { linkBad++; return; }
  if (star - (line + 6) != 8) { linkBad++; return; } /* fixed width, so a short line is rejected outright */
  uint32_t v = 0;
  for (const char *p = line + 6; p < star; p++) {
    if (*p < '0' || *p > '9') { linkBad++; return; }
    v = v * 10u + (uint32_t)(*p - '0');
  }
  uint32_t y = v / 10000u, m = (v / 100u) % 100u, d = v % 100u;
  if (y < 2020u || y > 2200u || m < 1u || m > 12u || d < 1u || d > 31u) { linkBad++; return; }
  linkDateYmd = v;
  linkDateMs = millis();
}

static void linkParseLine(const char *line) {
  if (strncmp(line, "$ADAT,", 6) == 0) { datParseLine(line); return; }  /* v1.1.1-43-M9N CHANGE 2 */
  if (strncmp(line, "$ADST,", 6) == 0) { distParseLine(line); return; } /* v1.0.10-DD43 CHANGE 1 */
  if (strncmp(line, "$ABTN,", 6) == 0) { abtnParseLine(line); return; } /* v1.0.8-DD43-M9N CHANGE 2 */
  if (strncmp(line, "$AHDG,", 6) == 0) { hdgParseLine(line); return; }  /* v1.0.6-DD43-M9N CHANGE 1 */
  if (strncmp(line, "$ASPD,", 6) != 0) return; /* other traffic on the wire — ignore silently */
  const char *star = strchr(line, '*');
  if (!star || star[1] == '\0' || star[2] == '\0') { linkBad++; return; }
  uint8_t cs = 0;
  for (const char *p = line + 1; p < star; p++) cs ^= (uint8_t)*p;
  int hi = hexNibble(star[1]), lo = hexNibble(star[2]);
  if (hi < 0 || lo < 0 || (uint8_t)((hi << 4) | lo) != cs) { linkBad++; return; }
  /* Fields: mph "ddd.d", fix "0|1" */
  const char *p = line + 6;
  char *end = NULL;
  long whole = strtol(p, &end, 10);
  if (end == p || *end != '.' || whole < 0 || whole > 999) { linkBad++; return; }
  p = end + 1;
  if (*p < '0' || *p > '9') { linkBad++; return; }
  int tenth = *p - '0';
  p++;
  if (*p != ',') { linkBad++; return; }
  p++;
  /* v1.0.8-DD43-M9N CHANGE 1 — after the fix digit: '*' (older 3.5", mph) or ",M*" / ",K*" */
  if (*p != '0' && *p != '1') { linkBad++; return; }
  bool unitK = false;
  if (p[1] == ',') {
    if ((p[2] != 'M' && p[2] != 'K') || p[3] != '*') { linkBad++; return; }
    unitK = (p[2] == 'K');
  } else if (p[1] != '*') { linkBad++; return; }
  linkUnitK = unitK;
  linkMph = (float)whole + (float)tenth / 10.0f;
  linkFix = (*p == '1');
  lastLinkMs = millis();
  linkEverSeen = true;
  linkGood++;
  linkNew = true; /* v1.0.2-DD43-M9N CHANGE 1 — draw it now (loop()) */
}

static void linkPoll() {
  static char buf[40];
  static uint8_t n = 0;
  static bool inLine = false;
  while (Serial1.available()) {
    int r = Serial1.read();
    if (r < 0) break;
    char c = (char)r;
    if (c == '$') { /* a '$' always starts a new line — resyncs after garbage */
      inLine = true;
      n = 0;
      buf[n++] = c;
      continue;
    }
    if (!inLine) continue;
    if (c == '\r' || c == '\n') {
      buf[n] = '\0';
      inLine = false;
      linkParseLine(buf);
    } else if (n < sizeof(buf) - 1) {
      buf[n++] = c;
    } else {
      inLine = false; /* over-long — drop */
      linkBad++;
    }
  }
}

// =====================
// ====== UI LOGIC =====
// =====================
/* Vertically centre the speed digits in the band between the top and bottom bars,
   whatever font is selected. Uses the '8' glyph box.
   v1.0.5-DD43 CHANGE 1 — font set and position follow the mode.
   v1.0.6-DD43 CHANGE 1 — horizontally centred with "mph" (centreSpeed());
   was right edge fixed at SPEED_RIGHT_X 395 / SPEEDO_RIGHT_X 403.
   v1.0.9-DD43 CHANGE 1 — "mph" above the digits; the digits are centred alone. */
static const int32_t SPEED_CENTER_Y = 133;  /* centre of the 56..210 band (Limit mode) */
static const int32_t SPEEDO_CENTER_Y = 160; /* v1.0.10-DD43-M9N CHANGE 1 — middle of the 53..272 band below the top row (was 137: between MENU bottom 53 and the GPS pill top 221) */
#ifdef ALTURA_RICHO
static const int32_t REC_CENTER_Y = 125;   /* v1.0.13-DD43-M9N CHANGE 2 — below the top row: digits y 62-188, angle / radius row y 186 (was 103: digits from y 40, row y 162); v1.0.6-DD43-M9N CHANGE 2 */
#else
static const int32_t REC_CENTER_Y = 137; /* v1.0.10-DD43-M9N CHANGE 1 — keeps y 137 (was SPEEDO_CENTER_Y); clear of the small speed bottom right */
#endif
static const int32_t SPEED_UNIT_GAP = 5;    /* v1.0.9-DD43 CHANGE 1 — vertical gap, bottom of "mph" to top of the digits; v1.0.6-DD43 CHANGE 1 was 8 (horizontal gap, digits to "mph") */

/* v1.0.6-DD43 CHANGE 1 — set by applySpeedFont(), used by centreSpeed(). */
static const lv_font_t *speedFont = NULL;
static int32_t speedDigitW = 0;   /* widest digit advance of speedFont, px */
static int32_t speedLabelTop = 0; /* lblSpeed y */
static int32_t speedGlyphTop = 0, speedGlyphBot = 0; /* v1.0.26-DD43-M9N CHANGE 1 — top / bottom of the '8' glyph, for the alarm bracket */
/* v1.0.26-DD43-M9N CHANGE 1 — over-limit alarm bracket (LIMIT mode): left, right, bottom */
#define BRK_W 6         /* bar thickness, px */
#define BRK_GAP 14      /* sides: clearance to the digit box, px */
#define BRK_GAP_BOT 10  /* bottom bar: clearance below the glyphs, px */
static lv_obj_t *brkL = NULL, *brkR = NULL, *brkB = NULL;
static lv_timer_t *brkTimer = NULL;
static bool brkWanted = false, brkOn = false;
static void alarmBracketPlace(int32_t boxLeft, int32_t boxRight) {
  if (!brkL) return;
  int32_t xl = boxLeft - BRK_GAP - BRK_W, xr = boxRight + BRK_GAP;
  int32_t yb = speedGlyphBot + BRK_GAP_BOT;
  int32_t h = yb + BRK_W - speedGlyphTop;
  lv_obj_set_pos(brkL, xl, speedGlyphTop);
  lv_obj_set_size(brkL, BRK_W, h);
  lv_obj_set_pos(brkR, xr, speedGlyphTop);
  lv_obj_set_size(brkR, BRK_W, h);
  lv_obj_set_pos(brkB, xl, yb);
  lv_obj_set_size(brkB, xr + BRK_W - xl, BRK_W);
}
static void alarmBracketShow(bool on) {
  if (!brkL || on == brkOn) return;
  brkOn = on;
  lv_obj_t *o[3] = { brkL, brkR, brkB };
  for (int i = 0; i < 3; i++) {
    if (on) lv_obj_clear_flag(o[i], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o[i], LV_OBJ_FLAG_HIDDEN);
  }
}
static void alarm_bracket_cb(lv_timer_t *) {
  alarmBracketShow(brkWanted ? !brkOn : false);
}
static int32_t unitTop = 0;       /* lblUnit y (v1.0.9-DD43 CHANGE 1 — set by applySpeedFont(), used there only) */
static int32_t speedBoxCx = LCD_H_RES / 2; /* v1.0.13-DD43-M9N CHANGE 1 — centre x of the digit box (a gauge moves it) */

/* ---- v1.0.13-DD43-M9N CHANGE 1 — Speedo gauges ---- */
#define COL_NEEDLE 0xE03020 /* needle (CLASSIC) and rim pointer (RING) */
#define GAUGE_TRACK_OPA LV_OPA_40
#define GC_CX 120 /* CLASSIC dial */
#define GC_CY 163
#define GC_R 104
#define GR_CX 240 /* RING */
#define GR_CY 180
#define GR_R 122
#define GR_W 10
#define GS_CX 240 /* SWEEP: centre below the screen */
#define GS_CY 322
#define GS_R 258
#define GS_W 16
#define GS_A0 210.0f
#define GS_SWEEP 120.0f
#define GT_X0 30 /* TAPE bar */
#define GT_X1 450
#define GT_Y0 66
#define GT_Y1 90
#define GD_A0 135.0f /* CLASSIC / RING: 0 bottom left, 270 degrees clockwise */
#define GD_SWEEP 270.0f
/* centre of the digits per style (DIGITS: not used) */
static const int16_t GAUGE_DIGIT_CX[NUM_GAUGES] = { 240, 353, 240, 240, 240, 240 }; /* v1.0.16-DD43-M9N CHANGE 1 — + VINTAGE (not used: digits drawn in the dial); v1.0.14 / v1.0.23 — SWEEP centred (was 218) */
static const int16_t GAUGE_DIGIT_CY[NUM_GAUGES] = { 160, 150, 200, 198, 168, 160 };
static const char *const GAUGE_NAMES[NUM_GAUGES] = { "DIGITS", "CLASSIC", "SWEEP", "TAPE", "RING", "VINTAGE" };
static int gaugeVal = 0; /* speed shown by the gauge */
/* v1.0.16-DD43-M9N CHANGE 1 — VINTAGE: fixed colours and geometry */
#define GV_CX 240
#define GV_CY 164
#define GV_R 106
#define GV_A0 180.0f /* 0 at 9 o'clock */
#define GV_FACE 0x15171B
#define GV_INK 0xE8E6DF
#define GV_RIM 0x8C9098
#define GV_NEEDLE 0xF2A33A
#define GV_CELL 0x2A2D33

static bool gaugeOn() {
  return cfg.mode == MODE_SPEEDO && cfg.gauge != GAUGE_DIGITS;
}

/* Scale: km/h while the 3.5" sends K (RICHO build: always), otherwise mph. */
static bool gaugeKmh() {
#ifdef ALTURA_RICHO
  return true;
#else
  return linkUnitK;
#endif
}
static int gaugeMax() { return gaugeKmh() ? 220 : 140; }
static int gaugeLabelStep() { return gaugeKmh() ? 40 : 20; }

static void gPolar(int32_t cx, int32_t cy, float r, float deg, int32_t *x, int32_t *y) {
  float a = deg * 3.14159265f / 180.0f;
  *x = cx + (int32_t)lroundf(r * cosf(a));
  *y = cy + (int32_t)lroundf(r * sinf(a));
}

static void gLine(lv_layer_t *L, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t w, uint32_t col) {
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.p1.x = x1; d.p1.y = y1;
  d.p2.x = x2; d.p2.y = y2;
  d.width = w;
  d.color = lv_color_hex(col);
  lv_draw_line(L, &d);
}

/* Arc from a0 to a1 degrees (0 = 3 o'clock, clockwise); r = outer radius. */
static void gArc(lv_layer_t *L, int32_t cx, int32_t cy, int32_t r, int32_t w, float a0, float a1, uint32_t col, lv_opa_t opa) {
  int32_t s = (int32_t)lroundf(a0), e = (int32_t)lroundf(a1);
  if (e <= s) return;
  if (e - s >= 360) { s = 0; e = 360; }
  else { s %= 360; e %= 360; }
  lv_draw_arc_dsc_t d;
  lv_draw_arc_dsc_init(&d);
  d.center.x = cx; d.center.y = cy;
  d.radius = (uint16_t)r;
  d.width = w;
  d.start_angle = s;
  d.end_angle = e;
  d.color = lv_color_hex(col);
  d.opa = opa;
  lv_draw_arc(L, &d);
}

static void gTri(lv_layer_t *L, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, uint32_t col) {
  lv_draw_triangle_dsc_t d;
  lv_draw_triangle_dsc_init(&d);
  d.p[0].x = x0; d.p[0].y = y0;
  d.p[1].x = x1; d.p[1].y = y1;
  d.p[2].x = x2; d.p[2].y = y2;
  d.color = lv_color_hex(col);
  d.opa = LV_OPA_COVER;
  lv_draw_triangle(L, &d);
}

static void gRect(lv_layer_t *L, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t radius, uint32_t col, lv_opa_t opa) {
  if (x2 < x1 || y2 < y1) return;
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = lv_color_hex(col);
  d.bg_opa = opa;
  d.radius = radius;
  d.border_width = 0;
  d.shadow_width = 0;
  d.outline_width = 0;
  lv_area_t a = { x1, y1, x2, y2 };
  lv_draw_rect(L, &d, &a);
}

/* Text centred on (cx, cy). */
static void gText(lv_layer_t *L, int32_t cx, int32_t cy, const char *txt, const lv_font_t *font, uint32_t col) {
  lv_point_t sz;
  lv_text_get_size(&sz, txt, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  lv_area_t a;
  a.x1 = cx - sz.x / 2;
  a.y1 = cy - sz.y / 2;
  a.x2 = a.x1 + sz.x;
  a.y2 = a.y1 + sz.y;
  lv_draw_label_dsc_t d;
  lv_draw_label_dsc_init(&d);
  d.font = font;
  d.color = lv_color_hex(col);
  d.text = txt;
  d.text_local = 1; /* txt is a stack buffer: copy it */
  lv_draw_label(L, &d, &a);
}

/* Ticks every 10 (long every 20) pointing to the centre from rTick, numbers at rLbl. */
static void gDialScale(lv_layer_t *L, int32_t cx, int32_t cy, int32_t rTick, int32_t lenMaj, int32_t lenMin, int32_t rLbl,
                       float a0, float sweep, uint32_t col) {
  int max = gaugeMax(), ls = gaugeLabelStep();
  for (int v = 0; v <= max; v += 10) {
    float a = a0 + sweep * (float)v / (float)max;
    bool maj = (v % 20) == 0;
    int32_t x1, y1, x2, y2;
    gPolar(cx, cy, (float)rTick, a, &x1, &y1);
    gPolar(cx, cy, (float)(rTick - (maj ? lenMaj : lenMin)), a, &x2, &y2);
    gLine(L, x1, y1, x2, y2, maj ? 3 : 2, col);
    if (v % ls == 0) {
      char b[8];
      snprintf(b, sizeof(b), "%d", v);
      gPolar(cx, cy, (float)rLbl, a, &x1, &y1);
      gText(L, x1, y1, b, &lv_font_montserrat_16, col);
    }
  }
}

/* Tapered pointer along angle a: tip at rTip, base (half width hw) at rBase. */
static void gPointer(lv_layer_t *L, int32_t cx, int32_t cy, float a, float rTip, float rBase, float hw) {
  float rad = a * 3.14159265f / 180.0f;
  float ux = cosf(rad), uy = sinf(rad);
  float bx = (float)cx + rBase * ux, by = (float)cy + rBase * uy;
  gTri(L, cx + (int32_t)lroundf(rTip * ux), cy + (int32_t)lroundf(rTip * uy),
       (int32_t)lroundf(bx - uy * hw), (int32_t)lroundf(by + ux * hw),
       (int32_t)lroundf(bx + uy * hw), (int32_t)lroundf(by - ux * hw), COL_NEEDLE);
}

static void gaugeDraw(lv_layer_t *L) {
  uint32_t fg = THEMES[cfg.theme].fg;
  int max = gaugeMax();
  int v = gaugeVal < 0 ? 0 : (gaugeVal > max ? max : gaugeVal);
  float frac = (float)v / (float)max;
  switch (cfg.gauge) {
    case GAUGE_CLASSIC: {
      gArc(L, GC_CX, GC_CY, GC_R, 2, 0.0f, 360.0f, fg, LV_OPA_COVER);
      gDialScale(L, GC_CX, GC_CY, GC_R - 5, 14, 7, GC_R - 34, GD_A0, GD_SWEEP, fg);
      gPointer(L, GC_CX, GC_CY, GD_A0 + GD_SWEEP * frac, (float)(GC_R - 12), -16.0f, 5.0f);
      gArc(L, GC_CX, GC_CY, 9, 9, 0.0f, 360.0f, fg, LV_OPA_COVER);
      break;
    }
    case GAUGE_RING: {
      float am = GD_A0 + GD_SWEEP * frac;
      gArc(L, GR_CX, GR_CY, GR_R, GR_W, GD_A0, GD_A0 + GD_SWEEP, fg, GAUGE_TRACK_OPA);
      gArc(L, GR_CX, GR_CY, GR_R, GR_W, GD_A0, am, fg, LV_OPA_COVER);
      gDialScale(L, GR_CX, GR_CY, GR_R - GR_W - 3, 11, 6, GR_R - 36, GD_A0, GD_SWEEP, fg);
      gPointer(L, GR_CX, GR_CY, am, (float)(GR_R - 27), (float)(GR_R + 3), 5.0f);
      break;
    }
    case GAUGE_SWEEP: {
      gArc(L, GS_CX, GS_CY, GS_R, GS_W, GS_A0, GS_A0 + GS_SWEEP, fg, GAUGE_TRACK_OPA);
      gArc(L, GS_CX, GS_CY, GS_R, GS_W, GS_A0, GS_A0 + GS_SWEEP * frac, fg, LV_OPA_COVER);
      gDialScale(L, GS_CX, GS_CY, GS_R - GS_W - 4, 13, 7, GS_R - 47, GS_A0, GS_SWEEP, fg);
      break;
    }
    case GAUGE_TAPE: {
      int32_t xv = GT_X0 + (int32_t)lroundf((float)(GT_X1 - GT_X0) * frac);
      gRect(L, GT_X0, GT_Y0, GT_X1, GT_Y1, 4, fg, GAUGE_TRACK_OPA);
      if (v > 0) gRect(L, GT_X0, GT_Y0, xv, GT_Y1, 4, fg, LV_OPA_COVER);
      int ls = gaugeLabelStep();
      for (int t = 0; t <= max; t += 10) {
        int32_t x = GT_X0 + (int32_t)lroundf((float)(GT_X1 - GT_X0) * (float)t / (float)max);
        bool maj = (t % 20) == 0;
        gLine(L, x, GT_Y1 + 6, x, GT_Y1 + (maj ? 19 : 12), maj ? 3 : 2, fg);
        if (t % ls == 0) {
          char b[8];
          snprintf(b, sizeof(b), "%d", t);
          gText(L, x, GT_Y1 + 31, b, &lv_font_montserrat_16, fg);
        }
      }
      break;
    }
    case GAUGE_VINTAGE: { /* v1.0.16-DD43-M9N CHANGE 1 */
      gArc(L, GV_CX, GV_CY, GV_R, GV_R, 0.0f, 360.0f, GV_FACE, LV_OPA_COVER); /* face */
      gArc(L, GV_CX, GV_CY, GV_R, 4, 0.0f, 360.0f, GV_RIM, LV_OPA_COVER);     /* rim */
      gArc(L, GV_CX, GV_CY, GV_R - 9, 2, GV_A0, GV_A0 + GD_SWEEP, GV_INK, LV_OPA_COVER);
      int ls = gaugeLabelStep();
      for (int q = 0; q <= max; q += 10) {
        float a = GV_A0 + GD_SWEEP * (float)q / (float)max;
        bool maj = (q % 20) == 0;
        int32_t x1, y1, x2, y2;
        gPolar(GV_CX, GV_CY, (float)(GV_R - 10), a, &x1, &y1);
        gPolar(GV_CX, GV_CY, (float)(GV_R - 10 - (maj ? 13 : 7)), a, &x2, &y2);
        gLine(L, x1, y1, x2, y2, maj ? 3 : 2, GV_INK);
        if (q % ls == 0) {
          char b[8];
          snprintf(b, sizeof(b), "%d", q);
          gPolar(GV_CX, GV_CY, (float)(GV_R - 38), a, &x1, &y1);
          gText(L, x1, y1, b, &lv_font_montserrat_18, GV_INK);
        }
      }
      /* counter window: three cells with the shown speed (not clamped to the scale), unit above the cap */
      int shown = gaugeVal < 0 ? 0 : (gaugeVal > 999 ? 999 : gaugeVal);
      char dg[4];
      snprintf(dg, sizeof(dg), "%03d", shown);
      for (int i = 0; i < 3; i++) {
        int32_t x = GV_CX - 68 + i * 28;
        gRect(L, x - 13, GV_CY + 26, x + 13, GV_CY + 58, 3, GV_CELL, LV_OPA_COVER);
        char one[2] = { dg[i], 0 };
        gText(L, x, GV_CY + 42, one, &lv_font_montserrat_32, GV_INK);
      }
      gText(L, GV_CX, GV_CY - 36, gaugeKmh() ? "km/h" : "mph", &lv_font_montserrat_16, GV_INK);
      /* slim tapered needle with a short tail, then the centre cap */
      float rad = (GV_A0 + GD_SWEEP * frac) * 3.14159265f / 180.0f;
      float ux = cosf(rad), uy = sinf(rad);
      float bx = (float)GV_CX - 18.0f * ux, by = (float)GV_CY - 18.0f * uy;
      lv_draw_triangle_dsc_t nd;
      lv_draw_triangle_dsc_init(&nd);
      nd.color = lv_color_hex(GV_NEEDLE);
      nd.opa = LV_OPA_COVER;
      nd.p[0].x = GV_CX + (int32_t)lroundf((float)(GV_R - 14) * ux);
      nd.p[0].y = GV_CY + (int32_t)lroundf((float)(GV_R - 14) * uy);
      nd.p[1].x = (int32_t)lroundf(bx - uy * 4.0f);
      nd.p[1].y = (int32_t)lroundf(by + ux * 4.0f);
      nd.p[2].x = (int32_t)lroundf(bx + uy * 4.0f);
      nd.p[2].y = (int32_t)lroundf(by - ux * 4.0f);
      lv_draw_triangle(L, &nd);
      gArc(L, GV_CX, GV_CY, 10, 10, 0.0f, 360.0f, 0x0A0B0D, LV_OPA_COVER);
      gArc(L, GV_CX, GV_CY, 10, 2, 0.0f, 360.0f, GV_RIM, LV_OPA_COVER);
      break;
    }
    default:
      break;
  }
}

static void gauge_draw_cb(lv_event_t *e) {
  if (!gaugeOn()) return;
  gaugeDraw(lv_event_get_layer(e));
}

/* Redraw the part of the gauge that follows the speed. */
static void gaugeInvalidateValue() {
  if (!gaugeObj || !gaugeOn()) return;
  lv_area_t a;
  switch (cfg.gauge) {
    case GAUGE_CLASSIC: a = { GC_CX - GC_R, GC_CY - GC_R, GC_CX + GC_R, GC_CY + GC_R }; break;
    case GAUGE_RING:    a = { GR_CX - GR_R - 6, GR_CY - GR_R - 6, GR_CX + GR_R + 6, GR_CY + GR_R + 6 }; break;
    case GAUGE_VINTAGE: a = { GV_CX - GV_R, GV_CY - GV_R, GV_CX + GV_R, GV_CY + GV_R }; break; /* v1.0.16-DD43-M9N CHANGE 1 */
    case GAUGE_SWEEP:   a = { 0, GS_CY - GS_R - 2, LCD_H_RES - 1, 200 }; break;
    default:            a = { GT_X0, GT_Y0, GT_X1, GT_Y1 }; break;
  }
  lv_obj_invalidate_area(gaugeObj, &a);
}

static void gaugeSet(int v) {
  if (v == gaugeVal) return;
  gaugeVal = v;
  gaugeInvalidateValue();
}

/* Unit label from the three-digit width (fixed, whatever the digit count): under it (CLASSIC, RING) or to its
   right on the digit baseline (SWEEP, TAPE). */
static void gaugePlaceUnit(int32_t glyphTop, int32_t boxH) {
  int32_t unitH = lv_font_get_line_height(&lv_font_montserrat_24);
  int32_t boxW = 3 * speedDigitW;
  if (cfg.gauge == GAUGE_CLASSIC) { /* under the box, right edges level */
    lv_obj_align(lblUnit, LV_ALIGN_TOP_RIGHT, speedBoxCx + boxW / 2 - LCD_H_RES, glyphTop + boxH + 3);
  } else if (cfg.gauge == GAUGE_RING) { /* under the box, centred in the ring */
    lv_obj_align(lblUnit, LV_ALIGN_TOP_MID, speedBoxCx - LCD_H_RES / 2, glyphTop + boxH + 3);
  } else {
    lv_obj_align(lblUnit, LV_ALIGN_TOP_LEFT, speedBoxCx + boxW / 2 + (cfg.gauge == GAUGE_SWEEP ? 3 : 8), glyphTop + boxH - unitH + 5); /* v1.0.14-DD43-M9N CHANGE 1 — SWEEP gap 3 (was 8) */
  }
}

/* Small drawing on a GAUGE screen tile (user data = style). */
static void gauge_preview_cb(lv_event_t *e) {
  lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
  lv_layer_t *L = lv_event_get_layer(e);
  int style = (int)(intptr_t)lv_event_get_user_data(e);
  lv_area_t c;
  lv_obj_get_coords(o, &c);
  int32_t cx = (c.x1 + c.x2) / 2, cy = (c.y1 + c.y2) / 2;
  const uint32_t col = 0xD9D9D9;
  switch (style) {
    case GAUGE_DIGITS:
      gText(L, cx, cy, "72", &lv_font_montserrat_36, col);
      break;
    case GAUGE_CLASSIC:
      gArc(L, cx, cy, 25, 2, 0.0f, 360.0f, col, LV_OPA_COVER);
      gPointer(L, cx, cy, 280.0f, 21.0f, -5.0f, 3.0f);
      gArc(L, cx, cy, 4, 4, 0.0f, 360.0f, col, LV_OPA_COVER);
      break;
    case GAUGE_SWEEP:
      gArc(L, cx, cy + 62, 80, 7, 232.0f, 308.0f, col, GAUGE_TRACK_OPA);
      gArc(L, cx, cy + 62, 80, 7, 232.0f, 272.0f, col, LV_OPA_COVER);
      gText(L, cx, cy + 12, "72", &lv_font_montserrat_22, col);
      break;
    case GAUGE_TAPE:
      gRect(L, cx - 46, cy - 24, cx + 46, cy - 15, 2, col, GAUGE_TRACK_OPA);
      gRect(L, cx - 46, cy - 24, cx + 2, cy - 15, 2, col, LV_OPA_COVER);
      for (int i = 0; i <= 6; i++) gLine(L, cx - 46 + i * 15, cy - 11, cx - 46 + i * 15, cy - 6, 2, col);
      gText(L, cx, cy + 12, "72", &lv_font_montserrat_22, col);
      break;
    case GAUGE_VINTAGE: { /* v1.0.16-DD43-M9N CHANGE 1 */
      gArc(L, cx, cy, 27, 27, 0.0f, 360.0f, GV_FACE, LV_OPA_COVER);
      gArc(L, cx, cy, 27, 2, 0.0f, 360.0f, GV_RIM, LV_OPA_COVER);
      gArc(L, cx, cy, 23, 2, 180.0f, 450.0f, GV_INK, LV_OPA_COVER);
      int32_t tx, ty;
      gPolar(cx, cy, 20.0f, 320.0f, &tx, &ty);
      gLine(L, cx, cy, tx, ty, 3, GV_NEEDLE);
      gArc(L, cx, cy, 4, 4, 0.0f, 360.0f, GV_RIM, LV_OPA_COVER);
      break;
    }
    default: /* GAUGE_RING */
      gArc(L, cx, cy + 3, 27, 5, 135.0f, 405.0f, col, GAUGE_TRACK_OPA);
      gArc(L, cx, cy + 3, 27, 5, 135.0f, 274.0f, col, LV_OPA_COVER);
      gText(L, cx, cy + 3, "72", &lv_font_montserrat_18, col);
      break;
  }
}

/* v1.0.6-DD43 CHANGE 1 — centre the number across the screen. Box width =
   digit count x widest digit, so it only changes with the digit count; the
   number is right-aligned inside the box (the last digit stays put while the
   digit count is the same).
   v1.0.9-DD43 CHANGE 1 — the box is centred alone ("mph" is above the digits,
   placed by applySpeedFont()); was number + gap + "mph" centred as a group. */
static void centreSpeed() {
  if (!speedFont) return;
  const char *txt = lv_label_get_text(lblSpeed);
  int32_t nDigits = (int32_t)strlen(txt);
  lv_point_t numSz;
  lv_text_get_size(&numSz, txt, speedFont, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  int32_t numBoxW = nDigits * speedDigitW;
  if (numBoxW < numSz.x) numBoxW = numSz.x; /* kerning can only widen it slightly — never clip */
  int32_t left = speedBoxCx - (numBoxW + 1) / 2; /* v1.0.13-DD43-M9N CHANGE 1 — box centre from the style; same result as (LCD_H_RES - numBoxW) / 2 at 240 */ /* v1.0.9-DD43 CHANGE 1 — was (LCD_H_RES - (numBoxW + SPEED_UNIT_GAP + unitSz.x)) / 2 */
  int32_t numRight = left + numBoxW;
  lv_obj_align(lblSpeed, LV_ALIGN_TOP_LEFT, numRight - numSz.x, speedLabelTop);
  alarmBracketPlace(left, numRight); /* v1.0.26-DD43-M9N CHANGE 1 — bracket follows the digit box */
}

/* v1.0.10-DD43 CHANGE 1 — Recce-mode metres layout.
   v1.0.11-DD43 CHANGE 1 — two sizes: large (RECXL_FONTS) for up to 4 digits
   and "---", small (REC_FONTS) for 5 digits; both centred on the '8' at
   SPEEDO_CENTER_Y (was top of the '8' at RECCE_DIGIT_TOP 95). */
static const lv_font_t *recFontL = NULL, *recFontS = NULL; /* large / small font of the selected family */
static int32_t recDigitWL = 0, recDigitWS = 0;             /* widest digit advance, px */
static int32_t recTopL = 0, recTopS = 0;                   /* lblRecDist y for each font */
static const lv_font_t *recFontCur = NULL;                 /* font currently set on lblRecDist */

/* v1.0.11-DD43 CHANGE 1 — label y that centres the '8' of f on
   SPEEDO_CENTER_Y, and the widest digit of f. */
static void recceMetrics(const lv_font_t *f, int32_t *top, int32_t *digitW) {
  lv_font_glyph_dsc_t g;
  int32_t boxH = 100, ofsY = 0;
  if (lv_font_get_glyph_dsc(f, &g, '8', 0)) {
    boxH = g.box_h;
    ofsY = g.ofs_y;
  }
  int32_t lineH = lv_font_get_line_height(f);
  int32_t baseLine = f->base_line;
  int32_t glyphTop = REC_CENTER_Y - boxH / 2; /* v1.0.6-DD43-M9N CHANGE 2 — was SPEEDO_CENTER_Y */
  *top = glyphTop - ((lineH - baseLine) - (ofsY + boxH));
  *digitW = 0;
  for (uint32_t c = '0'; c <= '9'; c++) {
    int32_t w = lv_font_get_glyph_width(f, c, 0);
    if (w > *digitW) *digitW = w;
  }
}

/* v1.0.10-DD43 CHANGE 1 — centre the metres like centreSpeed(): box = digit
   count x widest digit, centred, digits right-aligned in it.
   v1.0.11-DD43 CHANGE 1 — picks the font from the digit count first (5 digits
   small, otherwise large). */
static void centreRecce() {
  if (!recFontL) return;
  const char *txt = lv_label_get_text(lblRecDist);
  int32_t nDigits = (int32_t)strlen(txt);
  bool small = (nDigits >= 5);
  const lv_font_t *f = small ? recFontS : recFontL;
  int32_t digitW = small ? recDigitWS : recDigitWL;
  int32_t top = small ? recTopS : recTopL;
  if (f != recFontCur) {
    lv_obj_set_style_text_font(lblRecDist, f, 0);
    recFontCur = f;
  }
  lv_point_t numSz;
  lv_text_get_size(&numSz, txt, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  int32_t numBoxW = nDigits * digitW;
  if (numBoxW < numSz.x) numBoxW = numSz.x;
  int32_t left = (LCD_H_RES - numBoxW) / 2;
  int32_t numRight = left + numBoxW;
  lv_obj_align(lblRecDist, LV_ALIGN_TOP_LEFT, numRight - numSz.x, top);
}

/* v1.0.10-DD43 CHANGE 1 — fonts and vertical position for the selected family.
   v1.0.11-DD43 CHANGE 1 — large + small font; the "m" is gone. */
static void applyRecceFont() {
  recFontL = RECXL_FONTS[cfg.font];
  recFontS = REC_FONTS[cfg.font];
  recceMetrics(recFontL, &recTopL, &recDigitWL);
  recceMetrics(recFontS, &recTopS, &recDigitWS);
  recFontCur = NULL; /* set the font again in centreRecce() */
  centreRecce();
}

static void applySpeedFont() {
  bool speedo = (cfg.mode == MODE_SPEEDO);                                      /* v1.0.5-DD43 CHANGE 1 */
  const lv_font_t *f = speedo ? SPEED_FONTS_XL[cfg.font] : SPEED_FONTS[cfg.font]; /* v1.0.5-DD43 CHANGE 1 — was SPEED_FONTS[cfg.font] */
  int32_t centerY = speedo ? SPEEDO_CENTER_Y : SPEED_CENTER_Y;                  /* v1.0.5-DD43 CHANGE 1 */
  /* v1.0.13-DD43-M9N CHANGE 1 — a gauge uses its own digit font and digit position */
  bool gauge = gaugeOn();
  speedBoxCx = LCD_H_RES / 2;
  if (gauge) {
    f = (cfg.gauge == GAUGE_RING) ? GAUGE_FONTS_S[cfg.font] : GAUGE_FONTS[cfg.font];
    centerY = GAUGE_DIGIT_CY[cfg.gauge];
    speedBoxCx = GAUGE_DIGIT_CX[cfg.gauge];
  }
  lv_obj_set_style_text_font(lblSpeed, f, 0);
  lv_font_glyph_dsc_t g;
  int32_t boxH = 100, ofsY = 0;
  if (lv_font_get_glyph_dsc(f, &g, '8', 0)) {
    boxH = g.box_h;
    ofsY = g.ofs_y;
  }
  int32_t lineH = lv_font_get_line_height(f);
  int32_t baseLine = f->base_line;
  int32_t glyphTop = centerY - boxH / 2; /* v1.0.5-DD43 CHANGE 1 — was SPEED_CENTER_Y */
  int32_t labelTop = glyphTop - ((lineH - baseLine) - (ofsY + boxH));
  speedGlyphTop = glyphTop;          /* v1.0.26-DD43-M9N CHANGE 1 */
  speedGlyphBot = glyphTop + boxH;   /* v1.0.26-DD43-M9N CHANGE 1 */
  speedLabelTop = labelTop; /* v1.0.6-DD43 CHANGE 1 — x set by centreSpeed(); was lv_obj_align(lblSpeed, LV_ALIGN_TOP_RIGHT, -(LCD_H_RES - rightX), labelTop) */
  /* v1.0.9-DD43 CHANGE 1 — "mph" centred across the screen, above the digits:
     its label box (bottom = bottom of the 'p' descender) ends SPEED_UNIT_GAP
     above the top of the '8'. Was: on the digit baseline, right of the digits
     (unitTop = glyphBottom - unitH + 4, x from centreSpeed()). */
  int32_t unitH = lv_font_get_line_height(&lv_font_montserrat_24);
  unitTop = glyphTop - SPEED_UNIT_GAP - unitH;
  if (!gauge) lv_obj_align(lblUnit, LV_ALIGN_TOP_MID, 0, unitTop); /* v1.0.13-DD43-M9N CHANGE 1 — with a gauge: gaugePlaceUnit() below */
  /* v1.0.6-DD43 CHANGE 1 — widest digit of this font, then centre. */
  speedFont = f;
  speedDigitW = 0;
  for (uint32_t c = '0'; c <= '9'; c++) {
    int32_t w = lv_font_get_glyph_width(f, c, 0);
    if (w > speedDigitW) speedDigitW = w;
  }
  centreSpeed();
  if (gauge) gaugePlaceUnit(glyphTop, boxH); /* v1.0.13-DD43-M9N CHANGE 1 */
  applyRecceFont(); /* v1.0.10-DD43 CHANGE 1 — Recce metres follow the font family */
  if (lblFontName) lv_label_set_text(lblFontName, FONT_NAMES[cfg.font]); /* v1.0.20-DD43-M9N CHANGE 1 — only while DISPLAY is built */ /* v1.0.11-DD43-M9N CHANGE 1 — FONT tile (was lblFnVal) */
}

/* v1.0.8-DD43 CHANGE 1 — current colour band: 0 normal, 1 warning, 2 alarm.
   Written only by bandColour() (100 ms UI tick) and refreshSpeedSettings(). */
static int8_t bandState = 0;

/* v1.0.8-DD43 CHANGE 1 — band with 1 mph hysteresis: up immediately at the
   threshold, down only when the shown speed is more than BAND_HYST_MPH below
   the current band's threshold. Call once per UI tick. */
static uint32_t bandColour(int spd) {
  const Theme &t = THEMES[cfg.theme];
  if (cfg.mode == MODE_SPEEDO) { bandState = 0; return t.fg; } /* v1.0.11-DD43 CHANGE 1 — Speedo only again: Recce speed uses the bands (v1.0.10-DD43 was != MODE_LIMIT); v1.0.5-DD43 CHANGE 1 — Speedo: no colour bands; v1.0.8-DD43 CHANGE 1 — band reset */
  if (cfg.limit == 0) { bandState = 0; return t.fg; }          /* v1.0.8-DD43 CHANGE 1 — band reset (was return t.fg) */
  int lower = (int)lowerWarn();
  int upper = (int)upperWarn();
  int8_t up = (spd >= upper) ? 2 : ((spd >= lower) ? 1 : 0);                                  /* rising thresholds (v1.0.7 rule) */
  int8_t down = (spd >= upper - BAND_HYST_MPH) ? 2 : ((spd >= lower - BAND_HYST_MPH) ? 1 : 0); /* falling thresholds */
  if (up > bandState) bandState = up;
  else if (down < bandState) bandState = down;
  if (bandState == 2) return COL_ALARM_RED;
  if (bandState == 1) return warnColour(); /* v1.0.7-DD43 CHANGE 2 — was COL_WARN_YELLOW */
  return t.fg;
}

/* v1.0.31-DD43-M9N CHANGE 3 — audible tiers. Deliberately NOT bandState: the visual WARN band
   begins BELOW the limit (limit - warnBelow%, an approach warning) and stays silent — eyes get
   the early warning, the buzzer only speaks once actually over. Sounds: crossing cfg.limit =
   chime, upperWarn() = double blip, upperWarn() x 1.05 (dynamic, as on the plan) = escalated.
   Same rise-at-threshold / fall-BAND_HYST_MPH-below pattern as bandColour(), so sound and
   colour can never flutter against each other. spd is the same number bandColour() sees — the
   link value as sent, so the limit is in the displayed unit, exactly as for the colours.
   buzSpdNow is -1 while the link is stale: stale data never beeps. */
/* v1.1.4-43-M9N CHANGE 2 — KINKON screen preview. A millis() deadline; 0 = not sounding.
   Only ever touched from loop(): the touch callback runs inside lv_timer_handler() and
   audibleTick() is called from loop() too, so this is single-threaded and needs neither
   volatile nor a critical section. KK_PREVIEW_MS covers SEQ_KINKON's two notes (340 + 340 ms)
   and lands 20 ms into the 660 ms rest, so the second note finishes cleanly and the rest of
   the loop is never heard. */
#define KK_PREVIEW_MS 700u
static uint32_t kkPreviewUntil = 0;

static int buzSpdNow = -1;
static uint8_t buzLevelState = 0; /* speed-tier latch, 0..3 — tiers only */
static uint8_t buzAsked = 0;      /* v1.1.2-43-M9N CHANGE 1 — level last handed to the buzzer */
static void audibleTick(void) {
  int spd = buzSpdNow;
  uint8_t want = 0; /* v1.1.2-43-M9N CHANGE 1 — what the buzzer should be playing this tick */

  if (cfg.audible && spd >= 0) {
    if (cfg.limit != 0 && cfg.mode != MODE_SPEEDO) {
      int lim = (int)cfg.limit;
      int alarm = (int)upperWarn();
      int esc = (alarm * 21 + 10) / 20; /* alarm x 1.05, nearest */
      if (esc <= alarm) esc = alarm + 1; /* always a distinct tier, even at tiny limits */
      uint8_t up = (spd >= esc) ? 3 : (spd >= alarm) ? 2 : (spd >= lim) ? 1 : 0;
      uint8_t down = (spd >= esc - BAND_HYST_MPH) ? 3 : (spd >= alarm - BAND_HYST_MPH) ? 2 : (spd >= lim - BAND_HYST_MPH) ? 1 : 0;
      if (up > buzLevelState) buzLevelState = up;
      else if (down < buzLevelState) buzLevelState = down;
      want = buzLevelState;
    } else {
      buzLevelState = 0; /* tiers do not apply here (no limit, or Speedo): drop the latch */
    }
    /* v1.1.2-43-M9N CHANGE 1 — the chime may speak only into silence. Every speed tier outranks it,
       so it can never delay or mask a real alarm; and it is gated on cfg.audible with everything
       else, because one master mute with no exceptions is the only kind anyone can reason about.
       buzLevelState is NOT used to carry it: that variable is the tiers' up/down hysteresis latch
       and writing a chime level into it would corrupt the latch and could leave a real alarm a
       tier low. */
    if (want == 0 && cfg.kinkon && kinkonRinging()) want = BUZ_KINKON;
  } else {
    buzLevelState = 0;
  }

  /* v1.1.4-43-M9N CHANGE 2 — one kin-kon strike, asked for by a tap on the drawing on KINKON.
     Resolved HERE and not by poking the buzzer from the touch callback, because audibleTick()
     owns the buzzer exclusively: a direct buzzerSetLevel() either sets buzAsked and is stopped
     on the very next tick by the guarded stop below, or does not and is never stopped at all,
     since buzzerUpdate() wraps with modulo and has no end condition — it would loop forever.
     Placed after the tiers and tested on want, so a real alarm outranks it and cuts it off
     mid-note, exactly as it outranks the chime itself. Gated on cfg.audible so the master mute
     keeps having no exceptions. Deliberately NOT gated on spd >= 0 or on cfg.kinkon: a unit on
     the bench has no link, and the whole point is to audition the sound before deciding whether
     to switch it on. */
  if (kkPreviewUntil) {
    if (!cfg.audible || want) kkPreviewUntil = 0;                            /* muted, or a tier took it */
    else if ((int32_t)(millis() - kkPreviewUntil) >= 0) kkPreviewUntil = 0;  /* the strike is done */
    else want = BUZ_KINKON;
  }

  if (want) { buzAsked = want; buzzerSetLevel(want); return; }
  /* v1.0.32-DD43-M9N CHANGE 1 — silence only when there is something to silence. This is the normal
     state (under the limit, link stale, AUDIBLE off), and audibleTick() runs every loop pass, so an
     unguarded buzzerStop() was an ledcWriteTone(pin, 0) register write about 200 times a second to
     no effect. buzAsked is the sketch's record of the level last asked for, so anything that
     silences the buzzer behind its back (confirm_limits_cb on AUDIBLE OFF) leaves it non-zero and
     the first tick after that still stops and clears it. v1.1.2-43-M9N CHANGE 1 — this record moved
     out of buzLevelState, which now carries only the tier latch. */
  if (buzAsked) { buzAsked = 0; buzzerStop(); }
}

/* v1.0.10-DD43 CHANGE 1 — true while $ASPD lines are arriving. */
static bool linkOkNow() {
  return linkEverSeen && (millis() - lastLinkMs <= LINK_TIMEOUT_MS);
}

/* v1.1.2-43-M9N CHANGE 1 — the kin-kon trigger. True for as long as the chime should be sounding.

   The threshold is PHYSICAL — 100.0 km/h, which is 62.14 mph — so it converts for itself from the
   raw link speed. It must NOT use buzSpdNow: that is the speed as displayed and follows the unit
   letter the 3.5" sends, so on a standard mph pair the chime would fire at 100 mph.

   Rising at 100.0 and falling at 99.0 is a deliberate 1 km/h gap. Without it, GPS speed hovering
   either side of exactly 100 would set and clear this several times a second, and because
   buzzerSetLevel() restarts a pattern on every change you would hear a stutter of clipped "kin"
   instead of a chime. There is no separate arming step: the flag IS the arming. */
static bool kinkonRinging(void) {
  static bool on = false;
  if (!linkOkNow() || !linkFix) { on = false; return false; } /* no trustworthy speed: silent */
  float kmh = linkUnitK ? linkMph : linkMph * 1.609344f;
  if (on) { if (kmh < 99.0f) on = false; }
  else    { if (kmh >= 100.0f) on = true; }
  return on;
}

static void setShown(lv_obj_t *o, bool shown) {
  if (shown) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

/* v1.0.10-DD43 CHANGE 1 — speed-screen readouts for the link state and mode:
   NO SIGNAL without link; speed + "mph" in Limit / Speedo; metres + small
   speed in Recce (v1.0.11-DD43 CHANGE 1 — "m" removed). */
static void showReadouts(bool linkOk) {
  bool recce = (cfg.mode == MODE_RECCE);
  setShown(lblNoSignal, !linkOk);
  setShown(pillGps, true); /* v1.0.22-DD43-M9N CHANGE 1 — always shown (was linkOk); grey GPS without link */
  if (!linkOk) {
    lv_obj_set_style_bg_color(pillGps, lv_color_hex(COL_GPS_NOLINK), 0);
    lv_label_set_text(lblGps, "GPS");
  }
  bool inDial = (cfg.mode == MODE_SPEEDO && cfg.gauge == GAUGE_VINTAGE); /* v1.0.16-DD43-M9N CHANGE 1 — VINTAGE draws the speed and unit inside the dial */
  setShown(lblSpeed, linkOk && !recce && !inDial);
  setShown(lblUnit, linkOk && !recce && !inDial);
  if (gaugeObj) { /* v1.0.13-DD43-M9N CHANGE 1 — gauge behind the digits, Speedo with a gauge style only */
    setShown(gaugeObj, linkOk && gaugeOn());
    lv_obj_invalidate(gaugeObj);
  }
  setShown(lblRecDist, linkOk && recce);
#ifdef ALTURA_RICHO
  setShown(lblRecSpd, false);            /* v1.0.6-DD43-M9N CHANGE 2 — replaced by the angle / radius row */
  setShown(lblRicAng, linkOk && recce);
  setShown(lblRicRad, linkOk && recce);
#else
  setShown(lblRecSpd, linkOk && recce);
#endif
}

/* Static parts of the speed screen that depend on settings. */
static void refreshSpeedSettings() {
  lv_label_set_text_fmt(lblLimVal, "%u", (unsigned)cfg.limit);
  if (cfg.limit == 0) {
    lv_label_set_text(lblWarnBelow, "LIMIT OFF"); /* v1.0.10-DD43-M9N CHANGE 1 — was "Limit off" */
    lv_obj_add_flag(lblWarnAbove, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_label_set_text_fmt(lblWarnBelow, "WARN %u", (unsigned)lowerWarn());  /* v1.0.10-DD43-M9N CHANGE 1 — was "Below %u" */
    lv_label_set_text_fmt(lblWarnAbove, "ALARM %u", (unsigned)upperWarn()); /* v1.0.10-DD43-M9N CHANGE 1 — was "Above %u" */
    lv_obj_clear_flag(lblWarnAbove, LV_OBJ_FLAG_HIDDEN);
  }
  if (cfg.showWarn && cfg.mode == MODE_LIMIT) { /* v1.0.5-DD43 CHANGE 1 — Speedo hides the warning values; was if (cfg.showWarn) */
    lv_obj_clear_flag(lblWarnBelow, LV_OBJ_FLAG_HIDDEN);
    if (cfg.limit != 0) lv_obj_clear_flag(lblWarnAbove, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(lblWarnBelow, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(lblWarnAbove, LV_OBJ_FLAG_HIDDEN);
  }
  /* Warning values: yellow and red as on the RaliTripp-S screen. */
  lv_obj_set_style_text_color(lblWarnBelow, lv_color_hex(cfg.limit ? warnColour() : THEMES[cfg.theme].fg), 0); /* v1.0.7-DD43 CHANGE 2 — was COL_WARN_YELLOW */
  lv_obj_set_style_text_color(lblWarnAbove, lv_color_hex(COL_ALARM_RED), 0);
  /* v1.0.5-DD43 CHANGE 1 — Speedo hides the limit controls.
     v1.0.5-DD43 CHANGE 2 — replaces the lblMode ("Speed") show / hide. */
  lv_obj_t *limitCtl[] = { lblLimitTxt, btnLimDn, lblLimVal, btnLimUp };
  for (lv_obj_t *o : limitCtl) {
    if (cfg.mode != MODE_LIMIT) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); /* v1.0.10-DD43 CHANGE 1 — Speedo and Recce (was == MODE_SPEEDO) */
    else lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
  }
  cacheSpeedCol = 0xFFFFFFFF; /* band edges may have moved — recolour on next tick */
  bandState = 0;              /* v1.0.8-DD43 CHANGE 1 — re-evaluate the band from the next speed */
  showReadouts(linkOkNow());  /* v1.0.10-DD43 CHANGE 1 — readouts follow the mode */
  cacheRecDist = -2;          /* v1.0.10-DD43 CHANGE 1 — redraw the Recce readouts */
  cacheRecSpd = -1;
  cacheRecCol = 0xFFFFFFFF;
}

static void setToggle(lv_obj_t *btn, bool selected) {
  const Theme &t = THEMES[cfg.theme];
  lv_obj_set_style_bg_color(btn, lv_color_hex(selected ? t.tile : t.bg), 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(btn, selected ? 0 : 2, 0);
  lv_obj_set_style_border_color(btn, lv_color_hex(t.btn), 0);
  lv_obj_t *lbl = lv_obj_get_child(btn, 0);
  uint32_t txt = selected ? (isLight(t.tile) ? 0x101010 : 0xF0F0F0) : t.fg;
  lv_obj_set_style_text_color(lbl, lv_color_hex(txt), 0);
}

/* v1.0.11-DD43-M9N CHANGE 1 — dim and switch off a widget that does not apply (Recce rows outside Recce). */
static void setDim(lv_obj_t *o, bool dim, bool isBtn) {
  lv_opa_t op = dim ? LV_OPA_30 : LV_OPA_COVER;
  if (isBtn) {
    lv_obj_set_style_bg_opa(o, op, 0);
    lv_obj_set_style_border_opa(o, op, 0);
    lv_obj_set_style_text_opa(lv_obj_get_child(o, 0), op, 0);
    if (dim) lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
  } else {
    lv_obj_set_style_text_opa(o, op, 0);
  }
}

/* v1.0.11-DD43-M9N CHANGE 1 — CONFIRM is green while the screen holds unsaved changes (3.5" updateConfirmBtnDirty). */
static void updateConfirmBtnDirty(lv_obj_t *btn, bool isDirty) {
  if (!btn) return;
  uint32_t col = isDirty ? COL_CONFIRM_DIRTY : THEMES[cfg.theme].btn;
  lv_obj_set_style_bg_color(btn, lv_color_hex(col), 0);
  /* v1.0.18-DD43-M9N BUG FIX 1 — label dark on the green, COL_TEXT_ON_BTN otherwise (was always COL_TEXT_ON_BTN). */
  lv_obj_t *lbl = lv_obj_get_child(btn, 0);
  if (lbl) lv_obj_set_style_text_color(lbl, lv_color_hex(isDirty ? 0x101010 : COL_TEXT_ON_BTN), 0);
}

/* v1.0.11-DD43-M9N CHANGE 1 — highlight one row of a THEME / FONT list (3.5" picker_highlight_row). */
static void picker_highlight_row(lv_obj_t *list, uint8_t selectedIdx) {
  uint32_t rowBg = THEMES[cfg.theme].bg;
  uint32_t rowFg = THEMES[cfg.theme].fg; /* v1.0.18-DD43-M9N BUG FIX 2 */
  uint32_t childCount = lv_obj_get_child_count(list);
  for (uint32_t ci = 0; ci < childCount; ci++) {
    lv_obj_t *child = lv_obj_get_child(list, (int32_t)ci);
    bool sel = (ci == (uint32_t)selectedIdx);
    if (list == themeList) {
      /* v1.0.24-DD43-M9N CHANGE 1 — THEME tile keeps its own colours; border in the current text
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
    /* v1.0.18-DD43-M9N BUG FIX 2 — selected inverted: background = text colour, text =
       background colour. v1.0.24-DD43-M9N CHANGE 1 — FONT tile: border in the text colour; both
       labels (sample and name) recoloured (was the row's one label). */
    lv_obj_set_style_bg_color(child, lv_color_hex(sel ? rowFg : rowBg), 0);
    lv_obj_set_style_border_color(child, lv_color_hex(rowFg), 0);
    uint32_t kids = lv_obj_get_child_count(child);
    for (uint32_t k = 0; k < kids; k++) lv_obj_set_style_text_color(lv_obj_get_child(child, (int32_t)k), lv_color_hex(sel ? rowBg : rowFg), 0);
  }
}

/* v1.0.24-DD43-M9N CHANGE 1 — page bar at the bottom of THEME: < n / N >, as on the 3.5".
   The arrow at an end is dimmed (40 % background and text). */
#define PAGER_Y (LCD_V_RES - 46) /* 226 */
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
#define THEME_PAGES ((uint8_t)((NUM_THEMES + 8) / 9)) /* 9 tiles a page */
/* Show page p of THEME: the tiles are themeList's only children, in theme order. */
static void themeShowPage(uint8_t p) {
  if (p >= THEME_PAGES) p = (uint8_t)(THEME_PAGES - 1);
  themePg = p;
  uint32_t n = lv_obj_get_child_count(themeList);
  for (uint32_t ci = 0; ci < n; ci++) {
    lv_obj_t *c = lv_obj_get_child(themeList, (int32_t)ci);
    if (ci / 9 == p) lv_obj_clear_flag(c, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(c, LV_OBJ_FLAG_HIDDEN);
  }
  pagerSet(btnThemePrev, btnThemeNext, lblThemePage, p, THEME_PAGES);
}

static bool limitsDirty() {
  return pend.warnBelow != cfg.warnBelow || pend.warnAbove != cfg.warnAbove || pend.showWarn != cfg.showWarn || pend.audible != cfg.audible; /* v1.0.31-DD43-M9N CHANGE 2 */
}

static bool chimeDirty() { return pend.kinkon != cfg.kinkon; } /* v1.1.2-43-M9N CHANGE 1 */

static bool modeDirty() {
  return pend.mode != cfg.mode || pend.recUnit != cfg.recUnit || pend.recRound != cfg.recRound || pend.recOnePress != cfg.recOnePress; /* v1.0.31-DD43-M9N CHANGE 1 */
}

/* v1.0.11-DD43-M9N CHANGE 1 — menu widgets from cfg (tiles) and pend (LIMITS / MODE screens). */
static void refreshOptions() {
  if (cfg.limit) lv_label_set_text_fmt(lblLimRoundel, "%u", (unsigned)cfg.limit);
  else lv_label_set_text(lblLimRoundel, "--");
  if (scr_limits) { /* v1.0.20-DD43-M9N CHANGE 1 — only while this screen is built */
    lv_label_set_text_fmt(lblWbVal, "%u%%", (unsigned)pend.warnBelow);
    lv_label_set_text_fmt(lblWaVal, "%u%%", (unsigned)pend.warnAbove);
    setToggle(btnShowYes, pend.showWarn);
    setToggle(btnShowNo, !pend.showWarn);
    setToggle(btnAudOn, pend.audible);   /* v1.0.31-DD43-M9N CHANGE 2 */
    setToggle(btnAudOff, !pend.audible);
    updateConfirmBtnDirty(btnLimitsConfirm, limitsDirty());
  }
  if (scr_chime) { /* v1.1.2-43-M9N CHANGE 1 — only while the hidden screen is built */
    setToggle(btnKkOn, pend.kinkon);
    setToggle(btnKkOff, !pend.kinkon);
    updateConfirmBtnDirty(btnChimeConfirm, chimeDirty());
  }
  if (scr_mode) { /* v1.0.20-DD43-M9N CHANGE 1 — only while this screen is built */
    setToggle(btnModeLimit, pend.mode == MODE_LIMIT);
    setToggle(btnModeSpeedo, pend.mode == MODE_SPEEDO);
    setToggle(btnModeRecce, pend.mode == MODE_RECCE);
    setToggle(btnRecYd, pend.recUnit == REC_UNIT_YD);
    setToggle(btnRecM, pend.recUnit == REC_UNIT_M);
    setToggle(btnRoundYes, pend.recRound);
    setToggle(btnRoundNo, !pend.recRound);
    setToggle(btnOneP, pend.recOnePress);  /* v1.0.31-DD43-M9N CHANGE 1 */
    setToggle(btnTwoP, !pend.recOnePress);
    bool dim = (pend.mode != MODE_RECCE);
    setDim(lblRecUnitTxt, dim, false);
    setDim(btnRecYd, dim, true);
    setDim(lblClearTxt, dim, false); /* v1.0.31-DD43-M9N CHANGE 1 — CLEAR BTN row follows the Recce dim group */
    setDim(btnOneP, dim, true);
    setDim(btnTwoP, dim, true);
    setDim(btnRecM, dim, true);
    setDim(lblRoundTxt, dim, false);
    setDim(btnRoundYes, dim, true);
    setDim(btnRoundNo, dim, true);
    updateConfirmBtnDirty(btnModeConfirm, modeDirty());
  }
  if (scr_gauge) { /* v1.0.20-DD43-M9N CHANGE 1 — only while this screen is built */
    for (uint8_t i = 0; i < NUM_GAUGES; i++) { /* v1.0.13-DD43-M9N CHANGE 1 — GAUGE screen: outline the chosen style */
      lv_obj_set_style_border_width(gaugeTile[i], (i == pend.gauge) ? 4 : 0, 0);
    }
    updateConfirmBtnDirty(btnGaugeConfirm, pend.gauge != cfg.gauge);
  }
  if (scr_display) { /* v1.0.20-DD43-M9N CHANGE 1 — only while this screen is built */
    lv_label_set_text_fmt(lblBrightPct, "LVL\n%u%%", (unsigned)cfg.bright);
    lv_label_set_text(lblThemeName, THEME_NAMES[cfg.theme]);
    lv_label_set_text(lblFontName, FONT_NAMES[cfg.font]);
  }
}

static void styleBtn(lv_obj_t *btn, uint32_t col) {
  lv_obj_set_style_bg_color(btn, lv_color_hex(col), 0);
  lv_obj_set_style_bg_color(btn, lv_color_hex(darken(col, 20)), LV_STATE_PRESSED);
}

/* v1.0.20-DD43-M9N CHANGE 1 — recolour the flagged buttons, tiles and dividers of one screen. */
static void themeTree(lv_obj_t *o, const Theme &t) {
  uint32_t n = lv_obj_get_child_count(o);
  for (uint32_t i = 0; i < n; i++) {
    lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
    if (lv_obj_has_flag(c, MENU_FLAG_BTN)) styleBtn(c, t.btn);
    else if (lv_obj_has_flag(c, MENU_FLAG_TILE)) styleBtn(c, t.tile);
    else if (lv_obj_has_flag(c, MENU_FLAG_DIV)) lv_obj_set_style_bg_color(c, lv_color_hex(t.fg), 0);
    else themeTree(c, t);
  }
}

static void applyTheme() {
  const Theme &t = THEMES[cfg.theme];
  /* v1.0.11-DD43-M9N CHANGE 1 — speed screen + every menu screen (was scr_speed, scr_opt, scr_disp, scr_recunit) */
  lv_obj_set_style_bg_color(scr_speed, lv_color_hex(t.bg), 0);
  lv_obj_set_style_text_color(scr_speed, lv_color_hex(t.fg), 0); /* inherited by plain labels */
  lv_obj_t *menuScrs[] = { scr_menu, scr_limits, scr_mode, scr_display, scr_theme, scr_font, scr_link, scr_freset, scr_gauge, scr_power, scr_usage, scr_chime, scr_batsvc, scr_svccode /* v1.2.0-43-M9N CHANGE 1 */ }; /* v1.1.0-43-M9N CHANGE 2 / 6 — + scr_power, scr_usage */
  for (lv_obj_t *ms : menuScrs) { /* v1.0.20-DD43-M9N CHANGE 1 — the screens that are built now (was menuScr[] / menuDiv[]) */
    if (!ms) continue;
    lv_obj_set_style_bg_color(ms, lv_color_hex(t.bg), 0);
    lv_obj_set_style_text_color(ms, lv_color_hex(t.fg), 0);
    themeTree(ms, t); /* buttons, tiles, divider (was the menuBtn[] / menuTile[] loops below) */
  }
  lv_obj_t *btns[] = { btnMenu, btnLimDn, btnLimUp };
  for (lv_obj_t *b : btns) styleBtn(b, t.btn);
  /* v1.0.11-DD43-M9N CHANGE 1 — THEME / FONT lists: background, row text, swatch outlines */
  lv_obj_t *lists[] = { themeList, fontList };
  for (lv_obj_t *l : lists) {
    if (!l) continue; /* v1.0.20-DD43-M9N CHANGE 1 — list not built */
    lv_obj_set_style_bg_color(l, lv_color_hex(t.bg), 0);
    /* v1.0.24-DD43-M9N CHANGE 1 — tile colours come from picker_highlight_row() below (was the scrollbar
       colour and the row text / swatch outline loop) */
  }
  if (themeList) picker_highlight_row(themeList, cfg.theme);
  if (fontList) picker_highlight_row(fontList, cfg.font);
  if (frPopPanel) lv_obj_set_style_bg_color(frPopPanel, lv_color_hex(t.bg), 0); /* v1.0.12-DD43-M9N CHANGE 1 — RESET / REBOOT pop-up */
  if (frPopPanel) lv_obj_set_style_border_color(frPopPanel, lv_color_hex(t.fg), 0);
  if (frPopCancel) styleBtn(frPopCancel, t.btn); /* v1.1.0-43-M9N CHANGE 2 — the pop-up is on lv_layer_top() now, outside every screen themeTree() walks */
  if (frPopPanel) lv_obj_set_style_text_color(frPopPanel, lv_color_hex(t.fg), 0); /* v1.1.0-43-M9N CHANGE 2 — its labels inherit from the panel now, not from a screen */
  if (lblWbTxt) lv_obj_set_style_text_color(lblWbTxt, lv_color_hex(warnColour()), 0); /* v1.0.7-DD43 CHANGE 2 — was COL_WARN_YELLOW */
  if (lblWaTxt) lv_obj_set_style_text_color(lblWaTxt, lv_color_hex(COL_ALARM_RED), 0);
  lv_obj_set_style_text_color(lblNoSignal, lv_color_hex(t.fg), 0);
  svcRefresh(); /* v1.2.0-43-M9N CHANGE 1 — only does anything while the keypad exists */
  refreshOptions();
  cacheSpeedCol = 0xFFFFFFFF;
}

/* v1.0.0-DD43-M9N CHANGE 1 — speed readout dead band (display only).
   The shown whole-mph value changes only when mph is more than
   0.5 + SPEED_DEADBAND_MPH from it; 0 is shown at once in both directions. */
#define SPEED_DEADBAND_MPH 0.3f
static int speedDeadband(float mph) {
  static int shown = -1;
  int r = (int)(mph + 0.5f);
  if (shown < 0 || r == 0 || shown == 0) {
    shown = r;
  } else if (mph >= (float)shown + 0.5f + SPEED_DEADBAND_MPH ||
             mph <= (float)shown - 0.5f - SPEED_DEADBAND_MPH) {
    shown = r;
  }
  return shown;
}

/* UI tick (v1.0.0-DD43-M9N CHANGE 2 — 40 ms, was 100 ms) — speed, colour band, NO SIGNAL, GPS pill. */
static void ui_update(lv_timer_t *timer) {
  (void)timer;
  bool linkOk = linkOkNow(); /* v1.0.10-DD43 CHANGE 1 — same test, shared helper */
  if (!linkOk) buzSpdNow = -1; /* v1.0.31-DD43-M9N CHANGE 3 — stale link: the buzzer falls silent */
  if ((int8_t)linkOk != cacheLinkOk) {
    cacheLinkOk = linkOk;
    showReadouts(linkOk); /* v1.0.10-DD43 CHANGE 1 — was the per-widget show / hide (now also the Recce readouts) */
    if (linkOk) cacheFix = -1;
  }
  { /* v1.0.26-DD43-M9N CHANGE 1 — alarm bracket on / off (band from the previous tick) */
    bool w = linkOk && cfg.mode == MODE_LIMIT && bandState == 2;
    if (w != brkWanted) {
      brkWanted = w;
      alarmBracketShow(w);
      if (brkTimer) lv_timer_reset(brkTimer);
    }
  }
  if (linkOk) {
#ifdef ALTURA_RICHO
    /* v1.0.8-DD43-M9N CHANGE 1 — always km/h: a K speed as sent, an M / unmarked speed converted (was always x 1.609344) */
    int spd = speedDeadband(linkFix ? (linkUnitK ? linkMph : linkMph * 1.609344f) : 0.0f); /* v1.0.6-DD43-M9N CHANGE 2 — km/h */
#else
    int spd = speedDeadband(linkFix ? linkMph : 0.0f); /* v1.0.0-DD43-M9N CHANGE 1 — was linkFix ? (int)(linkMph + 0.5f) : 0 */
    if ((int8_t)linkUnitK != cacheUnitK) { /* v1.0.8-DD43-M9N CHANGE 1 — unit label follows the $ASPD letter */
      cacheUnitK = (int8_t)linkUnitK;
      lv_label_set_text(lblUnit, linkUnitK ? "km/h" : "mph");
      if (gaugeObj) lv_obj_invalidate(gaugeObj); /* v1.0.13-DD43-M9N CHANGE 1 — the gauge scale follows the unit */
    }
#endif
    buzSpdNow = spd; /* v1.0.31-DD43-M9N CHANGE 3 — the same value the colour bands get */
    if (spd != cacheSpeed) {
      cacheSpeed = spd;
      lv_label_set_text_fmt(lblSpeed, "%d", spd);
      centreSpeed(); /* v1.0.6-DD43 CHANGE 1 — re-centre (moves only when the digit count changes) */
      gaugeSet(spd); /* v1.0.13-DD43-M9N CHANGE 1 */
    }
    uint32_t col = bandColour(spd);
    /* v1.0.26-DD43-M9N CHANGE 1 — alarm band: digits stay solid red; the bracket flashes instead (was a red / theme-colour blink, v1.0.7-DD43-M9N CHANGE 1) */
    if (col != cacheSpeedCol) {
      cacheSpeedCol = col;
      lv_obj_set_style_text_color(lblSpeed, lv_color_hex(col), 0);
      lv_obj_set_style_text_color(lblUnit, lv_color_hex(col), 0);
      lv_obj_set_style_text_color(lblRecSpd, lv_color_hex(col), 0); /* v1.0.11-DD43 CHANGE 1 — Recce speed: Limit-mode colours */
    }
    if ((int8_t)linkFix != cacheFix) {
      cacheFix = linkFix;
      lv_obj_set_style_bg_color(pillGps, lv_color_hex(linkFix ? COL_GPS_OK : COL_GPS_NO), 0);
      lv_label_set_text(lblGps, linkFix ? "GPS" : "NO GPS");
    }
    /* v1.0.10-DD43 CHANGE 1 — Recce readouts: small speed, metres RECCE10 style
       (nearest 10 m, wraps at 100 km); while counting "---" without $ADST for
       1 s; green while not counting.
       v1.0.11-DD43 CHANGE 1 — speed is the number only; centreRecce() picks
       the metres font size. */
    if (cfg.mode == MODE_RECCE) {
      if (spd != cacheRecSpd) {
        cacheRecSpd = spd;
        lv_label_set_text_fmt(lblRecSpd, "%d", spd); /* v1.0.11-DD43 CHANGE 1 — was "%d mph" */
      }
      int32_t rd = -1;
      if (recState != REC_COUNTING || (distEverSeen && (millis() - lastDistMs <= LINK_TIMEOUT_MS))) {
        /* v1.0.11-DD43-M9N CHANGE 1 — unit and rounding from the MODE screen (was: nearest 10,
           RICHO build as received). Yards = metres x 1.0936133. */
        double d = (double)recceMetres();
        if (cfg.recUnit == REC_UNIT_YD) d *= 1.0936133;
        if (cfg.recRound) rd = (int32_t)(((uint32_t)(d + 5.0) / 10u * 10u) % 100000u); /* nearest 10 */
        else rd = (int32_t)((uint32_t)(d + 0.5) % 100000u);                          /* nearest 1 */
      }
      uint32_t rcol = recceColour();
      if (rcol != cacheRecCol) {
        cacheRecCol = rcol;
        lv_obj_set_style_text_color(lblRecDist, lv_color_hex(rcol), 0);
      }
      if (rd != cacheRecDist) {
        cacheRecDist = rd;
        if (rd < 0) lv_label_set_text(lblRecDist, "---");
        else lv_label_set_text_fmt(lblRecDist, "%ld", (long)rd);
        centreRecce();
      }
#ifdef ALTURA_RICHO
      /* v1.0.6-DD43-M9N CHANGE 2 — angle turned and average radius since the press. */
      int32_t angShow = -1000;
      if (recState == REC_COUNTING && !recStartPending && ricHdgSeen) angShow = (int32_t)lround(ricAngSum);
      int32_t radShow = -1;
      if (angShow != -1000 && fabs(ricAngSum) >= 10.0) {
        double r = (double)recceMetres() / (fabs(ricAngSum) * M_PI / 180.0);
        radShow = (r > 999.0) ? 1000 : (int32_t)lround(r);
      }
      uint32_t rcCol = (angShow == -1000) ? (isLight(THEMES[cfg.theme].bg) ? COL_REC_IDLE_LIGHT : COL_REC_IDLE_DARK) : THEMES[cfg.theme].fg;
      if (rcCol != cacheRicCol) {
        cacheRicCol = rcCol;
        lv_obj_set_style_text_color(lblRicAng, lv_color_hex(rcCol), 0);
        lv_obj_set_style_text_color(lblRicRad, lv_color_hex(rcCol), 0);
      }
      if (angShow != cacheRicAng) {
        cacheRicAng = angShow;
        if (angShow == -1000) lv_label_set_text(lblRicAng, "---");
        else if (angShow == 0) lv_label_set_text(lblRicAng, "0°");
        else lv_label_set_text_fmt(lblRicAng, "%c %ld°", angShow < 0 ? 'L' : 'R', (long)(angShow < 0 ? -angShow : angShow));
      }
      if (radShow != cacheRicRad) {
        cacheRicRad = radShow;
        if (radShow < 0) lv_label_set_text(lblRicRad, "---");
        else if (radShow >= 1000) lv_label_set_text(lblRicRad, "R 999+");
        else lv_label_set_text_fmt(lblRicRad, "R %ld m", (long)radShow);
      }
#endif
    }
  }
#ifdef DD43_TOUCH_DIAG
  if (touchRawNew) {
    touchRawNew = false;
    lv_label_set_text_fmt(lblTouchDiag, "raw %d,%d", touchRawX, touchRawY);
    Serial.printf("[DD43 TOUCH] raw %d,%d\n", touchRawX, touchRawY);
  }
#endif
}

// =====================
// ====== CALLBACKS ====
// =====================
static void step_cb(lv_event_t *e) {
  StepId id = (StepId)(intptr_t)lv_event_get_user_data(e);
  switch (id) {
    case STEP_LIMIT_DN: cfg.limit = wrapStep(cfg.limit, -LIMIT_STEP, LIMIT_MAX); break;
    case STEP_LIMIT_UP: cfg.limit = wrapStep(cfg.limit, LIMIT_STEP, LIMIT_MAX); break;
    /* v1.0.11-DD43-M9N CHANGE 1 — LIMITS screen: the warning steps change pend; CONFIRM applies (was cfg, applied at once) */
    case STEP_WB_DN: pend.warnBelow = wrapStep(pend.warnBelow, -WARN_STEP, WARN_MAX); break;
    case STEP_WB_UP: pend.warnBelow = wrapStep(pend.warnBelow, WARN_STEP, WARN_MAX); break;
    case STEP_WA_DN: pend.warnAbove = wrapStep(pend.warnAbove, -WARN_STEP, WARN_MAX); break;
    case STEP_WA_UP: pend.warnAbove = wrapStep(pend.warnAbove, WARN_STEP, WARN_MAX); break;
  }
  if (id == STEP_LIMIT_DN || id == STEP_LIMIT_UP) refreshSpeedSettings();
  refreshOptions();
}

static void step_release_cb(lv_event_t *e) {
  (void)e;
  saveSettings();
}

/* v1.0.11-DD43-M9N CHANGE 1 — LIMITS / MODE toggles change pend only; CONFIRM applies (was cfg, applied and saved at once). */
/* v1.0.34-DD43-M9N CHANGE 1 — dispatch on the id handed over as user_data, the idiom step_cb()
   already uses, instead of comparing lv_event_get_target() against thirteen file-scope widget
   pointers. Those pointers are nulled by forgetChild() when a screen is freed; a missed one let a
   block LVGL had reused alias a toggle, so a tap could write a setting the user never touched.
   That is the fault repaired in v1.0.31 CHANGE 1 and CHANGE 2, and it was a repair of the symptom.
   The id now travels with the widget, so a stale pointer cannot reach this function at all. The
   pointers themselves stay — refreshOptions() reads them for styling — but there a stale one is a
   cosmetic no-op, never a wrong write to NVS.
   The 3.5" never had this exposure: it gives each control its own callback. */
static void toggle_cb(lv_event_t *e) {
  switch ((TogId)(intptr_t)lv_event_get_user_data(e)) {
    case TOG_SHOW_YES: pend.showWarn = true; break;
    case TOG_SHOW_NO: pend.showWarn = false; break;
    case TOG_MODE_LIMIT: pend.mode = MODE_LIMIT; break;
    case TOG_MODE_SPEEDO: pend.mode = MODE_SPEEDO; break;
    case TOG_MODE_RECCE: pend.mode = MODE_RECCE; break;
    case TOG_REC_YD: pend.recUnit = REC_UNIT_YD; break;
    case TOG_REC_M: pend.recUnit = REC_UNIT_M; break;
    case TOG_ROUND_YES: pend.recRound = true; break;
    case TOG_ROUND_NO: pend.recRound = false; break;
    case TOG_AUD_ON: pend.audible = true; break;    /* v1.0.31-DD43-M9N CHANGE 2 */
    case TOG_AUD_OFF: pend.audible = false; break;
    case TOG_ONE_PRESS: pend.recOnePress = true; break; /* v1.0.31-DD43-M9N CHANGE 1 */
    case TOG_TWO_PRESS: pend.recOnePress = false; break;
    case TOG_KK_ON: pend.kinkon = true; break;    /* v1.1.2-43-M9N CHANGE 1 */
    case TOG_KK_OFF: pend.kinkon = false; break;
  }
  refreshOptions();
}

/* ---- v1.0.20-DD43-M9N CHANGE 1 — menu screens on demand (as on the 3.5") ----
   scr_speed and scr_menu stay built. Every other menu screen is built by
   childReady() when it is opened and freed by menuGo() when it is left. */
static void buildLimitsScr();
static void buildModeScr();
static void buildDisplayScr();
static void buildThemeScr();
static void buildFontScr();
static void buildLinkScr();
static void buildFresetScr();
static void buildGaugeScr();
static void buildPowerScr(); /* v1.1.0-43-M9N CHANGE 2 */
static void buildUsageScr(); /* v1.1.0-43-M9N CHANGE 6 */
static void buildChimeScr(); /* v1.1.2-43-M9N CHANGE 1 */
static void buildBatSvcScr();  /* v1.2.0-43-M9N CHANGE 1 */
static void buildSvcCodeScr();

/* Builder for a screen pointer; NULL for the screens that are never freed. */
static ScrBuild childBuilder(lv_obj_t **scr) {
  if (scr == &scr_limits) return buildLimitsScr;
  if (scr == &scr_mode) return buildModeScr;
  if (scr == &scr_display) return buildDisplayScr;
  if (scr == &scr_theme) return buildThemeScr;
  if (scr == &scr_font) return buildFontScr;
  if (scr == &scr_link) return buildLinkScr;
  if (scr == &scr_freset) return buildFresetScr;
  if (scr == &scr_gauge) return buildGaugeScr;
  if (scr == &scr_power) return buildPowerScr; /* v1.1.0-43-M9N CHANGE 2 */
  if (scr == &scr_usage) return buildUsageScr; /* v1.1.0-43-M9N CHANGE 6 */
  if (scr == &scr_chime) return buildChimeScr; /* v1.1.2-43-M9N CHANGE 1 */
  if (scr == &scr_batsvc) return buildBatSvcScr; /* v1.2.0-43-M9N CHANGE 1 */
  if (scr == &scr_svccode) return buildSvcCodeScr;
  return NULL;
}

/* Build the screen if it is not built: widgets, then theme colours and values. */
static void childReady(lv_obj_t **scr) {
  if (*scr) return;
  ScrBuild build = childBuilder(scr);
  if (!build) return;
  build();
  applyTheme(); /* ends with refreshOptions() */
}

/* Clear every pointer into an on-demand screen. Returns false for a screen
   that is never freed (speed, MENU, boot, calibration). */
static bool forgetChild(lv_obj_t *s) {
  if (!s) return false;
  if (s == scr_limits) {
    scr_limits = btnLimitsConfirm = lblWbTxt = lblWbVal = lblWaTxt = lblWaVal = btnShowYes = btnShowNo = NULL;
    btnAudOn = btnAudOff = NULL; /* v1.0.31-DD43-M9N CHANGE 2 — as every other widget here:
                                    refreshOptions() guards on scr_limits but reads these for styling.
                                    v1.0.34-DD43-M9N CHANGE 1 — toggle_cb no longer compares against
                                    them, so a missed null here is now a cosmetic risk, not a tap
                                    writing a setting the user never touched. Still null them all. */
  } else if (s == scr_mode) {
    scr_mode = btnModeConfirm = btnModeLimit = btnModeSpeedo = btnModeRecce = NULL;
    lblRecUnitTxt = btnRecYd = btnRecM = lblRoundTxt = btnRoundYes = btnRoundNo = NULL;
    lblClearTxt = btnOneP = btnTwoP = NULL; /* v1.0.31-DD43-M9N CHANGE 1 */
  } else if (s == scr_display) {
    scr_display = lblBrightPct = lblThemeName = lblFontName = NULL;
  } else if (s == scr_theme) {
    scr_theme = btnThemeConfirm = themeList = NULL;
    btnThemePrev = btnThemeNext = lblThemePage = NULL; /* v1.0.24-DD43-M9N CHANGE 1 */
  } else if (s == scr_font) {
    scr_font = btnFontConfirm = fontList = NULL;
  } else if (s == scr_link) {
    scr_link = lblLinkSig = lblLinkFix = lblLinkSpd = lblLinkDist = lblLinkLines = lblLinkBtn = NULL;
    lblLinkSpdUnit = lblLinkBad = lblLinkWired = NULL;
  } else if (s == scr_freset) {
    scr_freset = lblFresetWarning = lblFresetStatus = btnFresetReboot = btnFresetConfirm = NULL;
    /* v1.1.0-43-M9N CHANGE 2 — the frPop* pointers are no longer cleared here: the confirm pop-up
       is built once on lv_layer_top() (buildConfirmPop()) and outlives every screen. */
  } else if (s == scr_gauge) {
    scr_gauge = btnGaugeConfirm = NULL;
    for (uint8_t i = 0; i < NUM_GAUGES; i++) gaugeTile[i] = NULL;
  } else if (s == scr_power) { /* v1.1.0-43-M9N CHANGE 2 */
    scr_power = capPwrSrc = iconPwrSrc = NULL;
  } else if (s == scr_usage) { /* v1.1.0-43-M9N CHANGE 6 */
    scr_usage = NULL;
    for (uint8_t i = 0; i < USAGE_ROWS; i++) lblUsageVal[i] = NULL;
  } else if (s == scr_chime) { /* v1.1.2-43-M9N CHANGE 1 */
    scr_chime = btnChimeConfirm = btnKkOn = btnKkOff = NULL;
  } else if (s == scr_batsvc) { /* v1.2.0-43-M9N CHANGE 1 */
    scr_batsvc = NULL;
  } else if (s == scr_svccode) {
    scr_svccode = lblScMsg = NULL;
    for (uint8_t i = 0; i < SVC_DIGITS; i++) svcBox[i] = svcDot[i] = NULL;
    for (uint8_t i = 0; i < SVC_KEYS; i++) svcKey[i] = NULL;
  } else {
    return false;
  }
  return true;
}

/* Show *dest (built first if needed). The screen being left is freed if it
   is an on-demand one: loaded away from first, so its unload event still
   sees its widgets, then forgotten, then deleted after this event returns. */
static void menuGo(lv_obj_t **dest) {
  lv_obj_t *cur = lv_screen_active();
  childReady(dest);
  if (!*dest || *dest == cur) return;
  lv_screen_load(*dest);
  if (forgetChild(cur)) lv_obj_delete_async(cur);
}

static void nav_cb(lv_event_t *e) {
  lv_obj_t **target = (lv_obj_t **)lv_event_get_user_data(e); /* v1.0.20-DD43-M9N CHANGE 1 — address of the screen pointer (was the screen) */
  menuGo(target);
}

/* ---- v1.0.11-DD43-M9N CHANGE 1 — menu callbacks ---- */
/* LIMITS / MODE tile: start editing from the current settings. */
static void open_limits_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_limits); /* v1.0.20-DD43-M9N CHANGE 1 — built on demand */
  pend = cfg;
  refreshOptions();
  menuGo(&scr_limits);
}

/* v1.1.2-43-M9N CHANGE 1 — CONFIRM on the hidden SPEED CHIME screen. Returns to LIMITS, where the
   gesture came from; any uncommitted LIMITS edits are untouched because they live in pend, not in
   the widgets, and saveSettings() only writes the fields that actually differ from savedCfg. */
static void confirm_chime_cb(lv_event_t *e) {
  (void)e;
  cfg.kinkon = pend.kinkon;
  kkPreviewUntil = 0; /* v1.1.4-43-M9N CHANGE 2 — else the next tick restarts the strike this stops */
  if (!cfg.kinkon) buzzerStop(); /* OFF silences at once, as AUDIBLE does */
  saveSettings();
  menuGo(&scr_limits);
}

static void confirm_limits_cb(lv_event_t *e) {
  (void)e;
  cfg.warnBelow = pend.warnBelow;
  cfg.warnAbove = pend.warnAbove;
  cfg.showWarn = pend.showWarn;
  cfg.audible = pend.audible;                 /* v1.0.31-DD43-M9N CHANGE 2 */
  if (!cfg.audible) buzzerStop();             /* OFF silences at once, as the spec requires */
  refreshSpeedSettings();
  saveSettings();
  menuGo(&scr_menu); /* v1.0.20-DD43-M9N CHANGE 1 — frees this screen */
}

static void open_mode_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_mode); /* v1.0.20-DD43-M9N CHANGE 1 — built on demand */
  pend = cfg;
  refreshOptions();
  menuGo(&scr_mode);
}

static void confirm_mode_cb(lv_event_t *e) {
  (void)e;
  uint8_t prevMode = cfg.mode;
  cfg.mode = pend.mode;
  cfg.recUnit = pend.recUnit;
  cfg.recRound = pend.recRound;
  cfg.recOnePress = pend.recOnePress; /* v1.0.31-DD43-M9N CHANGE 1 */
  if (prevMode == MODE_RECCE && cfg.mode != MODE_RECCE) recceToWaiting(); /* v1.0.10-DD43 CHANGE 1 — leaving Recce: back to 0, not counting */
  refreshSpeedSettings();
  if (cfg.mode != prevMode) applySpeedFont(); /* v1.0.5-DD43 CHANGE 1 — digit size / position follow the mode */
  saveSettings();
  menuGo(&scr_menu); /* v1.0.20-DD43-M9N CHANGE 1 — frees this screen */
}

/* BRIGHT tile: +10 %, 100 -> 10; applied at once, saved on release (step_release_cb). */
static void bright_cb(lv_event_t *e) {
  (void)e;
  cfg.bright = (cfg.bright >= BRIGHT_MAX) ? BRIGHT_MIN : (uint8_t)(cfg.bright + BRIGHT_STEP);
  applyBrightness();
  refreshOptions();
}

static void open_theme_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_theme); /* v1.0.20-DD43-M9N CHANGE 1 — built on demand */
  pend = cfg;
  picker_highlight_row(themeList, pend.theme);
  themeShowPage((uint8_t)(pend.theme / 9)); /* v1.0.24-DD43-M9N CHANGE 1 — page of the current theme */
  updateConfirmBtnDirty(btnThemeConfirm, false);
  menuGo(&scr_theme);
}

static void theme_row_cb(lv_event_t *e) {
  lv_obj_t *row = (lv_obj_t *)lv_event_get_target(e);
  pend.theme = (uint8_t)(uintptr_t)lv_obj_get_user_data(row);
  picker_highlight_row(themeList, pend.theme);
  updateConfirmBtnDirty(btnThemeConfirm, pend.theme != cfg.theme);
}

/* v1.0.24-DD43-M9N CHANGE 1 — THEME page bar < / > */
static void theme_prev_cb(lv_event_t *e) {
  (void)e;
  if (themePg > 0) themeShowPage((uint8_t)(themePg - 1));
}
static void theme_next_cb(lv_event_t *e) {
  (void)e;
  if (themePg + 1 < THEME_PAGES) themeShowPage((uint8_t)(themePg + 1));
}

static void confirm_theme_cb(lv_event_t *e) {
  (void)e;
  cfg.theme = pend.theme;
  applyTheme();
  refreshSpeedSettings();
  saveSettings();
  menuGo(&scr_display); /* v1.0.20-DD43-M9N CHANGE 1 — frees this screen */
}

static void open_font_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_font); /* v1.0.20-DD43-M9N CHANGE 1 — built on demand */
  pend = cfg;
  picker_highlight_row(fontList, pend.font);
  updateConfirmBtnDirty(btnFontConfirm, false);
  menuGo(&scr_font);
}

static void font_row_cb(lv_event_t *e) {
  lv_obj_t *row = (lv_obj_t *)lv_event_get_target(e);
  pend.font = (uint8_t)(uintptr_t)lv_obj_get_user_data(row);
  picker_highlight_row(fontList, pend.font);
  updateConfirmBtnDirty(btnFontConfirm, pend.font != cfg.font);
}

static void confirm_font_cb(lv_event_t *e) {
  (void)e;
  cfg.font = pend.font;
  applySpeedFont();
  refreshSpeedSettings();
  saveSettings();
  menuGo(&scr_display); /* v1.0.20-DD43-M9N CHANGE 1 — frees this screen */
}

/* ---- v1.0.12-DD43-M9N CHANGE 1 — LINK screen ---- */
static void linkScreenRefresh() {
  bool ok = linkOkNow();
  uint32_t age = linkEverSeen ? (millis() - lastLinkMs) : 0;
  if (ok) lv_label_set_text_fmt(lblLinkSig, "OK - LAST %lu.%lu s", /* v1.0.15-DD43-M9N CHANGE 1 — was "OK - %lu.%lu s AGO" */ (unsigned long)(age / 1000u), (unsigned long)((age % 1000u) / 100u));
  else if (linkEverSeen) lv_label_set_text_fmt(lblLinkSig, "NO SIGNAL - %lu s", (unsigned long)(age / 1000u));
  else lv_label_set_text(lblLinkSig, "NO SIGNAL");
  lv_obj_set_style_text_color(lblLinkSig, lv_color_hex(ok ? COL_GPS_OK : COL_GPS_NO), 0);
  if (!ok) { /* v1.0.22-DD43-M9N BUG FIX 1 — was !linkEverSeen: last values stayed up with NO SIGNAL */
    lv_label_set_text(lblLinkFix, "--");
    lv_obj_set_style_text_color(lblLinkFix, lv_color_hex(THEMES[cfg.theme].fg), 0);
    lv_label_set_text(lblLinkSpd, "--");
    lv_label_set_text(lblLinkSpdUnit, "");
  } else {
    lv_label_set_text(lblLinkFix, linkFix ? "YES" : "NO");
    lv_obj_set_style_text_color(lblLinkFix, lv_color_hex(linkFix ? COL_GPS_OK : COL_GPS_NO), 0);
    uint32_t tenths = (uint32_t)(linkMph * 10.0f + 0.5f);
    lv_label_set_text_fmt(lblLinkSpd, "%lu.%lu", (unsigned long)(tenths / 10u), (unsigned long)(tenths % 10u)); /* v1.0.15-DD43-M9N CHANGE 1 — unit in its own label */
    lv_label_set_text(lblLinkSpdUnit, linkUnitK ? "km/h" : "mph");
  }
  if (distEverSeen) lv_label_set_text_fmt(lblLinkDist, "%lu m", (unsigned long)distLinkM);
  else lv_label_set_text(lblLinkDist, "--");
  lv_label_set_text_fmt(lblLinkLines, "GOOD %lu", (unsigned long)linkGood); /* v1.0.15-DD43-M9N CHANGE 1 — was "%lu GOOD - %lu BAD" */
  lv_label_set_text_fmt(lblLinkBad, "BAD %lu", (unsigned long)linkBad);
  if (abtnSeen) lv_label_set_text_fmt(lblLinkBtn, "BT %lu", (unsigned long)abtnLast); /* v1.0.15-DD43-M9N CHANGE 1 — was "%lu PRESSES" */
  else lv_label_set_text(lblLinkBtn, "BT --");
  lv_label_set_text_fmt(lblLinkWired, "WIRED %lu", (unsigned long)wiredPressCount); /* v1.0.15-DD43-M9N CHANGE 2 */
}

static void link_tick_cb(lv_timer_t *t) {
  (void)t;
  if (scr_link && lv_screen_active() == scr_link) linkScreenRefresh(); /* v1.0.20-DD43-M9N CHANGE 1 — scr_link is NULL while LINK is not built */
}

static void open_link_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_link); /* v1.0.20-DD43-M9N CHANGE 1 — built on demand */
  linkScreenRefresh();
  menuGo(&scr_link);
}

/* ---- v1.0.12-DD43-M9N CHANGE 1 — RESET / REBOOT, copied from the 3.5" ---- */
static void open_freset_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_freset); /* v1.0.20-DD43-M9N CHANGE 1 — built on demand */
  lv_label_set_text(lblFresetStatus, "");
  menuGo(&scr_freset);
}

#define REBOOT_COUNTDOWN_S 5
static lv_timer_t *rebootTimer = NULL;
static int8_t rebootCountdown = 0;

static void stopRebootCountdown() {
  if (rebootTimer) {
    lv_timer_delete(rebootTimer);
    rebootTimer = NULL;
  }
}

/* v1.0.37-DD43-M9N CHANGE 2 — the 3.5" v1.1.22-24 restart shield, ported. The panel holds the
   last image written to it and nothing refreshes it from the MCU, so from the moment
   ESP.restart() fires until the splash is drawn the user is looking at a frozen screenshot.
   Filmed on the 3.5" on 2026-12-11: the countdown stopped on "REBOOTING IN 1" and sat there
   for the whole of boot. The shield makes that frozen frame deliberate instead of stale.
   Geometry is the only thing that differs from the 3.5": this panel is 272 px tall, not 320,
   so the three elements sit at y 100 / 148 / 196 rather than 124 / 174 / 226. The crossing is
   the same 589 px (480 + the loon's 109) in the same 2500 ms, because the panel is the same
   480 px wide. */
#define LOON_W 109
#define LOON_H 37
#define LOON_TRAVEL_MS 2500u
static void altRestartShield(const char *sub) {
  const Theme &t = THEMES[cfg.theme];
  lv_obj_t *sh = lv_obj_create(lv_layer_top());
  lv_obj_set_size(sh, LCD_H_RES, LCD_V_RES);
  lv_obj_set_pos(sh, 0, 0);
  lv_obj_set_style_bg_color(sh, lv_color_hex(t.bg), 0);
  lv_obj_set_style_bg_opa(sh, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(sh, 0, 0);
  lv_obj_set_style_radius(sh, 0, 0);
  lv_obj_set_style_pad_all(sh, 0, 0);
  lv_obj_clear_flag(sh, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *lt = makeLabel(sh, &lv_font_montserrat_32, 20, 100, "RESTARTING");
  lv_obj_set_size(lt, LCD_H_RES - 40, 40);
  lv_obj_set_style_text_color(lt, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_align(lt, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t *ls = makeLabel(sh, &lv_font_montserrat_18, 20, 148, sub);
  lv_obj_set_size(ls, LCD_H_RES - 40, 26);
  lv_obj_set_style_text_color(ls, lv_color_hex(t.gps), 0);
  lv_obj_set_style_text_align(ls, LV_TEXT_ALIGN_CENTER, 0);
  /* The loon crosses once and leaves. It must FINISH before the restart: a loon stopped in
     mid-flight would read as a hang, worse than the still screen. lv_refr_now(), not lv_anim —
     this runs inside an LVGL timer callback where re-entering lv_timer_handler() is not safe.
     x is stepped from millis(), so the crossing takes LOON_TRAVEL_MS whatever the redraw rate.
     The bitmap is the splash's, already linked; drawn at native size, not the splash's 1.5x. */
  static const lv_image_dsc_t loon_dsc = {
    .header = { .cf = LV_COLOR_FORMAT_ARGB8888, .w = LOON_W, .h = LOON_H },
    .data_size = LOON_W * LOON_H * 4,
    .data = loon_argb8888,
  };
  lv_obj_t *loon = lv_image_create(sh);
  lv_image_set_src(loon, &loon_dsc);
  lv_obj_set_pos(loon, -LOON_W, 196);
  lv_refr_now(NULL);
  uint32_t t0 = millis(), el, frames = 0;
  while ((el = millis() - t0) < LOON_TRAVEL_MS) {
    lv_obj_set_x(loon, (int32_t)(-LOON_W + (int32_t)(((uint64_t)(LCD_H_RES + LOON_W) * el) / LOON_TRAVEL_MS)));
    lv_refr_now(NULL);
    frames++;
  }
  lv_obj_set_x(loon, LCD_H_RES); /* at rest off the right edge: the restart freezes a clean panel */
  lv_refr_now(NULL);
  { uint32_t ms = millis() - t0; /* measured 264.6 fps / 0.9 px per frame on the 3.5" */
    Serial.printf("[SHIELD] loon %lu frames in %lu ms = %.1f fps, %.1f px/frame\n",
                  (unsigned long)frames, (unsigned long)ms,
                  ms ? (float)frames * 1000.0f / (float)ms : 0.0f,
                  frames ? (float)(LCD_H_RES + LOON_W) / (float)frames : 0.0f);
    Serial.flush(); }
}

/* One tick per second; restarts at 0. */
static void reboot_tick_cb(lv_timer_t *t) {
  (void)t;
  rebootCountdown--;
  /* v1.0.37-DD43-M9N CHANGE 2 — the text was written after the restart check, so at zero the
     restart ran first and "REBOOTING IN 1" was the last thing ever drawn. */
  if (rebootCountdown > 0) {
    lv_label_set_text_fmt(frPopMsg, "REBOOTING IN %d", (int)rebootCountdown);
    return;
  }
  altRestartShield("");
  ESP.restart();
}

#define POP_RESET 1
#define POP_REBOOT 2
#define POP_REPLACE 3 /* v1.1.0-43-M9N CHANGE 6 — REPLACE BATTERY (USAGE screen) */
static uint8_t frPopMode = 0; /* v1.1.0-43-M9N CHANGE 6 — which question the pop-up is asking; read by confirm_freset_cb() */
static void usageReplace();   /* v1.1.0-43-M9N CHANGE 6 — defined with the USAGE ledger */

/* v1.1.1-43-M9N CHANGE 2 — days since 1970-01-01 for a YYYYMMDD date (civil-from-days, proleptic
   Gregorian), as the 3.5" v1.5.0. Both ends are UTC, so the difference is right whatever the zone. */
static int32_t usageDayNo(uint32_t ymd) {
  int32_t y = (int32_t)(ymd / 10000u), m = (int32_t)((ymd / 100u) % 100u), d = (int32_t)(ymd % 100u);
  if (m <= 2) y -= 1;
  int32_t era = (y >= 0 ? y : y - 399) / 400;
  int32_t yoe = y - era * 400;
  int32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
static void pop_cancel_cb(lv_event_t *e);
static void confirm_freset_cb(lv_event_t *e);
static void pop_reboot_confirm_cb(lv_event_t *e);

/* v1.1.0-43-M9N CHANGE 2 — the confirm pop-up, built once on lv_layer_top() the first time it is
   asked for. It was a child of scr_freset and was built and freed with that screen. POWER raises
   it from its F RESET and REBOOT tiles, and USAGE from REPLACE BATTERY, and menuGo() frees the
   screen it leaves — so a pop-up owned by one screen could not serve the other. On the top layer
   it shows over whichever screen is up and its pointers never dangle. Geometry and colours are
   exactly those buildFresetScr() used. */
static void buildConfirmPop() {
  if (frPopBackdrop) return;
  const Theme &t = THEMES[cfg.theme];
  frPopBackdrop = lv_obj_create(lv_layer_top());
  lv_obj_set_size(frPopBackdrop, LCD_H_RES, LCD_V_RES);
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
  lv_obj_set_size(frPopPanel, 440, 210);
  lv_obj_set_pos(frPopPanel, 20, 31);
  lv_obj_set_style_bg_opa(frPopPanel, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(frPopPanel, lv_color_hex(t.bg), 0);
  lv_obj_set_style_border_width(frPopPanel, 2, 0);
  lv_obj_set_style_border_color(frPopPanel, lv_color_hex(t.fg), 0);
  lv_obj_set_style_radius(frPopPanel, 12, 0);
  lv_obj_set_style_pad_all(frPopPanel, 0, 0);
  lv_obj_set_style_text_color(frPopPanel, lv_color_hex(t.fg), 0); /* the labels inherited this from the screen; the top layer has no theme colour */
  lv_obj_clear_flag(frPopPanel, LV_OBJ_FLAG_SCROLLABLE);
  frPopTitle = makeLabel(frPopPanel, &lv_font_montserrat_22, 0, 14, "");
  lv_obj_set_size(frPopTitle, 436, 28);
  lv_obj_set_style_text_align(frPopTitle, LV_TEXT_ALIGN_CENTER, 0);
  frPopMsg = makeLabel(frPopPanel, &lv_font_montserrat_18, 0, 56, "");
  lv_obj_set_size(frPopMsg, 436, 70);
  lv_obj_set_style_text_align(frPopMsg, LV_TEXT_ALIGN_CENTER, 0);
  frPopCancel = makeBtn(frPopPanel, 12, 137, 200, 55);
  makeBtnLabel(frPopCancel, &lv_font_montserrat_24, LV_SYMBOL_CLOSE " CANCEL");
  lv_obj_add_event_cb(frPopCancel, pop_cancel_cb, LV_EVENT_CLICKED, NULL);
  styleBtn(frPopCancel, t.btn); /* applyTheme() restyles it by name on a theme change */
  frPopResetConfirm = makeBtn(frPopPanel, 224, 137, 200, 55);
  lv_obj_set_style_bg_color(frPopResetConfirm, lv_color_hex(0x8B0000), 0);
  lv_obj_set_style_bg_color(frPopResetConfirm, lv_color_hex(0x5A0000), LV_STATE_PRESSED);
  makeBtnLabel(frPopResetConfirm, &lv_font_montserrat_24, LV_SYMBOL_WARNING " CONFIRM");
  lv_obj_add_event_cb(frPopResetConfirm, confirm_freset_cb, LV_EVENT_CLICKED, NULL);
  frPopRebootConfirm = makeBtn(frPopPanel, 224, 137, 200, 55);
  lv_obj_set_style_bg_color(frPopRebootConfirm, lv_color_hex(0xB36B00), 0);
  lv_obj_set_style_bg_color(frPopRebootConfirm, lv_color_hex(0x8A5200), LV_STATE_PRESSED);
  makeBtnLabel(frPopRebootConfirm, &lv_font_montserrat_24, LV_SYMBOL_REFRESH " CONFIRM");
  lv_obj_add_event_cb(frPopRebootConfirm, pop_reboot_confirm_cb, LV_EVENT_CLICKED, NULL);
}

static void showFresetPopup(uint8_t mode) {
  buildConfirmPop(); /* v1.1.0-43-M9N CHANGE 2 — idempotent */
  frPopMode = mode;  /* v1.1.0-43-M9N CHANGE 6 */
  lv_obj_set_style_text_font(frPopMsg, &lv_font_montserrat_18, 0);
  if (mode == POP_RESET) {
    lv_label_set_text(frPopTitle, "F RESET");
    lv_label_set_text(frPopMsg, "All saved data will be erased.\nThis cannot be undone.");
    lv_obj_clear_flag(frPopResetConfirm, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(frPopRebootConfirm, LV_OBJ_FLAG_HIDDEN);
  } else if (mode == POP_REPLACE) { /* v1.1.0-43-M9N CHANGE 6 — the red CONFIRM is shared with F RESET */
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
  lv_obj_move_to_index(frPopBackdrop, -1); /* v1.1.0-43-M9N CHANGE 2 — last child of lv_layer_top(): above the battery pop-ups built there */
}

static void hideFresetPopup() {
  if (frPopBackdrop) lv_obj_add_flag(frPopBackdrop, LV_OBJ_FLAG_HIDDEN); /* v1.0.20-DD43-M9N CHANGE 1 */
}

/* Leaving scr_freset by any route stops the countdown and closes the pop-up. */
static void freset_unload_cb(lv_event_t *e) {
  (void)e;
  stopRebootCountdown();
  hideFresetPopup();
}

static void reboot_freset_cb(lv_event_t *e) {
  (void)e;
  showFresetPopup(POP_REBOOT);
}

static void ask_freset_cb(lv_event_t *e) {
  (void)e;
  showFresetPopup(POP_RESET);
}

/* Pop-up CANCEL: stop any countdown, close the pop-up, stay on the screen. */
static void pop_cancel_cb(lv_event_t *e) {
  (void)e;
  stopRebootCountdown();
  hideFresetPopup();
  if (frPopMode == POP_REPLACE) menuGo(&scr_usage); /* v1.2.0-43-M9N CHANGE 1 — the accepted code is spent: back to USAGE */
}

/* Pop-up CONFIRM for REBOOT: count down in the pop-up, then restart. A tap
   while already counting is ignored. */
static void pop_reboot_confirm_cb(lv_event_t *e) {
  (void)e;
  if (rebootTimer) return;
  rebootCountdown = REBOOT_COUNTDOWN_S;
  lv_obj_add_flag(frPopRebootConfirm, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_text_font(frPopMsg, &lv_font_montserrat_22, 0);
  lv_label_set_text_fmt(frPopMsg, "REBOOTING IN %d", (int)rebootCountdown);
  rebootTimer = lv_timer_create(reboot_tick_cb, 1000, NULL);
}

static void freset_done_cb(lv_timer_t *t) {
  menuGo(&scr_speed); /* v1.0.20-DD43-M9N CHANGE 1 — frees RESET / REBOOT */
  lv_timer_delete(t);
}

/* Pop-up CONFIRM for F RESET: erase NVS, settings back to defaults, no restart. */
static void confirm_freset_cb(lv_event_t *e) {
  (void)e;
  /* v1.1.0-43-M9N CHANGE 6 — the same red CONFIRM answers REPLACE BATTERY. That clears the usage
     ledger and nothing else: no "dd43" key, no setting. */
  if (frPopMode == POP_REPLACE) {
    hideFresetPopup();
    usageReplace();
    menuGo(&scr_usage); /* v1.2.0-43-M9N CHANGE 1 — the pop-up is over the keypad now, not over USAGE */
    return;
  }
  stopRebootCountdown();
  hideFresetPopup();
  prefs.clear();
  Settings def = CFG_DEFAULTS;
  cfg = def;
  savedCfg = cfg; /* NVS is empty: the defaults load at the next start, nothing to write */
  pend = cfg;
  recceToWaiting();
  applyBrightness();
  applyTheme();
  applySpeedFont();
  refreshSpeedSettings();
  refreshOptions();
  if (lblFresetStatus) lv_label_set_text(lblFresetStatus, "RESET COMPLETE"); /* v1.1.0-43-M9N CHANGE 2 — null when F RESET was raised from POWER: scr_freset is not built */
  lv_timer_create(freset_done_cb, 1000, NULL);
}

/* ---- v1.0.13-DD43-M9N CHANGE 1 — GAUGE screen ---- */
static void open_gauge_cb(lv_event_t *e) {
  (void)e;
  childReady(&scr_gauge); /* v1.0.20-DD43-M9N CHANGE 1 — built on demand */
  pend = cfg;
  refreshOptions();
  menuGo(&scr_gauge);
}

static void gauge_tile_cb(lv_event_t *e) {
  pend.gauge = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
  refreshOptions();
}

static void confirm_gauge_cb(lv_event_t *e) {
  (void)e;
  cfg.gauge = pend.gauge;
  applySpeedFont();
  refreshSpeedSettings();
  saveSettings();
  menuGo(&scr_menu); /* v1.0.20-DD43-M9N CHANGE 1 — frees this screen */
}

static void splash_timer_cb(lv_timer_t *timer) {
  (void)timer;
#ifdef DD43_TOUCH_DIAG
  calStep = 0; /* v1.0.2-DD43 CHANGE 1 — calibration first in diagnostic builds (armed only now, */
  calShowStep(); /* so touches during the boot screen are not counted) */
  lv_screen_load(scr_cal);
#else
  lv_screen_load(scr_speed);
#endif
}

// =====================
// ====== BUILD UI =====
// =====================
/* Same as the 3.5" splash, 24 px higher (480x320 → 480x272), always Altura colours. */
static void buildSplashUI() {
  scr_splash = makeScreen();
#ifdef ALTURA_ARGONAUT
  /* v1.0.17-DD43-M9N CHANGE 1 — Argonaut Motor Club boot screen */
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
  lv_obj_set_pos(argo_img, (480 - ARGONAUT_LOGO_W) / 2, 31);
  lv_obj_t *divider = lv_obj_create(scr_splash);
  lv_obj_set_size(divider, 426, 1);
  lv_obj_set_pos(divider, 27, 165);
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
  lv_obj_set_pos(lbl_sub, 27, 176);
  lv_obj_set_style_text_align(lbl_sub, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t *lbl_ver = lv_label_create(scr_splash);
  lv_label_set_text(lbl_ver, FIRMWARE_VERSION);
  lv_obj_set_style_text_font(lbl_ver, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lbl_ver, lv_color_hex(0x7F8A9C), 0);
  lv_obj_set_style_text_letter_space(lbl_ver, 2, 0);
  lv_obj_set_width(lbl_ver, 426);
  lv_obj_set_pos(lbl_ver, 27, 244);
  lv_obj_set_style_text_align(lbl_ver, LV_TEXT_ALIGN_CENTER, 0);
#else
  lv_obj_set_style_bg_color(scr_splash, lv_color_hex(0xDDDDE8), 0);

  static const lv_image_dsc_t loon_dsc = {
    .header = {
      .cf = LV_COLOR_FORMAT_ARGB8888,
      .w = 109,
      .h = 37,
    },
    .data_size = 109 * 37 * 4,
    .data = loon_argb8888,
  };
  lv_obj_t *loon_img = lv_image_create(scr_splash);
  lv_image_set_src(loon_img, &loon_dsc);
  lv_image_set_pivot(loon_img, 0, 0);
  lv_image_set_scale(loon_img, 384); /* 109x37 → 164x56 (1.5x), as on the 3.5" */
  lv_obj_set_pos(loon_img, 311, 100);

  lv_obj_t *lbl_wordmark = lv_label_create(scr_splash);
  lv_label_set_text(lbl_wordmark, ".altura");
  lv_obj_set_style_text_font(lbl_wordmark, &montserrat_64, 0);
  lv_obj_set_style_text_color(lbl_wordmark, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_text_letter_space(lbl_wordmark, -1, 0);
  lv_obj_set_pos(lbl_wordmark, 27, 85);

  lv_obj_t *divider = lv_obj_create(scr_splash);
  lv_obj_set_size(divider, 426, 1);
  lv_obj_set_pos(divider, 27, 165);
  lv_obj_set_style_bg_color(divider, lv_color_hex(0x1A2A6C), 0);
  lv_obj_set_style_bg_opa(divider, LV_OPA_20, 0);
  lv_obj_set_style_border_width(divider, 0, 0);
  lv_obj_set_style_radius(divider, 0, 0);
  lv_obj_set_style_pad_all(divider, 0, 0);
  lv_obj_clear_flag(divider, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *lbl_sub = lv_label_create(scr_splash);
  lv_label_set_text(lbl_sub, "RALLY COMPUTER");
  lv_obj_set_style_text_font(lbl_sub, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lbl_sub, lv_color_hex(0x555577), 0);
  lv_obj_set_style_text_letter_space(lbl_sub, 5, 0);
  lv_obj_set_width(lbl_sub, 426);
  lv_obj_set_pos(lbl_sub, 27, 176);
  lv_obj_set_style_text_align(lbl_sub, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t *lbl_ver = lv_label_create(scr_splash);
  lv_label_set_text(lbl_ver, FIRMWARE_VERSION);
  lv_obj_set_style_text_font(lbl_ver, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lbl_ver, lv_color_hex(0x8A8A8A), 0);
  lv_obj_set_style_text_letter_space(lbl_ver, 2, 0);
  lv_obj_set_width(lbl_ver, 426);
  lv_obj_set_pos(lbl_ver, 27, 244);
  lv_obj_set_style_text_align(lbl_ver, LV_TEXT_ALIGN_CENTER, 0);

#endif
  lv_timer_t *splash_timer = lv_timer_create(splash_timer_cb, SPLASH_DURATION_MS, NULL);
  lv_timer_set_repeat_count(splash_timer, 1);
}

/* v1.0.3-DD43-M9N CHANGE 1 — power pill: battery estimate (software power model) / USB mode. */
/* v1.0.36-DD43-M9N CHANGE 1 — BAT_CAPACITY_MAH was the cell's nameplate rating, used as if all
   of it were available. It is not: a LiPo is taken out of service near 3.5 V/cell under load, so
   about a fifth of the nameplate charge is never drawn. Same correction as v1.1.19-M9N-35 on the
   3.5", same cell, same three defines; only the BAT_I_* figures differ between the two units.
   The symbol keeps its name so none of its six call sites change. */
/* v1.0.39-43-M9N CHANGE 1 — nameplate 4000, was 5000, matching the 3.5" from v1.5.1-35-M9N. Some
   cells sold as 706090 deliver what a 606090 does, and the model has no sense line to find that
   out. Usable capacity is therefore 3200 mAh (was 4000), and every figure derived from
   BAT_CAPACITY_MAH moves with it. */
#define BAT_CELL_NAMEPLATE_MAH 4000.0f /* 706090 cell, vendor rating. VERIFY against the cell's own
                                          data sheet: 706090 pouches are commonly sold at 4000. */
#define BAT_USABLE_FRAC        0.80f   /* stop near 3.5 V/cell under load */
#define BAT_CAPACITY_MAH       (BAT_CELL_NAMEPLATE_MAH * BAT_USABLE_FRAC) /* 3200 mAh usable; v1.0.39-43-M9N CHANGE 1 — was 4000 */
#define BAT_I_BASE_MA    100.0f   /* ESP32-S3 + RGB panel, backlight off (estimate) */
#define BAT_I_BL_MA      180.0f   /* backlight at 100 % (estimate) */
#define BAT_I_RING_MA    20.0f    /* v1.0.19-DD43-M9N CHANGE 1 — power switch LED ring, lit whenever the unit is on */
#define BAT_LOW_PCT      15.0f
#define BAT_SAVE_MS      300000u
#define BAT_SAVE_LOW_MS  60000u
#define BAT_LONGPRESS_MS 2000u
#define BAT_COL_OK      0x2A3A7C
#define BAT_COL_USB     0x1A4FB8
#define BAT_COL_UNKNOWN 0x555577
/* v1.0.4-DD43-M9N CHANGE 1 — low-battery backstop. */
#define BAT_SHUTDOWN_PCT    5.0f     /* shut down at or below this */
#define BAT_MOVING_MPH      0.5f     /* link speed at or above = moving (shows 1 mph) */
/* v1.1.0-43-M9N CHANGE 1 / 4 — BAT_IDLE_MS (60000u), BAT_IDLE_NOLINK_MS (600000u) and BAT_WARN_SEC
   (30u) removed with what they timed: the idle rule that opened the panel on absence, and the
   countdown to a shutdown that no longer exists. */
#define BAT_STILL_MS        300000u  /* v1.1.0-43-M9N CHANGE 3 — link up, fix reported and below BAT_MOVING_MPH this long = confirmed still */
#define BAT_SAVE_CRIT_MS    15000u   /* v1.1.0-43-M9N CHANGE 5 — NVS save interval at or below BAT_SHUTDOWN_PCT */
#define BAT_POSTPONE_MS     900000u  /* CANCEL: no shutdown for 15 min */
#define BAT_BOOT_GUARD_MS   600000u  /* after a backstop restart: none for 10 min */
static uint32_t batStillSince = 0;      /* v1.0.4-DD43-M9N CHANGE 1 — last time moving, or without the link */
static bool batHold = false;            /* v1.0.4-DD43-M9N CHANGE 1 — postponed (CANCEL / boot guard) */
static uint32_t batHoldUntil = 0;
static bool batWarnActive = false;      /* v1.0.4-DD43-M9N CHANGE 1 — countdown showing */
/* v1.1.0-43-M9N CHANGE 1 — batWarnEndMs removed: nothing expires. */
static uint8_t batBadgeCache = 0xFF;    /* v1.1.0-43-M9N CHANGE 4 — 0 none, 1 LOW, 2 EMPTY; 0xFF = not drawn yet */
static bool batPanelArmed = false;      /* v1.1.0-43-M9N CHANGE 4 — batBackstop() arms, batTouchPoll() opens */
static uint32_t batArmTouchMs = 0;      /* batLastTouchMs when it was armed: a later press differs */
static bool batBsPopupPending = false;  /* v1.0.4-DD43-M9N CHANGE 1 — open POWER after a backstop restart */
static lv_obj_t *batWarnBackdrop = nullptr, *batWarnPanel = nullptr, *batWarnTitle = nullptr, *batWarnMsg = nullptr; /* v1.0.4-DD43-M9N CHANGE 1 */
static float batUsedMah = 0.0f;
static uint32_t batOnSec = 0, batMsAcc = 0;
static bool batKnown = false, batUsb = false;
static uint32_t batTickMs = 0, batLastSaveMs = 0, batPressMs = 0;
static bool batPressFired = false;
static lv_obj_t *batPill = nullptr, *batTxt = nullptr, *batIcon = nullptr;
static lv_obj_t *batPopBackdrop = nullptr, *batPopPanel = nullptr, *batPopTitle = nullptr, *batPopMsg = nullptr, *batPopMidLbl = nullptr;
static char batTxtCache[16] = { 0 }; /* v1.1.0-43-M9N CHANGE 4 — was [12]: "EMPTY\nPLUG IN" is 13 characters */
static const char *batSymCache = nullptr;
static uint32_t batBgCache = 0xFFFFFFFFu;

/* ============================================================================
   v1.1.0-43-M9N CHANGE 6 — USAGE ledger, as the 3.5" v1.5.0 / v1.5.1, less the two date rows.
   Four counters, each something this unit observes or is told: powered-on time, time in BATTERY
   mode, CHARGED presses, and the mAh the model has counted in BATTERY mode. No health percentage
   and no cycle estimate: there is no sense line, so capacity cannot be observed.
   NOT here: "Tracking since" and "Battery age". The 3.5" takes those from the GPS date; this unit
   has no receiver and the link ($ASPD / $ADST / $AHDG / $ABTN) carries no date, so there is nothing
   truthful to show until the link is given one.
   Own NVS namespace, "usage": F RESET is prefs.clear() on "dd43" and cannot reach it. Saved every
   USE_SAVE_MS; whole mAh in an integer from the start (3.5" v1.5.1 BUG FIX 3). ============== */
static Preferences usagePrefs;
#define USE_SAVE_MS 60000u
static uint32_t useSince = 0;    /* v1.1.1-43-M9N CHANGE 2 — YYYYMMDD the ledger began, from the link */
static uint32_t useOnSec = 0;    /* powered-on seconds, WIRED or BATTERY */
static uint32_t useBatSec = 0;   /* seconds in BATTERY mode */
static uint32_t useChg = 0;      /* CHARGED presses */
static uint32_t useMahWhole = 0; /* mAh counted by the model in BATTERY mode */
static float useMahFrac = 0.0f;  /* the part of a mAh not yet carried; not saved */
static uint32_t useOnMsAcc = 0, useBatMsAcc = 0, useLastSaveMs = 0;
static void usageRefresh();      /* defined with buildUsageScr() */
static void powerRefresh();      /* defined with buildPowerScr() */

static void usageSave() {
  usagePrefs.putULong("on", useOnSec);
  usagePrefs.putULong("bat", useBatSec);
  usagePrefs.putULong("mah", useMahWhole);
  useLastSaveMs = millis();
}

static void usageRestore() {
  usagePrefs.begin("usage", false);
  useSince = usagePrefs.getULong("since", 0); /* v1.1.1-43-M9N CHANGE 2 */
  useOnSec = usagePrefs.getULong("on", 0);
  useBatSec = usagePrefs.getULong("bat", 0);
  useChg = usagePrefs.getULong("chg", 0);
  useMahWhole = usagePrefs.getULong("mah", 0);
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
    useMahFrac += dMah;
    if (useMahFrac >= 1.0f) {
      uint32_t w = (uint32_t)useMahFrac;
      useMahWhole += w;
      useMahFrac -= (float)w;
    }
  }
  /* v1.1.1-43-M9N CHANGE 2 — the ledger's start date, stored once, the first time the link supplies
     a fresh one. A unit that has never been linked keeps 0 and says so on the screen. */
  if (useSince == 0 && linkDateFresh()) {
    useSince = linkDateYmd;
    usagePrefs.putULong("since", useSince);
  }
  if (now - useLastSaveMs >= USE_SAVE_MS) usageSave();
}

/* REPLACE BATTERY, after its confirm: the ledger starts again. The estimate and the power source
   are not touched: those are CHARGED and BATTERY / WIRED. */
static void usageReplace() {
  useSince = 0; /* v1.1.1-43-M9N CHANGE 2 — re-dated from the link, normally within a second */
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

static float batCurrentMa() {
  return BAT_I_BASE_MA + BAT_I_RING_MA + BAT_I_BL_MA * (float)cfg.bright / 100.0f; /* v1.0.19-DD43-M9N CHANGE 1 — + BAT_I_RING_MA */
}

static void batSave() {
  prefs.putFloat("bat_used", batUsedMah);
  prefs.putULong("bat_sec", batOnSec);
  prefs.putBool("bat_known", batKnown);
  prefs.putBool("bat_usb", batUsb);
  batLastSaveMs = millis();
}

static void batRestore() {
  batKnown = prefs.getBool("bat_known", false);
  /* v1.1.0-43-M9N CHANGE 1 — the default is WIRED (was false = BATTERY), as the 3.5" v1.4.0 CHANGE 1.
     With no stored key the unit has never been told where its power comes from, and BATTERY is the
     one answer that can be harmfully wrong: it starts an estimate nothing can contradict. A unit
     that already stored a choice keeps it. */
  batUsb = prefs.getBool("bat_usb", true);
  batUsedMah = prefs.getFloat("bat_used", 0.0f);
  batOnSec = prefs.getULong("bat_sec", 0);
  if (!(batUsedMah >= 0.0f) || batUsedMah > 2.0f * BAT_CAPACITY_MAH) batUsedMah = 2.0f * BAT_CAPACITY_MAH; /* NaN / corrupt guard: reads empty */
  batTickMs = millis();
  batLastSaveMs = batTickMs;
  batLastTouchMs = batTickMs;  /* v1.0.4-DD43-M9N CHANGE 1 */
  batStillSince = batTickMs;   /* v1.0.4-DD43-M9N CHANGE 1 */
  if (prefs.getBool("bat_bs", false)) { /* v1.0.4-DD43-M9N CHANGE 1 — the backstop shut the unit down */
    prefs.putBool("bat_bs", false);
    batHold = true;
    batHoldUntil = batTickMs + BAT_BOOT_GUARD_MS;
    batBsPopupPending = true;
  }
}

/* Pill colour, text and symbol from the current state; each written only when it changes. */
static void batRefresh() {
  if (!batPill || !batTxt || !batIcon) return;
  const char *sym;
  uint32_t bg;
  char buf[16]; /* v1.1.0-43-M9N CHANGE 4 — was [12] */
  uint8_t badge = 0; /* v1.1.0-43-M9N CHANGE 4 — 0 none, 1 LOW (<= BAT_SHUTDOWN_PCT), 2 EMPTY (estimate at zero) */
  if (batUsb) {
    sym = LV_SYMBOL_USB;
    bg = BAT_COL_USB;
    /* v1.1.0-43-M9N CHANGE 2 — the pill keeps "USB" beside the USB glyph, exactly as before. This is
       the one place the mains state is not called WIRED: the pill is this unit's own design, a
       word-plus-glyph pair in a coloured pill, and "WIRED" is 66 px in montserrat_18, which does
       not fit a 94 px pill beside the glyph. The 3.5" shows the glyph alone; that is its readout,
       not this one. Every control that names the state in words says WIRED. */
    snprintf(buf, sizeof(buf), "USB");
  } else if (!batKnown) {
    sym = LV_SYMBOL_BATTERY_EMPTY;
    bg = BAT_COL_UNKNOWN;
    snprintf(buf, sizeof(buf), "--");
  } else {
    float rem = BAT_CAPACITY_MAH - batUsedMah;
    if (rem < 0.0f) rem = 0.0f;
    float pct = rem * 100.0f / BAT_CAPACITY_MAH;
    float hrs = rem / batCurrentMa();
    sym = (pct > 80.0f) ? LV_SYMBOL_BATTERY_FULL
        : (pct > 60.0f) ? LV_SYMBOL_BATTERY_3
        : (pct > 40.0f) ? LV_SYMBOL_BATTERY_2
        : (pct > BAT_LOW_PCT) ? LV_SYMBOL_BATTERY_1
        : LV_SYMBOL_BATTERY_EMPTY;
    bg = (pct <= BAT_LOW_PCT) ? COL_GPS_NO : BAT_COL_OK;
    if (pct <= BAT_SHUTDOWN_PCT) badge = (rem <= 0.0f) ? 2 : 1; /* v1.1.0-43-M9N CHANGE 4 */
    if (badge) {
      /* v1.1.0-43-M9N CHANGE 4 — the badge. The pill is already red from BAT_LOW_PCT down; at
         BAT_SHUTDOWN_PCT its content changes from the time and glyph to two lines of montserrat_14
         ("PLUG IN" is 60 px, two lines are 32 px, in a 94 x 40 pill). Steady, and independent of
         motion, touch and DISMISS. */
      snprintf(buf, sizeof(buf), badge == 2 ? "EMPTY\nPLUG IN" : "LOW\nPLUG IN");
    } else if (hrs >= 2.0f) {
      snprintf(buf, sizeof(buf), "%dh", (int)(hrs + 0.5f));
    } else {
      int q = (int)(hrs * 4.0f + 0.5f); /* quarter hours */
      int h = q / 4, m = (q % 4) * 15;
      if (h > 0 && m > 0) snprintf(buf, sizeof(buf), "%dh%02d", h, m);
      else if (h > 0) snprintf(buf, sizeof(buf), "%dh", h);
      else snprintf(buf, sizeof(buf), "%dm", m);
    }
  }
  if (badge != batBadgeCache) { /* v1.1.0-43-M9N CHANGE 4 — text size and the glyph follow the badge */
    batBadgeCache = badge;
    lv_obj_set_style_text_font(batTxt, badge ? &lv_font_montserrat_14 : &lv_font_montserrat_18, 0);
    if (badge) lv_obj_add_flag(batIcon, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(batIcon, LV_OBJ_FLAG_HIDDEN);
  }
  if (sym != batSymCache) { lv_label_set_text(batIcon, sym); batSymCache = sym; }
  if (bg != batBgCache) { lv_obj_set_style_bg_color(batPill, lv_color_hex(bg), 0); batBgCache = bg; }
  if (strncmp(buf, batTxtCache, sizeof(batTxtCache)) != 0) {
    lv_label_set_text(batTxt, buf);
    strncpy(batTxtCache, buf, sizeof(batTxtCache) - 1);
    batTxtCache[sizeof(batTxtCache) - 1] = '\0';
  }
}

static void batBackstop(uint32_t now); /* v1.0.4-DD43-M9N CHANGE 1 */

/* 1 s timer: count used mAh and battery on-time (not in USB mode), save when due, redraw. */
static void batTick_cb(lv_timer_t *) {
  uint32_t now = millis();
  uint32_t dt = now - batTickMs;
  batTickMs = now;
  if (batUsb) { usageTick(now, dt, false, 0.0f); usageRefresh(); /* v1.1.0-43-M9N CHANGE 6 */ batBackstop(now); batRefresh(); return; } /* v1.0.4-DD43-M9N CHANGE 1 — backstop runs first (hides a countdown) */
  float dMah = batCurrentMa() * (float)dt / 3600000.0f; /* v1.1.0-43-M9N CHANGE 6 — named, so the ledger counts the same figure */
  batUsedMah += dMah;
  usageTick(now, dt, true, dMah); /* v1.1.0-43-M9N CHANGE 6 */
  if (batUsedMah > 2.0f * BAT_CAPACITY_MAH) batUsedMah = 2.0f * BAT_CAPACITY_MAH;
  batMsAcc += dt;
  batOnSec += batMsAcc / 1000u;
  batMsAcc %= 1000u;
  float pctNow = (BAT_CAPACITY_MAH - batUsedMah) * 100.0f / BAT_CAPACITY_MAH;
  bool low = batKnown && (pctNow <= BAT_LOW_PCT);
  bool crit = batKnown && (pctNow <= BAT_SHUTDOWN_PCT); /* v1.1.0-43-M9N CHANGE 5 — nothing shuts the unit down, so the pack can cut out at any moment here */
  if (now - batLastSaveMs >= (crit ? BAT_SAVE_CRIT_MS : low ? BAT_SAVE_LOW_MS : BAT_SAVE_MS)) batSave();
  batBackstop(now); /* v1.0.4-DD43-M9N CHANGE 1 */
  batRefresh();
  usageRefresh(); /* v1.1.0-43-M9N CHANGE 6 — only does anything while the USAGE screen exists */
}

static void batHidePopup() {
  if (batPopBackdrop) lv_obj_add_flag(batPopBackdrop, LV_OBJ_FLAG_HIDDEN);
}

static void batShowPopup() {
  if (!batPopBackdrop) return;
  const Theme &t = THEMES[cfg.theme];
  lv_obj_set_style_bg_color(batPopPanel, lv_color_hex(t.bg), 0);
  lv_obj_set_style_border_color(batPopPanel, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(batPopTitle, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(batPopMsg, lv_color_hex(t.fg), 0);
  uint32_t mins = batOnSec / 60u;
  /* v1.1.0-43-M9N CHANGE 2 — WIRED naming, and CHARGED reads the same in both modes because it now does the same thing in both */
  lv_label_set_text_fmt(batPopMsg, batUsb ? "BATTERY: resume the estimate\nCHARGED: set the estimate to full\nOn since last reset: %luh %02lum"
                                          : "CHARGED: set the estimate to full\nWIRED: running on mains\nOn since last reset: %luh %02lum",
                        (unsigned long)(mins / 60u), (unsigned long)(mins % 60u));
  if (batPopMidLbl) lv_label_set_text(batPopMidLbl, batUsb ? "BATTERY" : "WIRED"); /* v1.1.0-43-M9N CHANGE 2 — was "USB" */
  lv_obj_clear_flag(batPopBackdrop, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_to_index(batPopBackdrop, -1); /* v1.1.0-43-M9N CHANGE 2 — last child of lv_layer_top() (was of scr_speed) */
}

/* v1.0.4-DD43-M9N CHANGE 1 — low-battery backstop. */
static void batWarnHide() {
  batWarnActive = false;
  if (batWarnBackdrop) lv_obj_add_flag(batWarnBackdrop, LV_OBJ_FLAG_HIDDEN);
}

/* v1.1.0-43-M9N CHANGE 1 — static text, was a per-second countdown to batShutdown(). */
static void batWarnText(uint32_t now) {
  (void)now;
  bool empty = (BAT_CAPACITY_MAH - batUsedMah) <= 0.0f;
  lv_label_set_text(batWarnMsg, empty ? "Estimated charge is empty.\nConnect power to this unit.\nWIRED: already on mains."
                                      : "Estimated charge is low.\nConnect power to this unit.\nWIRED: already on mains.");
}

static void batWarnShow(uint32_t now) {
  if (!batWarnBackdrop) return;
  const Theme &t = THEMES[cfg.theme];
  lv_obj_set_style_bg_color(batWarnPanel, lv_color_hex(t.bg), 0);
  lv_obj_set_style_border_color(batWarnPanel, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(batWarnTitle, lv_color_hex(t.fg), 0);
  lv_obj_set_style_text_color(batWarnMsg, lv_color_hex(t.fg), 0);
  batWarnActive = true;
  batWarnText(now);
  lv_obj_clear_flag(batWarnBackdrop, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_to_index(batWarnBackdrop, -1); /* v1.1.0-43-M9N CHANGE 2 — above the other top-layer pop-ups */
}

/* v1.1.0-43-M9N CHANGE 1 — batShutdown() removed, as the 3.5" v1.3.0 CHANGE 1. It saved, set the
   bat_bs breadcrumb, drove LCD_BL_PIN low and pin-held it, then called
   esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL) and esp_deep_sleep_start() — unwakeable,
   recoverable only by cycling power, on the strength of an open-loop estimate with no sense line
   behind it. That is the 2026-12-14 failure on the 3.5", and this unit was still exposed to it.
   The pack has its own protection PCB and the unit has a power button; a guess must not end a
   session. The boot-time read of bat_bs and the gpio_hold_dis() in setup() are kept: a unit that
   went down under the old build still has the flag set and the pin held. */

/* Once a second from batTick_cb(). */
static void batBackstop(uint32_t now) {
  if (batBsPopupPending && lv_screen_active() == scr_speed) {
    batBsPopupPending = false;
    batShowPopup();
  }
  /* v1.1.0-43-M9N CHANGE 3 — "still" has to be reported, not assumed. This unit has no receiver;
     what it knows about motion is the $ASPD line, which carries the speed and the 3.5"'s fix flag.
     WAS: moving = link && speed >= BAT_MOVING_MPH, and with no link an untouched screen for
     BAT_IDLE_NOLINK_MS counted as idle — so a dead link, or a 3.5" with no fix sending 0.0, read
     as parked. NOW: loc needs the link fresh (linkOkNow(), LINK_TIMEOUT_MS) AND the fix flag set;
     without both the state is unknown, which is neither moving nor still. confirmedStill is still
     for BAT_STILL_MS without interruption; moving or unknown restarts the clock. This is the 3.5"
     rule (v1.4.0 CHANGE 2) with the link's staleness standing in for rally.locValid. */
  bool loc = linkOkNow() && linkFix;
  bool moving = loc && ((linkUnitK ? linkMph / 1.609344f : linkMph) >= BAT_MOVING_MPH); /* v1.0.8-DD43-M9N CHANGE 1 — km/h reading back to mph */
  bool still = loc && !moving;
  if (!still) batStillSince = now;
  bool confirmedStill = still && (now - batStillSince >= BAT_STILL_MS);
  if (batHold && (int32_t)(now - batHoldUntil) >= 0) batHold = false;
  bool warnDue = !batUsb && batKnown && !batHold &&
                 ((BAT_CAPACITY_MAH - batUsedMah) * 100.0f / BAT_CAPACITY_MAH <= BAT_SHUTDOWN_PCT);
  if (!warnDue || !still) {
    batPanelArmed = false;
    if (batWarnActive) batWarnHide();
    return;
  }
  if (batWarnActive) { batPanelArmed = false; return; }
  /* v1.1.0-43-M9N CHANGE 4 — the panel opens on a touch, never on absence: armed here, opened by
     batTouchPoll() after the next press is released. DISMISS holds it off for BAT_POSTPONE_MS
     through batHold. The badge is not gated by any of this. */
  if (confirmedStill && !batPanelArmed) batArmTouchMs = batLastTouchMs;
  batPanelArmed = confirmedStill;
}

/* v1.1.0-43-M9N CHANGE 4 — from loop(), straight after lv_timer_handler(): touch_read() clears
   touchDown in the read that reports RELEASED, and LVGL delivers that press's CLICKED inside the
   same handler call, so the tap has done its work before the panel lands on top. The condition is
   re-read here because batBackstop() only runs once a second, and it does not open over another
   pop-up (3.5" v1.5.1 BUG FIX 1, built in from the start). */
static void batTouchPoll() {
  if (!batPanelArmed || batWarnActive) return;
  if (touchDown || batLastTouchMs == batArmTouchMs) return; /* still pressed, or no press since arming */
  bool due = !batUsb && batKnown && !batHold &&
             ((BAT_CAPACITY_MAH - batUsedMah) * 100.0f / BAT_CAPACITY_MAH <= BAT_SHUTDOWN_PCT);
  if (!due) { batPanelArmed = false; return; }
  if (batPopBackdrop && !lv_obj_has_flag(batPopBackdrop, LV_OBJ_FLAG_HIDDEN)) return;
  if (frPopBackdrop && !lv_obj_has_flag(frPopBackdrop, LV_OBJ_FLAG_HIDDEN)) return;
  batPanelArmed = false; /* batBackstop() re-arms on a later tick if it is still due */
  batWarnShow(millis());
}

/* Hold the pill for BAT_LONGPRESS_MS to open the pop-up. */
static void batPill_cb(lv_event_t *e) {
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

/* Power pill and its pop-up on scr_speed (end of buildSpeedUI()). */
static void batBuildUI() {
  batPill = lv_obj_create(scr_speed);
  lv_obj_set_size(batPill, 94, 40);  /* v1.0.10-DD43-M9N CHANGE 1 — was 90 x 40 */
  lv_obj_set_pos(batPill, 6, 9);     /* v1.0.10-DD43-M9N CHANGE 1 — top row, left; was (270, 221) */
  lv_obj_set_style_radius(batPill, 20, 0);
  lv_obj_set_style_border_width(batPill, 0, 0);
  lv_obj_set_style_pad_all(batPill, 0, 0);
  lv_obj_set_style_pad_column(batPill, 6, 0);
  lv_obj_set_style_bg_opa(batPill, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(batPill, lv_color_hex(BAT_COL_UNKNOWN), 0);
  lv_obj_set_style_shadow_width(batPill, 0, 0);
  lv_obj_clear_flag(batPill, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(batPill, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(batPill, 6);
  lv_obj_set_flex_flow(batPill, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(batPill, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_add_event_cb(batPill, batPill_cb, LV_EVENT_ALL, NULL);

  batTxt = lv_label_create(batPill);   /* text first, symbol right (as the 3.5") */
  lv_obj_set_style_text_font(batTxt, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_color(batTxt, lv_color_hex(0xFFFFFF), 0);
  lv_label_set_text(batTxt, "--");
  /* v1.1.0-43-M9N CHANGE 2 — the cache starts equal to what the label shows (it started empty), so
     the first batRefresh() always writes whatever the state calls for. */
  strncpy(batTxtCache, "--", sizeof(batTxtCache) - 1);
  lv_obj_set_style_text_align(batTxt, LV_TEXT_ALIGN_CENTER, 0);   /* v1.1.0-43-M9N CHANGE 4 — the badge is two lines */
  lv_obj_set_style_text_line_space(batTxt, 0, 0);                 /* v1.1.0-43-M9N CHANGE 4 */
  batIcon = lv_label_create(batPill);
  lv_obj_set_style_text_font(batIcon, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_color(batIcon, lv_color_hex(0xFFFFFF), 0);
  lv_label_set_text(batIcon, LV_SYMBOL_BATTERY_EMPTY);

  batPopBackdrop = lv_obj_create(lv_layer_top()); /* v1.1.0-43-M9N CHANGE 2 — was scr_speed: POWER's CHARGED tile opens this pop-up, and on scr_speed it could only appear there */
  lv_obj_set_size(batPopBackdrop, LCD_H_RES, LCD_V_RES);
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
  lv_obj_set_size(batPopPanel, 440, 200);
  lv_obj_set_pos(batPopPanel, 20, 36);
  lv_obj_set_style_bg_opa(batPopPanel, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(batPopPanel, 2, 0);
  lv_obj_set_style_radius(batPopPanel, 12, 0);
  lv_obj_set_style_pad_all(batPopPanel, 0, 0);
  lv_obj_clear_flag(batPopPanel, LV_OBJ_FLAG_SCROLLABLE);

  batPopTitle = lv_label_create(batPopPanel);
  lv_label_set_text(batPopTitle, "POWER");
  lv_obj_set_size(batPopTitle, 436, 28);
  lv_obj_set_pos(batPopTitle, 0, 10);
  lv_obj_set_style_text_font(batPopTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_align(batPopTitle, LV_TEXT_ALIGN_CENTER, 0);

  batPopMsg = lv_label_create(batPopPanel);
  lv_label_set_text(batPopMsg, "");
  lv_obj_set_size(batPopMsg, 436, 70);
  lv_obj_set_pos(batPopMsg, 0, 44);
  lv_obj_set_style_text_font(batPopMsg, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_align(batPopMsg, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t *bCancel = makeBtn(batPopPanel, 8, 132, 136, 55);
  makeBtnLabel(bCancel, &lv_font_montserrat_22, "CANCEL");
  lv_obj_add_event_cb(bCancel, [](lv_event_t *) { batHidePopup(); }, LV_EVENT_CLICKED, NULL);

  lv_obj_t *bMid = makeBtn(batPopPanel, 150, 132, 136, 55);
  batPopMidLbl = makeBtnLabel(bMid, &lv_font_montserrat_22, "WIRED"); /* v1.1.0-43-M9N CHANGE 2 — was "USB"; batShowPopup() sets the real one */
  lv_obj_add_event_cb(bMid, [](lv_event_t *) {
    batUsb = !batUsb;          /* USB <-> BATTERY; the estimate resumes where it stopped */
    batTickMs = millis();
    batSave();
    batHidePopup();
    batRefresh();
    if (scr_power) powerRefresh(); /* v1.1.0-43-M9N CHANGE 2 — POWER can be underneath (its CHARGED tile opens this pop-up) */
  }, LV_EVENT_CLICKED, NULL);

  lv_obj_t *bCharged = makeBtn(batPopPanel, 292, 132, 136, 55);
  makeBtnLabel(bCharged, &lv_font_montserrat_22, "CHARGED");
  lv_obj_add_event_cb(bCharged, [](lv_event_t *) {
    batUsedMah = 0.0f;
    batOnSec = 0;
    batMsAcc = 0;
    batKnown = true;
    /* v1.1.0-43-M9N CHANGE 2 — batUsb is no longer set false here, as the 3.5" v1.3.4 BUG FIX 1:
       CHARGED says the pack is full, WIRED / BATTERY says where power comes from, and folding the
       second into the first switched a wired unit to BATTERY and started it counting down on mains. */
    useChg++; /* v1.1.0-43-M9N CHANGE 6 — USAGE: one charge, written now */
    usagePrefs.putULong("chg", useChg);
    batTickMs = millis();
    batSave();
    batHidePopup();
    batRefresh();
  }, LV_EVENT_CLICKED, NULL);

  /* v1.0.4-DD43-M9N CHANGE 1 — LOW BATTERY countdown pop-up on the top layer (shows over any screen). */
  batWarnBackdrop = lv_obj_create(lv_layer_top());
  lv_obj_set_size(batWarnBackdrop, LCD_H_RES, LCD_V_RES);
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
  lv_obj_set_size(batWarnPanel, 440, 200);
  lv_obj_set_pos(batWarnPanel, 20, 36);
  lv_obj_set_style_bg_opa(batWarnPanel, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(batWarnPanel, 2, 0);
  lv_obj_set_style_radius(batWarnPanel, 12, 0);
  lv_obj_set_style_pad_all(batWarnPanel, 0, 0);
  lv_obj_clear_flag(batWarnPanel, LV_OBJ_FLAG_SCROLLABLE);

  batWarnTitle = lv_label_create(batWarnPanel);
  lv_label_set_text(batWarnTitle, "LOW BATTERY");
  lv_obj_set_size(batWarnTitle, 436, 28);
  lv_obj_set_pos(batWarnTitle, 0, 10);
  lv_obj_set_style_text_font(batWarnTitle, &lv_font_montserrat_22, 0);
  lv_obj_set_style_text_align(batWarnTitle, LV_TEXT_ALIGN_CENTER, 0);

  batWarnMsg = lv_label_create(batWarnPanel);
  lv_label_set_text(batWarnMsg, "");
  lv_obj_set_size(batWarnMsg, 436, 70);
  lv_obj_set_pos(batWarnMsg, 0, 44);
  lv_obj_set_style_text_font(batWarnMsg, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_align(batWarnMsg, LV_TEXT_ALIGN_CENTER, 0);

  lv_obj_t *bWarnCancel = makeBtn(batWarnPanel, 8, 132, 200, 55);
  makeBtnLabel(bWarnCancel, &lv_font_montserrat_22, "DISMISS"); /* v1.1.0-43-M9N CHANGE 1 — was "CANCEL", which cancelled a shutdown that no longer happens */
  lv_obj_add_event_cb(bWarnCancel, [](lv_event_t *) {
    batHold = true;            /* v1.1.0-43-M9N CHANGE 1 — no warning for BAT_POSTPONE_MS (was: no shutdown) */
    batHoldUntil = millis() + BAT_POSTPONE_MS;
    batWarnHide();
  }, LV_EVENT_CLICKED, NULL);

  lv_obj_t *bWarnUsb = makeBtn(batWarnPanel, 228, 132, 200, 55);
  makeBtnLabel(bWarnUsb, &lv_font_montserrat_22, "WIRED"); /* v1.1.0-43-M9N CHANGE 2 — was "USB" */
  lv_obj_add_event_cb(bWarnUsb, [](lv_event_t *) {
    batUsb = true;             /* USB mode, as the POWER pop-up's USB button */
    batTickMs = millis();
    batSave();
    batWarnHide();
    batRefresh();
    if (scr_power) powerRefresh(); /* v1.1.0-43-M9N CHANGE 2 */
  }, LV_EVENT_CLICKED, NULL);

  batRefresh();
}

static void buildSpeedUI() {
  scr_speed = makeScreen();

  /* MENU — top right, same position and size as on the 3.5" (321,5,150x48). */
  btnMenu = makeBtn(scr_speed, 321, 5, 150, 48);
  makeBtnLabel(btnMenu, &lv_font_montserrat_24, LV_SYMBOL_SETTINGS " MENU"); /* v1.0.9-DD43 CHANGE 2 — was &lv_font_montserrat_18 */
  /* click handler added in buildOptionsUI() once scr_menu exists (v1.0.11-DD43-M9N CHANGE 1 — was scr_opt) */

  /* Warning values — bottom right, right aligned (v1.0.10-DD43-M9N CHANGE 1 — were top left at (12, 6) / (12, 31)) */
  lblWarnBelow = makeLabel(scr_speed, &lv_font_montserrat_22, 12, 6, "");
  lblWarnAbove = makeLabel(scr_speed, &lv_font_montserrat_22, 12, 31, "");
  lv_obj_align(lblWarnBelow, LV_ALIGN_BOTTOM_RIGHT, -10, -32);
  lv_obj_align(lblWarnAbove, LV_ALIGN_BOTTOM_RIGHT, -10, -6);

  /* Speed digits + unit */
  /* v1.0.26-DD43-M9N CHANGE 1 — over-limit alarm bracket, hidden until the alarm band */
  {
    lv_obj_t **o[3] = { &brkL, &brkR, &brkB };
    for (int i = 0; i < 3; i++) {
      lv_obj_t *b = lv_obj_create(scr_speed);
      lv_obj_remove_style_all(b);
      lv_obj_set_style_bg_color(b, lv_color_hex(COL_ALARM_RED), 0);
      lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
      lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
      lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
      *o[i] = b;
    }
    brkOn = false;
    brkTimer = lv_timer_create(alarm_bracket_cb, ALARM_BLINK_MS, NULL);
  }
  lblSpeed = lv_label_create(scr_speed);
  lv_label_set_text(lblSpeed, "0");
#ifdef ALTURA_RICHO
  lblUnit = makeLabel(scr_speed, &lv_font_montserrat_24, 0, 0, "km/h"); /* v1.0.6-DD43-M9N CHANGE 2 */
#else
  lblUnit = makeLabel(scr_speed, &lv_font_montserrat_24, 0, 0, "mph"); /* v1.0.6-DD43 CHANGE 1 — placed by centreSpeed(); was (SPEED_RIGHT_X + 8, 170) */
#endif

  /* v1.0.10-DD43 CHANGE 1 — Recce readouts: metres (font / position by
     applyRecceFont() / centreRecce()), speed small at top left.
     v1.0.11-DD43 CHANGE 1 — "m" removed; speed number only. */
  lblRecDist = lv_label_create(scr_speed);
  lv_label_set_text(lblRecDist, "0");
  lblRecSpd = makeLabel(scr_speed, &lv_font_montserrat_48, 12, 2, "0"); /* v1.0.11-DD43 CHANGE 1 — was "0 mph" */
  lv_obj_align(lblRecSpd, LV_ALIGN_BOTTOM_RIGHT, -10, -2); /* v1.0.10-DD43-M9N CHANGE 1 — bottom right, right aligned; was top left at (12, 2) */
#ifdef ALTURA_RICHO
  /* v1.0.6-DD43-M9N CHANGE 2 — angle / radius row under the metres, each centred in a half. */
  lblRicAng = makeLabel(scr_speed, &lv_font_montserrat_48, 0, 186, "---"); /* v1.0.13-DD43-M9N CHANGE 2 — y was 162 */
  lv_obj_set_width(lblRicAng, LCD_H_RES / 2);
  lv_obj_set_style_text_align(lblRicAng, LV_TEXT_ALIGN_CENTER, 0);
  lblRicRad = makeLabel(scr_speed, &lv_font_montserrat_48, LCD_H_RES / 2, 186, "---"); /* v1.0.13-DD43-M9N CHANGE 2 — y was 162 */
  lv_obj_set_width(lblRicRad, LCD_H_RES / 2);
  lv_obj_set_style_text_align(lblRicRad, LV_TEXT_ALIGN_CENTER, 0);
#endif

  /* NO SIGNAL — centred in the speed band */
  lblNoSignal = lv_label_create(scr_speed);
  lv_obj_set_style_text_font(lblNoSignal, &lv_font_montserrat_48, 0);
  lv_label_set_text(lblNoSignal, "NO SIGNAL");
  lv_obj_align(lblNoSignal, LV_ALIGN_TOP_MID, 0, SPEED_CENTER_Y - 28);

  /* Bottom bar: Limit ⬇ value ⬆, GPS pill (v1.0.5-DD43 CHANGE 2 — mode name removed) */
  lblLimitTxt = makeLabel(scr_speed, &lv_font_montserrat_22, 10, 230, "LIMIT"); /* v1.0.10-DD43-M9N CHANGE 1 — was "Limit" */
  btnLimDn = makeStepBtn(scr_speed, 74, 216, 60, 50, false, STEP_LIMIT_DN, true);
  lblLimVal = lv_label_create(scr_speed);
  lv_obj_set_style_text_font(lblLimVal, &lv_font_montserrat_32, 0);
  lv_obj_set_width(lblLimVal, 66);
  lv_obj_set_style_text_align(lblLimVal, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(lblLimVal, 136, 225);
  btnLimUp = makeStepBtn(scr_speed, 204, 216, 60, 50, true, STEP_LIMIT_UP, true);

  pillGps = lv_obj_create(scr_speed);
  lv_obj_set_size(pillGps, 94, 40);  /* v1.0.10-DD43-M9N CHANGE 1 — was 104 x 40 */
  lv_obj_set_pos(pillGps, 104, 9);   /* v1.0.10-DD43-M9N CHANGE 1 — top row, right of the power pill; was (366, 221) */
  lv_obj_set_style_radius(pillGps, 20, 0);
  lv_obj_set_style_border_width(pillGps, 0, 0);
  lv_obj_set_style_pad_all(pillGps, 0, 0);
  lv_obj_set_style_bg_opa(pillGps, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(pillGps, lv_color_hex(COL_GPS_NO), 0);
  lv_obj_clear_flag(pillGps, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(pillGps, LV_OBJ_FLAG_CLICKABLE);
  lblGps = lv_label_create(pillGps);
  lv_obj_set_style_text_font(lblGps, &lv_font_montserrat_18, 0);
  lv_obj_set_style_text_color(lblGps, lv_color_hex(0xFFFFFF), 0);
  lv_label_set_text(lblGps, "NO GPS");
  lv_obj_center(lblGps);

#ifdef DD43_TOUCH_DIAG
  lblTouchDiag = makeLabel(scr_speed, &lv_font_montserrat_14, 12, 58, "raw -,-");
#endif

  /* Start in NO SIGNAL until the first valid $ASPD line. */
  lv_obj_add_flag(lblSpeed, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(lblUnit, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_bg_color(pillGps, lv_color_hex(COL_GPS_NOLINK), 0); /* v1.0.22-DD43-M9N CHANGE 1 — grey GPS until the first line (was hidden) */
  lv_label_set_text(lblGps, "GPS");
  lv_obj_add_flag(lblRecDist, LV_OBJ_FLAG_HIDDEN); /* v1.0.10-DD43 CHANGE 1 */
  lv_obj_add_flag(lblRecSpd, LV_OBJ_FLAG_HIDDEN);
#ifdef ALTURA_RICHO
  lv_obj_add_flag(lblRicAng, LV_OBJ_FLAG_HIDDEN); /* v1.0.6-DD43-M9N CHANGE 2 */
  lv_obj_add_flag(lblRicRad, LV_OBJ_FLAG_HIDDEN);
#endif

  /* v1.0.13-DD43-M9N CHANGE 1 — Speedo gauge: one object under the labels, drawn by gauge_draw_cb() */
  gaugeObj = lv_obj_create(scr_speed);
  lv_obj_remove_style_all(gaugeObj);
  lv_obj_set_pos(gaugeObj, 0, 54);
  lv_obj_set_size(gaugeObj, LCD_H_RES, LCD_V_RES - 54);
  lv_obj_clear_flag(gaugeObj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(gaugeObj, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(gaugeObj, gauge_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
  lv_obj_add_flag(gaugeObj, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_to_index(gaugeObj, 0);

  batBuildUI(); /* v1.0.3-DD43-M9N CHANGE 1 — power pill + pop-up (created last: on top) */
}

/* ---- v1.0.11-DD43-M9N CHANGE 1 — menu builders (replace makeTitle(), makeStepRow() and the Options pages) ---- */
static void menuRegBtn(lv_obj_t *b) {
  lv_obj_add_flag(b, MENU_FLAG_BTN); /* v1.0.20-DD43-M9N CHANGE 1 — was menuBtn[] */
}

/* Screen with the 3.5" header: title (15, 16) Montserrat 22, optional
   CONFIRM (135, 5, 180 x 48), BACK (321, 5, 150 x 48) to backTarget,
   divider 480 x 2 at y 61. */
static lv_obj_t *menuScreen(const char *title, lv_event_cb_t confirmCb, lv_obj_t **btnConfirm, lv_obj_t **backTarget) { /* v1.0.20-DD43-M9N CHANGE 1 — backTarget: address of the screen pointer */
  lv_obj_t *s = makeScreen();
  makeLabel(s, &lv_font_montserrat_22, 15, 16, title);
  if (confirmCb) {
    lv_obj_t *c = makeBtn(s, 135, 5, 180, 48);
    makeBtnLabel(c, &lv_font_montserrat_24, LV_SYMBOL_OK " CONFIRM");
    lv_obj_add_event_cb(c, confirmCb, LV_EVENT_CLICKED, NULL);
    menuRegBtn(c);
    *btnConfirm = c;
  }
  lv_obj_t *b = makeBtn(s, 321, 5, 150, 48);
  makeBtnLabel(b, &lv_font_montserrat_24, LV_SYMBOL_NEW_LINE " BACK");
  lv_obj_add_event_cb(b, nav_cb, LV_EVENT_CLICKED, backTarget);
  menuRegBtn(b);
  lv_obj_t *d = lv_obj_create(s);
  lv_obj_set_size(d, 480, 2);
  lv_obj_set_pos(d, 0, 61);
  lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(d, 0, 0);
  lv_obj_set_style_radius(d, 0, 0);
  lv_obj_set_style_pad_all(d, 0, 0);
  lv_obj_clear_flag(d, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(d, MENU_FLAG_DIV); /* v1.0.20-DD43-M9N CHANGE 1 — was menuScr[] / menuDiv[] */
  return s;
}

/* Tile as on the 3.5" (makeTile): radius 14, icon above caption. themed =
   follows the theme tile colour; cb may be NULL. */
static lv_obj_t *makeTile(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_event_cb_t cb, bool themed) {
  lv_obj_t *tile = lv_button_create(parent);
  lv_obj_set_size(tile, w, h);
  lv_obj_set_pos(tile, x, y);
  lv_obj_set_style_bg_color(tile, lv_color_hex(0x2A3A7C), 0);
  lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(tile, lv_color_hex(0x1A2A6C), LV_STATE_PRESSED);
  lv_obj_set_style_border_width(tile, 0, 0);
  lv_obj_set_style_shadow_width(tile, 0, 0);
  lv_obj_set_style_radius(tile, 14, 0);
  lv_obj_set_style_pad_all(tile, 0, 0);
  if (cb) lv_obj_add_event_cb(tile, cb, LV_EVENT_CLICKED, NULL);
  lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(tile, 4, 0);
  if (themed) lv_obj_add_flag(tile, MENU_FLAG_TILE); /* v1.0.20-DD43-M9N CHANGE 1 — was menuTile[] */
  return tile;
}

/* Icon or caption inside a tile (text 0xD9D9D9 as on the 3.5"). */
static lv_obj_t *tileLabel(lv_obj_t *tile, const lv_font_t *font, const char *txt) {
  lv_obj_t *l = lv_label_create(tile);
  lv_label_set_text(l, txt);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(0xD9D9D9), 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  return l;
}

/* - / + button of a LIMITS row: one step per tap, hold repeats. */
static lv_obj_t *makePmBtn(lv_obj_t *parent, int32_t x, int32_t y, bool plus, StepId id) {
  lv_obj_t *btn = makeBtn(parent, x, y, 58, 42);
  makeBtnLabel(btn, &lv_font_montserrat_24, plus ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS);
  lv_obj_add_event_cb(btn, step_cb, LV_EVENT_SHORT_CLICKED, (void *)id);
  lv_obj_add_event_cb(btn, step_cb, LV_EVENT_LONG_PRESSED, (void *)id);
  lv_obj_add_event_cb(btn, step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)id);
  menuRegBtn(btn);
  return btn;
}

/* Row: caption, -, value, + (LIMITS). */
static void makePmRow(lv_obj_t *scr, int32_t y, const char *txt, StepId dn, StepId up, lv_obj_t **lblTxt, lv_obj_t **lblVal) {
  *lblTxt = makeLabel(scr, &lv_font_montserrat_22, 15, y + 9, txt);
  makePmBtn(scr, 262, y, false, dn);
  *lblVal = lv_label_create(scr);
  lv_obj_set_style_text_font(*lblVal, &lv_font_montserrat_22, 0);
  lv_obj_set_width(*lblVal, 90);
  lv_obj_set_style_text_align(*lblVal, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(*lblVal, LV_LABEL_LONG_CLIP);
  lv_obj_set_pos(*lblVal, 322, y + 9);
  makePmBtn(scr, 414, y, true, up);
}

/* Choice button (YES / NO, mode, unit); colours from setToggle(). */
static lv_obj_t *makeToggle(lv_obj_t *scr, int32_t x, int32_t y, int32_t w, int32_t h, const char *txt,
                            TogId id) { /* v1.0.34-DD43-M9N CHANGE 1 — + id; no default argument, as makeStepBtn */
  lv_obj_t *b = makeBtn(scr, x, y, w, h);
  makeBtnLabel(b, &lv_font_montserrat_22, txt);
  lv_obj_add_event_cb(b, toggle_cb, LV_EVENT_CLICKED, (void *)id);
  return b;
}

/* v1.0.24-DD43-M9N CHANGE 1 — tile area under the header (THEME / FONT), as on the 3.5";
   it does not scroll (was makePickerList(), a 480 x 206 scrolling list). */
static lv_obj_t *makePickerGrid(lv_obj_t *scr, int32_t y, int32_t h) {
  lv_obj_t *l = lv_obj_create(scr);
  lv_obj_set_size(l, 480, h);
  lv_obj_set_pos(l, 0, y);
  lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(l, 0, 0);
  lv_obj_set_style_radius(l, 0, 0);
  lv_obj_set_style_pad_all(l, 0, 0);
  lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
  return l;
}

/* v1.0.24-DD43-M9N CHANGE 1 — one THEME / FONT tile, radius 6 (was makePickerRow(), a 474 px row);
   colours from the builder and picker_highlight_row(). */
static lv_obj_t *makePickerTile(lv_obj_t *list, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t idx, lv_event_cb_t cb) {
  lv_obj_t *tile = lv_button_create(list);
  lv_obj_set_size(tile, w, h);
  lv_obj_set_pos(tile, x, y);
  lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(tile, 6, 0);
  lv_obj_set_style_shadow_width(tile, 0, 0);
  lv_obj_set_style_pad_all(tile, 0, 0);
  lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_user_data(tile, (void *)(uintptr_t)idx);
  lv_obj_add_event_cb(tile, cb, LV_EVENT_CLICKED, NULL);
  return tile;
}

/* v1.0.24-DD43-M9N CHANGE 1 — page bar: < (15, PAGER_Y, 110 x 40), "n / N" (Montserrat 22,
   centred in 200 px at x 140), > (355, PAGER_Y, 110 x 40). Returns the label. */
static lv_obj_t *makePager(lv_obj_t *scr, lv_event_cb_t prevCb, lv_event_cb_t nextCb, lv_obj_t **prev, lv_obj_t **next) {
  *prev = makeBtn(scr, 15, PAGER_Y, 110, 40);
  makeBtnLabel(*prev, &lv_font_montserrat_24, LV_SYMBOL_LEFT);
  lv_obj_add_event_cb(*prev, prevCb, LV_EVENT_CLICKED, NULL);
  menuRegBtn(*prev);
  *next = makeBtn(scr, 355, PAGER_Y, 110, 40);
  makeBtnLabel(*next, &lv_font_montserrat_24, LV_SYMBOL_RIGHT);
  lv_obj_add_event_cb(*next, nextCb, LV_EVENT_CLICKED, NULL);
  menuRegBtn(*next);
  lv_obj_t *l = makeLabel(scr, &lv_font_montserrat_22, 140, PAGER_Y + 9, "");
  lv_obj_set_width(l, 200);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  return l;
}

/* ---- v1.0.20-DD43-M9N CHANGE 1 — one builder per on-demand menu screen, run by childReady()
   when the screen is opened (all of this was inside buildOptionsUI() and
   ran once at start-up) ---- */
/* v1.1.2-43-M9N CHANGE 1 — SPEED CHIME, the only hidden screen in the firmware. It is deliberately
   NOT in the menu tree and no tile reaches it: the single way in is an 8.6 s hold on the AUDIBLE
   ALARM label on LIMITS, and BACK returns there. The setting it writes survives a power cycle like
   any other, but the door stays shut — F RESET restores CFG_DEFAULTS and closes it again. */
/* v1.1.4-43-M9N CHANGE 2 — tap the drawing on KINKON to hear one strike. Sets a request only;
   audibleTick() decides whether it is allowed to sound and when it ends. */
static void kkPreview_cb(lv_event_t *e) {
  (void)e;
  if (!cfg.audible) return;   /* master mute, no exceptions */
  if (kkPreviewUntil) return; /* already sounding: a further tap is ignored, never a clipped restart */
  uint32_t until = millis() + KK_PREVIEW_MS;
  kkPreviewUntil = until ? until : 1u; /* 0 is the "not sounding" sentinel */
}

static void buildChimeScr() {
  /* v1.1.3-43-M9N CHANGE 1 — was "SPEED CHIME". menuScreen() sets the title in
     montserrat_22 at x 15 and the CONFIRM button starts at x 135, so a title has 120 px.
     "SPEED CHIME" measures 159.50 px and was drawn under the button, reading "SPEED CH"
     (116.94 px) on the unit. "KINKON" is 92.69 px, fits with 27 px to spare, and matches
     the キンコン set into the artwork. */
  scr_chime = menuScreen("KINKON", confirm_chime_cb, &btnChimeConfirm, &scr_limits);
  static const lv_image_dsc_t kk_dsc = {
    .header = {
      .cf = LV_COLOR_FORMAT_RGB565,
      .w = KINKON_ART_W,
      .h = KINKON_ART_H,
    },
    .data_size = KINKON_ART_W * KINKON_ART_H * 2,
    .data = kinkon_art_rgb565,
  };
  lv_obj_t *img = lv_image_create(scr_chime);
  lv_image_set_src(img, &kk_dsc);
  lv_obj_set_pos(img, 6, 68);
  lv_obj_add_flag(img, LV_OBJ_FLAG_CLICKABLE); /* v1.1.4-43-M9N CHANGE 2 — the drawing previews the chime */
  lv_obj_add_event_cb(img, kkPreview_cb, LV_EVENT_CLICKED, NULL);
  makeLabel(scr_chime, &lv_font_montserrat_18, 258, 76, "CHIME AT");
  /* v1.1.4-43-M9N CHANGE 1 — both figures in montserrat_22. They were montserrat_24 and
     montserrat_18, which read as a value and a footnote rather than as two units of the same
     thing. The column runs from x 258 to the right edge of the OFF toggle at x 468, so 210 px:
     at montserrat_24 the pair needs 217.44 px with a 12 px gap and does not fit, and stacking
     them at that size would run into the toggles at y 136. montserrat_22 needs 200.38 px and
     fits, and it is already compiled in (LV_FONT_MONTSERRAT_22 = 1, used for menu titles), so
     it costs no flash — montserrat_20 would have fitted too but is disabled and would have
     pulled a whole font in for one label. Same font means one baseline, so both sit at y 98:
     "100 km/h" is 103.00 px and ends at x 361.00, "62 mph" is 85.38 px from x 375 and ends at
     x 460.38, inside the toggle edge. 62 mph is 99.78 km/h; the trip point is 100 km/h exactly
     and kinkonRinging() is unchanged. */
  makeLabel(scr_chime, &lv_font_montserrat_22, 258, 98, "100 km/h");
  makeLabel(scr_chime, &lv_font_montserrat_22, 375, 98, "62 mph");
  btnKkOn = makeToggle(scr_chime, 258, 136, 102, 42, "ON", TOG_KK_ON);
  btnKkOff = makeToggle(scr_chime, 366, 136, 102, 42, "OFF", TOG_KK_OFF);
  /* v1.1.3-43-M9N CHANGE 3 — was "2515 / 2270 Hz". The two tone frequencies live in
     SEQ_KINKON[] in buzzer.cpp; the screen now labels the number on the line below it.
     Those two figures are the MEASURED ones and no longer what plays: v1.1.4-43-M9N CHANGE 3
     transposed the chime up a fourth. Another reason the screen is better off not quoting them. */
  makeLabel(scr_chime, &lv_font_montserrat_18, 258, 196, "PART NUMBER");
  makeLabel(scr_chime, &lv_font_montserrat_18, 258, 220, "86640-12070");
}

/* v1.1.2-43-M9N CHANGE 1 — the hidden door. LV_EVENT_LONG_PRESSED is no use here: its time is a
   global indev setting shared with every other widget, and 8600 ms is far outside it. So time the
   press stream directly. LV_EVENT_PRESSING arrives repeatedly while the finger is down.
   8600 ms = 8.6 s = 86, which is the whole joke.
   Nothing is shown during the hold — no highlight, no progress. Nine seconds of apparently doing
   nothing is what makes this an easter egg rather than a menu item, and the screen opening is the
   reward. eggFired makes it strictly one open per press. */
static uint32_t eggDownMs = 0;
static bool eggFired = false;

static void egg_hold_cb(lv_event_t *e) {
  lv_event_code_t c = lv_event_get_code(e);
  if (c == LV_EVENT_PRESSED) { eggDownMs = millis(); eggFired = false; }
  else if (c == LV_EVENT_PRESSING) {
    if (!eggFired && eggDownMs && (uint32_t)(millis() - eggDownMs) >= 8600u) {
      eggFired = true;
      eggDownMs = 0;
      pend.kinkon = cfg.kinkon; /* seed the toggle from what is actually stored */
      menuGo(&scr_chime);
    }
  } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
    eggDownMs = 0;
  }
}

static void buildLimitsScr() {
  /* ---- LIMITS ---- */
  scr_limits = menuScreen("LIMITS", confirm_limits_cb, &btnLimitsConfirm, &scr_menu);
  makePmRow(scr_limits, 72, "WARN BELOW", STEP_WB_DN, STEP_WB_UP, &lblWbTxt, &lblWbVal);
  makePmRow(scr_limits, 122, "WARN ABOVE", STEP_WA_DN, STEP_WA_UP, &lblWaTxt, &lblWaVal);
  makeLabel(scr_limits, &lv_font_montserrat_22, 15, 181, "SHOW LIMITS");
  btnShowYes = makeToggle(scr_limits, 262, 172, 102, 42, "YES", TOG_SHOW_YES);
  btnShowNo = makeToggle(scr_limits, 370, 172, 102, 42, "NO", TOG_SHOW_NO);
  lv_obj_t *lblAud = makeLabel(scr_limits, &lv_font_montserrat_22, 15, 231, "AUDIBLE ALARM"); /* v1.0.38-43-M9N CHANGE 1 — label text only, was "AUDIBLE" */
  /* v1.1.2-43-M9N CHANGE 1 — and, since v1.1.2, the hidden door. This label had no handler and is
     not otherwise clickable, so nothing competes for the gesture and no existing behaviour moves.
     The hit area is sized to the words only: any larger and a stray thumb finds it by accident. */
  lv_obj_set_size(lblAud, 196, 34);
  lv_obj_add_flag(lblAud, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(lblAud, egg_hold_cb, LV_EVENT_ALL, NULL);
  btnAudOn = makeToggle(scr_limits, 262, 222, 102, 42, "ON", TOG_AUD_ON);
  btnAudOff = makeToggle(scr_limits, 370, 222, 102, 42, "OFF", TOG_AUD_OFF);
}

static void buildModeScr() {
  /* ---- MODE ---- */
  scr_mode = menuScreen("MODE", confirm_mode_cb, &btnModeConfirm, &scr_menu);
  btnModeLimit = makeToggle(scr_mode, 15, 72, 146, 46, "LIMIT", TOG_MODE_LIMIT);
  btnModeSpeedo = makeToggle(scr_mode, 167, 72, 146, 46, "SPEEDO", TOG_MODE_SPEEDO);
  btnModeRecce = makeToggle(scr_mode, 319, 72, 146, 46, "RECCE", TOG_MODE_RECCE);
  lblRecUnitTxt = makeLabel(scr_mode, &lv_font_montserrat_22, 15, 139, "RECCE UNIT");
  btnRecYd = makeToggle(scr_mode, 221, 130, 119, 42, "YARDS", TOG_REC_YD);
  btnRecM = makeToggle(scr_mode, 346, 130, 119, 42, "METERS", TOG_REC_M);
  lblRoundTxt = makeLabel(scr_mode, &lv_font_montserrat_22, 15, 189, "ROUND TO 10");
  btnRoundYes = makeToggle(scr_mode, 221, 180, 119, 42, "YES", TOG_ROUND_YES);
  btnRoundNo = makeToggle(scr_mode, 346, 180, 119, 42, "NO", TOG_ROUND_NO);
  lblClearTxt = makeLabel(scr_mode, &lv_font_montserrat_22, 15, 235, "CLEAR BTN"); /* v1.0.31-DD43-M9N CHANGE 1 */
  btnOneP = makeToggle(scr_mode, 221, 226, 119, 42, "1-PRESS", TOG_ONE_PRESS);
  btnTwoP = makeToggle(scr_mode, 346, 226, 119, 42, "2-PRESS", TOG_TWO_PRESS);
}

static void buildDisplayScr() {
  /* v1.0.33-DD43-M9N CHANGE 2 — four tiles in ONE row at 102 px: 4*102 + 3*10 = 438 -> 21 px
     margins, the same tile geometry already shipping on the 3.5" logger MENU. A second row of
     107 px tiles would start at y = 187 and end at y = 294 on a 272 px panel, so GAUGE could not
     go underneath; one row of four is the only arrangement that fits. Touch target 102 x 107 px
     is about 20.2 x 21.2 mm here (0.198 mm/px), i.e. taller than every 92 px MENU tile. */
  const int32_t TW = 102, HGAP = 10;
  const int32_t X0 = 21, X1 = X0 + TW + HGAP, X2 = X1 + TW + HGAP, X3 = X2 + TW + HGAP;
  /* ---- DISPLAY: BRIGHT | THEME | FONT | GAUGE ---- */
  scr_display = menuScreen("DISPLAY", NULL, NULL, &scr_menu);
  lv_obj_t *tileBright = makeTile(scr_display, X0, 68, TW, 107, NULL, true);
  lv_obj_add_event_cb(tileBright, bright_cb, LV_EVENT_SHORT_CLICKED, NULL);
  lv_obj_add_event_cb(tileBright, bright_cb, LV_EVENT_LONG_PRESSED, NULL);
  lv_obj_add_event_cb(tileBright, bright_cb, LV_EVENT_LONG_PRESSED_REPEAT, NULL);
  lv_obj_add_event_cb(tileBright, step_release_cb, LV_EVENT_RELEASED, NULL);
  lv_obj_add_event_cb(tileBright, step_release_cb, LV_EVENT_PRESS_LOST, NULL);
  lv_obj_add_event_cb(tileBright, step_release_cb, LV_EVENT_CLICKED, NULL);
  tileLabel(tileBright, &fa_circle_half_48, FA_CIRCLE_HALF_SYMBOL);
  lblBrightPct = tileLabel(tileBright, &lv_font_montserrat_16, "");
  lv_obj_set_width(lblBrightPct, TW);
  lv_obj_t *tileTheme = makeTile(scr_display, X1, 68, TW, 107, open_theme_cb, true);
  tileLabel(tileTheme, &lv_font_montserrat_48, LV_SYMBOL_EYE_OPEN);
  tileLabel(tileTheme, &lv_font_montserrat_16, "THEME");
  lblThemeName = tileLabel(tileTheme, &lv_font_montserrat_16, "");
  lv_obj_t *tileFont = makeTile(scr_display, X2, 68, TW, 107, open_font_cb, true);
  tileLabel(tileFont, &fa_font_48, FA_FONT_SYMBOL);
  tileLabel(tileFont, &lv_font_montserrat_16, "FONT");
  lblFontName = tileLabel(tileFont, &lv_font_montserrat_16, "");
  /* v1.0.33-DD43-M9N CHANGE 2 — GAUGE was a MENU tile (v1.0.13 CHANGE 1). It selects a display
     face, so it belongs with the other display settings; the 3.5" already keeps LAYOUT here.
     Carried over verbatim: same icon, same caption, same open_gauge_cb. No value label is added
     (BRIGHT, THEME and FONT each show one) — that would be new behaviour, not a move. */
  lv_obj_t *tileGauge = makeTile(scr_display, X3, 68, TW, 107, open_gauge_cb, true);
  tileLabel(tileGauge, &fa_tachometer_48, FA_TACHOMETER_SYMBOL);
  tileLabel(tileGauge, &lv_font_montserrat_16, "GAUGE");
}

static void buildThemeScr() {
  /* ---- THEME: v1.0.24-DD43-M9N CHANGE 1 — tiles 142 x 46, 3 x 3 a page, and the page bar (was a
     scrolling list of rows: 5 swatches (bg, fg, btn, tile, gps) + name). themeList
     holds only the tiles, in theme order, so its child index is the theme index.
     Each tile: name (child 0), button / tile / GPS chips (children 1-3), check
     mark (child 4, last). ---- */
  scr_theme = menuScreen("THEME", confirm_theme_cb, &btnThemeConfirm, &scr_display);
  themeList = makePickerGrid(scr_theme, 63, PAGER_Y - 63); /* y 63-225 */
  const int32_t rowH = (PAGER_Y - 6 - 70 - 12) / 3; /* 46 */
  for (uint8_t i = 0; i < NUM_THEMES; i++) {
    uint8_t k = (uint8_t)(i % 9); /* place on its page */
    lv_obj_t *tile = makePickerTile(themeList, 15 + (k % 3) * 154, 7 + (k / 3) * (rowH + 6), 142, rowH, i, theme_row_cb); /* screen y 70 / 122 / 174 */
    lv_obj_set_style_bg_color(tile, lv_color_hex(THEMES[i].bg), 0);
    lv_obj_set_style_border_width(tile, 1, 0);
    lv_obj_set_style_outline_width(tile, 0, 0);
    lv_obj_set_style_outline_pad(tile, 2, 0);
    lv_obj_t *lbl = makeLabel(tile, &lv_font_montserrat_16, 8, 5, THEME_NAMES[i]); /* name in its own text colour */
    lv_obj_set_style_text_color(lbl, lv_color_hex(THEMES[i].fg), 0);
    const uint32_t chipColours[3] = { THEMES[i].btn, THEMES[i].tile, THEMES[i].gps };
    for (uint8_t c = 0; c < 3; c++) {
      lv_obj_t *o = lv_obj_create(tile);
      lv_obj_remove_style_all(o);
      lv_obj_set_size(o, 22, 10);
      lv_obj_set_pos(o, 8 + c * 26, rowH - 16);
      lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
      lv_obj_set_style_bg_color(o, lv_color_hex(chipColours[c]), 0);
      lv_obj_set_style_border_color(o, lv_color_hex(THEMES[i].fg), 0);
      lv_obj_set_style_border_width(o, 1, 0);
      lv_obj_set_style_radius(o, 2, 0);
      lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    }
    lv_obj_t *ok = makeLabel(tile, &lv_font_montserrat_22, 0, 0, LV_SYMBOL_OK); /* check mark, shown on the picked tile */
    lv_obj_set_style_text_color(ok, lv_color_hex(THEMES[i].fg), 0);
    lv_obj_align(ok, LV_ALIGN_RIGHT_MID, -8, 4);
    lv_obj_add_flag(ok, LV_OBJ_FLAG_HIDDEN);
  }
  lblThemePage = makePager(scr_theme, theme_prev_cb, theme_next_cb, &btnThemePrev, &btnThemeNext);
  themeShowPage(0);
}

static void buildFontScr() {
  /* ---- FONT: v1.0.24-DD43-M9N CHANGE 1 — tiles 222 x 44, 2 x 4 on one page (was a scrolling
     list of rows "NAME 420 69", each in its font). Each tile: "420" in the font
     (child 0) and the font name (child 1). ---- */
  scr_font = menuScreen("FONT", confirm_font_cb, &btnFontConfirm, &scr_display);
  fontList = makePickerGrid(scr_font, 66, LCD_V_RES - 66); /* y 66-271 */
  const int32_t rowH = (LCD_V_RES - 6 - 70 - 18) / 4; /* 44 */
  for (uint8_t i = 0; i < NUM_FONTS; i++) {
    lv_obj_t *tile = makePickerTile(fontList, 15 + (i % 2) * 228, 4 + (i / 2) * (rowH + 6), 222, rowH, i, font_row_cb); /* screen y 70 / 120 / 170 / 220 */
    lv_obj_set_style_border_width(tile, 2, 0);
    lv_obj_t *smp = makeLabel(tile, LIST_FONTS[i], 0, 0, "420");
    lv_obj_align(smp, LV_ALIGN_LEFT_MID, 8, 0);
    lv_obj_t *nm = makeLabel(tile, &lv_font_montserrat_16, 0, 0, FONT_NAMES[i]);
    lv_obj_set_width(nm, 112);
    lv_label_set_long_mode(nm, LV_LABEL_LONG_WRAP);
    lv_obj_align(nm, LV_ALIGN_RIGHT_MID, -6, 0);
  }
}

static void buildLinkScr() {
  /* ---- v1.0.12-DD43-M9N CHANGE 1 — LINK: what arrives from the 3.5" (read only) ---- */
  scr_link = menuScreen("LINK", NULL, NULL, &scr_menu);
  static const char *const linkKeys[6] = { "SIGNAL", "GPS FIX", "SPEED", "DISTANCE", "LINES", "BUTTON" };
  lv_obj_t **linkVals[6] = { &lblLinkSig, &lblLinkFix, &lblLinkSpd, &lblLinkDist, &lblLinkLines, &lblLinkBtn };
  for (uint8_t i = 0; i < 6; i++) {
    makeLabel(scr_link, &lv_font_montserrat_22, 15, 68 + i * 33, linkKeys[i]);
    *linkVals[i] = makeLabel(scr_link, &lv_font_montserrat_22, 180, 68 + i * 33, "--");
  }
  lblLinkSpdUnit = makeLabel(scr_link, &lv_font_montserrat_22, 345, 68 + 2 * 33, ""); /* v1.0.15-DD43-M9N CHANGE 1 — second column */
  lblLinkBad = makeLabel(scr_link, &lv_font_montserrat_22, 345, 68 + 4 * 33, "");
  lblLinkWired = makeLabel(scr_link, &lv_font_montserrat_22, 345, 68 + 5 * 33, "");
}

static void buildFresetScr() {
  /* ---- v1.0.12-DD43-M9N CHANGE 1 — RESET / REBOOT (3.5" buildFResetUI, y positions for 272 px) ---- */
  scr_freset = menuScreen("RESET / REBOOT", NULL, NULL, &scr_menu);
  lv_obj_add_event_cb(scr_freset, freset_unload_cb, LV_EVENT_SCREEN_UNLOAD_START, NULL);
  lblFresetWarning = makeLabel(scr_freset, &lv_font_montserrat_18, 15, 72,
                               "REBOOT restarts the unit (like RST).\nF RESET erases all saved data.\nThis cannot be undone.");
  lv_obj_set_size(lblFresetWarning, 450, 76);
  lv_obj_set_style_text_align(lblFresetWarning, LV_TEXT_ALIGN_CENTER, 0);
  lblFresetStatus = makeLabel(scr_freset, &lv_font_montserrat_22, 15, 152, "");
  lv_obj_set_size(lblFresetStatus, 450, 32);
  lv_obj_set_style_text_align(lblFresetStatus, LV_TEXT_ALIGN_CENTER, 0);
  btnFresetReboot = makeBtn(scr_freset, 15, 204, 215, 59);
  makeBtnLabel(btnFresetReboot, &lv_font_montserrat_24, LV_SYMBOL_REFRESH " REBOOT");
  lv_obj_add_event_cb(btnFresetReboot, reboot_freset_cb, LV_EVENT_CLICKED, NULL);
  menuRegBtn(btnFresetReboot);
  btnFresetConfirm = makeBtn(scr_freset, 250, 204, 215, 59);
  lv_obj_set_style_bg_color(btnFresetConfirm, lv_color_hex(0x8B0000), 0);
  lv_obj_set_style_bg_color(btnFresetConfirm, lv_color_hex(0x5A0000), LV_STATE_PRESSED);
  makeBtnLabel(btnFresetConfirm, &lv_font_montserrat_24, LV_SYMBOL_WARNING " F RESET");
  lv_obj_add_event_cb(btnFresetConfirm, ask_freset_cb, LV_EVENT_CLICKED, NULL);
  /* v1.1.0-43-M9N CHANGE 2 — the confirm pop-up this function used to create here (backdrop, panel,
     title, message, CANCEL and the two CONFIRMs) is now buildConfirmPop(), on lv_layer_top(). The
     amber REBOOT confirm and the dark red F RESET confirm keep their colours there, and neither is
     flagged MENU_FLAG_BTN, for the reason v1.0.37-DD43-M9N CHANGE 1 gave. This screen is no longer
     reachable from MENU (its tile opens POWER); the builder is kept so nothing that names it breaks. */
  buildConfirmPop();
}

static void buildGaugeScr() {
  /* v1.0.33-DD43-M9N CHANGE 2 — BACK returns to DISPLAY, which is where GAUGE is opened from
     now; the same idiom THEME and FONT already use. scr_display may have been freed by menuGo()
     on the way in, and nav_cb -> menuGo() -> childReady() rebuilds it on demand. */
  scr_gauge = menuScreen("GAUGE", confirm_gauge_cb, &btnGaugeConfirm, &scr_display);
  for (uint8_t i = 0; i < NUM_GAUGES; i++) {
    lv_obj_t *t = makeTile(scr_gauge, 12 + (i % 3) * 156, 68 + (i / 3) * 102, 144, 96, NULL, true);
    lv_obj_add_event_cb(t, gauge_tile_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
    lv_obj_set_style_border_color(t, lv_color_hex(COL_CONFIRM_DIRTY), 0);
    lv_obj_set_style_border_opa(t, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_row(t, 2, 0);
    lv_obj_t *p = lv_obj_create(t);
    lv_obj_remove_style_all(p);
    lv_obj_set_size(p, 120, 60);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(p, gauge_preview_cb, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)i);
    tileLabel(t, &lv_font_montserrat_16, GAUGE_NAMES[i]);
    gaugeTile[i] = t;
  }
}

/* ============================================================================
   v1.1.0-43-M9N CHANGE 2 — POWER (MENU > PWR/RST), as the 3.5" v1.3.0 / v1.3.2. Five tiles on the
   MENU's own grid, because this panel is 272 px tall and a second row of the 3.5"'s 107 px tiles
   would end at y 294: three across at 132 x 92 (x 30 / 174 / 318, y 68) — source, CHARGED, USAGE —
   and two centred beneath (x 102 / 246, y 170) — F RESET and REBOOT. The source tile writes the
   same batUsb flag the pill's pop-up writes. There is no SHUT DOWN: the unit has a power button. */
static void powerRefresh() {
  if (!scr_power || !capPwrSrc) return;
  lv_label_set_text(capPwrSrc, batUsb ? "WIRED" : "BATTERY");
  if (iconPwrSrc) lv_label_set_text(iconPwrSrc, batUsb ? LV_SYMBOL_USB : LV_SYMBOL_BATTERY_2);
}

static void pwrSrc_cb(lv_event_t *e) {
  (void)e;
  batUsb = !batUsb;
  batTickMs = millis();
  batSave();
  if (batWarnActive) batWarnHide(); /* switching to WIRED answers the warning */
  batRefresh();
  powerRefresh();
}

static void pwrCharged_cb(lv_event_t *e) {
  (void)e;
  batShowPopup();
}

static void buildPowerScr() {
  const int32_t TW = 132, TH = 92, HGAP = 12;
  const int32_t X0 = 30, X1 = X0 + TW + HGAP, X2 = X1 + TW + HGAP;
  const int32_t R2X0 = (480 - (2 * TW + HGAP)) / 2, R2X1 = R2X0 + TW + HGAP;
  scr_power = menuScreen("POWER", NULL, NULL, &scr_menu);
  lv_obj_t *tSrc = makeTile(scr_power, X0, 68, TW, TH, pwrSrc_cb, true);
  iconPwrSrc = tileLabel(tSrc, &lv_font_montserrat_48, LV_SYMBOL_USB);
  capPwrSrc = tileLabel(tSrc, &lv_font_montserrat_16, "");
  lv_obj_t *tChg = makeTile(scr_power, X1, 68, TW, TH, pwrCharged_cb, true);
  tileLabel(tChg, &lv_font_montserrat_48, LV_SYMBOL_BATTERY_FULL);
  tileLabel(tChg, &lv_font_montserrat_16, "CHARGED");
  lv_obj_t *tUse = makeTile(scr_power, X2, 68, TW, TH, NULL, true);
  lv_obj_add_event_cb(tUse, nav_cb, LV_EVENT_CLICKED, &scr_usage);
  tileLabel(tUse, &lv_font_montserrat_48, LV_SYMBOL_LIST);
  tileLabel(tUse, &lv_font_montserrat_16, "USAGE");
  /* F RESET and REBOOT keep the colours of their own CONFIRM buttons, and are not themed. Each
     raises its confirm directly (showFresetPopup() builds the pop-up on first use). */
  lv_obj_t *tFr = makeTile(scr_power, R2X0, 170, TW, TH, ask_freset_cb, false);
  lv_obj_set_style_bg_color(tFr, lv_color_hex(0x8B0000), 0);
  lv_obj_set_style_bg_color(tFr, lv_color_hex(0x5A0000), LV_STATE_PRESSED);
  tileLabel(tFr, &lv_font_montserrat_48, LV_SYMBOL_WARNING);
  tileLabel(tFr, &lv_font_montserrat_16, "F RESET");
  lv_obj_t *tRb = makeTile(scr_power, R2X1, 170, TW, TH, reboot_freset_cb, false);
  lv_obj_set_style_bg_color(tRb, lv_color_hex(0xB36B00), 0);
  lv_obj_set_style_bg_color(tRb, lv_color_hex(0x8A5200), LV_STATE_PRESSED);
  tileLabel(tRb, &lv_font_montserrat_48, LV_SYMBOL_REFRESH);
  tileLabel(tRb, &lv_font_montserrat_16, "REBOOT");
  powerRefresh();
}

/* v1.1.0-43-M9N CHANGE 6 — USAGE (POWER > USAGE): four rows and REPLACE BATTERY. Rows at
   y 72 + 30 n (72 .. 162), key at x 21, value right-aligned to x 459; the button at y 204. */
static void usageRefresh() {
  if (!scr_usage || !lblUsageVal[0]) return;
  static const char *const MON[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
  char b[24];
  /* v1.1.1-43-M9N CHANGE 2 — the two date rows. "Tracking since" is stored and never changes once
     set. "Battery age" needs TODAY, which only the link can supply, so it reads "--" whenever the
     date is not being refreshed rather than counting from a stale one. */
  uint32_t sm = (useSince / 100u) % 100u;
  if (useSince && sm >= 1u && sm <= 12u) {
    snprintf(b, sizeof b, "%lu %s %lu", (unsigned long)(useSince % 100u), MON[sm - 1], (unsigned long)(useSince / 10000u));
  } else {
    snprintf(b, sizeof b, "needs link date");
  }
  lv_label_set_text(lblUsageVal[0], b);
  if (useSince && linkDateFresh()) {
    int32_t days = usageDayNo(linkDateYmd) - usageDayNo(useSince);
    if (days < 0) days = 0;
    snprintf(b, sizeof b, "%ld %s", (long)days, days == 1 ? "day" : "days");
  } else {
    snprintf(b, sizeof b, "--");
  }
  lv_label_set_text(lblUsageVal[1], b);
  snprintf(b, sizeof b, "%luh %02lum", (unsigned long)(useOnSec / 3600u), (unsigned long)((useOnSec / 60u) % 60u));
  lv_label_set_text(lblUsageVal[2], b);
  snprintf(b, sizeof b, "%luh %02lum", (unsigned long)(useBatSec / 3600u), (unsigned long)((useBatSec / 60u) % 60u));
  lv_label_set_text(lblUsageVal[3], b);
  snprintf(b, sizeof b, "%lu", (unsigned long)useChg);
  lv_label_set_text(lblUsageVal[4], b);
  /* v1.1.1-43-M9N CHANGE 1 — whole mAh below 1 Ah: one decimal of an amp-hour is a 100 mAh step,
     which this unit takes about 20 minutes to draw, so a new ledger read "0.0 Ah" for a third of an
     hour on battery and looked broken. */
  if (useMahWhole < 1000u) snprintf(b, sizeof b, "%lu mAh", (unsigned long)useMahWhole);
  else snprintf(b, sizeof b, "%lu.%lu Ah", (unsigned long)(useMahWhole / 1000u), (unsigned long)((useMahWhole % 1000u) / 100u));
  lv_label_set_text(lblUsageVal[5], b);
}

/* v1.1.1-43-M9N CHANGE 2 — six rows on a 272 px panel. The 3.5" has 320 px and spaces its rows at
   30 px from y 72; here that would put the last row at y 222 and leave no room for the button. At
   26 px from y 70 the rows end at y 221 (montserrat_18 is 21 px tall) and the 42 px button runs
   226-268, clear of the bottom edge. */
#define USAGE_Y0 70
#define USAGE_DY 26
static void buildUsageScr() {
  static const char *const KEY[USAGE_ROWS] = { "Tracking since", "Battery age", "Powered on", "On battery", "Charges", "Modelled use" };
  scr_usage = menuScreen("USAGE", NULL, NULL, &scr_power); /* BACK rebuilds POWER on demand, as GAUGE does DISPLAY */
  for (uint8_t r = 0; r < USAGE_ROWS; r++) {
    makeLabel(scr_usage, &lv_font_montserrat_18, 21, USAGE_Y0 + USAGE_DY * r, KEY[r]);
    lblUsageVal[r] = makeLabel(scr_usage, &lv_font_montserrat_18, 240, USAGE_Y0 + USAGE_DY * r, "");
    lv_obj_set_size(lblUsageVal[r], 219, 24);
    lv_obj_set_style_text_align(lblUsageVal[r], LV_TEXT_ALIGN_RIGHT, 0);
  }
  /* v1.2.0-43-M9N CHANGE 1 — was REPLACE BATTERY in dark red, which raised the confirm at once. The
     battery is not for the owner to replace, so this is BATTERY SERVICE, an ordinary themed button:
     it clears nothing itself. The reset is behind the service code (svc_key_cb). */
  lv_obj_t *bSvc = makeBtn(scr_usage, 100, 226, 280, 42); /* v1.1.1-43-M9N CHANGE 2 — was (100, 204, 280, 55) */
  makeBtnLabel(bSvc, &lv_font_montserrat_22, "BATTERY SERVICE");
  lv_obj_add_event_cb(bSvc, nav_cb, LV_EVENT_CLICKED, &scr_batsvc);
  menuRegBtn(bSvc);
  usageRefresh();
}

/* ============================================================================
   v1.2.0-43-M9N CHANGE 1 — BATTERY SERVICE and SERVICE CODE, as the 3.5" v1.7.0.
   USAGE > BATTERY SERVICE says who replaces the battery and how to reach them; SERVICE CODE on it
   opens a keypad; the right code raises the REPLACE BATTERY confirm that USAGE used to raise
   directly. The rules (three tries, five minutes, where the code is kept) are in service_code.h.
   The panel is 48 px shorter than the 3.5", so the keys are 47 px tall (55 there). =============== */
static char svcEntry[SVC_DIGITS + 1] = { 0 };
static uint8_t svcEntryN = 0;
static bool svcSaidWrong = false;
static bool svcWaitShown = false; /* the keypad is showing the countdown */

/* This unit has no hotspot, so its name is made from its own MAC address, in the 3.5" form. */
static const char *svcUnitName() {
  static char n[16] = { 0 };
  if (!n[0]) {
    uint64_t m = ESP.getEfuseMac(); /* byte 0 is the first of the address */
    snprintf(n, sizeof n, "ALTURA-%02X%02X", (unsigned)((m >> 32) & 0xFF), (unsigned)((m >> 40) & 0xFF));
  }
  return n;
}

/* The boxes, the message and which keys answer. */
static void svcRefresh() {
  if (!scr_svccode) return;
  const Theme &t = THEMES[cfg.theme];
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
    styleBtn(svcKey[i], ok && on ? t.tile : t.btn);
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
  uint8_t k = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
  if (k == SVC_KEYS - 1) {
    if (svcEntryN != SVC_DIGITS) return;
    uint8_t res = svcTry(svcEntry);
    svcEntryClear();
    svcSaidWrong = res == SVC_WRONG;
    svcRefresh();
    if (res == SVC_OK) showFresetPopup(POP_REPLACE);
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
  svcTimer = NULL;
  svcEntryClear();
}

static void buildSvcCodeScr() {
  scr_svccode = menuScreen("SERVICE CODE", NULL, NULL, &scr_batsvc);
  makeLabel(scr_svccode, &lv_font_montserrat_18, 21, 66, "For authorized repair\nafter a new battery\nhas been fitted.");
  for (uint8_t i = 0; i < SVC_DIGITS; i++) {
    lv_obj_t *b = lv_obj_create(scr_svccode);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, 31, 38);
    lv_obj_set_pos(b, 21 + i * 36, 134);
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
  lblScMsg = makeLabel(scr_svccode, &lv_font_montserrat_18, 21, 178, "");
  char u[32];
  snprintf(u, sizeof u, "Unit %s", svcUnitName());
  makeLabel(scr_svccode, &lv_font_montserrat_18, 21, 246, u);
  static const char *const K[SVC_KEYS] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", LV_SYMBOL_BACKSPACE, "0", LV_SYMBOL_OK };
  for (uint8_t i = 0; i < SVC_KEYS; i++) {
    svcKey[i] = makeBtn(scr_svccode, 252 + (i % 3) * 74, 68 + (i / 3) * 51, 68, 47);
    makeBtnLabel(svcKey[i], &lv_font_montserrat_24, K[i]);
    lv_obj_add_event_cb(svcKey[i], svc_key_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
  }
  svcEntryClear();
  svcSaidWrong = false;
  if (!svcTimer) svcTimer = lv_timer_create(svc_tick_cb, 500, NULL);
  lv_obj_add_event_cb(scr_svccode, svc_gone_cb, LV_EVENT_DELETE, NULL);
}

static void buildBatSvcScr() {
  scr_batsvc = menuScreen("BATTERY SERVICE", NULL, NULL, &scr_usage);
  makeLabel(scr_batsvc, &lv_font_montserrat_18, 21, 70, "The battery is built in and is not designed to be\nreplaced by the user.");
  makeLabel(scr_batsvc, &lv_font_montserrat_18, 21, 117, "If your battery needs replacement, please\ncontact us. We will be happy to help.");
  lv_obj_t *m = makeLabel(scr_batsvc, &lv_font_montserrat_24, 21, 165, "support@alturarally.com");
  lv_obj_set_width(m, 438);
  lv_obj_set_style_text_align(m, LV_TEXT_ALIGN_CENTER, 0);
  char u[32];
  snprintf(u, sizeof u, "Unit %s", svcUnitName());
  lv_obj_t *n = makeLabel(scr_batsvc, &lv_font_montserrat_18, 21, 196, u);
  lv_obj_set_width(n, 438);
  lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t *b = makeBtn(scr_batsvc, 100, 226, 280, 42);
  makeBtnLabel(b, &lv_font_montserrat_22, "SERVICE CODE");
  lv_obj_add_event_cb(b, nav_cb, LV_EVENT_CLICKED, &scr_svccode);
  menuRegBtn(b);
}

/* USB serial: only the "K" command (service_code.h), for the first-flash tool. */
static void svcSerialPoll() {
  static char cmd[12];
  static uint8_t cn = 0;
  while (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch == '\r') continue;
    if (ch != '\n') { if (cn < sizeof cmd - 1) cmd[cn++] = ch; continue; }
    cmd[cn] = 0;
    cn = 0;
    if (cmd[0] == 'K') svcSerial(cmd + 1, svcUnitName());
  }
}

/* v1.0.20-DD43-M9N CHANGE 1 — builds MENU only (with its five tiles; six until v1.0.33-DD43-M9N CHANGE 1 moved GAUGE to DISPLAY); the other screens are built by the build*Scr() functions above */
static void buildOptionsUI() {
  pend = cfg;
  const int32_t TW = 132, HGAP = 12;
  const int32_t X0 = 30, X1 = X0 + TW + HGAP, X2 = X1 + TW + HGAP;
  /* v1.0.33-DD43-M9N CHANGE 1 — row 2 holds two tiles now that GAUGE has moved to DISPLAY, so it
     is centred: 2*132 + 12 = 276 -> (480 - 276) / 2 = 102. Two reasons, both layout: the grid
     keeps a symmetric outline instead of a 3-then-2 ragged corner, and F RST/RBT leaves the
     bottom-right corner, which is where the eye and thumb expect a safe CONFIRM. The pop-up
     confirm on F RESET / REBOOT is unchanged — this is about reflex position, not about risk. */
  const int32_t R2X0 = (480 - (2 * TW + HGAP)) / 2, R2X1 = R2X0 + TW + HGAP;

  /* ---- MENU ---- */
  scr_menu = menuScreen("MENU", NULL, NULL, &scr_speed);
  lblMenuVersion = makeLabel(scr_menu, &lv_font_montserrat_12, 90, 24, MENU_VERSION_TEXT) /* v1.0.17-DD43-M9N CHANGE 1 — was "Altura " FIRMWARE_VERSION */;
  lv_obj_set_width(lblMenuVersion, 226);
  lv_obj_set_style_text_align(lblMenuVersion, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(lblMenuVersion, LV_LABEL_LONG_CLIP);
  /* v1.0.38-43-M9N CHANGE 2 — LIMITS and MODE swap places on menu row 1: LIMITS was X0, MODE was X1.
     Only the x argument of each makeTile() moves. Creation order is unchanged, so limRoundel stays a
     child of tileLimits and travels with it; the tiles are absolutely positioned and do not overlap,
     and there is no lv_group / encoder navigation on this build, so creation order carries no focus
     order to preserve. Callbacks (open_limits_cb / open_mode_cb), sizes, styling and labels untouched. */
  tileLimits = makeTile(scr_menu, X1, 68, TW, 92, open_limits_cb, true);
  limRoundel = lv_obj_create(tileLimits); /* speed-limit roundel with the current limit */
  lv_obj_set_size(limRoundel, 48, 48);
  lv_obj_set_style_radius(limRoundel, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(limRoundel, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(limRoundel, 5, 0);
  lv_obj_set_style_border_color(limRoundel, lv_color_hex(0xD9D9D9), 0);
  lv_obj_set_style_pad_all(limRoundel, 0, 0);
  lv_obj_clear_flag(limRoundel, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(limRoundel, LV_OBJ_FLAG_CLICKABLE); /* the tap goes to the tile */
  lblLimRoundel = lv_label_create(limRoundel);
  lv_obj_set_style_text_font(lblLimRoundel, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(lblLimRoundel, lv_color_hex(0xD9D9D9), 0);
  lv_label_set_text(lblLimRoundel, "");
  lv_obj_center(lblLimRoundel);
  tileLabel(tileLimits, &lv_font_montserrat_16, "LIMITS");
  lv_obj_t *tileMode = makeTile(scr_menu, X0, 68, TW, 92, open_mode_cb, true); /* v1.0.38-43-M9N CHANGE 2 — was X1 */
  tileLabel(tileMode, &lv_font_montserrat_48, LV_SYMBOL_LIST);
  tileLabel(tileMode, &lv_font_montserrat_16, "MODE");
  lv_obj_t *tileDisplay = makeTile(scr_menu, X2, 68, TW, 92, NULL, true);
  tileLabel(tileDisplay, &fa_desktop_48, FA_DESKTOP_SYMBOL);
  tileLabel(tileDisplay, &lv_font_montserrat_16, "DISPLAY");

  /* ---- v1.0.12-DD43-M9N CHANGE 1 — menu row 2: LINK, F RST/RBT (centred, v1.0.33 CHANGE 1) ---- */
  lv_obj_t *tileLink = makeTile(scr_menu, R2X0, 170, TW, 92, open_link_cb, true);
  tileLabel(tileLink, &fa_link_48, FA_LINK_SYMBOL);
  tileLabel(tileLink, &lv_font_montserrat_16, "LINK");
  /* v1.1.0-43-M9N CHANGE 2 — this tile opens POWER (was open_freset_cb -> RESET / REBOOT), and is
     named for its contents: bolt glyph, "PWR/RST" (was the warning triangle and "F RST/RBT").
     Still dark red and unthemed, still at R2X1. F RESET and REBOOT are tiles inside POWER. */
  lv_obj_t *tileFreset = makeTile(scr_menu, R2X1, 170, TW, 92, NULL, false);
  lv_obj_add_event_cb(tileFreset, nav_cb, LV_EVENT_CLICKED, &scr_power);
  lv_obj_set_style_bg_color(tileFreset, lv_color_hex(0x8B0000), 0);
  lv_obj_set_style_bg_color(tileFreset, lv_color_hex(0x5A0000), LV_STATE_PRESSED);
  tileLabel(tileFreset, &lv_font_montserrat_48, LV_SYMBOL_CHARGE);
  tileLabel(tileFreset, &lv_font_montserrat_16, "PWR/RST");

  /* v1.0.33-DD43-M9N CHANGE 1 — the GAUGE tile that stood at X0, 170 (v1.0.13 CHANGE 1) now lives
     on DISPLAY; see CHANGE 2 in buildDisplayScr(). Reaching a gauge face costs one more tap. */

  lv_obj_add_event_cb(tileDisplay, nav_cb, LV_EVENT_CLICKED, &scr_display); /* v1.0.20-DD43-M9N CHANGE 1 — moved from the DISPLAY section; address of the pointer */
  lv_timer_create(link_tick_cb, 250, NULL); /* v1.0.20-DD43-M9N CHANGE 1 — moved from the LINK section; one timer for the whole run */

  /* Navigation */
  lv_obj_add_event_cb(btnMenu, nav_cb, LV_EVENT_CLICKED, &scr_menu);
}

// =====================
// ====== SETUP ========
// =====================
/* v1.0.35-DD43-M9N CHANGE 1 — LVGL warnings and errors into Serial behind the [DD43 LVGL] prefix.
   Registered after lv_init(), which initialises the global the callback pointer lives in.
   The trailing newline is added only when LVGL has not already put one there. */
static void lvglLog_cb(lv_log_level_t level, const char *buf) {
  if (!buf) return;
  size_t n = strlen(buf);
  Serial.printf("[DD43 LVGL %s] %s", level >= LV_LOG_LEVEL_ERROR ? "ERR" : "WARN", buf);
  if (n == 0 || buf[n - 1] != '\n') Serial.println();
}

void setup() {
  gpio_hold_dis((gpio_num_t)LCD_BL_PIN); /* v1.0.4-DD43-M9N CHANGE 1 — release the backstop pin hold */
  Serial.begin(115200);
  Serial.printf("\n[DD43] %s boot\n", FIRMWARE_VERSION);

  loadSettings();
  batRestore(); /* v1.0.3-DD43-M9N CHANGE 1 — battery estimate from NVS */
  usageRestore(); /* v1.1.0-43-M9N CHANGE 6 — USAGE ledger from its own NVS namespace */
  svcBegin(); /* v1.2.0-43-M9N CHANGE 1 — the service code from its own NVS namespace */
  recordResetReason(); /* v1.0.8-DD43 CHANGE 2 */

  /* Backlight off until the first frame is drawn. */
  ledcAttach(LCD_BL_PIN, BL_PWM_FREQ, BL_PWM_RES);
  ledcWrite(LCD_BL_PIN, 0);

  /* v1.0.2-DD43 BUG FIX 1 — create the RGB panel from a task pinned to Core 0 so the
     bounce-buffer interrupt is allocated on Core 0 (LVGL runs on Core 1). Was lcdInit(). */
  {
    static volatile bool lcdReady = false;
    xTaskCreatePinnedToCore([](void *) {
      lcdInit();
      lcdReady = true;
      vTaskDelete(NULL);
    }, "lcdInit", 4096, NULL, 5, NULL, 0);
    while (!lcdReady) delay(1);
  }
  Serial.printf("[DD43] heap internal free %u largest %u | PSRAM free %u\n",
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM)); /* v1.0.2-DD43 BUG FIX 1 */

  /* Touch — TF-card CS held high so the card stays off the shared bus. */
  pinMode(TF_CS_PIN, OUTPUT);
  digitalWrite(TF_CS_PIN, HIGH);
  touchSPI.begin(TP_SCLK_PIN, TP_MISO_PIN, TP_MOSI_PIN, TP_CS_PIN);
  ts.begin(touchSPI);
  ts.setRotation(1); /* v1.0.1-DD43 CHANGE 1 — raw axes for calibration; was 0 */

  /* Speed link */
  Serial1.begin(LINK_BAUD, SERIAL_8N1, LINK_RX_PIN, LINK_TX_PIN);
  pinMode(RECCE_BTN_PIN, INPUT_PULLUP); /* v1.0.10-DD43 CHANGE 1 — Recce start / stop button to GND */
  buzzerInit(BUZZER_PIN); /* v1.0.31-DD43-M9N CHANGE 3 — attached + silenced before anything can set a level */

  /* LVGL */
  lv_init();
  lv_log_register_print_cb(lvglLog_cb); /* v1.0.35-DD43-M9N CHANGE 1 */
  lv_tick_set_cb(lv_tick_cb);
  disp = lv_display_create(LCD_H_RES, LCD_V_RES);
  Serial.printf("[DD43] fb %s, pclk %u Hz\n", lcdFbInSram ? "internal SRAM" : "PSRAM + bounce buffers (fallback)",
                (unsigned)(lcdFbInSram ? LCD_PCLK_HZ_SRAM : LCD_PCLK_HZ_PSRAM)); /* v1.0.3-DD43 BUG FIX 1 */
  /* v1.0.1-DD43-M9N CHANGE 1 — tear-free: one full-screen PSRAM shadow in
     DIRECT mode when the frame buffer is in SRAM and the VSYNC hook is set. */
  if (lcdFbInSram && tfFb && tfVsyncSem) {
    size_t shadowBytes = (size_t)LCD_H_RES * LCD_V_RES * sizeof(uint16_t);
    tfShadow = (uint16_t *)heap_caps_aligned_alloc(4, shadowBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (tfShadow) {
      memcpy(tfShadow, tfFb, shadowBytes); /* start from what is on screen */
      lv_display_set_buffers(disp, tfShadow, NULL, shadowBytes, LV_DISPLAY_RENDER_MODE_DIRECT);
      tfOn = true;
    }
  }
  Serial.printf("[DD43] tear-free %s\n", tfOn ? "ON (PSRAM shadow, VSYNC copy)" : "OFF (partial buffers)");
  if (!tfOn) {
  size_t bufBytes = LCD_H_RES * (lcdFbInSram ? DRAW_BUF_LINES_SRAM : DRAW_BUF_LINES_PSRAM) * sizeof(uint16_t); /* v1.0.3-DD43 BUG FIX 1 */
  void *buf1 = heap_caps_malloc(bufBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  void *buf2 = heap_caps_malloc(bufBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!buf1 || !buf2) {
    Serial.println("[DD43] draw buffer allocation failed");
    esp_restart();
  }
  lv_display_set_buffers(disp, buf1, buf2, bufBytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
  } /* v1.0.1-DD43-M9N CHANGE 1 — end of the fallback path */
  lv_display_set_flush_cb(disp, lv_flush_cb);
  lv_timer_set_period(lv_display_get_refr_timer(disp), 16); /* v1.0.25-DD43-M9N CHANGE 1 — refresh period 33 (LVGL default) → 16 ms */

  indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touch_read);
  lv_indev_set_long_press_time(indev, 400);
  lv_indev_set_long_press_repeat_time(indev, 150);
  lv_timer_set_period(lv_indev_get_read_timer(indev), 20); /* v1.0.4-DD43 CHANGE 3 — touch poll 33 → 20 ms */

  buildSplashUI();
  buildSpeedUI();
  buildOptionsUI();
#ifdef DD43_TOUCH_DIAG
  buildCalUI(); /* v1.0.2-DD43 CHANGE 1 */
#endif
  applyTheme();
  applySpeedFont();
  refreshSpeedSettings();
  refreshOptions();

  lv_screen_load(scr_splash);
  lv_timer_create(ui_update, 40, NULL); /* v1.0.0-DD43-M9N CHANGE 2 — 25 Hz (was 100 ms) */
  lv_timer_create(batTick_cb, 1000, NULL); /* v1.0.3-DD43-M9N CHANGE 1 — battery estimate, 1 s */
  lv_refr_now(NULL);
  blFadeUp(); /* v1.2.1-43-M9N CHANGE 1 — was applyBrightness() */
  enableLoopWDT(); /* v1.0.7-DD43 CHANGE 1 — restart if loop() stalls for 5 s (core feeds it each pass) */
}

// =====================
// ====== LOOP =========
// =====================
/* v1.0.10-DD43 CHANGE 1 — Recce start / stop button on IO37 (to GND). A press
   counts after 6 consecutive low reads (~30 ms at the 5 ms loop); one action
   per press, re-armed after a high read. */
static void recceButtonPoll() {
  static uint8_t lowCount = 0;
  static bool latched = false;
  if (digitalRead(RECCE_BTN_PIN) == LOW) {
    if (lowCount < 255) lowCount++;
    if (!latched && lowCount >= 6) {
      latched = true;
      wiredPressCount++; /* v1.0.15-DD43-M9N CHANGE 2 */
      recceButtonPress();
    }
  } else {
    lowCount = 0;
    latched = false;
  }
}

void loop() {
  linkPoll();
  svcSerialPoll(); /* v1.2.0-43-M9N CHANGE 1 */
  /* v1.0.2-DD43-M9N CHANGE 1 — update on arrival: draw a new reading at once
     instead of on the next 40 ms tick + 33 ms refresh. */
  if (linkNew) {
    linkNew = false;
    ui_update(NULL);
    lv_refr_now(disp);
  }
  recceButtonPoll(); /* v1.0.10-DD43 CHANGE 1 */
  audibleTick();           /* v1.0.31-DD43-M9N CHANGE 3 — level from the latest tick's speed */
  buzzerUpdate(millis());  /* v1.0.31-DD43-M9N CHANGE 3 — advance the pattern, never blocks */
  lv_timer_handler();
  batTouchPoll(); /* v1.1.0-43-M9N CHANGE 4 — opens the low-battery panel after a tap has been delivered */
#ifdef DD43_LINK_DIAG
  static uint32_t lastDiag = 0;
  if (millis() - lastDiag >= 5000) {
    lastDiag = millis();
    Serial.printf("[DD43 LINK] good %lu bad %lu last %.1f mph fix %d age %lu ms | fb %s | int heap %u largest %u | boot: %s | unexpected %lu | dist %lu m good %lu | recce %lu m %s\n",
                  (unsigned long)linkGood, (unsigned long)linkBad, linkMph, linkFix ? 1 : 0,
                  linkEverSeen ? (unsigned long)(millis() - lastLinkMs) : 0UL,
                  lcdFbInSram ? "SRAM" : "PSRAM", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), /* v1.0.3-DD43 CHANGE 2 */
                  resetReasonName((uint8_t)bootReason), (unsigned long)rstCount, /* v1.0.8-DD43 CHANGE 2 — boot reason + stored unexpected restarts */
                  (unsigned long)distLinkM, (unsigned long)distGood, (unsigned long)recceMetres(),
                  recState == REC_COUNTING ? "RUN" : (recState == REC_STOPPED ? "STOP" : "WAIT")); /* v1.0.10-DD43 CHANGE 1 */
    /* v1.0.1-DD43-M9N CHANGE 1 — tear-free timing for the last 5 s */
    Serial.printf("[DD43 TF] %s | %lu refreshes, wait max %lu us, copy max %lu us (%lu px), lines/ms min %lu, timeouts %lu\n",
                  tfOn ? "on" : "off", (unsigned long)tfRefreshes, (unsigned long)tfWaitMaxUs,
                  (unsigned long)tfCopyMaxUs, (unsigned long)tfCopyMaxPx,
                  (unsigned long)(tfLinesPerMsMin == 0xFFFFFFFFu ? 0u : tfLinesPerMsMin), (unsigned long)tfTimeouts);
    tfRefreshes = tfWaitMaxUs = tfCopyMaxUs = tfCopyMaxPx = tfTimeouts = 0;
    tfLinesPerMsMin = 0xFFFFFFFFu;
  }
#endif
  delay(5);
}
