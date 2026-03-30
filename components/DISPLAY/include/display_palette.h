#ifndef DISPLAY_PALETTE_H_
#define DISPLAY_PALETTE_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DISPLAY_COLOR_BLACK = 0,
    DISPLAY_COLOR_WHITE = 1,
    DISPLAY_COLOR_RED_DIM = 2,
    DISPLAY_COLOR_BLUE = 3,
    DISPLAY_COLOR_GREEN = 4,
    DISPLAY_COLOR_AMBER = 5,
    DISPLAY_COLOR_RED = 6,
    DISPLAY_COLOR_GRAY = 7,
    DISPLAY_COLOR_COUNT
} display_color_t;

typedef enum {
    DISPLAY_THEME_AMBER = 0,
    DISPLAY_THEME_CYAN = 1,
    DISPLAY_THEME_BLUE = 2,
    DISPLAY_THEME_GREEN = 3,
    DISPLAY_THEME_CUSTOM = 4,
    DISPLAY_THEME_COUNT
} display_theme_t;

void display_palette_color_to_rgb(uint8_t color, uint8_t *r, uint8_t *g, uint8_t *b);

#ifdef __cplusplus
}
#endif

#endif
