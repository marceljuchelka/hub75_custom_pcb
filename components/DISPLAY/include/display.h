#ifndef DISPLAY_H_
#define DISPLAY_H_

#include <stdint.h>
#include "esp_err.h"
#include "sdkconfig.h"
#include "display_emoji.h"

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

typedef void (*display_text_overlay_cb_t)(void *ctx);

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

// Inicializace display subsystemu (nastavi backend, framebuffer a vychozi stav).
extern esp_err_t display_init(void);
// Vycisti framebuffer (pozadi), vykresleni az po display_render().
extern void display_clear(void);
// Odesle pripraveny framebuffer na displej.
extern void display_render(void);
// Nastavi jeden pixel v logickem framebufferu (barva indexem).
// x, y: souradnice v logickem viewportu. point: index barvy v palete.
extern void display_pixel(int16_t x, int16_t y, uint8_t point);
// Nastavi jas v rozsahu 0-255.
// value: intenzita 0..255.
extern void display_set_brightness(uint8_t value);
// Nastavi jas v procentech (0-100), prelozi na 0-255.
// percent: 0..100.
extern void display_set_percent(uint8_t percent);
// Pripravi framebuffer pro dalsi snimek (napr. vymaz/pozadi dle scene).
extern void display_prepare_frame(void);
// Vykresli ASCII text fixedisk fontem na pozici (x,y).
// x: pozice zleva. y: offset od spodu u HUB75, jinak odshora.
// text: ASCII retezec.
extern void display_text(int16_t x, int16_t y, char *text);
// Vykresli UTF-8 text fixedisk fontem na pozici (x,y).
// x: pozice zleva. y: offset od spodu u HUB75, jinak odshora.
// text: UTF-8 retezec.
extern void display_text_utf8(int16_t x, int16_t y, const char *text);
// Roluje ASCII text fixedisk fontem na Y (offset od spodu u HUB75).
// y: offset od spodu u HUB75, jinak odshora.
// incoming/stay/outgoing: casy zpozdeni v ms.
extern void display_text_scroll(int16_t y, char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing);
// Roluje UTF-8 text fixedisk fontem na Y (offset od spodu u HUB75).
// y: offset od spodu u HUB75, jinak odshora.
// incoming/stay/outgoing: casy zpozdeni v ms.
extern void display_text_utf8_scroll(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing);
// Roluje UTF-8 text fixedisk fontem s rychlosti z registry.scroll_speed.
// y: offset od spodu u HUB75, jinak odshora.
extern void display_text_utf8_scroll_date(int16_t y, const char *text);
// Roluje UTF-8 text fixedisk fontem a v kazdem frame zavola callback pro overlay (napr. hodiny).
// overlay_cb: musi si pripravit frame (typicky display_prepare_frame + vlastni kresleni).
extern void display_text_utf8_scroll_overlay(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing,
                                             display_text_overlay_cb_t overlay_cb, void *overlay_ctx);
// Vykresli UTF-8 text MAX fontem (5x8) na pozici (x,y).
// x: pozice zleva. y: offset od spodu u HUB75, jinak odshora.
// text: UTF-8 retezec.
extern void display_text_utf8_max(int16_t x, int16_t y, const char *text);
// Vykresli UTF-8 text MAX fontem (5x8) na absolutni pozici (x,y) ve viewportu.
// x, y: absolutni souradnice (0,0 je horni levy roh viewportu).
extern void display_text_utf8_max_abs(int16_t x, int16_t y, const char *text);
// Vykresli UTF-8 text MAX fontem (5x8) na pozici (x,y) s barvou.
// color: index barvy v palete.
// Pouziti: display_text_utf8_max_color(0, 0, "Ahoj", DISPLAY_COLOR_AMBER);
extern void display_text_utf8_max_color(int16_t x, int16_t y, const char *text, uint8_t color);
// Vykresli UTF-8 text MAX fontem (5x8) na absolutni pozici (x,y) s barvou.
// x, y: absolutni souradnice (0,0 je horni levy roh viewportu).
extern void display_text_utf8_max_abs_color(int16_t x, int16_t y, const char *text, uint8_t color);

