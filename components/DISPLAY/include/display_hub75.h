#ifndef DISPLAY_HUB75_H_
#define DISPLAY_HUB75_H_

#include <stdint.h>
#include "esp_err.h"

esp_err_t display_hub75_init(void);
void display_hub75_clear(void);
void display_hub75_render(void);
void display_hub75_pixel(int16_t x, int16_t y, uint8_t point);
void display_hub75_set_brightness(uint8_t value);
void display_hub75_set_percent(uint8_t percent);

#endif
