#include <string.h>

#include "display.h"
#include "display_hub75_s3_parallel.h"

#include "esp_log.h"

typedef struct {
    uint8_t mono[DISPLAY_PANEL_HEIGHT_PX][DISPLAY_PANEL_WIDTH_PX];
    uint8_t brightness;
    uint8_t percent;
    uint8_t initialized;
} display_hub75_s3_parallel_state_t;

static display_hub75_s3_parallel_state_t s_hub75_s3;
static const char *TAG = "HUB75_S3_PAR";

static int display_hub75_s3_parallel_map_x(int16_t x) {
    int mapped = x;
#if defined(CONFIG_DISPLAY_VIEW_FLIP_X) && CONFIG_DISPLAY_VIEW_FLIP_X
    mapped = (DISPLAY_VIEW_WIDTH_PX - 1) - mapped;
#endif
    return mapped + DISPLAY_VIEW_OFFSET_X;
}

static int display_hub75_s3_parallel_map_y(int16_t y) {
    int mapped = y;
#if defined(CONFIG_DISPLAY_VIEW_FLIP_Y) && CONFIG_DISPLAY_VIEW_FLIP_Y
    mapped = (DISPLAY_VIEW_HEIGHT_PX - 1) - mapped;
#endif
    return mapped + DISPLAY_VIEW_OFFSET_Y;
}

esp_err_t display_hub75_s3_parallel_init(void) {
    memset(&s_hub75_s3, 0, sizeof(s_hub75_s3));
    s_hub75_s3.brightness = 64;
    s_hub75_s3.initialized = 1;

    ESP_LOGW(TAG, "init placeholder only; LCD_CAM/I2S engine not implemented yet");
    ESP_LOGI(TAG,
        "planned pinout R1=%d G1=%d B1=%d R2=%d G2=%d B2=%d A=%d B=%d C=%d D=%d E=%d CLK=%d LAT=%d OE=%d",
        CONFIG_HUB75_R1_GPIO, CONFIG_HUB75_G1_GPIO, CONFIG_HUB75_B1_GPIO,
        CONFIG_HUB75_R2_GPIO, CONFIG_HUB75_G2_GPIO, CONFIG_HUB75_B2_GPIO,
        CONFIG_HUB75_A_GPIO, CONFIG_HUB75_B_GPIO, CONFIG_HUB75_C_GPIO,
        CONFIG_HUB75_D_GPIO, CONFIG_HUB75_E_GPIO, CONFIG_HUB75_CLK_GPIO,
        CONFIG_HUB75_LAT_GPIO, CONFIG_HUB75_OE_GPIO);
    return ESP_ERR_NOT_SUPPORTED;
}

void display_hub75_s3_parallel_clear(void) {
    memset(s_hub75_s3.mono, 0, sizeof(s_hub75_s3.mono));
}

void display_hub75_s3_parallel_render(void) {
#if CONFIG_DISPLAY_DEBUG_CORNER_MARKER
    int marker_w = (DISPLAY_PANEL_WIDTH_PX < 4) ? DISPLAY_PANEL_WIDTH_PX : 4;
    int marker_h = (DISPLAY_PANEL_HEIGHT_PX < 4) ? DISPLAY_PANEL_HEIGHT_PX : 4;
    int right_x0 = DISPLAY_PANEL_WIDTH_PX - marker_w;
    int bottom_y0 = DISPLAY_PANEL_HEIGHT_PX - marker_h;

    for (int y = 0; y < marker_h; y++) {
        for (int x = 0; x < marker_w; x++) {
            s_hub75_s3.mono[y][x] = 1U;
            s_hub75_s3.mono[y][right_x0 + x] = 1U;
            s_hub75_s3.mono[bottom_y0 + y][x] = 1U;
            s_hub75_s3.mono[bottom_y0 + y][right_x0 + x] = 1U;
        }
    }
#endif
}

void display_hub75_s3_parallel_pixel(int16_t x, int16_t y, uint8_t point) {
    if (x < 0 || y < 0) return;
    if (x >= DISPLAY_VIEW_WIDTH_PX || y >= DISPLAY_VIEW_HEIGHT_PX) return;

    int panel_x = display_hub75_s3_parallel_map_x(x);
    int panel_y = display_hub75_s3_parallel_map_y(y);
    if (panel_x < 0 || panel_x >= DISPLAY_PANEL_WIDTH_PX) return;
    if (panel_y < 0 || panel_y >= DISPLAY_PANEL_HEIGHT_PX) return;

    s_hub75_s3.mono[panel_y][panel_x] = point ? 1U : 0U;
}

void display_hub75_s3_parallel_set_brightness(uint8_t value) {
    s_hub75_s3.brightness = value;
}

void display_hub75_s3_parallel_set_percent(uint8_t percent) {
    s_hub75_s3.percent = percent;
}
