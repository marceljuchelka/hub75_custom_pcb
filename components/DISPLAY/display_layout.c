#include "display_layout.h"

static const display_layout_t k_display_layout = {
    .clock_y_offset = 19,
    .date_scroll_y = 2,
    .svatek_scroll_y = 2,
    .event_scroll_y = 2,
    .temp_scroll_y = 2,
    .hum_scroll_y = 2,
    .alarm_banner_y = 14,
};

const display_layout_t *display_layout_get(void) {
    return &k_display_layout;
}
