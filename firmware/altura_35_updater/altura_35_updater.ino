// altura_35_updater — the SD-card updater for 3.5" units with 4 MB of flash.  UPDATER U1  (2026-12-20)
//
// Lives in the "factory" partition at 0x310000. The main firmware (app0, 0x10000) saves a new firmware file
// to the card as /update/new.bin, records its length and SHA-256 in settings (NVS namespace "altupd"), points
// the bootloader here and restarts. This program then:
//   1. checks the file against the recorded length and SHA-256      (bad file: nothing is changed)
//   2. copies the firmware now in app0 to the card as /update/old.bin and checks the copy
//   3. writes the new file into app0; the ESP32's own image check must pass
//   4. points the bootloader at app0 and restarts
// The new firmware must confirm itself. If it does not, the bootloader comes back here by itself and this
// program puts /update/old.bin back. Power lost at any point leaves the bootloader pointed here, and the
// work is taken up again from the recorded stage.
//
// No Wi-Fi, Bluetooth, LVGL or GPS: SD card (VSPI, same pins and 10 MHz as the main firmware), flash,
// settings, and plain text on the screen through TFT_eSPI.
//
// Settings, namespace "altupd":
//   req    1 = the main firmware asks for an update
//   len    length of /update/new.bin         sha   its SHA-256, 64 hex characters
//   stage  0 idle, 1 backup made / write in progress, 2 written, waiting for the new firmware to confirm
//   olen / osha   length and SHA-256 of /update/old.bin
//   tries  write attempts for this request
//   res    result for the main firmware to report:
//          1 written   2 bad file, nothing changed   3 new firmware did not confirm, old one restored
//          4 write failed, old one restored          5 backup failed, nothing changed
//   ulog   a short history (bench testing)           tabort  bench hook: restart once half way through a write
#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <SD.h>
#include <TFT_eSPI.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_image_format.h>
#include <driver/gpio.h>
#include "sha256_small.h"

#define UPD_VERSION "U1"
#define SD_SCK 18
#define SD_MISO 19
#define SD_MOSI 23
#define SD_CS 5
#define SD_HZ 10000000
#define F_NEW "/update/new.bin"
#define F_OLD "/update/old.bin"
#define F_TMP "/update/old.tmp"
#define NS "altupd"
#define MAX_TRIES 3

static TFT_eSPI tft = TFT_eSPI();
static SPIClass sdSpi(VSPI);
static uint8_t buf[4096];
static const esp_partition_t *app0 = NULL;
static esp_image_metadata_t imgMeta;

static void ulog(const char *s) {
  Serial.printf("[UPD] %s\n", s);
  Preferences p; p.begin(NS, false);
  String l = p.getString("ulog", ""); l += s; l += ' ';
  if (l.length() > 1500) l = l.substring(l.length() - 1500);
  p.putString("ulog", l); p.end();
}
static uint32_t nvGetU(const char *k, uint32_t d) { Preferences p; p.begin(NS, false); uint32_t v = p.getUInt(k, d); p.end(); return v; }
static void nvPutU(const char *k, uint32_t v) { Preferences p; p.begin(NS, false); p.putUInt(k, v); p.end(); }
static String nvGetS(const char *k) { Preferences p; p.begin(NS, false); String v = p.getString(k, ""); p.end(); return v; }
static void nvPutS(const char *k, const String &v) { Preferences p; p.begin(NS, false); p.putString(k, v); p.end(); }

static void show(const char *l1, const char *l2, uint16_t col) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("ALTURA FIRMWARE UPDATE", 240, 60, 4);
  tft.setTextColor(col, TFT_BLACK);
  tft.drawString(l1, 240, 140, 4);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  if (l2) tft.drawString(l2, 240, 200, 4);
  Serial.printf("[UPD] screen: %s | %s\n", l1, l2 ? l2 : "");
}
static void showPct(int pct) {
  char b[16]; snprintf(b, sizeof b, "  %d %%  ", pct);
  tft.setTextDatum(MC_DATUM); tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(b, 240, 260, 4);
}

static void sdMount(void) {
  bool told = false;
  for (;;) {
    SD.end();
    sdSpi.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
    if (SD.begin(SD_CS, sdSpi, SD_HZ, "/sd", 2)) return;
    if (!told) { show("INSERT CARD", "the update continues by itself", TFT_YELLOW); ulog("nocard"); told = true; }
    delay(1000);
  }
}

