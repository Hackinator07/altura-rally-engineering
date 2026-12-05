#pragma once
/* Host stub of the ESP-IDF RGB LCD driver: the renderer's own flush copies the pixels instead. */
#include <stdint.h>
#include <stddef.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERROR_CHECK(x) do { (void)(x); } while (0)
typedef struct host_lcd_panel *esp_lcd_panel_handle_t;
esp_err_t esp_lcd_panel_reset(esp_lcd_panel_handle_t);
esp_err_t esp_lcd_panel_init(esp_lcd_panel_handle_t);
esp_err_t esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t, int x1, int y1, int x2, int y2, const void *px);
