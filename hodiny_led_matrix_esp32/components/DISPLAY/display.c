#include "display.h"
#include "display_hub75.h"

#if CONFIG_DISPLAY_BACKEND_MAX7219
#include "MY_MAX7219.h"
#endif

#define DISPLAY_DIGIT_WIDTH 4
#define DISPLAY_DIGIT_STEP  5
#define DISPLAY_HUB75_BG_COLOR 2

static void display_fill_background(uint8_t color) {
    for (int16_t y = 0; y < DISPLAY_VIEW_HEIGHT_PX; y++) {
        for (int16_t x = 0; x < DISPLAY_VIEW_WIDTH_PX; x++) {
            display_pixel(x, y, color);
        }
    }
}

void display_prepare_frame(void) {
    display_clear();
#if CONFIG_DISPLAY_BACKEND_HUB75
    // Slabe cervene pozadi pomuze pri ladeni artefaktu a zustane pod casem i textem.
    display_fill_background(DISPLAY_HUB75_BG_COLOR);
#endif
}

static void display_draw_time_basic(uint8_t hh, uint8_t mm, uint8_t ss, uint8_t show_seconds) {
    uint8_t digits[6] = {
        (uint8_t)(hh / 10),
        (uint8_t)(hh % 10),
        (uint8_t)(mm / 10),
        (uint8_t)(mm % 10),
        (uint8_t)(ss / 10),
        (uint8_t)(ss % 10),
    };
    int16_t digit_count = show_seconds ? 6 : 4;
    int16_t total_width = (digit_count * DISPLAY_DIGIT_WIDTH) + ((digit_count - 1) * 1) + (show_seconds ? 4 : 2);
    int16_t x = (DISPLAY_VIEW_WIDTH_PX - total_width) / 2;
    int16_t y = (DISPLAY_VIEW_HEIGHT_PX >= 8) ? ((DISPLAY_VIEW_HEIGHT_PX - 8) / 2) : 0;

    if (x < 0) {
        x = 0;
    }

    display_prepare_frame();

    display_char4x8(x, y, digits[0]);
    x += DISPLAY_DIGIT_STEP;
    display_char4x8(x, y, digits[1]);
    x += DISPLAY_DIGIT_STEP;

    display_pixel(x, y + 2, 1);
    display_pixel(x, y + 5, 1);
    x += 2;

    display_char4x8(x, y, digits[2]);
    x += DISPLAY_DIGIT_STEP;
    display_char4x8(x, y, digits[3]);
    x += DISPLAY_DIGIT_STEP;

    if (show_seconds) {
        display_pixel(x, y + 2, (uint8_t)((ss & 1U) != 0U));
        display_pixel(x, y + 5, (uint8_t)((ss & 1U) != 0U));
        x += 2;

        display_char4x8(x, y, digits[4]);
        x += DISPLAY_DIGIT_STEP;
        display_char4x8(x, y, digits[5]);
    }

    display_render();
}

esp_err_t display_init(void) {
#if CONFIG_DISPLAY_BACKEND_MAX7219
    max7219_init();
    return ESP_OK;
#elif CONFIG_DISPLAY_BACKEND_HUB75
    return display_hub75_init();
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

void display_clear(void) {
#if CONFIG_DISPLAY_BACKEND_MAX7219
    max7219_display_clear();
#elif CONFIG_DISPLAY_BACKEND_HUB75
    display_hub75_clear();
#endif
}

void display_render(void) {
#if CONFIG_DISPLAY_BACKEND_MAX7219
    max7219_send_display_buf();
#elif CONFIG_DISPLAY_BACKEND_HUB75
    display_hub75_render();
#endif
}

void display_pixel(int16_t x, int16_t y, uint8_t point) {
#if CONFIG_DISPLAY_BACKEND_MAX7219
    max7219_display_pixel(x, y, point);
#elif CONFIG_DISPLAY_BACKEND_HUB75
    display_hub75_pixel(x, y, point);
#else
    (void)x;
    (void)y;
    (void)point;
#endif
}

void display_set_brightness(uint8_t value) {
#if CONFIG_DISPLAY_BACKEND_MAX7219
    max7219_intensity_set(value);
#elif CONFIG_DISPLAY_BACKEND_HUB75
    display_hub75_set_brightness(value);
#else
    (void)value;
#endif
}

void display_set_percent(uint8_t percent) {
#if CONFIG_DISPLAY_BACKEND_MAX7219
    max_729_send_percent(percent);
#elif CONFIG_DISPLAY_BACKEND_HUB75
    display_hub75_set_percent(percent);
#else
    (void)percent;
#endif
}

void display_time_anim_vertical(uint8_t hh, uint8_t mm, uint8_t ss) {
#if CONFIG_DISPLAY_BACKEND_MAX7219
    max_7219_time_anim_vertical(hh, mm, ss);
#elif CONFIG_DISPLAY_BACKEND_HUB75
    display_draw_time_basic(hh, mm, ss, 1);
#else
    (void)hh;
    (void)mm;
    (void)ss;
#endif
}

void display_full_time_show_anim(display_time_t *time_anim) {
#if CONFIG_DISPLAY_BACKEND_MAX7219
    MY_TIME legacy_time = {.hh = time_anim->hh, .mm = time_anim->mm, .ss = time_anim->ss};
    max_7219_ful_time_show_anim(&legacy_time);
#elif CONFIG_DISPLAY_BACKEND_HUB75
    if (time_anim) {
        display_draw_time_basic(time_anim->hh, time_anim->mm, time_anim->ss, 1);
    }
#else
    (void)time_anim;
#endif
}
