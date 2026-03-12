#ifndef DISPLAY_FRAMEBUFFER_H_
#define DISPLAY_FRAMEBUFFER_H_

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t display_framebuffer_init(void);
void display_framebuffer_clear(void);
void display_framebuffer_fill(uint8_t color);
void display_framebuffer_pixel(int16_t x, int16_t y, uint8_t color);
uint8_t display_framebuffer_get_pixel(int16_t x, int16_t y);
void display_framebuffer_flush(void);
bool display_framebuffer_is_ready(void);

#endif
