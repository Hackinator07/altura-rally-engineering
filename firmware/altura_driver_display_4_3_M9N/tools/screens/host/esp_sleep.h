#pragma once
#include <stdint.h>
typedef int esp_err_t;
static inline void esp_deep_sleep_start(void) {}
static inline esp_err_t esp_sleep_disable_wakeup_source(int) { return 0; }
#define ESP_SLEEP_WAKEUP_ALL 0
