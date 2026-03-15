#ifndef DISPLAY_EMOJI_H_
#define DISPLAY_EMOJI_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DISPLAY_EMOJI_SMILE = 0,
    DISPLAY_EMOJI_SAD,
    DISPLAY_EMOJI_WINK,
    DISPLAY_EMOJI_GRIN,
    DISPLAY_EMOJI_TONGUE,
    DISPLAY_EMOJI_HEART,
    DISPLAY_EMOJI_COUNT
} display_emoji_t;

// Vykresli emoji 5x5 na pozici (x,y).
void display_emoji5x5(int16_t x, int16_t y, display_emoji_t emoji, uint8_t color);

// Vykresli emoji 9x12 na pozici (x,y).
void display_emoji9x12(int16_t x, int16_t y, display_emoji_t emoji, uint8_t color);

#ifdef __cplusplus
}
#endif

#endif