// Vykresli ASCII text tiny fontem 4x6 na absolutni pozici (x,y) s barvou.
// x, y: absolutni souradnice (0,0 je horni levy roh viewportu).
extern void display_text_tiny4x6_abs_color(int16_t x, int16_t y, const char *text, uint8_t color);

// Vykresli ASCII text tiny fontem 3x5 na absolutni pozici (x,y) s barvou.
// x, y: absolutni souradnice (0,0 je horni levy roh viewportu).
extern void display_text_tiny3x5_abs_color(int16_t x, int16_t y, const char *text, uint8_t color);
// Roluje UTF-8 text MAX fontem (5x8) na Y (offset od spodu u HUB75).
// y: offset od spodu u HUB75, jinak odshora.
// incoming/stay/outgoing: casy zpozdeni v ms.
// Pouziti: display_text_utf8_scroll_max(0, "Text", 1, 80, 1);
extern void display_text_utf8_scroll_max(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing);
// Roluje UTF-8 text MAX fontem (5x8) na Y s barvou.
// color: index barvy v palete.
// Pouziti: display_text_utf8_scroll_max_color(0, "Text", 1, 80, 1, DISPLAY_COLOR_GREEN);
extern void display_text_utf8_scroll_max_color(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing, uint8_t color);
// Roluje UTF-8 text MAX fontem (5x8) a v kazdem frame zavola callback pro overlay (napr. hodiny).
// overlay_cb: musi si pripravit frame (typicky display_prepare_frame + vlastni kresleni).
// Pouziti: display_text_utf8_scroll_overlay_max(0, "Text", 1, 80, 1, display_clock_overlay_frame, NULL);
extern void display_text_utf8_scroll_overlay_max(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing,
                                                 display_text_overlay_cb_t overlay_cb, void *overlay_ctx);
// Roluje UTF-8 text MAX fontem (5x8) a v kazdem frame zavola callback pro overlay, s barvou.
// color: index barvy v palete.
// Pouziti: display_text_utf8_scroll_overlay_max_color(0, "Text", 1, 80, 1, display_clock_overlay_frame, NULL, DISPLAY_COLOR_AMBER);
extern void display_text_utf8_scroll_overlay_max_color(int16_t y, const char *text, uint16_t incoming, uint16_t stay, uint16_t outgoing,
                                                       display_text_overlay_cb_t overlay_cb, void *overlay_ctx, uint8_t color);
// Roluje UTF-8 text MAX fontem (5x8) s rychlosti z registry.scroll_speed.
// y: offset od spodu u HUB75, jinak odshora.
extern void display_text_utf8_scroll_date_max(int16_t y, const char *text);
// Vykresli jeden 4x8 znak (stopky).
// x, y: pozice znaku. character: index znaku (0-12).
extern void display_char4x8(int8_t x, int8_t y, uint8_t character);
// Vykresli jeden 4x8 znak (stopky) s barvou.
// x, y: pozice znaku. character: index znaku (0-12). color: index barvy.
extern void display_char4x8_color(int16_t x, int16_t y, uint8_t character, uint8_t color);
// Vertikalni animace hodin.
// hh/mm/ss: jednotlive casti casu.
extern void display_time_anim_vertical(uint8_t hh, uint8_t mm, uint8_t ss);
// Vykresli animovany cas (struktura s hh/mm/ss).
// time_anim: ukazatel na strukturu s casem.
extern void display_full_time_show_anim(display_time_t *time_anim);

// Vykresli emoji 5x5 na pozici (x,y).
// x, y: pozice znaku. emoji: vyber z display_emoji_t. color: index barvy.
extern void display_emoji5x5(int16_t x, int16_t y, display_emoji_t emoji, uint8_t color);

// Vykresli emoji 9x12 na pozici (x,y).
// x, y: pozice znaku. emoji: vyber z display_emoji_t. color: index barvy.
extern void display_emoji9x12(int16_t x, int16_t y, display_emoji_t emoji, uint8_t color);

#endif
