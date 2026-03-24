#include "display_renderer_clock.h"

#include "display.h"
#include "display_scene.h"
#include "COMMAND.h"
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
#define DISPLAY_HUB75_NIGHT_BLEND_STEPS 12
#define DISPLAY_HUB75_NIGHT_BLEND_DELAY_TICKS 2

// HUB75: rucni X pozice pro kazdy prvek (v pixelech od leveho okraje viewportu).
// Uprav si podle oka: H1, H2, DH (dvojtecka hodin), M1, M2, DM (dvojtecka minut), S1, S2.
#define DISPLAY_HUB75_CLK_X_OFFSET 2
#define DISPLAY_HUB75_CLK_Y_OFFSET -18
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

static void display_fixedisk_draw_char_rows(int16_t x, int16_t y, uint8_t ascii, uint8_t color, int16_t row_start, int16_t row_end) {
    if (display_fixedisk_get_index(ascii) < 0) {
        return;
    }
    if (row_start < 0) row_start = 0;
    if (row_end > DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT) row_end = DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT;
    if (row_start >= row_end) return;

    for (int16_t row = row_start; row < row_end; row++) {
        uint16_t row_bits = display_fixedisk_get_row(ascii, (uint8_t)row);
        for (uint8_t col = 0; col < DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH; col++) {
            if ((row_bits >> col) & 0x01) {
                display_pixel(x + col, y + row, color);
            }
        }
    }
}

static uint8_t display_bayer4x4_value(uint8_t x, uint8_t y) {
    // 4x4 Bayer matrix pro dithering (0..15).
    static const uint8_t bayer4x4[4][4] = {
        {0, 8, 2, 10},
        {12, 4, 14, 6},
        {3, 11, 1, 9},
        {15, 7, 13, 5},
    };
    return bayer4x4[y & 3U][x & 3U];
}

static void display_fixedisk_draw_char_blend_dither(int16_t x, int16_t y, uint8_t old_ascii, uint8_t new_ascii, uint8_t color, uint8_t threshold16) {
    if (display_fixedisk_get_index(old_ascii) < 0 || display_fixedisk_get_index(new_ascii) < 0) {
        return;
    }

    for (uint8_t row = 0; row < DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT; row++) {
        uint16_t old_bits = display_fixedisk_get_row(old_ascii, row);
        uint16_t new_bits = display_fixedisk_get_row(new_ascii, row);
        for (uint8_t col = 0; col < DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH; col++) {
            bool old_on = ((old_bits >> col) & 0x01) != 0;
            bool new_on = ((new_bits >> col) & 0x01) != 0;
            if (!old_on && !new_on) {
                continue;
            }

            bool draw_new = false;
            bool draw_old = false;

            if (old_on && new_on) {
                draw_new = true;
            } else {
                uint8_t b = display_bayer4x4_value(col, row);
                if (new_on) {
                    draw_new = (b < threshold16);
                } else if (old_on) {
                    draw_old = (b >= threshold16);
                }
            }

            if (draw_new) {
                display_pixel(x + col, y + row, color);
            } else if (draw_old) {
                display_pixel(x + col, y + row, color);
            }
        }
    }
}

static void display_hub75_build_anim_mask(const uint8_t *last_digits, const uint8_t *digits, uint8_t show_seconds, bool *anim_mask, int *out_limit) {
    int limit = show_seconds ? 6 : 4;
    if (out_limit) *out_limit = limit;
    for (int i = 0; i < 6; i++) {
        anim_mask[i] = false;
    }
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
}

static void display_hub75_draw_clock_static(const uint8_t *digits, uint8_t show_seconds, uint8_t blink, uint8_t fg, uint8_t bg, int16_t y) {
    display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_H1 + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[0]), fg);
    display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_H2 + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[1]), fg);
    display_fixedisk_draw_char(
        DISPLAY_HUB75_CLK_X_DH + DISPLAY_HUB75_CLK_X_OFFSET,
        y + DISPLAY_HUB75_CLK_Y_OFFSET + DISPLAY_HUB75_CLK_COLON_Y_OFFSET,
        (uint8_t)':',
        blink ? fg : bg);

    display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_M1 + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[2]), fg);
    display_fixedisk_draw_char(DISPLAY_HUB75_CLK_X_M2 + DISPLAY_HUB75_CLK_X_OFFSET, y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[3]), fg);

    if (show_seconds) {
        display_fixedisk_draw_char(
            DISPLAY_HUB75_CLK_X_DM + DISPLAY_HUB75_CLK_X_OFFSET,
            y + DISPLAY_HUB75_CLK_Y_OFFSET + DISPLAY_HUB75_CLK_COLON_Y_OFFSET,
            (uint8_t)':',
            blink ? fg : bg);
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
    int limit = 0;
    display_hub75_build_anim_mask(last_digits, digits, show_seconds, anim_mask, &limit);

    int16_t base_y = (int16_t)(y + DISPLAY_HUB75_CLK_Y_OFFSET);
    // Animace jen v ramci vysky fontu (ne pres cely viewport).
    int16_t max_shift = (int16_t)DISPLAY_FIXEDISK_DIGIT_HEIGHT;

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
        display_fixedisk_draw_char(
            DISPLAY_HUB75_CLK_X_DH + DISPLAY_HUB75_CLK_X_OFFSET,
            base_y + DISPLAY_HUB75_CLK_COLON_Y_OFFSET,
            (uint8_t)':',
            blink ? fg : bg);

        if (show_seconds) {
            // Dvojtecka minut
            display_fixedisk_draw_char(
                DISPLAY_HUB75_CLK_X_DM + DISPLAY_HUB75_CLK_X_OFFSET,
                base_y + DISPLAY_HUB75_CLK_COLON_Y_OFFSET,
                (uint8_t)':',
                blink ? fg : bg);
        }

        display_render();
        vTaskDelay(DISPLAY_HUB75_ANIM_DELAY_TICKS);
    }

    // Finalni staticky frame, aby nezustavala "spadla" stara cifra.
    display_prepare_frame();
    display_hub75_draw_clock_static(digits, show_seconds, blink, fg, bg, y);
    display_render();
}

