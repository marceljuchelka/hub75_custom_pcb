#ifndef DISPLAY_FONT_MAX7219_H_
#define DISPLAY_FONT_MAX7219_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Font data vytazena z puvodni MAX7219 sady.
extern const uint8_t display_font_max_stopky4x8[];
extern const uint8_t display_font_max_square5x8_diak[];
extern const uint8_t display_font_max_diakritiky[][5];

#ifdef __cplusplus
}
#endif

#endif
