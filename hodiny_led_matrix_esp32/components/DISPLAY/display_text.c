#include <string.h>

#include "display.h"
#include "MY_MAX7219.h"
#include "../../main/main.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define CHAR_OFFSET 6

static void display_draw_char4x8_impl(int16_t x, int16_t y, uint8_t character) {
    if (character > 12) return;
    for (uint8_t col = 0; col < 4; col++) {
        uint8_t col_byte = stopky4x8[(character * 4) + col];
        for (uint8_t row = 0; row < 8; row++) {
            display_pixel(x + col, y + row, (uint8_t)((col_byte >> row) & 0x01));
        }
    }
}

static void display_draw_char5x5_diak_impl(int16_t x, int16_t y, uint8_t num, uint8_t diak) {
    for (uint8_t col = 0; col < 5; col++) {
        uint8_t col_byte = square5x8_diak[num * 5 + col];
        if (diak) col_byte |= (uint8_t)(diakritiky[diak][col] >> 1);
        for (uint8_t row = 0; row < 7; row++) {
            display_pixel(x + col, y + row, (uint8_t)((col_byte >> row) & 0x01));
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
        uint16_t code = (uint16_t)(((s[0] & 0x1F) << 6) | (s[1] & 0x3F));
        *str += 2;
        switch (code) {
            case 0x00E1: out = (utf8_cz_char_t){'a', DIAC_CARKA}; break;
            case 0x00E9: out = (utf8_cz_char_t){'e', DIAC_CARKA}; break;
            case 0x00ED: out = (utf8_cz_char_t){'i', DIAC_CARKA}; break;
            case 0x00F3: out = (utf8_cz_char_t){'o', DIAC_CARKA}; break;
            case 0x00FA: out = (utf8_cz_char_t){'u', DIAC_CARKA}; break;
            case 0x00FD: out = (utf8_cz_char_t){'y', DIAC_CARKA}; break;
            case 0x00C1: out = (utf8_cz_char_t){'A', DIAC_CARKA}; break;
            case 0x00C9: out = (utf8_cz_char_t){'E', DIAC_CARKA}; break;
            case 0x00CD: out = (utf8_cz_char_t){'I', DIAC_CARKA}; break;
            case 0x00D3: out = (utf8_cz_char_t){'O', DIAC_CARKA}; break;
            case 0x00DA: out = (utf8_cz_char_t){'U', DIAC_CARKA}; break;
            case 0x00DD: out = (utf8_cz_char_t){'Y', DIAC_CARKA}; break;
            default: break;
        }
        return out;
    }

    if ((s[0] & 0xF0) == 0xE0 && s[1] && s[2]) {
        uint16_t code = (uint16_t)(((s[0] & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F));
        *str += 3;
        switch (code) {
            case 0x010D: out = (utf8_cz_char_t){'c', DIAC_HACEK}; break;
            case 0x010F: out = (utf8_cz_char_t){'d', DIAC_HACEK}; break;
            case 0x011B: out = (utf8_cz_char_t){'e', DIAC_HACEK}; break;
            case 0x0148: out = (utf8_cz_char_t){'n', DIAC_HACEK}; break;
            case 0x0159: out = (utf8_cz_char_t){'r', DIAC_HACEK}; break;
            case 0x0161: out = (utf8_cz_char_t){'s', DIAC_HACEK}; break;
            case 0x0165: out = (utf8_cz_char_t){'t', DIAC_HACEK}; break;
            case 0x017E: out = (utf8_cz_char_t){'z', DIAC_HACEK}; break;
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

void display_text(int16_t x, int16_t y, char *text) {
    int16_t xx = x;
    int16_t len = (int16_t)strlen(text);
    int16_t i = len;
    while (i) {
        display_draw_char5x5_diak_impl(xx, y, (uint8_t)(text[len - (i--)] - 32), DIAC_NONE);
        xx += CHAR_OFFSET;
    }
}

void display_text_utf8(int16_t x, int16_t y, const char *text) {
    while (*text) {
        utf8_cz_char_t znak = decode_utf8_cz_char_impl(&text);
        if (znak.base_ascii >= 32 && znak.base_ascii <= 127) {
            display_draw_char5x5_diak_impl(x, y, (uint8_t)(znak.base_ascii - 32), znak.diakritika);
            x += CHAR_OFFSET;
        }
    }
}

void display_text_scroll(int16_t y, char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing) {
    int16_t len_px = 0 - ((int16_t)strlen(text) * CHAR_OFFSET);
    for (int16_t pixel_x = DISPLAY_VIEW_WIDTH_PX; pixel_x > len_px; pixel_x--) {
        display_prepare_frame();
        display_text(pixel_x, y, text);
        if (pixel_x > 0) vTaskDelay(incoming);
        if (pixel_x == 0) vTaskDelay(stay);
        if (pixel_x < 0) vTaskDelay(outgoing);
        display_render();
    }
}

void display_text_utf8_scroll(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing) {
    int16_t len_px = 0 - (display_count_utf8_chars(text) * CHAR_OFFSET);
    for (int16_t pixel_x = DISPLAY_VIEW_WIDTH_PX; pixel_x > len_px; pixel_x--) {
        display_prepare_frame();
        const char *p = text;
        int16_t x = pixel_x;
        while (*p) {
            utf8_cz_char_t znak = decode_utf8_cz_char_impl(&p);
            if (znak.base_ascii >= 32 && znak.base_ascii <= 127) {
                display_draw_char5x5_diak_impl(x, y, (uint8_t)(znak.base_ascii - 32), znak.diakritika);
                x += CHAR_OFFSET;
            }
        }
        if (pixel_x > 0) vTaskDelay(incoming);
        else if (pixel_x == 0) vTaskDelay(stay);
        else vTaskDelay(outgoing);
        display_render();
    }
}

void display_text_utf8_scroll_date(int16_t y, const char *text) {
    uint16_t stay = registry.scroll_speed;
    if (stay < 50) stay = 50;
    if (stay > 300) stay = 300;
    int16_t len_px = 0 - (display_count_utf8_chars(text) * CHAR_OFFSET);
    for (int16_t pixel_x = DISPLAY_VIEW_WIDTH_PX; pixel_x > len_px; pixel_x--) {
        display_prepare_frame();
        const char *p = text;
        int16_t x = pixel_x;
        while (*p) {
            utf8_cz_char_t znak = decode_utf8_cz_char_impl(&p);
            if (znak.base_ascii >= 32 && znak.base_ascii <= 127) {
                display_draw_char5x5_diak_impl(x, y, (uint8_t)(znak.base_ascii - 32), znak.diakritika);
                x += CHAR_OFFSET;
            }
        }
        if (pixel_x > 0) vTaskDelay(2);
        else if (pixel_x == 0) vTaskDelay(stay);
        else vTaskDelay(3);
        display_render();
    }
}

void display_char4x8(int8_t x, int8_t y, uint8_t character) {
    display_draw_char4x8_impl(x, y, character);
}
