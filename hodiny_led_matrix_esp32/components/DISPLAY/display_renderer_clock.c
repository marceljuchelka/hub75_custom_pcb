#include "display_renderer_clock.h"

#include "display.h"
#include "display_scene.h"
#include "scroll_font_fixedisk_9x12.h"

#define DISPLAY_DIGIT_WIDTH 4
#define DISPLAY_DIGIT_STEP  5

#if CONFIG_DISPLAY_BACKEND_HUB75
#define DISPLAY_FIXEDISK_DIGIT_WIDTH  DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH
#define DISPLAY_FIXEDISK_DIGIT_STEP   (DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH + 1)
#define DISPLAY_FIXEDISK_DIGIT_HEIGHT DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT

static int display_fixedisk_get_index(uint8_t ascii) {
    if (ascii < DISPLAY_SCROLL_FONT_FIXEDISK_FIRST_CHAR || ascii > DISPLAY_SCROLL_FONT_FIXEDISK_LAST_CHAR) {
        return -1;
    }
    return (int)(ascii - DISPLAY_SCROLL_FONT_FIXEDISK_FIRST_CHAR);
}

static uint16_t display_fixedisk_get_row(uint8_t ascii, uint8_t row) {
    int index = display_fixedisk_get_index(ascii);
    if (index < 0 || row >= DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT) {
        return 0;
    }

    size_t base = ((size_t)index * DISPLAY_SCROLL_FONT_FIXEDISK_BYTES_PER_GLYPH) + ((size_t)row * DISPLAY_SCROLL_FONT_FIXEDISK_BYTES_PER_ROW);
    return (uint16_t)fixedisk9x12[base] | ((uint16_t)fixedisk9x12[base + 1] << 8);
}

static void display_fixedisk_draw_char(int16_t x, int16_t y, uint8_t ascii, uint8_t color) {
    if (display_fixedisk_get_index(ascii) < 0) {
        return;
    }

    for (uint8_t row = 0; row < DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT; row++) {
        uint16_t row_bits = display_fixedisk_get_row(ascii, row);
        for (uint8_t col = 0; col < DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH; col++) {
            if ((row_bits >> col) & 0x01) {
                display_pixel(x + col, y + row, color);
            }
        }
    }
}
#endif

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

#if CONFIG_DISPLAY_BACKEND_HUB75
    // HUB75: fixedisk 9x12 a zarovnani na spodni okraj viewportu.
    total_width = (digit_count * DISPLAY_FIXEDISK_DIGIT_WIDTH) + ((digit_count - 1) * 1) + (show_seconds ? 4 : 2);
    x = (DISPLAY_VIEW_WIDTH_PX - total_width) / 2;
    x += 2;
    y = (DISPLAY_VIEW_HEIGHT_PX >= DISPLAY_FIXEDISK_DIGIT_HEIGHT)
        ? (DISPLAY_VIEW_HEIGHT_PX - DISPLAY_FIXEDISK_DIGIT_HEIGHT)
        : 0;
    y -= 1;
#endif

    if (x < 0) {
        x = 0;
    }

    display_prepare_frame();

#if CONFIG_DISPLAY_BACKEND_HUB75
    uint8_t bg = display_scene_background();
    display_fixedisk_draw_char(x, y, (uint8_t)('0' + digits[0]), fg);
    x += DISPLAY_FIXEDISK_DIGIT_STEP;
    display_fixedisk_draw_char(x, y, (uint8_t)('0' + digits[1]), fg);
    x += DISPLAY_FIXEDISK_DIGIT_STEP;

    display_pixel(x, y + 3, sep);
    display_pixel(x, y + 7, sep);
    x += 2;

    display_fixedisk_draw_char(x, y, (uint8_t)('0' + digits[2]), fg);
    x += DISPLAY_FIXEDISK_DIGIT_STEP;
    display_fixedisk_draw_char(x, y, (uint8_t)('0' + digits[3]), fg);
    x += DISPLAY_FIXEDISK_DIGIT_STEP;

    if (show_seconds) {
        uint8_t blink = (uint8_t)((ss & 1U) != 0U);
        display_pixel(x, y + 3, blink ? sep : bg);
        display_pixel(x, y + 7, blink ? sep : bg);
        x += 2;

        display_fixedisk_draw_char(x, y, (uint8_t)('0' + digits[4]), fg);
        x += DISPLAY_FIXEDISK_DIGIT_STEP;
        display_fixedisk_draw_char(x, y, (uint8_t)('0' + digits[5]), fg);
    }
#else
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
#endif
}
