#ifndef DISPLAY_RENDERER_CLOCK_H_
#define DISPLAY_RENDERER_CLOCK_H_

#include <stdint.h>

void display_renderer_clock_draw(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds);
void display_renderer_clock_draw_layer(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds);
void display_renderer_clock_draw_static_layer(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds);

#endif
