#pragma once
#include <stdint.h>
typedef int gpio_num_t;
/* v1.0.30-DD43-M9N — the enum's own name for "no pin" in core 4.0.0. The sketch began
   using it in lcdPanelInit(); the host shim had no counterpart and the render failed. */
#define GPIO_NUM_NC ((gpio_num_t)-1)
typedef int esp_err_t;
static inline esp_err_t gpio_hold_en(gpio_num_t) { return 0; }
static inline esp_err_t gpio_hold_dis(gpio_num_t) { return 0; }
