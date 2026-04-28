#ifndef DISPLAY_LAYOUT_H_
#define DISPLAY_LAYOUT_H_

#include <stdint.h>

typedef struct {
    int16_t x_h1;
    int16_t x_h2;
    int16_t x_dh;
    int16_t x_m1;
    int16_t x_m2;
    int16_t x_dm;
    int16_t x_s1;
    int16_t x_s2;
    int16_t y;
} display_clock_large_layout_t;

typedef struct {
    int16_t x;
    int16_t y;
} display_clock_small_layout_t;

typedef struct {
    int16_t clear_top;
    int16_t cols;
    int16_t rows;
    int16_t side_margin;
    int16_t slot_h;
    int16_t label_y_off;
    int16_t value_y_off;
} display_inverter_layout_t;

typedef struct {
    display_clock_large_layout_t clock_large;
    display_clock_small_layout_t clock_small;
    display_inverter_layout_t inverter;
    int16_t date_scroll_y;
    int16_t svatek_scroll_y;
    int16_t event_scroll_y;
    int16_t temp_scroll_y;
    int16_t hum_scroll_y;
    int16_t alarm_banner_y;
} display_layout_t;

// Vrati layout podle aktualniho rezimu.
const display_layout_t *display_layout_get(void);

// Vrati layout pro konkretni layout_mode.
const display_layout_t *display_layout_get_for_mode(int layout_mode);

#endif
