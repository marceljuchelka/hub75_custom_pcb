#include "display.h"
#include "display_emoji.h"

// Emoji 5x5, ukladame po radcich (LSB je vlevo).
static const uint8_t k_emoji5x5[DISPLAY_EMOJI_COUNT][5] = {
    // DISPLAY_EMOJI_SMILE
    { 0x0E, 0x11, 0x01, 0x11, 0x0E },
    // DISPLAY_EMOJI_SAD
    { 0x0E, 0x11, 0x01, 0x0A, 0x11 },
    // DISPLAY_EMOJI_WINK
    { 0x0E, 0x11, 0x01, 0x19, 0x0E },
    // DISPLAY_EMOJI_GRIN
    { 0x0E, 0x11, 0x1F, 0x11, 0x0E },
    // DISPLAY_EMOJI_TONGUE
    { 0x0E, 0x11, 0x1F, 0x04, 0x04 },
    // DISPLAY_EMOJI_HEART
    { 0x0A, 0x1F, 0x1F, 0x0E, 0x04 }
};

// Emoji 9x12, ukladame po radcich (LSB je vlevo).
static const uint16_t k_emoji9x12[DISPLAY_EMOJI_COUNT][12] = {
    // DISPLAY_EMOJI_SMILE
    { 0x01E, 0x021, 0x041, 0x041, 0x001, 0x001, 0x041, 0x041, 0x021, 0x01E, 0x000, 0x000 },
    // DISPLAY_EMOJI_SAD
    { 0x01E, 0x021, 0x041, 0x041, 0x001, 0x001, 0x041, 0x02A, 0x041, 0x021, 0x000, 0x000 },
    // DISPLAY_EMOJI_WINK
    { 0x01E, 0x021, 0x041, 0x041, 0x001, 0x001, 0x061, 0x041, 0x021, 0x01E, 0x000, 0x000 },
    // DISPLAY_EMOJI_GRIN
    { 0x01E, 0x021, 0x041, 0x07F, 0x07F, 0x07F, 0x041, 0x041, 0x021, 0x01E, 0x000, 0x000 },
    // DISPLAY_EMOJI_TONGUE
    { 0x01E, 0x021, 0x041, 0x07F, 0x07F, 0x07F, 0x008, 0x008, 0x008, 0x000, 0x000, 0x000 },
    // DISPLAY_EMOJI_HEART
    { 0x036, 0x07F, 0x07F, 0x07F, 0x03E, 0x01C, 0x008, 0x000, 0x000, 0x000, 0x000, 0x000 }
};

void display_emoji5x5(int16_t x, int16_t y, display_emoji_t emoji, uint8_t color) {
    if ((int)emoji < 0 || emoji >= DISPLAY_EMOJI_COUNT) return;
    for (uint8_t row = 0; row < 5; row++) {
        uint8_t bits = k_emoji5x5[emoji][row];
        for (uint8_t col = 0; col < 5; col++) {
            if ((bits >> col) & 0x01) {
                display_pixel(x + col, y + row, color);
            }
        }
    }
}

void display_emoji9x12(int16_t x, int16_t y, display_emoji_t emoji, uint8_t color) {
    if ((int)emoji < 0 || emoji >= DISPLAY_EMOJI_COUNT) return;
    for (uint8_t row = 0; row < 12; row++) {
        uint16_t bits = k_emoji9x12[emoji][row];
        for (uint8_t col = 0; col < 9; col++) {
            if ((bits >> col) & 0x01) {
                display_pixel(x + col, y + row, color);
            }
        }
    }
}
