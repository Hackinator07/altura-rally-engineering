/**
 * lv_conf.h – LVGL 9.x config for Elecrow CrowPanel DIS04028H (320x240 landscape, ILI9341, RGB565)
 *
 * Place at: Arduino/libraries/lv_conf.h
 * (one level ABOVE the lvgl folder, NOT inside it)
 *
 * NOTE: Do NOT #include <stdint.h> or anything else here.
 * LVGL v9 has assembly sections that break if stdint.h is included in this file.
 *
 * v1.0.17-NeoGPS: LV_USE_SPAN enabled (1) — TOTAL/TRIP lv_spangroup readouts.
 *   LV_USE_LINE and LV_USE_SCALE remain 0.
 *   lv_scale.c is absent from the PlatformIO LVGL 9.2.2 package.
 *   HDOP zone bar implemented with plain lv_obj rects instead.
 *
 * v1.0.24-NeoGPS: LV_USE_ARC enabled (1) — required by LV_USE_SPINNER.
 *   LV_USE_SPINNER enabled (1) — GPS and HDOP no-fix animated red arc indicators.
 *
 * v1.0.20-NeoGPS: LV_USE_TABLE enabled (1) — GPS diagnostics screen (scr_gps)
 *   refactored from manual lv_label pairs to a single lv_table widget.
 *
 * v1.0.56-NeoGPS: Custom font sentinel migration — _36 → _40.
 *
 *   SYMPTOM — On scr_font, the B612 / DIN1451 / DSEG14 / DSEG7 preview rows
 *     rendered in Montserrat fallback, and selecting/confirming any of those
 *     fonts did not apply them to scr_main. Fonts 5–7 (LCD, Segment7,
 *     ShareTechMono) were unaffected because they use unconditional extern
 *     declarations in the .ino (no sentinel guard).
 *
 *   ROOT CAUSE — The .ino's custom-font block (lines ~1488, 1505, 1522, 1539
 *     in altura_rally_neogps_crowpanel.ino) gates each of the first four
 *     families behind #ifdef LV_FONT_B612_40 / _DIN1451_40 / _DSEG14_40 /
 *     _DSEG7_40. Those sentinels were never defined in lv_conf.h — only the
 *     legacy _36 variants (which were the previous size set) were defined.
 *     Every #ifdef evaluated false, so the #else branch aliased every
 *     FONT_X_N macro to &lv_font_montserrat_N. Preview rows (FONT_X_24) and
 *     applyFont() assignments (FONT_X_40 and FONT_X_48) both resolved to
 *     Montserrat. fontIdx persisted correctly to NVS but had no visible
 *     effect.
 *
 *   FIX — Replace the four _36 sentinels with their _40 counterparts:
 *       LV_FONT_B612_36    → LV_FONT_B612_40
 *       LV_FONT_DSEG7_36   → LV_FONT_DSEG7_40
 *       LV_FONT_DSEG14_36  → LV_FONT_DSEG14_40
 *       LV_FONT_DIN1451_36 → LV_FONT_DIN1451_40
 *     The .ino's v1.0.38-NeoGPS changelog (CHANGE 1 at line 1485) states
 *     "_36 C files replaced with _40; #ifdef guards updated" — the .ino
 *     guards were updated, but the matching lv_conf.h sentinels were not.
 *     This change completes that migration. The _48 sentinels were already
 *     correct and are not modified. No other families or entries change.
 *
 *   SCOPE — Four #define lines in the BUILT-IN FONTS section, plus this
 *     changelog entry. All font .c files (including _12, _24, _40, _48 for
 *     all seven families and the FA symbol fonts) are confirmed present in
 *     the sketch src/ folder.
 *
 *   REVERT — Restore the four _36 sentinels:
 *       #define LV_FONT_B612_36    1
 *       #define LV_FONT_DSEG7_36   1
 *       #define LV_FONT_DSEG14_36  1
 *       #define LV_FONT_DIN1451_36 1
 *     and remove their _40 replacements. Note: reverting will reintroduce
 *     the Montserrat-fallback symptom unless the corresponding .ino #ifdef
 *     guards are also reverted to check _36.
 *
 * v2.1.6-M9V: Custom font sentinel migration — _40 → _42 for distance readout slot.
 *
 *   SYMPTOM — n/a (intentional size change, not a bug fix).
 *
 *   FIX — Four new sentinels added for the _42 C files, which replace _40 as the
 *   "medium" readout size for TOTAL/TRIP distances and lblClockBig:
 *       LV_FONT_B612_42    1
 *       LV_FONT_DIN1451_42 1
 *       LV_FONT_DSEG14_42  1
 *       LV_FONT_DSEG7_42   1
 *   LCD14 / Segment7 / ShareTechMono use unconditional extern declarations in the
 *   .ino and do not require sentinels here.
 *
 *   SCOPE — Four #define lines added in the BUILT-IN FONTS section, plus this
 *   changelog entry. The _40 sentinels are retained; they gate nothing in the
 *   .ino after v2.1.6 but cause no harm.
 *
 *   REVERT — Remove the four LV_FONT_XXX_42 lines; restore FIRMWARE_VERSION
 *   "v2.1.5-M9V" in the .ino.
 */

