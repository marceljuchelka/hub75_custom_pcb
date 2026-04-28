#include "display_layout.h"

static const display_layout_t k_layout1 = {
    .clock_large = {
        .x_h1 = 2,
        .x_h2 = 10,
        .x_dh = 18,
        .x_m1 = 23,
        .x_m2 = 31,
        .x_dm = 39,
        .x_s1 = 44,
        .x_s2 = 52,
        .y = 0,
    },
    .clock_small = {
        .x = 1,
        .y = 0,
    },
    .inverter = {
        .clear_top = 7,
        .cols = 3,
        .rows = 2,
        .side_margin = 2,
        .slot_h = 11,
        .label_y_off = 1,
        .value_y_off = 7,
    },
    .date_scroll_y = 2,
    .svatek_scroll_y = 2,
    .event_scroll_y = 2,
    .temp_scroll_y = 2,
    .hum_scroll_y = 2,
    .alarm_banner_y = 14,
};

static const display_layout_t k_layout2 = {
    .clock_large = {
        .x_h1 = 2,
        .x_h2 = 10,
        .x_dh = 18,
        .x_m1 = 23,
        .x_m2 = 31,
        .x_dm = 39,
        .x_s1 = 44,
        .x_s2 = 52,
        .y = 0,
    },
    .clock_small = {
        .x = 1,
        .y = 0,
    },
    .inverter = {
        .clear_top = 7,
        .cols = 3,
        .rows = 2,
        .side_margin = 2,
        .slot_h = 11,
        .label_y_off = 1,
        .value_y_off = 7,
    },
    .date_scroll_y = 2,
    .svatek_scroll_y = 2,
    .event_scroll_y = 2,
    .temp_scroll_y = 2,
    .hum_scroll_y = 2,
    .alarm_banner_y = 14,
};

extern int inverter_display_get_layout_mode(void);

const display_layout_t *display_layout_get_for_mode(int layout_mode) {
    return (layout_mode == 2) ? &k_layout2 : &k_layout1;
}

const display_layout_t *display_layout_get(void) {
    return display_layout_get_for_mode(inverter_display_get_layout_mode());
}
