#include <string.h>

#include "display.h"
#include "display_hub75.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

typedef struct {
    uint8_t mono[DISPLAY_PANEL_HEIGHT_PX][DISPLAY_PANEL_WIDTH_PX];
    uint8_t brightness;
    uint8_t percent;
    uint8_t initialized;
    TaskHandle_t refresh_task;
} display_hub75_state_t;

static display_hub75_state_t s_hub75;
static const char *TAG = "DISPLAY_HUB75";

static inline int display_hub75_row_pairs(void) {
    return DISPLAY_PANEL_HEIGHT_PX / 2;
}

static int display_hub75_map_x(int16_t x) {
    return x + DISPLAY_VIEW_OFFSET_X;
}

static int display_hub75_map_y(int16_t y) {
    return y + DISPLAY_VIEW_OFFSET_Y;
}

static inline void hub75_set_rgb(uint8_t top_on, uint8_t bottom_on) {
    // Current panel wiring shows the logical top half on the physical bottom
    // half, so drive the row groups swapped for bring-up.
    gpio_set_level(CONFIG_HUB75_R1_GPIO, bottom_on);
    gpio_set_level(CONFIG_HUB75_G1_GPIO, bottom_on);
    gpio_set_level(CONFIG_HUB75_B1_GPIO, bottom_on);
    gpio_set_level(CONFIG_HUB75_R2_GPIO, top_on);
    gpio_set_level(CONFIG_HUB75_G2_GPIO, top_on);
    gpio_set_level(CONFIG_HUB75_B2_GPIO, top_on);
}

static inline void hub75_set_addr(int row) {
    gpio_set_level(CONFIG_HUB75_A_GPIO, (row >> 0) & 0x01);
    gpio_set_level(CONFIG_HUB75_B_GPIO, (row >> 1) & 0x01);
    gpio_set_level(CONFIG_HUB75_C_GPIO, (row >> 2) & 0x01);
    gpio_set_level(CONFIG_HUB75_D_GPIO, (row >> 3) & 0x01);
    if (CONFIG_HUB75_E_GPIO >= 0) {
        gpio_set_level(CONFIG_HUB75_E_GPIO, (row >> 4) & 0x01);
    }
}

static inline void hub75_clk_pulse(void) {
    gpio_set_level(CONFIG_HUB75_CLK_GPIO, 1);
    gpio_set_level(CONFIG_HUB75_CLK_GPIO, 0);
}

static inline void hub75_lat_pulse(void) {
    gpio_set_level(CONFIG_HUB75_LAT_GPIO, 1);
    gpio_set_level(CONFIG_HUB75_LAT_GPIO, 0);
}

static void hub75_gpio_init(void) {
    uint64_t pin_mask =
        (1ULL << CONFIG_HUB75_R1_GPIO) |
        (1ULL << CONFIG_HUB75_G1_GPIO) |
        (1ULL << CONFIG_HUB75_B1_GPIO) |
        (1ULL << CONFIG_HUB75_R2_GPIO) |
        (1ULL << CONFIG_HUB75_G2_GPIO) |
        (1ULL << CONFIG_HUB75_B2_GPIO) |
        (1ULL << CONFIG_HUB75_A_GPIO) |
        (1ULL << CONFIG_HUB75_B_GPIO) |
        (1ULL << CONFIG_HUB75_C_GPIO) |
        (1ULL << CONFIG_HUB75_D_GPIO) |
        (1ULL << CONFIG_HUB75_CLK_GPIO) |
        (1ULL << CONFIG_HUB75_LAT_GPIO) |
        (1ULL << CONFIG_HUB75_OE_GPIO);

    if (CONFIG_HUB75_E_GPIO >= 0) {
        pin_mask |= (1ULL << CONFIG_HUB75_E_GPIO);
    }

    gpio_config_t cfg = {
        .pin_bit_mask = pin_mask,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);

    ESP_LOGI(TAG,
        "GPIO map R1=%d G1=%d B1=%d R2=%d G2=%d B2=%d A=%d B=%d C=%d D=%d E=%d CLK=%d LAT=%d OE=%d",
        CONFIG_HUB75_R1_GPIO, CONFIG_HUB75_G1_GPIO, CONFIG_HUB75_B1_GPIO,
        CONFIG_HUB75_R2_GPIO, CONFIG_HUB75_G2_GPIO, CONFIG_HUB75_B2_GPIO,
        CONFIG_HUB75_A_GPIO, CONFIG_HUB75_B_GPIO, CONFIG_HUB75_C_GPIO,
        CONFIG_HUB75_D_GPIO, CONFIG_HUB75_E_GPIO, CONFIG_HUB75_CLK_GPIO,
        CONFIG_HUB75_LAT_GPIO, CONFIG_HUB75_OE_GPIO);

    gpio_set_level(CONFIG_HUB75_CLK_GPIO, 0);
    gpio_set_level(CONFIG_HUB75_LAT_GPIO, 0);
    gpio_set_level(CONFIG_HUB75_OE_GPIO, 1);
    hub75_set_rgb(0, 0);
    hub75_set_addr(0);
}