#ifndef LV_CONF_H
#define LV_CONF_H

#if 1  /* Set to "1" to enable content */

/*====================
   COLOR SETTINGS
 *====================*/
/* ILI9341 is 16-bit RGB565 */
#define LV_COLOR_DEPTH 16

/* LV_COLOR_16_SWAP was REMOVED in LVGL v9.
 * Byte-swap for SPI hardware is handled at runtime in setup() via:
 *   lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565A8);
 * or by the lv_tft_espi_create() driver which handles this internally. */

/*====================
   MEMORY SETTINGS
 *====================*/
/* v1.0.0-NeoGPS-35 — LVGL allocator moved from the built-in 64 kB static pool to
   the system heap (malloc). Root cause: Arduino LVGL is now 9.6.0 (Library Manager
   replaced 9.2.2 on 2026-10-29); 9.6 renders clip_corner objects (the RESET buttons)
   through ARGB8888 layers allocated from lv_malloc(), and with every screen's
   widgets already in the pool the 64 kB ran out at the splash→main transition:
   lv_draw_sw_mask_rect() got NULL from lv_malloc(area_w) → StoreProhibited panic
   (verified from the backtrace on the 3.5" build). Applies to every sketch built
   with this lv_conf.h, including the 2.8" one. LV_MEM_SIZE is ignored under CLIB.
   Revert: restore LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN (previous file saved as
   lv_conf.h.pre35.bak). */
#define LV_USE_STDLIB_MALLOC  LV_STDLIB_CLIB
#define LV_MEM_CUSTOM  0
#define LV_MEM_SIZE    (64U * 1024U)   /* 64 kB LVGL heap — unused with LV_STDLIB_CLIB */
#define LV_MEM_ADR     0               /* 0 = allocate automatically */

/*====================
   HAL / TICK
 *====================*/
/* Tick driven by lv_tick_inc(5) called in loop() — no custom tick needed */
#define LV_TICK_CUSTOM 0

#define LV_DPI_DEF 166 /* v1.2.0-NeoGPS-35: QD354801 3.5" is 166 PPI (was 130 for the 2.8") */

/*====================
   SPRINTF
 *====================*/
#define LV_SPRINTF_USE_FLOAT 1

/*====================
   DRAWING
 *====================*/
#define LV_DRAW_BUF_STRIDE_ALIGN    1
#define LV_DRAW_BUF_ALIGN           4
#define LV_SHADOW_CACHE_SIZE        0
#define LV_CIRCLE_CACHE_SIZE        4

/*====================
   LOGGING
 *====================*/
/* v1.0.35-DD43-M9N CHANGE 1 / v1.1.18-M9N-35 CHANGE 1 (2026-12-11) — LVGL's own warnings and errors are routed into Serial.
   Two asserts are armed below (NULL, MALLOC) and LV_ASSERT_HANDLER is "while(1);", so
   until now a failed LVGL assert was a silent hang that the task watchdog turned into a
   reset, with nothing anywhere naming LVGL as the cause; it landed in rstCount looking
   like every other watchdog. LV_LOG_PRINTF stays 0 because each sketch registers its own
   callback with lv_log_register_print_cb(), so the lines carry that unit's own prefix. */
#define LV_USE_LOG      1
#define LV_LOG_LEVEL    LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF   0

/*====================
   ASSERTIONS
 *====================*/
#define LV_USE_ASSERT_NULL          1
#define LV_USE_ASSERT_MALLOC        1
#define LV_USE_ASSERT_STYLE         0
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ           0

#define LV_ASSERT_HANDLER while(1);

