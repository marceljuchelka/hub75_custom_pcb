#include "display_renderer_clock.h"

#include "display.h"
#include "display_layout.h"
#include "display_scene.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "scroll_font_fixedisk_9x12.h"
#include <stdio.h>

#define DISPLAY_DIGIT_WIDTH 4
#define DISPLAY_DIGIT_STEP  5

extern int inverter_display_get_layout_mode(void);

#if CONFIG_DISPLAY_BACKEND_HUB75
#define DISPLAY_FIXEDISK_DIGIT_WIDTH  DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH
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

static void display_clock_layout1_large(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t fg, uint8_t bg,
                                        const display_clock_large_layout_t *layout) {
    if (!layout) {
        return;
    }
    uint8_t blink = (uint8_t)((ss & 1U) != 0U);
    display_fixedisk_draw_char(layout->x_h1, layout->y, (uint8_t)('0' + (hh / 10U)), fg);
    display_fixedisk_draw_char(layout->x_h2, layout->y, (uint8_t)('0' + (hh % 10U)), fg);
    display_fixedisk_draw_char(layout->x_dh, layout->y + 1, (uint8_t)':', blink ? fg : bg);
    display_fixedisk_draw_char(layout->x_m1, layout->y, (uint8_t)('0' + (mm / 10U)), fg);
    display_fixedisk_draw_char(layout->x_m2, layout->y, (uint8_t)('0' + (mm % 10U)), fg);
    display_fixedisk_draw_char(layout->x_dm, layout->y + 1, (uint8_t)':', blink ? fg : bg);
    display_fixedisk_draw_char(layout->x_s1, layout->y, (uint8_t)('0' + (ss / 10U)), fg);
    display_fixedisk_draw_char(layout->x_s2, layout->y, (uint8_t)('0' + (ss % 10U)), fg);
}

static void display_clock_layout2_small(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t fg,
                                         const display_clock_small_layout_t *layout) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%02u%c%02u",
             (unsigned)hh, (ss & 1U) ? ':' : ' ',
             (unsigned)mm);
    // Stejny maly font jako ve spodni casti displeje.
    if (!layout) {
        return;
    }
    display_text_tiny3x5_abs_color(layout->x, layout->y, buf, fg);
}
#endif

static void display_renderer_clock_draw_impl(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds, bool prepare_frame,
                                             bool force_static) {
    uint8_t fg = display_scene_clock_foreground();

#if CONFIG_DISPLAY_BACKEND_HUB75
    int layout_mode = inverter_display_get_layout_mode();
    const display_layout_t *layout = display_layout_get_for_mode(layout_mode);
    if (prepare_frame) {
        display_prepare_frame();
    }

    if (layout_mode == 2) {
        display_clock_layout2_small(hh, mm, ss, fg, &layout->clock_small);
    } else {
        uint8_t bg = display_scene_background();
        display_clock_layout1_large(hh, mm, ss, fg, bg, &layout->clock_large);
    }
    (void)show_seconds;
    (void)force_static;
#else
    uint8_t digits[6] = {
        (uint8_t)(hh / 10),
        (uint8_t)(hh % 10),
        (uint8_t)(mm / 10),
        (uint8_t)(mm % 10),
        (uint8_t)(ss / 10),
        (uint8_t)(ss % 10),
    };
    uint8_t sep = display_scene_clock_separator();
    int16_t digit_count = show_seconds ? 6 : 4;
    int16_t total_width = (digit_count * DISPLAY_DIGIT_WIDTH) + ((digit_count - 1) * 1) + (show_seconds ? 4 : 2);
    int16_t x = (DISPLAY_VIEW_WIDTH_PX - total_width) / 2;
    int16_t y = (DISPLAY_VIEW_HEIGHT_PX >= 8) ? ((DISPLAY_VIEW_HEIGHT_PX - 8) / 2) : 0;

    if (x < 0) {
        x = 0;
    }

    if (prepare_frame) {
        display_prepare_frame();
    }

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

void display_renderer_clock_draw(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds) {
    display_renderer_clock_draw_impl(hh, mm, ss, show_seconds, true, false);
}

void display_renderer_clock_draw_layer(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds) {
    display_renderer_clock_draw_impl(hh, mm, ss, show_seconds, false, false);
}

void display_renderer_clock_draw_static_layer(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds) {
    display_renderer_clock_draw_impl(hh, mm, ss, show_seconds, false, true);
}