static uint32_t hub75_on_time_us(void) {
    uint32_t on_time = 20 + ((uint32_t)s_hub75.brightness * 180U) / 255U;
    if (on_time < 20) on_time = 20;
    if (on_time > 200) on_time = 200;
    return on_time;
}

static void display_hub75_draw_percent_bar(uint8_t percent) {
    int bar_height = 2;
    int usable_width = DISPLAY_VIEW_WIDTH_PX;
    int filled = (usable_width * percent) / 100;
    int y_start = DISPLAY_VIEW_HEIGHT_PX - bar_height;

    if (y_start < 0) {
        y_start = 0;
        bar_height = DISPLAY_VIEW_HEIGHT_PX;
    }

    for (int y = y_start; y < (y_start + bar_height); y++) {
        for (int x = 0; x < usable_width; x++) {
            display_hub75_pixel((int16_t)x, (int16_t)y, (uint8_t)(x < filled));
        }
    }
}

static void display_hub75_refresh_task(void *arg) {
    (void)arg;
    const int row_pairs = display_hub75_row_pairs();

    while (1) {
        for (int row = 0; row < row_pairs; row++) {
            gpio_set_level(CONFIG_HUB75_OE_GPIO, 1);
            hub75_set_addr(row);

            for (int x = DISPLAY_PANEL_WIDTH_PX - 1; x >= 0; x--) {
                uint8_t top_on = s_hub75.mono[row][x] ? 1U : 0U;
                uint8_t bottom_on = 0U;

                if ((row + row_pairs) < DISPLAY_PANEL_HEIGHT_PX) {
                    bottom_on = s_hub75.mono[row + row_pairs][x] ? 1U : 0U;
                }

                hub75_set_rgb(top_on, bottom_on);
                hub75_clk_pulse();
            }

            hub75_lat_pulse();
            hub75_set_rgb(0, 0);

            if (s_hub75.brightness > 0) {
                // Bring-up refresh path: keep the row enabled briefly using the
                // RTOS scheduler instead of busy-waiting in ROM. This avoids
                // starving the idle task and triggering the task watchdog.
                gpio_set_level(CONFIG_HUB75_OE_GPIO, 0);
                vTaskDelay(pdMS_TO_TICKS(1));
                gpio_set_level(CONFIG_HUB75_OE_GPIO, 1);
            } else {
                vTaskDelay(pdMS_TO_TICKS(1));
            }
        }
    }
}

esp_err_t display_hub75_init(void) {
    memset(&s_hub75, 0, sizeof(s_hub75));
    s_hub75.brightness = 64;
    ESP_LOGI(TAG, "init start panel=%dx%d viewport=%dx%d@(%d,%d)",
        DISPLAY_PANEL_WIDTH_PX, DISPLAY_PANEL_HEIGHT_PX,
        DISPLAY_VIEW_WIDTH_PX, DISPLAY_VIEW_HEIGHT_PX,
        DISPLAY_VIEW_OFFSET_X, DISPLAY_VIEW_OFFSET_Y);
    hub75_gpio_init();

    if (s_hub75.refresh_task == NULL) {
        xTaskCreatePinnedToCore(display_hub75_refresh_task, "hub75_refresh", 4096, NULL, 1, &s_hub75.refresh_task, tskNO_AFFINITY);
        ESP_LOGI(TAG, "refresh task started");
    }

    s_hub75.initialized = 1;
    ESP_LOGI(TAG, "init done");
    return ESP_OK;
}

void display_hub75_clear(void) {
    memset(s_hub75.mono, 0, sizeof(s_hub75.mono));
}

void display_hub75_render(void) {
    // GPIO refresh task scans the active framebuffer continuously.
}

void display_hub75_pixel(int16_t x, int16_t y, uint8_t point) {
    if (x < 0 || y < 0) return;
    if (x >= DISPLAY_VIEW_WIDTH_PX || y >= DISPLAY_VIEW_HEIGHT_PX) return;

    int panel_x = display_hub75_map_x(x);
    int panel_y = display_hub75_map_y(y);
    if (panel_x < 0 || panel_x >= DISPLAY_PANEL_WIDTH_PX) return;
    if (panel_y < 0 || panel_y >= DISPLAY_PANEL_HEIGHT_PX) return;

    s_hub75.mono[panel_y][panel_x] = point ? 1U : 0U;
}

void display_hub75_set_brightness(uint8_t value) {
    s_hub75.brightness = value;
}

void display_hub75_set_percent(uint8_t percent) {
    if (percent > 100) {
        percent = 100;
    }
    s_hub75.percent = percent;
    display_hub75_draw_percent_bar(percent);
}