/*====================
   BUILT-IN FONTS
   Fonts used by rally UI:
     12  — GPS signal status label, HDOP label
     14  — button text, default fallback
     16  — TOTAL/TRIP headers, mph/avg/max unit label
     24  — font picker screen preview row fallback (Montserrat)
     40  — TOTAL/TRIP distance values (v1.0.35-NeoGPS: was 36)
     48  — speed number
 *====================*/
#define LV_FONT_MONTSERRAT_8  1   /* splash version string */
#define LV_FONT_MONTSERRAT_10 0
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_18 1
#define LV_FONT_MONTSERRAT_20 0
#define LV_FONT_MONTSERRAT_22 1 /* v1.2.0-NeoGPS-35: 3.5" headers/titles */
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_26 0
#define LV_FONT_MONTSERRAT_28 0
#define LV_FONT_MONTSERRAT_30 0
#define LV_FONT_MONTSERRAT_32 1 /* v1.2.0-NeoGPS-35: 3.5" font-picker Montserrat row */
#define LV_FONT_MONTSERRAT_34 0
#define LV_FONT_MONTSERRAT_36 1
#define LV_FONT_MONTSERRAT_38 0
#define LV_FONT_MONTSERRAT_40 1   /* v1.0.35-NeoGPS: enabled — TOTAL/TRIP distance readouts */
#define LV_FONT_MONTSERRAT_42 1
#define LV_FONT_MONTSERRAT_44 0
#define LV_FONT_MONTSERRAT_46 0
#define LV_FONT_MONTSERRAT_48 1

// Custom converted fonts for numeric readouts (speed, distances).
// B612 — Airbus cockpit readability font (SIL OFL)
// DSEG7 — 7-segment LED Classic (SIL OFL)
// DSEG14 — 14-segment LED Classic (SIL OFL)
// DIN1451 — Alte DIN 1451 Mittelschrift (SIL OFL)
// LCD, Segment7, ShareTechMono — see src/ for .c files
// Corresponding .c files must be present in the sketch/src folder.
// _24 sizes used on scr_font preview rows; _40/_48 used on main screen readouts.
// v1.0.56-NeoGPS: sentinel migration _36 → _40. See header changelog for details.
//
// FontAwesome symbol fonts — single-glyph, 36pt, 2bpp, src/ .c files:
//   fa_clock_36       — U+F017 clock outline (FA classic regular) — scr_menu CLOCK tile
//   fa_circle_half_36 — U+F042 circle half stroke (FA solid)      — future use
//   fa_font_36        — U+F031 font icon (FA solid)               — future use
#define LV_FONT_B612_40    1
#define LV_FONT_B612_42    1   /* v2.1.6-M9V: distance readout slot (replaces _40) */
#define LV_FONT_B612_48    1
#define LV_FONT_DSEG7_40   1
#define LV_FONT_DSEG7_42   1   /* v2.1.6-M9V: distance readout slot (replaces _40) */
#define LV_FONT_DSEG7_48   1
#define LV_FONT_DSEG14_40  1
#define LV_FONT_DSEG14_42  1   /* v2.1.6-M9V: distance readout slot (replaces _40) */
#define LV_FONT_DSEG14_48  1
#define LV_FONT_DIN1451_40 1
#define LV_FONT_DIN1451_42 1   /* v2.1.6-M9V: distance readout slot (replaces _40) */
#define LV_FONT_DIN1451_48 1
/* v1.2.0-NeoGPS-35 — 3.5" tiers (altura_rally_neogps_crowpanel_M8_35). The guarded
   families fall back to Montserrat 32/56/64 when these are 0 or the .c files are absent. */
#define LV_FONT_B612_32    1
#define LV_FONT_B612_56    1
#define LV_FONT_B612_64    1
#define LV_FONT_DSEG7_32   1
#define LV_FONT_DSEG7_56   1
#define LV_FONT_DSEG7_64   1
#define LV_FONT_DSEG14_32  1
#define LV_FONT_DSEG14_56  1
#define LV_FONT_DSEG14_64  1
#define LV_FONT_DIN1451_32 1
#define LV_FONT_DIN1451_56 1
#define LV_FONT_DIN1451_64 1

#define LV_FONT_DEFAULT &lv_font_montserrat_14

#define LV_FONT_FMT_TXT_LARGE   0
#define LV_USE_FONT_SUBPX       0
#define LV_USE_FONT_PLACEHOLDER 1