static void hex32(const uint8_t *d, char *out) { for (int i = 0; i < 32; i++) sprintf(out + 2 * i, "%02x", d[i]); out[64] = 0; }

/* SHA-256 of a card file. false when it cannot be opened, is not `len` bytes long, or a read comes up short. */
static bool shaFile(const char *path, uint32_t len, char *hexOut) {
  File f = SD.open(path, FILE_READ);
  if (!f) return false;
  if ((uint32_t)f.size() != len) { f.close(); return false; }
  sha256s_t c; sha256s_init(&c);
  uint32_t off = 0; bool ok = true;
  while (off < len) {
    size_t k = (len - off < sizeof buf) ? (len - off) : sizeof buf;
    int r = f.read(buf, k);
    if (r != (int)k) { ok = false; break; }
    sha256s_update(&c, buf, k); off += k;
  }
  f.close();
  uint8_t d[32]; sha256s_finish(&c, d);
  if (ok) hex32(d, hexOut);
  return ok;
}

/* Length of the valid firmware image in app0; false when app0 holds no valid image. */
static bool app0Len(uint32_t *len) {
  esp_partition_pos_t pos = { app0->address, app0->size };
  if (esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &imgMeta) != ESP_OK) return false;
  *len = imgMeta.image_len;
  return true;
}

/* app0 -> /update/old.bin, checked by reading the file back. */
static bool backup(uint32_t len) {
  show("SAVING CURRENT FIRMWARE", "do not switch off", TFT_CYAN);
  SD.mkdir("/update");
  SD.remove(F_TMP);
  File f = SD.open(F_TMP, FILE_WRITE);
  if (!f) return false;
  sha256s_t c; sha256s_init(&c);
  uint32_t off = 0; bool ok = true; int last = -1;
  while (off < len) {
    size_t k = (len - off < sizeof buf) ? (len - off) : sizeof buf;
    if (esp_partition_read(app0, off, buf, k) != ESP_OK) { ok = false; break; }
    if (f.write(buf, k) != k) { ok = false; break; }
    sha256s_update(&c, buf, k); off += k;
    int pct = (int)((uint64_t)off * 100u / len); if (pct / 5 != last) { last = pct / 5; showPct(pct); }
  }
  f.close();
  uint8_t d[32]; sha256s_finish(&c, d);
  if (!ok) { SD.remove(F_TMP); return false; }
  char want[65], got[65]; hex32(d, want);
  if (!shaFile(F_TMP, len, got) || strcmp(want, got) != 0) { SD.remove(F_TMP); return false; }
  SD.remove(F_OLD);
  if (!SD.rename(F_TMP, F_OLD)) return false;
  nvPutU("olen", len); nvPutS("osha", String(want));
  return true;
}

/* A card file -> app0. A short read is retried from the same place; the image check in esp_ota_end() decides. */
static esp_err_t flashFrom(const char *path, uint32_t len, const char *what, bool allowAbortHook) {
  show(what, "do not switch off", TFT_GREEN);
  File f = SD.open(path, FILE_READ);
  if (!f) return ESP_ERR_NOT_FOUND;
  esp_ota_handle_t h = 0;
  esp_err_t e = esp_ota_begin(app0, len, &h);
  if (e != ESP_OK) { f.close(); return e; }
  uint32_t off = 0; int last = -1, bad = 0;
  while (off < len) {
    size_t k = (len - off < sizeof buf) ? (len - off) : sizeof buf;
    int r = f.read(buf, k);
    if (r != (int)k) {
      if (++bad > 5) { e = ESP_ERR_INVALID_RESPONSE; break; }
      f.close(); delay(200); sdMount(); f = SD.open(path, FILE_READ);
      if (!f || !f.seek(off)) { e = ESP_ERR_INVALID_RESPONSE; break; }
      continue;
    }
    e = esp_ota_write(h, buf, k);
    if (e != ESP_OK) break;
    off += k;
    int pct = (int)((uint64_t)off * 100u / len); if (pct / 5 != last) { last = pct / 5; showPct(pct); }
    if (allowAbortHook && off > len / 2 && nvGetU("tabort", 0)) { /* bench hook: stands in for power lost mid-write */
      nvPutU("tabort", 0); ulog("TEST:restartMidWrite"); delay(200); ESP.restart();
    }
  }
  if (f) f.close();
  if (e != ESP_OK) { esp_ota_abort(h); return e; }
  return esp_ota_end(h);
}

