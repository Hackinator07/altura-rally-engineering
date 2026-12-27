/* Renders every screen of the 4.3" driver display to a PPM on the host, from the real sketch and the
   real LVGL config, so a layout can be checked without the unit. Run: sh tools/screens/render.sh [outdir].
   Everything fed in here is invented: no real speed, distance or beacon. The link from the 3.5" is
   replaced by setting the parsed link state directly (linkMph, linkFix, distLinkM ...). */
#include "Arduino.h"
#include <vector>
#include <string>

/* v1.0.31-DD43-M9N — buzzer.cpp is a C++ module the renderer does not compile; the screens never sound. */
#include "buzzer.h"
void buzzerInit(uint8_t) {}
void buzzerSetLevel(uint8_t) {}
void buzzerStop(void) {}
void buzzerUpdate(uint32_t) {}
/* forward-used before its definition in the .ino; the Arduino IDE auto-prototypes this, the host build does not */
static bool kinkonRinging(void);
#define setup altura_setup
#define loop altura_loop
#include "altura_driver_display_4_3_M9N.ino"
#undef setup
#undef loop

/* ---- host runtime ------------------------------------------------------------------------- */
HostSerial Serial, Serial1, Serial2;
HostEsp ESP;
SPIClass SPI;
static uint32_t s_ms = 3723000; /* 1 h 2 min 3 s of uptime */
uint32_t millis(void) { return s_ms; }
uint32_t micros(void) { return s_ms * 1000u; }
void delay(uint32_t) {}
void delayMicroseconds(uint32_t) {}
void pinMode(int, int) {}
void digitalWrite(int, int) {}
int digitalRead(int) { return 1; }
int analogRead(int) { return 0; }
void analogWrite(int, int) {}
void ledcAttach(int, int, int) {}
void ledcDetach(int) {}
void ledcWrite(int, int) {}
bool setCpuFrequencyMhz(uint32_t) { return true; }
long map(long x, long a, long b, long c, long d) { return (x - a) * (d - c) / (b - a) + c; }
long random(long n) { return n ? (long)(rand() % n) : 0; }
long random(long a, long b) { return a + random(b - a); }
void randomSeed(unsigned long) {}
void enableLoopWDT(void) {}
esp_reset_reason_t esp_reset_reason(void) { return ESP_RST_POWERON; }
uint32_t esp_get_minimum_free_heap_size(void) { return 150000; }
uint32_t esp_get_free_heap_size(void) { return 200000; }
uint32_t esp_random(void) { return (uint32_t)rand(); }
void esp_restart(void) {}
void *heap_caps_malloc(size_t n, uint32_t) { return malloc(n); }
void *heap_caps_calloc(size_t n, size_t sz, uint32_t) { return calloc(n, sz); }
void *heap_caps_aligned_alloc(size_t, size_t n, uint32_t) { return malloc(n); }
void heap_caps_free(void *p) { free(p); }
size_t heap_caps_get_free_size(uint32_t) { return 200000; }
size_t heap_caps_get_minimum_free_size(uint32_t) { return 150000; }
size_t heap_caps_get_largest_free_block(uint32_t) { return 100000; }
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (SemaphoreHandle_t)1; }
SemaphoreHandle_t xSemaphoreCreateBinary(void) { return (SemaphoreHandle_t)1; }
BaseType_t xSemaphoreTake(SemaphoreHandle_t, TickType_t) { return 1; }
BaseType_t xSemaphoreGive(SemaphoreHandle_t) { return 1; }
BaseType_t xSemaphoreGiveFromISR(SemaphoreHandle_t, BaseType_t *) { return 1; }
void vTaskDelay(TickType_t) {}
void vTaskDelete(TaskHandle_t) {}
void vTaskSuspend(TaskHandle_t) {}
void vTaskResume(TaskHandle_t) {}
BaseType_t xTaskCreatePinnedToCore(void (*)(void *), const char *, uint32_t, void *, int, TaskHandle_t *, int) { return 1; }
BaseType_t xTaskCreate(void (*)(void *), const char *, uint32_t, void *, int, TaskHandle_t *) { return 1; }
uint32_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 2048; }
void portENTER_CRITICAL(portMUX_TYPE *) {}
void portEXIT_CRITICAL(portMUX_TYPE *) {}
QueueHandle_t xQueueCreate(uint32_t, uint32_t) { return (QueueHandle_t)1; }
void vQueueDelete(QueueHandle_t) {}
BaseType_t xQueueSend(QueueHandle_t, const void *, TickType_t) { return 1; }
BaseType_t xQueueReceive(QueueHandle_t, void *, TickType_t) { return 0; }
/* the RGB panel driver: never created here, the renderer has its own display */
esp_err_t esp_lcd_panel_reset(esp_lcd_panel_handle_t) { return 0; }
esp_err_t esp_lcd_panel_init(esp_lcd_panel_handle_t) { return 0; }
esp_err_t esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t, int, int, int, int, const void *) { return 0; }
esp_err_t esp_lcd_new_rgb_panel(const esp_lcd_rgb_panel_config_t *, esp_lcd_panel_handle_t *) { return -1; }
esp_err_t esp_lcd_rgb_panel_get_frame_buffer(esp_lcd_panel_handle_t, uint32_t, void **, ...) { return -1; }
esp_err_t esp_lcd_rgb_panel_register_event_callbacks(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_callbacks_t *, void *) { return -1; }

