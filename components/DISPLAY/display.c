#include "display.h"
#include "display_framebuffer.h"
#include "display_hub75.h"
#include "display_renderer_clock.h"
#include "display_scene.h"

#if CONFIG_DISPLAY_BACKEND_MAX7219
#include "MY_MAX7219.h"
#endif

void display_prepare_frame(void) {
    display_scene_prepare_frame();
}

esp_err_t display_init(void) {
#if CONFIG_DISPLAY_BACKEND_MAX7219
    max7219_init();
    return display_framebuffer_init();
#elif CONFIG_DISPLAY_BACKEND_HUB75
    esp_err_t err = display_hub75_init();
    if (err != ESP_OK) return err;
    return display_framebuffer_init();
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

void display_clear(void) {
    display_framebuffer_clear();
}

void display_render(void) {
    display_framebuffer_flush();
}

void display_pixel(int16_t x, int16_t y, uint8_t point) {
    display_framebuffer_pixel(x, y, point);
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
    display_renderer_clock_draw(hh, mm, ss, 1);
    display_render();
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
        display_renderer_clock_draw(time_anim->hh, time_anim->mm, time_anim->ss, 1);
        display_render();
    }
#else
    (void)time_anim;
#endif
}
