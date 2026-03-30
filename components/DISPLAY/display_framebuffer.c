#include <string.h>

#include "display_framebuffer.h"

#include "display.h"
#include "display_hub75.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

#if CONFIG_DISPLAY_BACKEND_MAX7219
#include "MY_MAX7219.h"
#endif

static const char *TAG = "DISPLAY_FB";
static uint8_t *s_framebuffer;
static size_t s_framebuffer_size;

static inline bool display_framebuffer_xy_valid(int16_t x, int16_t y) {
    if (x < 0 || y < 0) return false;
    if (x >= DISPLAY_VIEW_WIDTH_PX || y >= DISPLAY_VIEW_HEIGHT_PX) return false;
    return true;
}

static inline size_t display_framebuffer_index(int16_t x, int16_t y) {
    return ((size_t)y * (size_t)DISPLAY_VIEW_WIDTH_PX) + (size_t)x;
}

esp_err_t display_framebuffer_init(void) {
    s_framebuffer_size = (size_t)DISPLAY_VIEW_WIDTH_PX * (size_t)DISPLAY_VIEW_HEIGHT_PX;
    if (s_framebuffer_size == 0) {
        return ESP_ERR_INVALID_SIZE;
    }

    if (s_framebuffer) {
        memset(s_framebuffer, 0, s_framebuffer_size);
        return ESP_OK;
    }

    // Vetsi panely maji jit prednostne do PSRAM, ale kdyz neni k dispozici,
    // radeji pouzijeme interni RAM nez abychom rozbili start displeje.
    s_framebuffer = (uint8_t *)heap_caps_malloc(s_framebuffer_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_framebuffer) {
        s_framebuffer = (uint8_t *)heap_caps_malloc(s_framebuffer_size, MALLOC_CAP_8BIT);
    }
    if (!s_framebuffer) {
        ESP_LOGE(TAG, "alloc framebuffer failed size=%u", (unsigned)s_framebuffer_size);
        return ESP_ERR_NO_MEM;
    }

    memset(s_framebuffer, 0, s_framebuffer_size);
    ESP_LOGI(TAG, "framebuffer ready %ux%u bytes=%u", DISPLAY_VIEW_WIDTH_PX, DISPLAY_VIEW_HEIGHT_PX, (unsigned)s_framebuffer_size);
    return ESP_OK;
}

bool display_framebuffer_is_ready(void) {
    return s_framebuffer != NULL;
}

void display_framebuffer_clear(void) {
    if (!s_framebuffer) return;
    memset(s_framebuffer, 0, s_framebuffer_size);
}

void display_framebuffer_fill(uint8_t color) {
    if (!s_framebuffer) return;
    memset(s_framebuffer, color, s_framebuffer_size);
}

void display_framebuffer_pixel(int16_t x, int16_t y, uint8_t color) {
    if (!s_framebuffer) return;
    if (!display_framebuffer_xy_valid(x, y)) return;
    s_framebuffer[display_framebuffer_index(x, y)] = color;
}

uint8_t display_framebuffer_get_pixel(int16_t x, int16_t y) {
    if (!s_framebuffer) return 0;
    if (!display_framebuffer_xy_valid(x, y)) return 0;
    return s_framebuffer[display_framebuffer_index(x, y)];
}

void display_framebuffer_flush(void) {
    if (!s_framebuffer) return;

#if CONFIG_DISPLAY_BACKEND_MAX7219
    max7219_display_clear();
    for (int16_t y = 0; y < DISPLAY_VIEW_HEIGHT_PX; y++) {
        for (int16_t x = 0; x < DISPLAY_VIEW_WIDTH_PX; x++) {
            uint8_t color = display_framebuffer_get_pixel(x, y);
            max7219_display_pixel(x, y, color ? 1U : 0U);
        }
    }
    max7219_send_display_buf();
#elif CONFIG_DISPLAY_BACKEND_HUB75
    display_hub75_clear();
    for (int16_t y = 0; y < DISPLAY_VIEW_HEIGHT_PX; y++) {
        for (int16_t x = 0; x < DISPLAY_VIEW_WIDTH_PX; x++) {
            display_hub75_pixel(x, y, display_framebuffer_get_pixel(x, y));
        }
    }
    display_hub75_render();
#endif
}
