#pragma once
#include "esp_lcd_panel_ops.h"
#define LCD_CLK_SRC_DEFAULT 0
/* v1.0.30-DD43-M9N — core 4.0.0 replaced bits_per_pixel with a format for each side of
   the panel. Mirrored here so the host build sees the same struct the firmware does. */
typedef int lcd_color_format_t;
#define LCD_COLOR_FMT_RGB565 1
typedef struct {
  int clk_src;
  struct {
    uint32_t pclk_hz; uint32_t h_res, v_res;
    uint32_t hsync_pulse_width, hsync_back_porch, hsync_front_porch, vsync_pulse_width, vsync_back_porch, vsync_front_porch;
    struct { uint32_t hsync_idle_low, vsync_idle_low, de_idle_high, pclk_active_neg, pclk_idle_high; } flags;
  } timings;
  size_t data_width, num_fbs, bounce_buffer_size_px, dma_burst_size;
  lcd_color_format_t in_color_format, out_color_format; /* v1.0.30-DD43-M9N — was bits_per_pixel */
  int hsync_gpio_num, vsync_gpio_num, de_gpio_num, pclk_gpio_num, disp_gpio_num, data_gpio_nums[16];
  struct { uint32_t fb_in_psram; } flags;
} esp_lcd_rgb_panel_config_t;
typedef struct { int dummy; } esp_lcd_rgb_panel_event_data_t;
typedef bool (*esp_lcd_rgb_panel_vsync_cb_t)(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t *, void *);
typedef struct { esp_lcd_rgb_panel_vsync_cb_t on_vsync; } esp_lcd_rgb_panel_event_callbacks_t;
esp_err_t esp_lcd_new_rgb_panel(const esp_lcd_rgb_panel_config_t *, esp_lcd_panel_handle_t *);
esp_err_t esp_lcd_rgb_panel_get_frame_buffer(esp_lcd_panel_handle_t, uint32_t n, void **fb0, ...);
esp_err_t esp_lcd_rgb_panel_register_event_callbacks(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_callbacks_t *, void *);