/* ---- the link from the 3.5", as the parser would have left it ------------------------------- */
static void link(bool on, float mph, bool fix, bool kmh = false) {
  linkEverSeen = on; lastLinkMs = on ? millis() : 0; linkMph = mph; linkFix = fix; linkUnitK = kmh;
  linkGood = on ? 18213 : 0; linkBad = on ? 2 : 0;
  distEverSeen = on; lastDistMs = on ? millis() : 0;
}
/* ui_update() writes only what changed, and refreshSpeedSettings() rebuilds the limit row and the
   caches it owns; the rest are cleared here before every shot. */
static void refresh() {
  cacheSpeed = -1; cacheLinkOk = -1; cacheFix = -1; cacheUnitK = -1;
  cacheRecDist = -2; cacheRecSpd = -1; cacheRecCol = 0xFFFFFFFFu;
  batTxtCache[0] = 0; batSymCache = nullptr;
  refreshSpeedSettings();
  ui_update(NULL);
  ui_update(NULL); /* twice: the alarm bracket follows the band state of the previous tick */
  batRefresh();
}

/* ---- LVGL on a RAM framebuffer -------------------------------------------------------------- */
#define RW LCD_H_RES
#define RH LCD_V_RES
static uint16_t s_fb[RW * RH];

static void hostFlush(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
  uint16_t *s = (uint16_t *)px;
  for (int32_t y = a->y1; y <= a->y2; y++)
    for (int32_t x = a->x1; x <= a->x2; x++)
      if (x >= 0 && x < RW && y >= 0 && y < RH) s_fb[y * RW + x] = *s++; else s++;
  lv_display_flush_ready(d);
}

