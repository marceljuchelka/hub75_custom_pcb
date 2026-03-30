#ifndef DISPLAY_LAYOUT_H_
#define DISPLAY_LAYOUT_H_

#include <stdint.h>

typedef struct {
    // HUB75: offset od spodu viewportu k dolni hrane hodin (fixedisk).
    // MAX7219: nepouziva se.
    int16_t clock_y_offset;

    // Scroll texty: Y offset od spodu u HUB75, odshora u MAX7219.
    int16_t date_scroll_y;
    int16_t svatek_scroll_y;
    int16_t event_scroll_y;
    int16_t temp_scroll_y;
    int16_t hum_scroll_y;
    int16_t alarm_banner_y;
} display_layout_t;

// Vrati layout s centralnimi pozicemi textu.
const display_layout_t *display_layout_get(void);

#endif
