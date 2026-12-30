// ============================================================
// User_Setup.h for TFT_eSPI — Altura Rally Computer
// Two Elecrow CrowPanel targets, selected by ONE macro below:
//   ALTURA_PANEL_35 defined   → CrowPanel ESP32 3.5" HMI (DIS05035H V2.2,
//                               QD354801 / ILI9488 320x480, XPT2046)
//   ALTURA_PANEL_35 undefined → CrowPanel ESP32 2.8" HMI (DIS04028H V2.1,
//                               ILI9341 240x320) — the original configuration,
//                               reproduced verbatim in the #else branch.
// Place this file in: Arduino/libraries/TFT_eSPI/User_Setup.h
// v1.0.0-NeoGPS-35 — switch added; previous file saved as User_Setup.h.altura28.bak
// ============================================================

#define ALTURA_PANEL_35   /* comment out to build the 2.8" sketch */

#define USER_SETUP_INFO "User_Setup"

#ifdef ALTURA_PANEL_35
// ---------------- CrowPanel 3.5" (V2.2) ----------------
// Driver — ILI9488 (QD354801 spec §1.1). SPI mode is 18-bit colour; TFT_eSPI
// converts the 16-bit LVGL buffer in pushColors(). LV_COLOR_DEPTH stays 16.
#define ILI9488_DRIVER

// Native portrait panel dimensions. Rotation to landscape is requested by
// lv_display_set_rotation(disp, LV_DISPLAY_ROTATION_90) in setup(); the LVGL
// lv_tft_espi driver maps that to setRotation(1). Do NOT add TFT_ROTATION here.
#define TFT_WIDTH  320
#define TFT_HEIGHT 480

// Backlight — IO27_LCD_BLK_CTR → 2N7002 cathode switch, active-high (V2.2 schematic)
#define TFT_BL   27
#define TFT_BACKLIGHT_ON HIGH

// TFT SPI pins (HSPI bus) — V2.2 schematic nets IO14_TFT_CLK, IO13_TFT_SDI,
// IO15_TFT_CS, IO2_TFT_RS. The LCD's SDO is NOT routed on this board; TFT_MISO
// is set to the touch controller's DOUT line (IO33) so the shared bus has one
// MISO. TFT reads are unsupported and unused.
#define TFT_MISO 33
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST  -1   /* TFT_RESET is tied to EN_RESET via R46 0R */

// XPT2046 touch chip select — V2.2 schematic IO12_TP_CS (V2.0 boards: 33)
#define TOUCH_CS 12

// Use HSPI for TFT — touch shares same HSPI bus
#define USE_HSPI_PORT

// SPI frequencies — ILI9488 write cycle is specified slower than ILI9341;
// 40 MHz is the Phase 1 starting point, drop to 27000000 if the image tears.
#define SPI_FREQUENCY       40000000   /* v1.3.4-NeoGPS-35: 80 → 40 MHz — 80 MHz garbled the whole 3.5" screen on hardware. ESP32 SPI runs at 80 MHz or 80/n, so 40 MHz is the fastest working rate (the old 55 MHz setting also ran at 40) */
#define SPI_READ_FREQUENCY  20000000
#define SPI_TOUCH_FREQUENCY  3000000

#else
// ---------------- CrowPanel 2.8" (V2.1) — original configuration ----------------
// Driver - ILI9341 variant for Elecrow CrowPanel
#define ILI9341_DRIVER

// Native portrait panel dimensions — rotation to landscape is handled in
// TFT_WIDTH/HEIGHT are portrait native dims. Display is rotated to landscape
// by lv_display_set_rotation(disp, LV_DISPLAY_ROTATION_270) in setup().
// Do NOT add TFT_ROTATION here; it conflicts with LVGL's software rotation.
#define TFT_WIDTH  240
#define TFT_HEIGHT 320

// Backlight
#define TFT_BL   27
#define TFT_BACKLIGHT_ON HIGH

// CrowPanel TFT SPI pins (HSPI bus)
#define TFT_MISO 12
#define TFT_MOSI 13
#define TFT_SCLK 14
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST  -1

// XPT2046 touch chip select (shared HSPI bus)
#define TOUCH_CS 33

// Use HSPI for TFT — touch shares same HSPI bus
#define USE_HSPI_PORT

// SPI frequencies
#define SPI_FREQUENCY       40000000
#define SPI_READ_FREQUENCY  20000000
#define SPI_TOUCH_FREQUENCY  3000000
#endif

// Fonts
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_FONT8
#define LOAD_GFXFF
#define SMOOTH_FONT
