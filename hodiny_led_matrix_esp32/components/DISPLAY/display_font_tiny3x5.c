#include "display_font_tiny3x5.h"

static void tiny_set(uint8_t out_rows[DISPLAY_TINY3X5_HEIGHT],
                     uint8_t r0, uint8_t r1, uint8_t r2, uint8_t r3, uint8_t r4) {
    out_rows[0] = r0;
    out_rows[1] = r1;
    out_rows[2] = r2;
    out_rows[3] = r3;
    out_rows[4] = r4;
}

bool display_tiny3x5_get_glyph(char c, uint8_t out_rows[DISPLAY_TINY3X5_HEIGHT]) {
    if (!out_rows) return false;

    switch (c) {
        case '0': tiny_set(out_rows, 0x7, 0x5, 0x5, 0x5, 0x7); return true;
        case '1': tiny_set(out_rows, 0x2, 0x6, 0x2, 0x2, 0x7); return true;
        case '2': tiny_set(out_rows, 0x7, 0x1, 0x7, 0x4, 0x7); return true;
        case '3': tiny_set(out_rows, 0x7, 0x1, 0x7, 0x1, 0x7); return true;
        case '4': tiny_set(out_rows, 0x5, 0x5, 0x7, 0x1, 0x1); return true;
        case '5': tiny_set(out_rows, 0x7, 0x4, 0x7, 0x1, 0x7); return true;
        case '6': tiny_set(out_rows, 0x7, 0x4, 0x7, 0x5, 0x7); return true;
        case '7': tiny_set(out_rows, 0x7, 0x1, 0x1, 0x2, 0x2); return true;
        case '8': tiny_set(out_rows, 0x7, 0x5, 0x7, 0x5, 0x7); return true;
        case '9': tiny_set(out_rows, 0x7, 0x5, 0x7, 0x1, 0x7); return true;

        case 'P': tiny_set(out_rows, 0x6, 0x5, 0x6, 0x4, 0x4); return true;
        case 'A': tiny_set(out_rows, 0x2, 0x5, 0x7, 0x5, 0x5); return true;
        case 'G': tiny_set(out_rows, 0x3, 0x4, 0x5, 0x5, 0x3); return true;
        case 'B': tiny_set(out_rows, 0x6, 0x5, 0x6, 0x5, 0x6); return true;

        case '+': tiny_set(out_rows, 0x0, 0x2, 0x7, 0x2, 0x0); return true;
        case '-': tiny_set(out_rows, 0x0, 0x0, 0x7, 0x0, 0x0); return true;
        case ' ': tiny_set(out_rows, 0x0, 0x0, 0x0, 0x0, 0x0); return true;
        default: break;
    }

    return false;
}
