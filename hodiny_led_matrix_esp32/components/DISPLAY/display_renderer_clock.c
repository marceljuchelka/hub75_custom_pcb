#include "display_renderer_clock.h"

#include "display.h"
#include "display_scene.h"
#include "scroll_font_fixedisk_9x12.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define DISPLAY_DIGIT_WIDTH 4
#define DISPLAY_DIGIT_STEP  5

#if CONFIG_DISPLAY_BACKEND_HUB75
#define DISPLAY_FIXEDISK_DIGIT_WIDTH  DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH
#define DISPLAY_FIXEDISK_DIGIT_STEP   (DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH + 1)
#define DISPLAY_FIXEDISK_DIGIT_HEIGHT DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT
#define DISPLAY_HUB75_ANIM_STEPS 7
#define DISPLAY_HUB75_ANIM_DELAY_TICKS 3
#define DISPLAY_HUB75_CLK_COLON_Y_OFFSET 1

// HUB75: rucni X pozice pro kazdy prvek (v pixelech od leveho okraje viewportu).
// Uprav si podle oka: H1, H2, DH (dvojtecka hodin), M1, M2, DM (dvojtecka minut), S1, S2.
#define DISPLAY_HUB75_CLK_X_OFFSET 2
#define DISPLAY_HUB75_CLK_Y_OFFSET -2
#define DISPLAY_HUB75_CLK_X_H1  2
#define DISPLAY_HUB75_CLK_X_H2  10
#define DISPLAY_HUB75_CLK_X_DH  18
#define DISPLAY_HUB75_CLK_X_M1  23
#define DISPLAY_HUB75_CLK_X_M2  31
#define DISPLAY_HUB75_CLK_X_DM  39
#define DISPLAY_HUB75_CLK_X_S1  44
#define DISPLAY_HUB75_CLK_X_S2  52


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

static void display_hub75_draw_clock_static(const uint8_t *digits, uint8_t show_seconds, uint8_t blink, uint8_t fg, uint8_t bg, int16_t y) {
    display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_H1 + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[0]), fg);
    display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_H2 + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[1]), fg);
    display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_DH + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET + DISPLAY_HUB75_CLK_COLON_Y_OFFSET, (uint8_t)':', fg);

    display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_M1 + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[2]), fg);
    display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_M2 + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[3]), fg);

    if (show_seconds) {
        display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_DM + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET + DISPLAY_HUB75_CLK_COLON_Y_OFFSET, (uint8_t)':', blink ? fg : bg);
        display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_S1 + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[4]), fg);
        display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_S2 + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[5]), fg);
    }
}