/*====================
   TEXT
 *====================*/
#define LV_TXT_ENC                 LV_TXT_ENC_UTF8
#define LV_TXT_BREAK_CHARS         " ,.;:-_"
#define LV_TXT_LINE_BREAK_LONG_LEN 0
#define LV_TXT_COLOR_CMD           "#"
#define LV_USE_BIDI                0
#define LV_USE_ARABIC_PERSIAN_CHARS 0

/*====================
   WIDGETS
   Only what the rally UI uses
 *====================*/
#define LV_USE_ARC        1   /* required by LV_USE_SPINNER (v1.0.24-NeoGPS) */
#define LV_USE_BAR        0
#define LV_USE_BTN        1   /* navigation and action buttons throughout */
#define LV_USE_LED        1   /* HDOP, GPS, and SAT leds on scr_main */
#define LV_USE_BTNMATRIX  0
#define LV_USE_CANVAS     0
#define LV_USE_CHECKBOX   0
#define LV_USE_DROPDOWN   0
#define LV_USE_IMG        1   /* splash screen loon silhouette (lv_img + PROGMEM) */
#define LV_USE_LABEL      1   /* all text labels */
#define LV_USE_LINE       0   /* not used by rally UI */
#define LV_USE_SCALE      0   /* not used — lv_scale.c absent from PlatformIO LVGL 9.2.2 package */
#define LV_USE_ROLLER     0
#define LV_USE_SLIDER     0
#define LV_USE_SWITCH     0
#define LV_USE_TEXTAREA   0
#define LV_USE_TABLE      1   /* GPS diagnostics lv_table on scr_gps (v1.0.20-NeoGPS) */

/*====================
   EXTRA WIDGETS (none used)
 *====================*/
#define LV_USE_ANIMIMG    0
#define LV_USE_CALENDAR   0
#define LV_USE_CHART      0
#define LV_USE_COLORWHEEL 0
#define LV_USE_IMGBTN     0
#define LV_USE_KEYBOARD   0
#define LV_USE_LIST       0
#define LV_USE_MENU       0
#define LV_USE_METER      0
#define LV_USE_MSGBOX     0
#define LV_USE_SPAN       1   /* TOTAL/TRIP lv_spangroup readouts on scr_main (v1.0.17-NeoGPS) */
#define LV_USE_SPINBOX    0
#define LV_USE_SPINNER    1   /* GPS/HDOP no-fix animated arc (v1.0.24-NeoGPS) */
#define LV_USE_TABVIEW    0
#define LV_USE_TILEVIEW   0
#define LV_USE_WIN        0

/*====================
   THEMES (none used — custom styles applied in code)
 *====================*/
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE  0
#define LV_USE_THEME_MONO    0

/*====================
   LAYOUTS
 *====================*/
#define LV_USE_FLEX  1   /* speed container row layout, GPS/theme/font scroll containers */
#define LV_USE_GRID  0

/*====================
   DISPLAY DRIVER
 *====================*/
/* v1.0.0-DD43 — the 4.3" driver display (ESP32-S3, RGB panel via esp_lcd) does not
   use TFT_eSPI; switch the LVGL TFT_eSPI driver off for S3 builds only.
   Every non-S3 build (2.8" / 3.5" CrowPanel, ESP32) is unchanged. */
#if defined(__has_include)
  #if __has_include("sdkconfig.h")
    #include "sdkconfig.h"
  #endif
#endif
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#define LV_USE_TFT_ESPI 0
#else
#define LV_USE_TFT_ESPI 1   /* required for lv_tft_espi_create() */
#endif

/*====================
   FILE SYSTEM (not used)
 *====================*/
#define LV_USE_FS_STDIO  0
#define LV_USE_FS_POSIX  0
#define LV_USE_FS_WIN32  0
#define LV_USE_FS_FATFS  0

/*====================
   MISC
 *====================*/
#define LV_USE_SNAPSHOT   0
#define LV_USE_MONKEY     0
#define LV_USE_GRIDNAV    0
#define LV_USE_FRAGMENT   0
#define LV_USE_IMGFONT    0
#define LV_USE_MSG        0
#define LV_USE_IME_PINYIN 0

/* CRITICAL: prevents lv_blend_helium.S and example files from compiling */
#define LV_BUILD_EXAMPLES 0

#endif /* if 1 */

#endif /* LV_CONF_H */
