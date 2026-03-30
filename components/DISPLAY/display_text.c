#include <stdlib.h>
#include <string.h>

#include "display.h"
#include "display_font_max7219.h"
#include "display_font_tiny4x6.h"
#include "display_font_tiny3x5.h"
#include "../../main/main.h"
#include "display_palette.h"
#include "scroll_font_fixedisk_9x12.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define DISPLAY_TEXT_FIXEDISK_CHAR_OFFSET (DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH + 1)
#define DISPLAY_TEXT_MAX_CHAR_OFFSET 6
#define DISPLAY_TEXT_TINY_CHAR_OFFSET 5
#define DISPLAY_TEXT_TINY3_CHAR_OFFSET 4
#define DISPLAY_TEXT_DIAK_TOP_ROWS 4
#define DISPLAY_TEXT_BITMAP_HEIGHT (DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT + DISPLAY_TEXT_DIAK_TOP_ROWS)

typedef struct {
    uint8_t *pixels;
    int16_t width;
    int16_t height;
} display_text_bitmap_t;

// Diakritika fixedisk fontu je ulozena primo u fontu (fixedisk_diacritics[]).

static int display_text_font_get_index(uint8_t ascii) {
    if (ascii < DISPLAY_SCROLL_FONT_FIXEDISK_FIRST_CHAR || ascii > DISPLAY_SCROLL_FONT_FIXEDISK_LAST_CHAR) {
        return -1;
    }
    return (int)(ascii - DISPLAY_SCROLL_FONT_FIXEDISK_FIRST_CHAR);
}

static uint16_t display_text_font_get_row(uint8_t ascii, uint8_t row) {
    int index = display_text_font_get_index(ascii);
    if (index < 0 || row >= DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT) {
        return 0;
    }

    size_t base = ((size_t)index * DISPLAY_SCROLL_FONT_FIXEDISK_BYTES_PER_GLYPH) + ((size_t)row * DISPLAY_SCROLL_FONT_FIXEDISK_BYTES_PER_ROW);
    return (uint16_t)fixedisk9x12[base] | ((uint16_t)fixedisk9x12[base + 1] << 8);
}

static void display_draw_char4x8_impl(int16_t x, int16_t y, uint8_t character) {
    display_char4x8_color(x, y, character, 1);
}

void display_char4x8_color(int16_t x, int16_t y, uint8_t character, uint8_t color) {
    if (character > 12) return;
    for (uint8_t col = 0; col < 4; col++) {
            uint8_t col_byte = display_font_max_stopky4x8[(character * 4) + col];
        for (uint8_t row = 0; row < 8; row++) {
            if ((col_byte >> row) & 0x01) {
                display_pixel(x + col, y + row, color);
            }
        }
    }
}

static inline void display_text_bitmap_pixel(display_text_bitmap_t *bitmap, int16_t x, int16_t y, uint8_t color) {
    if (!bitmap || !bitmap->pixels) return;
    if (x < 0 || y < 0) return;
    if (x >= bitmap->width || y >= bitmap->height) return;
    bitmap->pixels[((size_t)y * (size_t)bitmap->width) + (size_t)x] = color;
}

static int16_t display_text_map_y_from_bottom(int16_t y_bottom, int16_t bitmap_height) {
#if CONFIG_DISPLAY_BACKEND_HUB75
    // HUB75: Y ignorujeme a kotvime text na spodni radek viewportu.
    y_bottom = 0;
#endif
    return (int16_t)DISPLAY_VIEW_HEIGHT_PX - bitmap_height - y_bottom;
}

