#ifndef DISPLAY_SCROLL_FONT_FIXEDISK_9X12_H_
#define DISPLAY_SCROLL_FONT_FIXEDISK_9X12_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DISPLAY_SCROLL_FONT_FIXEDISK_FIRST_CHAR 33
#define DISPLAY_SCROLL_FONT_FIXEDISK_LAST_CHAR  129
#define DISPLAY_SCROLL_FONT_FIXEDISK_WIDTH      9
#define DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT     12
#define DISPLAY_SCROLL_FONT_FIXEDISK_BYTES_PER_ROW 2
#define DISPLAY_SCROLL_FONT_FIXEDISK_BYTES_PER_GLYPH (DISPLAY_SCROLL_FONT_FIXEDISK_HEIGHT * DISPLAY_SCROLL_FONT_FIXEDISK_BYTES_PER_ROW)

typedef struct {
    uint8_t width;
    uint8_t height;
    uint8_t x_offset;
    uint8_t columns[6];
} display_text_diacritic_t;

#define FIXEDISK_DIACRITIC_WIDTH   6
#define FIXEDISK_DIACRITIC_HEIGHT  5
#define FIXEDISK_DIACRITIC_X_OFFSET 1
// Diakritiku chceme kotvit dle poctu radku od spodu celeho 9x16 boxu.
#define FIXEDISK_DIACRITIC_Y_FROM_BOTTOM_LOWER 13
#define FIXEDISK_DIACRITIC_Y_FROM_BOTTOM_UPPER 15

extern const uint8_t fixedisk9x12[];
extern const display_text_diacritic_t fixedisk_diacritics[];

#ifdef __cplusplus
}
#endif

#endif
