#include "display_scene.h"

#include "display_framebuffer.h"
#include "display_palette.h"

void display_scene_prepare_frame(void) {
#if CONFIG_DISPLAY_BACKEND_HUB75
    // Slabe cervene pozadi nechavame jen jako docasny debug motiv,
    // ale uz je centralne na scene vrstve a pujde snadno vypnout nahradou tematu.
    display_framebuffer_fill(DISPLAY_COLOR_RED_DIM);
#else
    display_framebuffer_clear();
#endif
}

uint8_t display_scene_background(void) {
#if CONFIG_DISPLAY_BACKEND_HUB75
    return DISPLAY_COLOR_RED_DIM;
#else
    return 0;
#endif
}

uint8_t display_scene_clock_foreground(void) {
#if CONFIG_DISPLAY_BACKEND_HUB75
    return DISPLAY_COLOR_AMBER;
#else
    return DISPLAY_COLOR_WHITE;
#endif
}

uint8_t display_scene_clock_separator(void) {
#if CONFIG_DISPLAY_BACKEND_HUB75
    return DISPLAY_COLOR_WHITE;
#else
    return DISPLAY_COLOR_WHITE;
#endif
}