static int16_t display_text_map_y_from_bottom_scroll(int16_t y_bottom, int16_t bitmap_height) {
#if CONFIG_DISPLAY_BACKEND_HUB75
    // HUB75: u scrollu chceme mit moznost posunu od spodu.
    // Zabrana zaporneho Y, jinak se ukazuje spodni cast textu na horni hrane.
    int16_t max_bottom = (int16_t)DISPLAY_VIEW_HEIGHT_PX - bitmap_height;
    if (max_bottom < 0) max_bottom = 0;
    if (y_bottom < 0) y_bottom = 0;
    if (y_bottom > max_bottom) y_bottom = max_bottom;
    return (int16_t)DISPLAY_VIEW_HEIGHT_PX - bitmap_height - y_bottom;
#else
    return display_text_map_y_from_bottom(y_bottom, bitmap_height);
#endif
}

static display_text_bitmap_t display_text_bitmap_alloc(int16_t width, int16_t height) {
    display_text_bitmap_t bitmap = {0};
    if (width <= 0 || height <= 0) {
        return bitmap;
    }

    size_t size = (size_t)width * (size_t)height;
    bitmap.pixels = (uint8_t *)heap_caps_calloc(size, sizeof(uint8_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!bitmap.pixels) {
        bitmap.pixels = (uint8_t *)heap_caps_calloc(size, sizeof(uint8_t), MALLOC_CAP_8BIT);
    }
    if (!bitmap.pixels) {
        return bitmap;
    }

    bitmap.width = width;
    bitmap.height = height;
    return bitmap;
}

static void display_text_bitmap_free(display_text_bitmap_t *bitmap) {
    if (!bitmap) return;
    if (bitmap->pixels) {
        free(bitmap->pixels);
    }
    bitmap->pixels = NULL;
    bitmap->width = 0;
    bitmap->height = 0;
}

static void display_text_bitmap_blit(const display_text_bitmap_t *bitmap, int16_t dst_x, int16_t dst_y) {
    if (!bitmap || !bitmap->pixels) return;
    for (int16_t y = 0; y < bitmap->height; y++) {
        for (int16_t x = 0; x < bitmap->width; x++) {
            uint8_t color = bitmap->pixels[((size_t)y * (size_t)bitmap->width) + (size_t)x];
            if (color) {
                display_pixel(dst_x + x, dst_y + y, color);
            }
        }
    }
}

static void display_text_bitmap_draw_char5x5_diak(display_text_bitmap_t *bitmap, int16_t x, int16_t y, uint8_t num, uint8_t diak, uint8_t color) {
    if (!bitmap || !bitmap->pixels) return;
    uint8_t ascii = (uint8_t)(num + 32U);
    int glyph_index = display_text_font_get_index(ascii);
    int16_t glyph_y = (int16_t)(y + DISPLAY_TEXT_DIAK_TOP_ROWS);
    if (glyph_index < 0) {
        return;
    }

    for (uint8_t row = 0; row < DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT; row++) {
        uint16_t row_bits = display_text_font_get_row(ascii, row);
        for (uint8_t col = 0; col < DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH; col++) {
            if ((row_bits >> col) & 0x01) {
                uint8_t dst_row = (uint8_t)(DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT - 1U - row);
#if CONFIG_DISPLAY_BACKEND_HUB75
                dst_row = row;
#endif
                display_text_bitmap_pixel(bitmap, x + col, glyph_y + dst_row, color);
            }
        }
    }

    if (diak && diak <= DIAC_MEKCEN_L) {
        const display_text_diacritic_t *overlay = &fixedisk_diacritics[diak];
        int16_t diak_y = y;
        // Diakritiku kotvime na pevnou linku od spodu 9x16 boxu.
        if (ascii >= 'a' && ascii <= 'z') {
            diak_y += (int16_t)(DISPLAY_TEXT_BITMAP_HEIGHT - FIXEDISK_DIACRITIC_Y_FROM_BOTTOM_LOWER);
        } else if (ascii >= 'A' && ascii <= 'Z') {
            diak_y += (int16_t)(DISPLAY_TEXT_BITMAP_HEIGHT - FIXEDISK_DIACRITIC_Y_FROM_BOTTOM_UPPER);
        }

        // Cisty model 9x16: horni 4 radky patri diakritice, 9x12 glyph zacina
        // az od radku 4. Diakritiku tedy kreslime natvrdo do horni casti boxu.
        // Docasne: otoceni diakritiky o 90 stupnu po smeru hodin jako celeho boxu.
        const uint8_t dst_w = overlay->height;
        const uint8_t dst_h = overlay->width;
        for (uint8_t col = 0; col < overlay->width; col++) {
            uint8_t col_bits = overlay->columns[col];
            for (uint8_t row = 0; row < overlay->height; row++) {
                if ((col_bits >> row) & 0x01) {
                    uint8_t rot_x = (uint8_t)(dst_w - 1U - row);
                    uint8_t rot_y = col;
                    display_text_bitmap_pixel(
                        bitmap,
                        x + overlay->x_offset + rot_x,
                        diak_y + rot_y,
                        color);
                }
            }
        }
    }
}

static utf8_cz_char_t decode_utf8_cz_char_impl(const char **str) {
    utf8_cz_char_t out = {'?', DIAC_NONE};
    const unsigned char *s = (const unsigned char *)*str;

    if (*s < 0x80) {
        out.base_ascii = *s;
        (*str)++;
        return out;
    }

    if ((s[0] & 0xE0) == 0xC0 && s[1]) {
        if ((s[1] & 0xC0) != 0x80) {
            // Fallback pro CP1250, kdyz prijde neplatna UTF-8 sekvence.
            switch (s[0]) {
                case 0xF9: out = (utf8_cz_char_t){'u', DIAC_KROUZEK}; break;
                case 0xD9: out = (utf8_cz_char_t){'U', DIAC_KROUZEK}; break;
                default: break;
            }
            (*str)++;
            return out;
        }
        uint16_t code = (uint16_t)(((s[0] & 0x1F) << 6) | (s[1] & 0x3F));
        *str += 2;
        switch (code) {
            case 0x010D: out = (utf8_cz_char_t){'c', DIAC_HACEK}; break;
            case 0x010F: out = (utf8_cz_char_t){'d', DIAC_HACEK}; break;
            case 0x011B: out = (utf8_cz_char_t){'e', DIAC_HACEK}; break;
            case 0x0148: out = (utf8_cz_char_t){'n', DIAC_HACEK}; break;
            case 0x0159: out = (utf8_cz_char_t){'r', DIAC_HACEK}; break;
            case 0x0161: out = (utf8_cz_char_t){'s', DIAC_HACEK}; break;
            case 0x0165: out = (utf8_cz_char_t){'t', DIAC_HACEK}; break;
            case 0x017E: out = (utf8_cz_char_t){'z', DIAC_HACEK}; break;
            case 0x00E1: out = (utf8_cz_char_t){'a', DIAC_CARKA}; break;
            case 0x00E9: out = (utf8_cz_char_t){'e', DIAC_CARKA}; break;
            case 0x00ED: out = (utf8_cz_char_t){'i', DIAC_CARKA}; break;
            case 0x00F3: out = (utf8_cz_char_t){'o', DIAC_CARKA}; break;
            case 0x00FA: out = (utf8_cz_char_t){'u', DIAC_CARKA}; break;
            case 0x00FD: out = (utf8_cz_char_t){'y', DIAC_CARKA}; break;
            case 0x016F: out = (utf8_cz_char_t){'u', DIAC_KROUZEK}; break;
            case 0x013E: out = (utf8_cz_char_t){'l', DIAC_MEKCEN_L}; break;
            case 0x0155: out = (utf8_cz_char_t){'r', DIAC_CARKA}; break;
            case 0x013A: out = (utf8_cz_char_t){'l', DIAC_CARKA}; break;
            case 0x010C: out = (utf8_cz_char_t){'C', DIAC_HACEK}; break;
            case 0x010E: out = (utf8_cz_char_t){'D', DIAC_HACEK}; break;
            case 0x011A: out = (utf8_cz_char_t){'E', DIAC_HACEK}; break;
            case 0x0147: out = (utf8_cz_char_t){'N', DIAC_HACEK}; break;
            case 0x0158: out = (utf8_cz_char_t){'R', DIAC_HACEK}; break;
            case 0x0160: out = (utf8_cz_char_t){'S', DIAC_HACEK}; break;
            case 0x0164: out = (utf8_cz_char_t){'T', DIAC_HACEK}; break;
            case 0x017D: out = (utf8_cz_char_t){'Z', DIAC_HACEK}; break;
            case 0x00C1: out = (utf8_cz_char_t){'A', DIAC_CARKA}; break;
            case 0x00C9: out = (utf8_cz_char_t){'E', DIAC_CARKA}; break;
            case 0x00CD: out = (utf8_cz_char_t){'I', DIAC_CARKA}; break;
            case 0x00D3: out = (utf8_cz_char_t){'O', DIAC_CARKA}; break;
            case 0x00DA: out = (utf8_cz_char_t){'U', DIAC_CARKA}; break;
            case 0x00DD: out = (utf8_cz_char_t){'Y', DIAC_CARKA}; break;
            case 0x016E: out = (utf8_cz_char_t){'U', DIAC_KROUZEK}; break;
            case 0x013D: out = (utf8_cz_char_t){'L', DIAC_MEKCEN_L}; break;
            case 0x0154: out = (utf8_cz_char_t){'R', DIAC_CARKA}; break;
            case 0x0139: out = (utf8_cz_char_t){'L', DIAC_CARKA}; break;
            default: break;
        }
        return out;
    }

    (*str)++;
    return out;
}

static int16_t display_count_utf8_chars(const char *str) {
    int16_t count = 0;
    while (*str) {
        decode_utf8_cz_char_impl(&str);
        count++;
    }
    return count;
}

static display_text_bitmap_t display_text_bitmap_from_ascii(const char *text, uint8_t color) {
    int16_t len = (int16_t)strlen(text);
    display_text_bitmap_t bitmap = display_text_bitmap_alloc((int16_t)(len * DISPLAY_TEXT_FIXEDISK_CHAR_OFFSET), DISPLAY_TEXT_BITMAP_HEIGHT);
    if (!bitmap.pixels) return bitmap;

    int16_t x = 0;
    for (int16_t i = 0; i < len; i++) {
        uint8_t c = (uint8_t)text[i];
        if (c >= 32 && c <= 127) {
            display_text_bitmap_draw_char5x5_diak(&bitmap, x, 0, (uint8_t)(c - 32), DIAC_NONE, color);
        }
        x += DISPLAY_TEXT_FIXEDISK_CHAR_OFFSET;
    }
    return bitmap;
}

static display_text_bitmap_t display_text_bitmap_from_utf8(const char *text, uint8_t color) {
    int16_t count = display_count_utf8_chars(text);
    display_text_bitmap_t bitmap = display_text_bitmap_alloc((int16_t)(count * DISPLAY_TEXT_FIXEDISK_CHAR_OFFSET), DISPLAY_TEXT_BITMAP_HEIGHT);
    if (!bitmap.pixels) return bitmap;

    int16_t x = 0;
    while (*text) {
        utf8_cz_char_t znak = decode_utf8_cz_char_impl(&text);
        if (znak.base_ascii >= 32 && znak.base_ascii <= 127) {
            display_text_bitmap_draw_char5x5_diak(&bitmap, x, 0, (uint8_t)(znak.base_ascii - 32), znak.diakritika, color);
            x += DISPLAY_TEXT_FIXEDISK_CHAR_OFFSET;
        }
    }
    return bitmap;
}

static void display_text_bitmap_draw_char5x8_diak_max(display_text_bitmap_t *bitmap, int16_t x, int16_t y, uint8_t num, uint8_t diak, uint8_t color) {
    if (!bitmap || !bitmap->pixels) return;
    // MAX sada je ve formatu radku (row-based) 5x5, ne sloupcu.
    // 5 radku posun dolu, aby znak sedel na spodni hranu 8px boxu.
    if (diak > DIAC_NONE && diak <= DIAC_MEKCEN_L) {
        for (uint8_t row = 0; row < 3; row++) {
            uint8_t row_bits = display_font_max_diac_rows[diak][row];
            for (uint8_t col = 0; col < 5; col++) {
                uint8_t src_col = (uint8_t)(4U - col);
                if ((row_bits >> src_col) & 0x01) {
                    display_text_bitmap_pixel(bitmap, x + col, y + row + 1, color);
                }
            }
        }
    }

    for (uint8_t row = 0; row < 5; row++) {
        uint8_t row_bits = 0;
        row_bits = display_font_max_square5x8_diak[num * 5 + row];
        uint8_t dst_row = (uint8_t)(row + 3U);
        for (uint8_t col = 0; col < 5; col++) {
            if ((row_bits >> col) & 0x01) {
                display_text_bitmap_pixel(bitmap, x + col, y + dst_row, color);
            }
        }
    }
}

static display_text_bitmap_t display_text_bitmap_from_utf8_max(const char *text, uint8_t color) {
    int16_t count = display_count_utf8_chars(text);
    display_text_bitmap_t bitmap = display_text_bitmap_alloc((int16_t)(count * DISPLAY_TEXT_MAX_CHAR_OFFSET), 8);
    if (!bitmap.pixels) return bitmap;

    int16_t x = 0;
    while (*text) {
        utf8_cz_char_t znak = decode_utf8_cz_char_impl(&text);
        if (znak.base_ascii >= 32 && znak.base_ascii <= 127) {
            display_text_bitmap_draw_char5x8_diak_max(&bitmap, x, 0, (uint8_t)(znak.base_ascii - 32), znak.diakritika, color);
            x += DISPLAY_TEXT_MAX_CHAR_OFFSET;
        }
    }
    return bitmap;
}

static void display_text_scroll_bitmap(int16_t y, const display_text_bitmap_t *bitmap, uint16_t incoming, uint16_t stay, uint16_t outgoing) {
    int16_t len_px = 0 - (bitmap ? bitmap->width : 0);
    int16_t dst_y = y;

    if (bitmap) {
        dst_y = display_text_map_y_from_bottom_scroll(y, bitmap->height);
    }
    for (int16_t pixel_x = DISPLAY_VIEW_WIDTH_PX; pixel_x > len_px; pixel_x--) {
        display_prepare_frame();
        display_text_bitmap_blit(bitmap, pixel_x, dst_y);
        if (pixel_x > 0) vTaskDelay(incoming);
        else if (pixel_x == 0) vTaskDelay(stay);
        else vTaskDelay(outgoing);
        display_render();
    }
}

void display_text(int16_t x, int16_t y, char *text) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_ascii(text, DISPLAY_COLOR_WHITE);
    int16_t dst_y = display_text_map_y_from_bottom(y, bitmap.height);
    display_text_bitmap_blit(&bitmap, x, dst_y);
    display_text_bitmap_free(&bitmap);
}