static void writePpm(const char *dir, const char *name) {
  char p[512];
  snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
  FILE *f = fopen(p, "wb");
  if (!f) { printf("cannot write %s\n", p); return; }
  fprintf(f, "P6\n%d %d\n255\n", RW, RH);
  for (int i = 0; i < RW * RH; i++) {
    uint16_t c = s_fb[i];
    uint8_t rgb[3] = { (uint8_t)(((c >> 11) & 0x1F) * 255 / 31),
                       (uint8_t)(((c >> 5) & 0x3F) * 255 / 63),
                       (uint8_t)((c & 0x1F) * 255 / 31) };
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
  printf("  %s.ppm\n", name);
}

static void snap(const char *dir, const char *name) {
  memset(s_fb, 0, sizeof s_fb);
  for (int i = 0; i < 4; i++) { lv_tick_inc(20); lv_timer_handler(); }
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(NULL);
  writePpm(dir, name);
}

/* the speed screen in a given mode / theme / font / gauge, with the link state set first */
static void speedShot(const char *dir, const char *name) {
  if (lv_screen_active() != scr_speed) menuGo(&scr_speed);
  applyTheme(); applySpeedFont(); refresh(); refreshOptions();
  snap(dir, name);
}

/* v1.2.0-43-M9N — presses the keypad: digits, '<' delete, '+' the check mark. A key that does not answer is skipped, as on the unit. */
static void svcType(const char *t) {
  for (; *t; t++) {
    uint8_t k = *t == '+' ? 11 : *t == '<' ? 9 : *t == '0' ? 10 : (uint8_t)(*t - '1');
    if (lv_obj_has_flag(svcKey[k], LV_OBJ_FLAG_CLICKABLE)) lv_obj_send_event(svcKey[k], LV_EVENT_CLICKED, NULL);
  }
}

int main(int argc, char **argv) {
  const char *dir = argc > 1 ? argv[1] : ".";
  lv_init();
  lv_tick_set_cb(lv_tick_cb);
  lv_display_t *d = lv_display_create(RW, RH);
  static uint8_t buf[RW * 40 * 2];
  lv_display_set_flush_cb(d, hostFlush);
  lv_display_set_buffers(d, buf, NULL, sizeof buf, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_default(d);

  printf("rendering to %s\n", dir);
  loadSettings();
  batRestore();
  pend = cfg;
  buildSplashUI();
  buildSpeedUI();
  buildOptionsUI();
  applyTheme(); applySpeedFont(); refreshSpeedSettings(); refreshOptions();

  lv_screen_load(scr_splash);
  snap(dir, "00_splash");

  /* battery known, 13 h left; the 3.5" is on the link with a fix */
  batKnown = true; batUsedMah = 1250.0f; batUsb = false;
  cfg.limit = 50;
  link(false, 0.0f, false);
  speedShot(dir, "01_limit_nosignal");
  link(true, 0.0f, false);
  speedShot(dir, "02_limit_nogps");
  link(true, 38.4f, true);
  speedShot(dir, "03_limit_ok");
  link(true, 47.3f, true);
  speedShot(dir, "04_limit_warn");
  link(true, 58.1f, true);
  speedShot(dir, "05_limit_alarm");
  cfg.limit = 0;
  link(true, 47.3f, true);
  speedShot(dir, "06_limit_off");
  cfg.limit = 50;

  cfg.mode = MODE_SPEEDO;
  for (uint8_t g = 0; g < NUM_GAUGES; g++) {
    cfg.gauge = g;
    char n[40]; snprintf(n, sizeof n, "07%c_speedo_%s", 'a' + g, GAUGE_NAMES[g]);
    for (char *p = n; *p; p++) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
    speedShot(dir, n);
  }
  cfg.gauge = GAUGE_DIGITS;
  cfg.theme = 1; /* Night Stage */
  speedShot(dir, "08a_speedo_night_stage");
  cfg.theme = 4; cfg.font = 3; /* Cobalt, DSEG14 */
  speedShot(dir, "08b_speedo_cobalt_dseg14");
  cfg.theme = THEME_DEFAULT; cfg.font = 0;

  cfg.mode = MODE_RECCE;
  recceToWaiting();
  distLinkM = 12345; link(true, 0.0f, true);
  speedShot(dir, "09a_recce_waiting");
  recceButtonPress();           /* the hand button: start */
  distLinkM = 12345 + 1834;     /* 1834 m further on */
  link(true, 31.2f, true);
  speedShot(dir, "09b_recce_counting");
  recceButtonPress();           /* stop */
  link(true, 0.0f, true);
  speedShot(dir, "09c_recce_stopped");
  cfg.recRound = false;
  speedShot(dir, "09d_recce_exact_m");
  cfg.recRound = true;
  recceToWaiting();
  cfg.mode = MODE_LIMIT;
  link(true, 38.4f, true);
  speedShot(dir, "03_limit_ok"); /* back to the normal screen so the menu shots start from it */

  menuGo(&scr_menu); refreshOptions(); snap(dir, "10_menu");
  open_limits_cb(NULL); snap(dir, "11_limits");
  open_mode_cb(NULL); snap(dir, "12_mode");
  childReady(&scr_display); menuGo(&scr_display); refreshOptions(); snap(dir, "13_display");
  open_theme_cb(NULL); snap(dir, "14_theme");
  open_font_cb(NULL); snap(dir, "15_font");
  open_gauge_cb(NULL); snap(dir, "16_gauge");
  open_link_cb(NULL); wiredPressCount = 2; abtnSeen = true; abtnLast = 3; linkScreenRefresh(); snap(dir, "17_link");
  /* v1.1.0-43-M9N — POWER (MENU > PWR/RST) and USAGE (POWER > USAGE), replacing the old
     reset/reboot and power-popup shots. */
  menuGo(&scr_power); applyTheme(); powerRefresh(); snap(dir, "18_power");
  /* USAGE: seed a plausible ledger, with a fresh link date equal to the tracking date (0 days). */
  useSince = 20261216u; useOnSec = 133920u; useBatSec = 32820u; useChg = 4u; useMahWhole = 1200u; useMahFrac = 0.0f;
  linkDateYmd = 20261216u; linkDateMs = millis();
  menuGo(&scr_usage); applyTheme(); usageRefresh(); snap(dir, "19_usage");
  /* v1.2.0-43-M9N — BATTERY SERVICE and SERVICE CODE, driven through the real callbacks. The code is
     invented; a real one is only ever on a unit and in units.csv. */
  s_ms += 5000; lv_timer_handler(); /* lets the boot-screen timer fire now and not in the middle of the wait below */
  menuGo(&scr_batsvc); snap(dir, "19b_battery_service");
  svcCode[0] = 0;
  menuGo(&scr_svccode); snap(dir, "19c_code_none");
  strcpy(svcCode, "482915");
  svcRefresh(); snap(dir, "19d_code_empty");
  svcType("482"); snap(dir, "19e_code_typing");
  svcType("915"); snap(dir, "19f_code_ready");
  svcType("<1+"); snap(dir, "19g_code_wrong"); /* last digit deleted, 1 typed, check mark */
  svcType("111111+111111+"); snap(dir, "19h_code_wait");
  s_ms += SVC_WAIT_MS; svc_tick_cb(NULL);
  link(true, 38.4f, true);
  svcType("482915+"); snap(dir, "19i_code_accepted");
  lv_obj_send_event(frPopResetConfirm, LV_EVENT_CLICKED, NULL); snap(dir, "19j_usage_new_battery");
  printf("done\n");
  return 0;
}
