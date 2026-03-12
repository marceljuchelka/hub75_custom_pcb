#include "display_palette.h"

void display_palette_color_to_rgb(uint8_t color, uint8_t *r, uint8_t *g, uint8_t *b) {
    uint8_t rr = 0;
    uint8_t gg = 0;
    uint8_t bb = 0;

    switch (color) {
        case DISPLAY_COLOR_WHITE:
            rr = 255;
            gg = 255;
            bb = 255;
            break;
        case DISPLAY_COLOR_RED_DIM:
            rr = 48;
            gg = 0;
            bb = 0;
            break;
        case DISPLAY_COLOR_BLUE:
            bb = 255;
            break;
        case DISPLAY_COLOR_GREEN:
            gg = 255;
            break;
        case DISPLAY_COLOR_AMBER:
            rr = 255;
            gg = 160;
            bb = 0;
            break;
        case DISPLAY_COLOR_RED:
            rr = 255;
            break;
        case DISPLAY_COLOR_GRAY:
            rr = 96;
            gg = 96;
            bb = 96;
            break;
        default:
            break;
    }

    *r = rr;
    *g = gg;
    *b = bb;
}
