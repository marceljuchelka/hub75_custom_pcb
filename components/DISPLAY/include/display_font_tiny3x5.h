#ifndef DISPLAY_FONT_TINY3X5_H_
#define DISPLAY_FONT_TINY3X5_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DISPLAY_TINY3X5_WIDTH 3
#define DISPLAY_TINY3X5_HEIGHT 5

// Vrati true, kdyz znak existuje a naplni 5 radku bitmapy (3 bity na radek).
bool display_tiny3x5_get_glyph(char c, uint8_t out_rows[DISPLAY_TINY3X5_HEIGHT]);

#ifdef __cplusplus
}
#endif

#endif