void display_text_utf8(int16_t x, int16_t y, const char *text) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8(text, DISPLAY_COLOR_WHITE);
    int16_t dst_y = display_text_map_y_from_bottom(y, bitmap.height);
    display_text_bitmap_blit(&bitmap, x, dst_y);
    display_text_bitmap_free(&bitmap);
}

void display_text_scroll(int16_t y, char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_ascii(text, DISPLAY_COLOR_WHITE);
    display_text_scroll_bitmap(y, &bitmap, incoming, stay, outgoing);
    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_scroll(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8(text, DISPLAY_COLOR_WHITE);
    display_text_scroll_bitmap(y, &bitmap, incoming, stay, outgoing);
    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_scroll_date(int16_t y, const char *text) {
    uint16_t stay = registry.scroll_speed;
    if (stay < 50) stay = 50;
    if (stay > 300) stay = 300;
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8(text, DISPLAY_COLOR_WHITE);
    display_text_scroll_bitmap(y, &bitmap, 2, stay, 3);
    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_scroll_overlay(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing,
                                      display_text_overlay_cb_t overlay_cb, void *overlay_ctx) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8(text, DISPLAY_COLOR_WHITE);
    int16_t len_px = 0 - (bitmap.pixels ? bitmap.width : 0);
    int16_t dst_y = y;

    if (bitmap.pixels) {
        dst_y = display_text_map_y_from_bottom_scroll(y, bitmap.height);
    }

    for (int16_t pixel_x = DISPLAY_VIEW_WIDTH_PX; pixel_x > len_px; pixel_x--) {
        uint16_t phase_ticks = (pixel_x > 0) ? incoming : (pixel_x == 0 ? stay : outgoing);
        if (phase_ticks == 0) phase_ticks = 1;

        // Behem cekani prekresluj overlay, aby se nezastavovaly sekundy.
        uint16_t remaining = phase_ticks;
        while (remaining > 0) {
            uint16_t step = remaining > 10 ? 10 : remaining;
            remaining = (uint16_t)(remaining - step);

            if (overlay_cb) {
                overlay_cb(overlay_ctx);
            } else {
                display_prepare_frame();
            }
            display_text_bitmap_blit(&bitmap, pixel_x, dst_y);
            display_render();
            vTaskDelay(step);
        }
    }

    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_max(int16_t x, int16_t y, const char *text) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8_max(text, DISPLAY_COLOR_WHITE);
    int16_t dst_y = display_text_map_y_from_bottom(y, bitmap.height);
    display_text_bitmap_blit(&bitmap, x, dst_y);
    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_max_abs(int16_t x, int16_t y, const char *text) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8_max(text, DISPLAY_COLOR_WHITE);
    display_text_bitmap_blit(&bitmap, x, y);
    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_max_color(int16_t x, int16_t y, const char *text, uint8_t color) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8_max(text, color);
    int16_t dst_y = display_text_map_y_from_bottom(y, bitmap.height);
    display_text_bitmap_blit(&bitmap, x, dst_y);
    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_max_abs_color(int16_t x, int16_t y, const char *text, uint8_t color) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8_max(text, color);
    display_text_bitmap_blit(&bitmap, x, y);
    display_text_bitmap_free(&bitmap);
}

void display_text_tiny4x6_abs_color(int16_t x, int16_t y, const char *text, uint8_t color) {
    if (!text) return;
    int16_t pos_x = x;
    while (*text) {
        char c = *text++;
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }

        uint8_t rows[DISPLAY_TINY4X6_HEIGHT] = {0};
        if (display_tiny4x6_get_glyph(c, rows)) {
            for (uint8_t row = 0; row < DISPLAY_TINY4X6_HEIGHT; row++) {
                uint8_t bits = rows[row];
                for (uint8_t col = 0; col < DISPLAY_TINY4X6_WIDTH; col++) {
                    uint8_t mask = (uint8_t)(1U << (DISPLAY_TINY4X6_WIDTH - 1U - col));
                    if (bits & mask) {
                        display_pixel(pos_x + col, y + row, color);
                    }
                }
            }
        }
        pos_x = (int16_t)(pos_x + DISPLAY_TEXT_TINY_CHAR_OFFSET);
    }
}

void display_text_tiny3x5_abs_color(int16_t x, int16_t y, const char *text, uint8_t color) {
    if (!text) return;
    int16_t pos_x = x;
    while (*text) {
        char c = *text++;
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        }

        uint8_t rows[DISPLAY_TINY3X5_HEIGHT] = {0};
        if (display_tiny3x5_get_glyph(c, rows)) {
            for (uint8_t row = 0; row < DISPLAY_TINY3X5_HEIGHT; row++) {
                uint8_t bits = rows[row];
                for (uint8_t col = 0; col < DISPLAY_TINY3X5_WIDTH; col++) {
                    uint8_t mask = (uint8_t)(1U << (DISPLAY_TINY3X5_WIDTH - 1U - col));
                    if (bits & mask) {
                        display_pixel(pos_x + col, y + row, color);
                    }
                }
            }
        }
        pos_x = (int16_t)(pos_x + DISPLAY_TEXT_TINY3_CHAR_OFFSET);
    }
}