static void display_hub75_draw_clock_anim(const uint8_t *last_digits, const uint8_t *digits, uint8_t show_seconds, uint8_t blink, uint8_t fg, uint8_t bg, int16_t y) {
    // Animace vertikalniho "preklopeni" pro zmenene cislice, stejne kroky jako MAX.
    const int16_t base_x[6] = {
        DISPLAY_HUB75_CLK_X_H1 + DISPLAY_HUB75_CLK_X_OFFSET,
        DISPLAY_HUB75_CLK_X_H2 + DISPLAY_HUB75_CLK_X_OFFSET,
        DISPLAY_HUB75_CLK_X_M1 + DISPLAY_HUB75_CLK_X_OFFSET,
        DISPLAY_HUB75_CLK_X_M2 + DISPLAY_HUB75_CLK_X_OFFSET,
        DISPLAY_HUB75_CLK_X_S1 + DISPLAY_HUB75_CLK_X_OFFSET,
        DISPLAY_HUB75_CLK_X_S2 + DISPLAY_HUB75_CLK_X_OFFSET,
    };

    bool anim_mask[6] = {false, false, false, false, false, false};
    int limit = show_seconds ? 6 : 4;

    for (int i = 0; i < limit; i++) {
        if (last_digits[i] != digits[i]) {
            anim_mask[i] = true;
        }
    }

    // Kaskadove preklopeni jako odometr: pri prechodu 9->0 preklopi i vyssi cislici.
    for (int i = limit - 1; i > 0; i--) {
        if (digits[i] < last_digits[i]) {
            anim_mask[i] = true;
            anim_mask[i - 1] = true;
        }
    }

    int16_t base_y = (int16_t)(y + DISPLAY_HUB75_CLK_Y_OFFSET);
    int16_t max_shift = (int16_t)DISPLAY_VIEW_HEIGHT_PX - base_y;
    if (max_shift < DISPLAY_FIXEDISK_DIGIT_HEIGHT) {
        max_shift = DISPLAY_FIXEDISK_DIGIT_HEIGHT;
    }

    for (int step = 0; step < DISPLAY_HUB75_ANIM_STEPS; step++) {
        int16_t shift_old = (int16_t)((max_shift * step) / (DISPLAY_HUB75_ANIM_STEPS - 1));
        int16_t shift_new = (int16_t)((DISPLAY_FIXEDISK_DIGIT_HEIGHT * step) / (DISPLAY_HUB75_ANIM_STEPS - 1));
        display_prepare_frame();

        for (int i = 0; i < limit; i++) {
            if (anim_mask[i]) {
                // Smer shora dolu: stara cifra sjizdi dolu, nova prijizdi shora.
                display_fixedisk_draw_char(base_x[i], base_y + shift_old, (uint8_t)('0' + last_digits[i]), fg);
                display_fixedisk_draw_char(base_x[i], base_y - (DISPLAY_FIXEDISK_DIGIT_HEIGHT - shift_new), (uint8_t)('0' + digits[i]), fg);
            } else {
                display_fixedisk_draw_char(base_x[i], base_y, (uint8_t)('0' + digits[i]), fg);
            }
        }

        // Dvojtecka hodin
        display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_DH + DISPLAY_HUB75_CLK_X_OFFSET, base_y + DISPLAY_HUB75_CLK_COLON_Y_OFFSET, (uint8_t)':', fg);

        if (show_seconds) {
            // Dvojtecka minut
            display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_DM + DISPLAY_HUB75_CLK_X_OFFSET, base_y + DISPLAY_HUB75_CLK_COLON_Y_OFFSET, (uint8_t)':', blink ? fg : bg);
        }

        display_render();
        vTaskDelay(DISPLAY_HUB75_ANIM_DELAY_TICKS);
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
    total_width -= show_seconds ? 10 : 5;
    x = (DISPLAY_VIEW_WIDTH_PX - total_width) / 2;
    x += 1;
    y = (DISPLAY_VIEW_HEIGHT_PX >= DISPLAY_FIXEDISK_DIGIT_HEIGHT)
        ? (DISPLAY_VIEW_HEIGHT_PX - DISPLAY_FIXEDISK_DIGIT_HEIGHT)
        : 0;
    // y -= 1;
#endif

    if (x < 0) {
        x = 0;
    }

    display_prepare_frame();

#if CONFIG_DISPLAY_BACKEND_HUB75
    static uint8_t last_digits[6] = {0};
    static bool last_valid = false;
    uint8_t bg = display_scene_background();
    uint8_t blink = (uint8_t)((ss & 1U) != 0U);
    bool changed = false;

    if (last_valid) {
        int limit = show_seconds ? 6 : 4;
        for (int i = 0; i < limit; i++) {
            if (last_digits[i] != digits[i]) {
                changed = true;
                break;
            }
        }
    }

    if (!last_valid || !changed) {
        display_hub75_draw_clock_static(digits, show_seconds, blink, fg, bg, y);
    } else {
        display_hub75_draw_clock_anim(last_digits, digits, show_seconds, blink, fg, bg, y);
    }

    for (int i = 0; i < 6; i++) {
        last_digits[i] = digits[i];
    }
    last_valid = true;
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
