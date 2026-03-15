#ifndef DISPLAY_H_
#define DISPLAY_H_

#include <stdint.h>
#include "esp_err.h"
#include "sdkconfig.h"

#ifndef CONFIG_DISPLAY_VIEW_OFFSET_Y
#define CONFIG_DISPLAY_VIEW_OFFSET_Y 0
#endif

#ifndef CONFIG_DISPLAY_VIEW_FLIP_X
#define CONFIG_DISPLAY_VIEW_FLIP_X 0
#endif

#ifndef CONFIG_DISPLAY_VIEW_FLIP_Y
#define CONFIG_DISPLAY_VIEW_FLIP_Y 0
#endif

#ifndef CONFIG_DISPLAY_DEBUG_CORNER_MARKER
#define CONFIG_DISPLAY_DEBUG_CORNER_MARKER 0
#endif

#if CONFIG_DISPLAY_VIEW_WIDTH > CONFIG_DISPLAY_PANEL_WIDTH
#error "DISPLAY_VIEW_WIDTH must be <= DISPLAY_PANEL_WIDTH"
#endif

#if CONFIG_DISPLAY_VIEW_HEIGHT > CONFIG_DISPLAY_PANEL_HEIGHT
#error "DISPLAY_VIEW_HEIGHT must be <= DISPLAY_PANEL_HEIGHT"
#endif

#if (CONFIG_DISPLAY_VIEW_OFFSET_X + CONFIG_DISPLAY_VIEW_WIDTH) > CONFIG_DISPLAY_PANEL_WIDTH
#error "Viewport X range exceeds physical panel width"
#endif

#if (CONFIG_DISPLAY_VIEW_OFFSET_Y + CONFIG_DISPLAY_VIEW_HEIGHT) > CONFIG_DISPLAY_PANEL_HEIGHT
#error "Viewport Y range exceeds physical panel height"
#endif

#define DISPLAY_PANEL_WIDTH_PX  CONFIG_DISPLAY_PANEL_WIDTH
#define DISPLAY_PANEL_HEIGHT_PX CONFIG_DISPLAY_PANEL_HEIGHT
#define DISPLAY_VIEW_WIDTH_PX   CONFIG_DISPLAY_VIEW_WIDTH
#define DISPLAY_VIEW_HEIGHT_PX  CONFIG_DISPLAY_VIEW_HEIGHT
#define DISPLAY_VIEW_OFFSET_X   CONFIG_DISPLAY_VIEW_OFFSET_X
#define DISPLAY_VIEW_OFFSET_Y   CONFIG_DISPLAY_VIEW_OFFSET_Y

typedef struct {
    uint8_t hh;
    uint8_t mm;
    uint8_t ss;
} display_time_t;

typedef enum {
    DIAC_NONE,
    DIAC_HACEK,
    DIAC_CARKA,
    DIAC_KROUZEK,
    DIAC_MEKCEN_L
} diakritika_t;

typedef struct {
    uint8_t base_ascii;      // ASCII zaklad (napr. 'c')
    uint8_t diakritika;      // DIAC_*
} utf8_cz_char_t;

esp_err_t display_init(void);
void display_clear(void);
void display_render(void);
void display_pixel(int16_t x, int16_t y, uint8_t point);
void display_set_brightness(uint8_t value);
void display_set_percent(uint8_t percent);
void display_prepare_frame(void);
void display_text(int16_t x, int16_t y, char *text);
void display_text_utf8(int16_t x, int16_t y, const char *text);
void display_text_scroll(int16_t y, char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing);
void display_text_utf8_scroll(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing);
void display_text_utf8_scroll_date(int16_t y, const char *text);
void display_char4x8(int8_t x, int8_t y, uint8_t character);
void display_char4x8_color(int16_t x, int16_t y, uint8_t character, uint8_t color);
void display_time_anim_vertical(uint8_t hh, uint8_t mm, uint8_t ss);
void display_full_time_show_anim(display_time_t *time_anim);

#endif