static void halt(const char *l1, const char *l2) {
  show(l1, l2, TFT_RED);
  for (;;) delay(1000);
}

static void bootApp0(void) {
  esp_err_t e = esp_ota_set_boot_partition(app0);
  if (e != ESP_OK) { char b[40]; snprintf(b, sizeof b, "bootApp0=%d", (int)e); ulog(b); halt("NO FIRMWARE", "update this unit by USB"); }
  show("RESTARTING", NULL, TFT_GREEN);
  delay(600);
  ESP.restart();
}

/* /update/old.bin -> app0. */
static bool restoreOld(void) {
  sdMount();
  uint32_t olen = nvGetU("olen", 0); String osha = nvGetS("osha");
  char got[65];
  if (!olen || !shaFile(F_OLD, olen, got) || osha != String(got)) { ulog("restore:noGoodBackup"); return false; }
  esp_err_t e = flashFrom(F_OLD, olen, "PUTTING BACK THE PREVIOUS FIRMWARE", false);
  char b[40]; snprintf(b, sizeof b, "restore=%d", (int)e); ulog(b);
  return e == ESP_OK;
}

static void finish(uint32_t res) { nvPutU("res", res); nvPutU("stage", 0); nvPutU("req", 0); nvPutU("tries", 0); }

void setup() {
  Serial.begin(115200); delay(200);
  gpio_hold_dis((gpio_num_t)TFT_BL);
  pinMode(TFT_BL, OUTPUT); digitalWrite(TFT_BL, HIGH);
  tft.begin(); tft.setRotation(1);
  show("STARTING", NULL, TFT_WHITE);
  app0 = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, NULL);
  if (!app0) halt("NO FIRMWARE SLOT", "update this unit by USB");
  uint32_t req = nvGetU("req", 0), stage = nvGetU("stage", 0), len = nvGetU("len", 0);
  String sha = nvGetS("sha");
  char b[96]; snprintf(b, sizeof b, UPD_VERSION ":req%lu:st%lu", (unsigned long)req, (unsigned long)stage); ulog(b);

  if (stage == 2) { /* the new firmware was written and did not confirm itself */
    ulog("notConfirmed");
    if (!restoreOld()) halt("UPDATE FAILED", "update this unit by USB");
    finish(3); bootApp0();
  }
  if (req != 1) { /* nothing asked for: started because app0 could not be */
    uint32_t l;
    if (app0Len(&l)) { ulog("idle:app0ok"); bootApp0(); }
    ulog("idle:app0bad");
    if (!restoreOld()) halt("NO FIRMWARE", "update this unit by USB");
    finish(4); bootApp0();
  }

  sdMount();
  show("CHECKING THE NEW FIRMWARE", NULL, TFT_CYAN);
  char got[65];
  bool ok = len > 0 && len <= app0->size && shaFile(F_NEW, len, got) && sha == String(got);
  if (!ok) {
    ulog("newFile:bad");
    if (stage == 1) { /* app0 may already be part written */
      if (!restoreOld()) halt("UPDATE FAILED", "update this unit by USB");
      finish(4); bootApp0();
    }
    finish(2); bootApp0();
  }
  ulog("newFile:ok");
  if (stage == 0) {
    uint32_t cur;
    if (app0Len(&cur)) {
      if (!backup(cur)) { ulog("backup:fail"); finish(5); bootApp0(); }
      snprintf(b, sizeof b, "backup:ok(%lu)", (unsigned long)cur); ulog(b);
    } else {
      nvPutU("olen", 0); ulog("backup:noValidApp0");
    }
    nvPutU("stage", 1);
  } else {
    ulog("resume");
  }
  uint32_t tries = nvGetU("tries", 0) + 1; nvPutU("tries", tries);
  esp_err_t e = (tries > MAX_TRIES) ? ESP_FAIL : flashFrom(F_NEW, len, "INSTALLING NEW FIRMWARE", true);
  snprintf(b, sizeof b, "write=%d(try%lu,%lu)", (int)e, (unsigned long)tries, (unsigned long)len); ulog(b);
  if (e != ESP_OK) {
    if (!restoreOld()) halt("UPDATE FAILED", "update this unit by USB");
    finish(4); bootApp0();
  }
  nvPutU("res", 1); nvPutU("stage", 2);
  bootApp0();
}
void loop() {}
