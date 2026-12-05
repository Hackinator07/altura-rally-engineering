/* Host stub of the Arduino core, enough to compile the 4.3" driver display sketch for tools/screens/render.cpp.
   Nothing here talks to hardware: the renderer only needs the UI code to build and run. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>

typedef uint8_t byte;
#define PROGMEM
#define pgm_read_byte(a) (*(const uint8_t *)(a))
#define pgm_read_word(a) (*(const uint16_t *)(a))
#define pgm_read_dword(a) (*(const uint32_t *)(a))
#define F(s) (s)
#define PI 3.1415926535897932384626433832795
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define HIGH 1
#define LOW 0
#define SERIAL_8N1 0x800001c
#define HSPI 2
#define VSPI 3
#define FSPI 1
#define ESP_IDF_VERSION_VAL(a, b, c) (((a) << 16) | ((b) << 8) | (c))
#define ESP_IDF_VERSION ESP_IDF_VERSION_VAL(5, 5, 0)
#define RTC_NOINIT_ATTR
#define RTC_DATA_ATTR
#define IRAM_ATTR
#define DRAM_ATTR

uint32_t millis(void);
uint32_t micros(void);
void delay(uint32_t ms);
void delayMicroseconds(uint32_t us);
void pinMode(int, int);
void digitalWrite(int, int);
int digitalRead(int);
int analogRead(int);
void analogWrite(int, int);
void ledcAttach(int, int, int);
void ledcDetach(int);
bool setCpuFrequencyMhz(uint32_t);
long map(long, long, long, long, long);
void ledcWrite(int, int);
long random(long);
long random(long, long);
void randomSeed(unsigned long);
uint64_t ESP_getEfuseMac(void);

struct String {
  std::string s;
  String() {}
  String(const char *p) : s(p ? p : "") {}
  String(const std::string &o) : s(o) {}
  String(int v) { char b[24]; snprintf(b, sizeof b, "%d", v); s = b; }
  String(unsigned v) { char b[24]; snprintf(b, sizeof b, "%u", v); s = b; }
  String(long v) { char b[24]; snprintf(b, sizeof b, "%ld", v); s = b; }
  String(unsigned long v) { char b[24]; snprintf(b, sizeof b, "%lu", v); s = b; }
  String(double v, int d = 2) { char b[40]; snprintf(b, sizeof b, "%.*f", d, v); s = b; }
  const char *c_str() const { return s.c_str(); }
  size_t length() const { return s.size(); }
  char operator[](size_t i) const { return s[i]; }
  int indexOf(const char *n) const { size_t p = s.find(n); return p == std::string::npos ? -1 : (int)p; }
  int indexOf(char c) const { size_t p = s.find(c); return p == std::string::npos ? -1 : (int)p; }
  bool endsWith(const char *n) const { size_t l = strlen(n); return s.size() >= l && s.compare(s.size() - l, l, n) == 0; }
  bool startsWith(const char *n) const { return s.rfind(n, 0) == 0; }
  String substring(size_t a) const { return String(s.substr(a < s.size() ? a : s.size())); }
  String substring(size_t a, size_t b) const { return String(s.substr(a, b > a ? b - a : 0)); }
  void trim() {}
  void toUpperCase() {}
  int toInt() const { return atoi(s.c_str()); }
  float toFloat() const { return (float)atof(s.c_str()); }
  String operator+(const String &o) const { return String(s + o.s); }
  String operator+(const char *o) const { return String(s + (o ? o : "")); }
  String &operator+=(const String &o) { s += o.s; return *this; }
  String &operator+=(const char *o) { if (o) s += o; return *this; }
  bool operator==(const char *o) const { return s == (o ? o : ""); }
  bool operator==(const String &o) const { return s == o.s; }
  bool operator!=(const char *o) const { return !(*this == o); }
  bool operator<(const String &o) const { return s < o.s; }
  operator bool() const { return !s.empty(); }
};
inline String operator+(const char *a, const String &b) { return String(std::string(a ? a : "") + b.s); }

struct HostSerial {
  HostSerial() {}
  explicit HostSerial(int) {}
  void begin(unsigned long) {}
  void begin(unsigned long, uint32_t, int, int) {}
  void end() {}
  void flush() {}
  void setRxBufferSize(size_t) {}
  void setTimeout(unsigned long) {}
  int available() { return 0; }
  int read() { return -1; }
  int peek() { return -1; }
  size_t write(uint8_t) { return 1; }
  size_t write(const uint8_t *, size_t n) { return n; }
  size_t print(const char *) { return 0; }
  size_t print(int) { return 0; }
  size_t println(const char *s = "") { (void)s; return 0; }
  size_t println(int) { return 0; }
  int printf(const char *, ...) { return 0; }
  String readStringUntil(char) { return String(); }
  operator bool() const { return true; }
};
extern HostSerial Serial;
extern HostSerial Serial1;
extern HostSerial Serial2;

struct HostEsp {
  uint32_t getFreeHeap() { return 200000; }
  uint32_t getMinFreeHeap() { return 150000; }
  uint32_t getHeapSize() { return 320000; }
  uint32_t getFreePsram() { return 0; }
  uint64_t getEfuseMac() { return 0x112233445529ULL; }
  void restart() {}
};
extern HostEsp ESP;

/* --- ESP system bits the sketch reaches for directly --- */
typedef enum {
  ESP_RST_UNKNOWN = 0, ESP_RST_POWERON, ESP_RST_EXT, ESP_RST_SW, ESP_RST_PANIC,
  ESP_RST_INT_WDT, ESP_RST_TASK_WDT, ESP_RST_WDT, ESP_RST_DEEPSLEEP, ESP_RST_BROWNOUT, ESP_RST_SDIO,
  ESP_RST_USB, ESP_RST_JTAG, ESP_RST_EFUSE, ESP_RST_PWR_GLITCH, ESP_RST_CPU_LOCKUP
} esp_reset_reason_t;
esp_reset_reason_t esp_reset_reason(void);
uint32_t esp_get_minimum_free_heap_size(void);
uint32_t esp_get_free_heap_size(void);
uint32_t esp_random(void);
void esp_restart(void);

