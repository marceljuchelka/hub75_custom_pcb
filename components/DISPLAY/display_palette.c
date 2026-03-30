#include "display_palette.h"
#include "CONFIG.h"

extern REGISTRY_T registry;

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} display_rgb_t;

// Barevne sety pro HUB75 (3 bity). Volba theme v registry.
static const display_rgb_t s_theme_palette[DISPLAY_THEME_COUNT][DISPLAY_COLOR_COUNT] = {
    // DISPLAY_THEME_AMBER
    {
        { 0,   0,   0   }, // BLACK
        { 255, 255, 255 }, // WHITE
        { 64,  0,   0   }, // RED_DIM (pozadi)
        { 0,   0,   255 }, // BLUE
        { 0,   255, 0   }, // GREEN
        { 255, 192, 0   }, // AMBER (hodiny)
        { 255, 0,   0   }, // RED
        { 128, 128, 128 }, // GRAY
    },
    // DISPLAY_THEME_CYAN (cyan na magenta pozadi)
    {
        { 0,   0,   0   }, // BLACK
        { 255, 255, 255 }, // WHITE
        { 48,  0,   48  }, // RED_DIM (pozadi)
        { 0,   0,   255 }, // BLUE
        { 0,   255, 0   }, // GREEN
        { 0,   255, 255 }, // AMBER -> CYAN
        { 255, 0,   0   }, // RED
        { 128, 128, 128 }, // GRAY
    },
    // DISPLAY_THEME_BLUE (zluta na modrem pozadi)
    {
        { 0,   0,   0   }, // BLACK
        { 255, 255, 255 }, // WHITE
        { 0,   0,   64  }, // RED_DIM (pozadi)
        { 0,   0,   255 }, // BLUE
        { 0,   255, 0   }, // GREEN
        { 255, 255, 0   }, // AMBER -> YELLOW
        { 255, 0,   0   }, // RED
        { 128, 128, 128 }, // GRAY
    },
    // DISPLAY_THEME_GREEN (cervena na zelenem pozadi)
    {
        { 0,   0,   0   }, // BLACK
        { 255, 255, 255 }, // WHITE
        { 0,   48,  0   }, // RED_DIM (pozadi)
        { 0,   0,   255 }, // BLUE
        { 0,   255, 0   }, // GREEN
        { 255, 0,   0   }, // AMBER -> RED
        { 255, 0,   0   }, // RED
        { 128, 128, 128 }, // GRAY
    },
    // DISPLAY_THEME_CUSTOM (placeholder, realne barvy jdou z registry)
    {
        { 0,   0,   0   }, // BLACK
        { 255, 255, 255 }, // WHITE
        { 64,  0,   0   }, // RED_DIM (pozadi)
        { 0,   0,   255 }, // BLUE
        { 0,   255, 0   }, // GREEN
        { 255, 192, 0   }, // AMBER (hodiny)
        { 255, 0,   0   }, // RED
        { 128, 128, 128 }, // GRAY
    },
};

static uint8_t lift_nonzero(uint8_t v, uint8_t min_nonzero) {
    if (v == 0) return 0;
    return (v < min_nonzero) ? min_nonzero : v;
}

void display_palette_color_to_rgb(uint8_t color, uint8_t *r, uint8_t *g, uint8_t *b) {
    uint8_t theme = registry.display_theme;
    if (theme >= DISPLAY_THEME_COUNT) theme = DISPLAY_THEME_AMBER;

    if (color >= DISPLAY_COLOR_COUNT) {
        *r = 0;
        *g = 0;
        *b = 0;
        return;
    }

    if (theme == DISPLAY_THEME_CUSTOM) {
        // Custom RGB z registry: pozadi a hodiny.
        if (color == DISPLAY_COLOR_RED_DIM) {
            *r = lift_nonzero(registry.display_bg_r, 8);
            *g = lift_nonzero(registry.display_bg_g, 8);
            *b = lift_nonzero(registry.display_bg_b, 8);
            return;
        }
        if (color == DISPLAY_COLOR_AMBER) {
            *r = lift_nonzero(registry.display_clock_r, 8);
            *g = lift_nonzero(registry.display_clock_g, 8);
            *b = lift_nonzero(registry.display_clock_b, 8);
            return;
        }
    }

    display_rgb_t rgb = s_theme_palette[theme][color];
    *r = rgb.r;
    *g = rgb.g;
    *b = rgb.b;
}
