#include "display_renderer_clock.h"

#include "display.h"
#include "display_scene.h"

#define DISPLAY_DIGIT_WIDTH 4
#define DISPLAY_DIGIT_STEP  5

void display_renderer_clock_draw(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds) {
    uint8_t digits[6] = {
        (uint8_t)(hh / 10),
        (uint8_t)(hh % 10),
        (uint8_t)(mm / 10),
        (uint8_t)(mm % 10),
        (uint8_t)(ss / 10),
        (uint8_t)(ss % 10),
    };
    uint8_t fg = display_scene_clock_foreground();
    uint8_t sep = display_scene_clock_separator();
    int16_t digit_count = show_seconds ? 6 : 4;
    int16_t total_width = (digit_count * DISPLAY_DIGIT_WIDTH) + ((digit_count - 1) * 1) + (show_seconds ? 4 : 2);
    int16_t x = (DISPLAY_VIEW_WIDTH_PX - total_width) / 2;
    int16_t y = (DISPLAY_VIEW_HEIGHT_PX >= 8) ? ((DISPLAY_VIEW_HEIGHT_PX - 8) / 2) : 0;

    if (x < 0) {
        x = 0;
    }

    display_prepare_frame();

    display_char4x8_color(x, y, digits[0], fg);
    x += DISPLAY_DIGIT_STEP;
    display_char4x8_color(x, y, digits[1], fg);
    x += DISPLAY_DIGIT_STEP;

    display_pixel(x, y + 2, sep);
    display_pixel(x, y + 5, sep);
    x += 2;

    display_char4x8_color(x, y, digits[2], fg);
    x += DISPLAY_DIGIT_STEP;
    display_char4x8_color(x, y, digits[3], fg);
    x += DISPLAY_DIGIT_STEP;

    if (show_seconds) {
        uint8_t blink = (uint8_t)((ss & 1U) != 0U);
        display_pixel(x, y + 2, blink ? sep : 0U);
        display_pixel(x, y + 5, blink ? sep : 0U);
        x += 2;

        display_char4x8_color(x, y, digits[4], fg);
        x += DISPLAY_DIGIT_STEP;
        display_char4x8_color(x, y, digits[5], fg);
    }
}