#define MALLOC_CAP_EXEC       (1 << 0)
#define MALLOC_CAP_32BIT      (1 << 1)
#define MALLOC_CAP_8BIT       (1 << 2)
#define MALLOC_CAP_DMA        (1 << 3)
#define MALLOC_CAP_SPIRAM     (1 << 10)
#define MALLOC_CAP_INTERNAL   (1 << 11)
#define MALLOC_CAP_DEFAULT    (1 << 12)
void *heap_caps_malloc(size_t n, uint32_t caps);
void *heap_caps_calloc(size_t n, size_t sz, uint32_t caps);
void heap_caps_free(void *p);
size_t heap_caps_get_free_size(uint32_t caps);
size_t heap_caps_get_minimum_free_size(uint32_t caps);
size_t heap_caps_get_largest_free_block(uint32_t caps);

/* --- FreeRTOS, enough to compile: the renderer is single-threaded --- */
typedef void *SemaphoreHandle_t;
typedef void *TaskHandle_t;
typedef void *QueueHandle_t;
typedef uint32_t TickType_t;
typedef int BaseType_t;
typedef struct { int dummy; } portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED { 0 }
#define portMAX_DELAY ((TickType_t)0xFFFFFFFFu)
#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define pdFAIL 0
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
#define tskNO_AFFINITY 0x7FFFFFFF
#define configMAX_PRIORITIES 25
SemaphoreHandle_t xSemaphoreCreateMutex(void);
SemaphoreHandle_t xSemaphoreCreateBinary(void);
BaseType_t xSemaphoreTake(SemaphoreHandle_t, TickType_t);
BaseType_t xSemaphoreGive(SemaphoreHandle_t);
BaseType_t xSemaphoreGiveFromISR(SemaphoreHandle_t, BaseType_t *);
void enableLoopWDT(void);
void *heap_caps_aligned_alloc(size_t align, size_t n, uint32_t caps);
void vTaskDelay(TickType_t);
void vTaskDelete(TaskHandle_t);
void vTaskSuspend(TaskHandle_t);
void vTaskResume(TaskHandle_t);
BaseType_t xTaskCreatePinnedToCore(void (*)(void *), const char *, uint32_t, void *, int, TaskHandle_t *, int);
BaseType_t xTaskCreate(void (*)(void *), const char *, uint32_t, void *, int, TaskHandle_t *);
uint32_t uxTaskGetStackHighWaterMark(TaskHandle_t);
void portENTER_CRITICAL(portMUX_TYPE *);
void portEXIT_CRITICAL(portMUX_TYPE *);
#define taskENTER_CRITICAL(m) portENTER_CRITICAL(m)
#define taskEXIT_CRITICAL(m) portEXIT_CRITICAL(m)
QueueHandle_t xQueueCreate(uint32_t, uint32_t);
void vQueueDelete(QueueHandle_t);
BaseType_t xQueueSend(QueueHandle_t, const void *, TickType_t);
BaseType_t xQueueReceive(QueueHandle_t, void *, TickType_t);

/* --- NeoGPS types the sketch names --- */
namespace NeoGPS {
struct Location_t {
  int32_t _lat = 0, _lon = 0;
  Location_t() {}
  Location_t(int32_t a, int32_t b) : _lat(a), _lon(b) {}
  int32_t lat() const { return _lat; }
  int32_t lon() const { return _lon; }
  void lat(int32_t v) { _lat = v; }
  void lon(int32_t v) { _lon = v; }
  float DistanceMiles(const Location_t &) const { return 0.0f; }
  float DistanceKm(const Location_t &) const { return 0.0f; }
};
}