static void display_hub75_draw_clock_blend_frame(const uint8_t *last_digits, const uint8_t *digits, uint8_t show_seconds, uint8_t blink,
                                                 uint8_t fg, uint8_t bg, int16_t y, uint8_t threshold16) {
    // Jemne "prolnuti" bez posunu: dithering pres celou cifru (sachovnice).
    const int16_t base_x[6] = {
        DISPLAY_HUB75_CLK_X_H1 + DISPLAY_HUB75_CLK_X_OFFSET,
        DISPLAY_HUB75_CLK_X_H2 + DISPLAY_HUB75_CLK_X_OFFSET,
        DISPLAY_HUB75_CLK_X_M1 + DISPLAY_HUB75_CLK_X_OFFSET,
        DISPLAY_HUB75_CLK_X_M2 + DISPLAY_HUB75_CLK_X_OFFSET,
        DISPLAY_HUB75_CLK_X_S1 + DISPLAY_HUB75_CLK_X_OFFSET,
        DISPLAY_HUB75_CLK_X_S2 + DISPLAY_HUB75_CLK_X_OFFSET,
    };

    bool anim_mask[6] = {false, false, false, false, false, false};
    int limit = 0;
    display_hub75_build_anim_mask(last_digits, digits, show_seconds, anim_mask, &limit);

    for (int i = 0; i < limit; i++) {
        if (anim_mask[i]) {
            display_fixedisk_draw_char_blend_dither(
                base_x[i],
                y + DISPLAY_HUB75_CLK_Y_OFFSET,
                (uint8_t)('0' + last_digits[i]),
                (uint8_t)('0' + digits[i]),
                fg,
                threshold16);
        } else {
            display_fixedisk_draw_char(base_x[i], y + DISPLAY_HUB75_CLK_Y_OFFSET, (uint8_t)('0' + digits[i]), fg);
        }
    }

    display_fixedisk_draw_char(
        DISPLAY_HUB75_CLK_X_DH + DISPLAY_HUB75_CLK_X_OFFSET,
        y + DISPLAY_HUB75_CLK_Y_OFFSET + DISPLAY_HUB75_CLK_COLON_Y_OFFSET,
        (uint8_t)':',
        blink ? fg : bg);
    if (show_seconds) {
        display_fixedisk_draw_char(
            DISPLAY_HUB75_CLK_X_DM + DISPLAY_HUB75_CLK_X_OFFSET,
            y + DISPLAY_HUB75_CLK_Y_OFFSET + DISPLAY_HUB75_CLK_COLON_Y_OFFSET,
            (uint8_t)':',
            blink ? fg : bg);
    }
}

static void display_hub75_draw_clock_blend(const uint8_t *last_digits, const uint8_t *digits, uint8_t show_seconds, uint8_t blink, uint8_t fg, uint8_t bg, int16_t y) {
    for (int step = 0; step < DISPLAY_HUB75_NIGHT_BLEND_STEPS; step++) {
        uint8_t threshold16 = (uint8_t)(((step + 1) * 16) / DISPLAY_HUB75_NIGHT_BLEND_STEPS);
        display_prepare_frame();
        display_hub75_draw_clock_blend_frame(last_digits, digits, show_seconds, blink, fg, bg, y, threshold16);
        display_render();
        vTaskDelay(DISPLAY_HUB75_NIGHT_BLEND_DELAY_TICKS);
    }
}
#endif

static void display_renderer_clock_draw_impl(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds, bool prepare_frame,
                                             bool force_static) {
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

    if (prepare_frame) {
        display_prepare_frame();
    }

#if CONFIG_DISPLAY_BACKEND_HUB75
    static uint8_t last_digits[6] = {0};
    static bool last_valid = false;
    uint8_t bg = display_scene_background();
    uint8_t blink = (uint8_t)((ss & 1U) != 0U);
    bool changed = false;
    bool night_quiet = is_night_quiet_active_now();
    uint8_t blink_colons = night_quiet ? 1U : blink;
    if (night_quiet) {
        blink = 1U;
    }

    if (last_valid) {
        int limit = show_seconds ? 6 : 4;
        for (int i = 0; i < limit; i++) {
            if (last_digits[i] != digits[i]) {
                changed = true;
                break;
            }
        }
    }

    if (force_static) {
        display_hub75_draw_clock_static(digits, show_seconds, blink_colons, fg, bg, y);
    } else if (night_quiet) {
        if (!last_valid || !changed) {
            display_hub75_draw_clock_static(digits, show_seconds, blink_colons, fg, bg, y);
        } else {
            display_hub75_draw_clock_blend(last_digits, digits, show_seconds, blink_colons, fg, bg, y);
        }
    } else {
        // Denni rezim: bez animace, prechod skokem.
        display_hub75_draw_clock_static(digits, show_seconds, blink_colons, fg, bg, y);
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

void display_renderer_clock_draw(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds) {
    display_renderer_clock_draw_impl(hh, mm, ss, show_seconds, true, false);
}

void display_renderer_clock_draw_layer(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds) {
    display_renderer_clock_draw_impl(hh, mm, ss, show_seconds, false, false);
}

void display_renderer_clock_draw_static_layer(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds) {
    display_renderer_clock_draw_impl(hh, mm, ss, show_seconds, false, true);
}