void display_text_utf8_scroll_max(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8_max(text, DISPLAY_COLOR_WHITE);
    display_text_scroll_bitmap(y, &bitmap, incoming, stay, outgoing);
    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_scroll_max_color(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing, uint8_t color) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8_max(text, color);
    display_text_scroll_bitmap(y, &bitmap, incoming, stay, outgoing);
    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_scroll_overlay_max(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing,
                                          display_text_overlay_cb_t overlay_cb, void *overlay_ctx) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8_max(text, DISPLAY_COLOR_WHITE);
    int16_t len_px = 0 - (bitmap.pixels ? bitmap.width : 0);
    int16_t dst_y = y;

    if (bitmap.pixels) {
        dst_y = display_text_map_y_from_bottom_scroll(y, bitmap.height);
    }

    for (int16_t pixel_x = DISPLAY_VIEW_WIDTH_PX; pixel_x > len_px; pixel_x--) {
        uint16_t phase_ticks = (pixel_x > 0) ? incoming : (pixel_x == 0 ? stay : outgoing);
        if (phase_ticks == 0) phase_ticks = 1;

        // Behem cekani prekresluj overlay, aby se nezastavovaly sekundy.
        uint16_t remaining = phase_ticks;
        while (remaining > 0) {
            uint16_t step = remaining > 10 ? 10 : remaining;
            remaining = (uint16_t)(remaining - step);

            if (overlay_cb) {
                overlay_cb(overlay_ctx);
            } else {
                display_prepare_frame();
            }
            display_text_bitmap_blit(&bitmap, pixel_x, dst_y);
            display_render();
            vTaskDelay(step);
        }
    }

    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_scroll_overlay_max_color(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing,
                                                display_text_overlay_cb_t overlay_cb, void *overlay_ctx, uint8_t color) {
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8_max(text, color);
    int16_t len_px = 0 - (bitmap.pixels ? bitmap.width : 0);
    int16_t dst_y = y;

    if (bitmap.pixels) {
        dst_y = display_text_map_y_from_bottom_scroll(y, bitmap.height);
    }

    for (int16_t pixel_x = DISPLAY_VIEW_WIDTH_PX; pixel_x > len_px; pixel_x--) {
        uint16_t phase_ticks = (pixel_x > 0) ? incoming : (pixel_x == 0 ? stay : outgoing);
        if (phase_ticks == 0) phase_ticks = 1;

        uint16_t remaining = phase_ticks;
        while (remaining > 0) {
            uint16_t step = remaining > 10 ? 10 : remaining;
            remaining = (uint16_t)(remaining - step);

            if (overlay_cb) {
                overlay_cb(overlay_ctx);
            } else {
                display_prepare_frame();
            }
            display_text_bitmap_blit(&bitmap, pixel_x, dst_y);
            display_render();
            vTaskDelay(step);
        }
    }

    display_text_bitmap_free(&bitmap);
}

void display_text_utf8_scroll_date_max(int16_t y, const char *text) {
    uint16_t stay = registry.scroll_speed;
    if (stay < 50) stay = 50;
    if (stay > 300) stay = 300;
    display_text_bitmap_t bitmap = display_text_bitmap_from_utf8_max(text, DISPLAY_COLOR_WHITE);
    display_text_scroll_bitmap(y, &bitmap, 2, stay, 3);
    display_text_bitmap_free(&bitmap);
}

void display_char4x8(int8_t x, int8_t y, uint8_t character) {
    display_draw_char4x8_impl(x, y, character);
}
