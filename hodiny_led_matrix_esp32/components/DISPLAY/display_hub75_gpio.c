#include <string.h>

#include "display.h"
#include "display_hub75_gpio.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/gpio_ll.h"

typedef struct {
    uint8_t mono[DISPLAY_PANEL_HEIGHT_PX][DISPLAY_PANEL_WIDTH_PX];
    uint8_t brightness;
    uint8_t percent;
    uint8_t initialized;
    TaskHandle_t refresh_task;
} display_hub75_gpio_state_t;

static display_hub75_gpio_state_t s_hub75;
static const char *TAG = "DISPLAY_HUB75";
static uint32_t s_rgb_mask;
static uint32_t s_addr_mask;
static uint32_t s_clk_mask;
static uint32_t s_lat_mask;
static uint32_t s_oe_mask;

static inline int display_hub75_row_pairs(void) {
    return DISPLAY_PANEL_HEIGHT_PX / 2;
}

static int display_hub75_map_x(int16_t x) {
    int mapped = x;
#if defined(CONFIG_DISPLAY_VIEW_FLIP_X) && CONFIG_DISPLAY_VIEW_FLIP_X
    mapped = (DISPLAY_VIEW_WIDTH_PX - 1) - mapped;
#endif
    return mapped + DISPLAY_VIEW_OFFSET_X;
}

static int display_hub75_map_y(int16_t y) {
    int mapped = y;
#if defined(CONFIG_DISPLAY_VIEW_FLIP_Y) && CONFIG_DISPLAY_VIEW_FLIP_Y
    mapped = (DISPLAY_VIEW_HEIGHT_PX - 1) - mapped;
#endif
    return mapped + DISPLAY_VIEW_OFFSET_Y;
}

static inline void hub75_write_mask(uint32_t set_mask, uint32_t clear_mask) {
    GPIO.out_w1tc = clear_mask;
    GPIO.out_w1ts = set_mask;
}

static inline void hub75_set_rgb(uint8_t top_on, uint8_t bottom_on) {
    uint32_t set_mask = 0;

    // HUB75: R1/G1/B1 drive the "upper" half (row), R2/G2/B2 drive the "lower" half (row + row_pairs).
    if (top_on) {
        set_mask |= (1UL << CONFIG_HUB75_R1_GPIO);
        set_mask |= (1UL << CONFIG_HUB75_G1_GPIO);
        set_mask |= (1UL << CONFIG_HUB75_B1_GPIO);
    }
    if (bottom_on) {
        set_mask |= (1UL << CONFIG_HUB75_R2_GPIO);
        set_mask |= (1UL << CONFIG_HUB75_G2_GPIO);
        set_mask |= (1UL << CONFIG_HUB75_B2_GPIO);
    }

    hub75_write_mask(set_mask, s_rgb_mask & ~set_mask);
}

static inline void hub75_set_addr(int row) {
    uint32_t set_mask = 0;

    if ((row >> 0) & 0x01) set_mask |= (1UL << CONFIG_HUB75_A_GPIO);
    if ((row >> 1) & 0x01) set_mask |= (1UL << CONFIG_HUB75_B_GPIO);
    if ((row >> 2) & 0x01) set_mask |= (1UL << CONFIG_HUB75_C_GPIO);
    if ((row >> 3) & 0x01) set_mask |= (1UL << CONFIG_HUB75_D_GPIO);
    if (CONFIG_HUB75_E_GPIO >= 0) {
        if ((row >> 4) & 0x01) set_mask |= (1UL << CONFIG_HUB75_E_GPIO);
    }

    hub75_write_mask(set_mask, s_addr_mask & ~set_mask);
}

static inline void hub75_clk_pulse(void) {
    GPIO.out_w1ts = s_clk_mask;
    GPIO.out_w1tc = s_clk_mask;
}

static inline void hub75_lat_pulse(void) {
    GPIO.out_w1ts = s_lat_mask;
    GPIO.out_w1tc = s_lat_mask;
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

    s_rgb_mask =
        (1UL << CONFIG_HUB75_R1_GPIO) |
        (1UL << CONFIG_HUB75_G1_GPIO) |
        (1UL << CONFIG_HUB75_B1_GPIO) |
        (1UL << CONFIG_HUB75_R2_GPIO) |
        (1UL << CONFIG_HUB75_G2_GPIO) |
        (1UL << CONFIG_HUB75_B2_GPIO);
    s_addr_mask =
        (1UL << CONFIG_HUB75_A_GPIO) |
        (1UL << CONFIG_HUB75_B_GPIO) |
        (1UL << CONFIG_HUB75_C_GPIO) |
        (1UL << CONFIG_HUB75_D_GPIO);
    if (CONFIG_HUB75_E_GPIO >= 0) {
        s_addr_mask |= (1UL << CONFIG_HUB75_E_GPIO);
    }
    s_clk_mask = (1UL << CONFIG_HUB75_CLK_GPIO);
    s_lat_mask = (1UL << CONFIG_HUB75_LAT_GPIO);
    s_oe_mask = (1UL << CONFIG_HUB75_OE_GPIO);

    ESP_LOGI(TAG,
        "GPIO map R1=%d G1=%d B1=%d R2=%d G2=%d B2=%d A=%d B=%d C=%d D=%d E=%d CLK=%d LAT=%d OE=%d",
        CONFIG_HUB75_R1_GPIO, CONFIG_HUB75_G1_GPIO, CONFIG_HUB75_B1_GPIO,
        CONFIG_HUB75_R2_GPIO, CONFIG_HUB75_G2_GPIO, CONFIG_HUB75_B2_GPIO,
        CONFIG_HUB75_A_GPIO, CONFIG_HUB75_B_GPIO, CONFIG_HUB75_C_GPIO,
        CONFIG_HUB75_D_GPIO, CONFIG_HUB75_E_GPIO, CONFIG_HUB75_CLK_GPIO,
        CONFIG_HUB75_LAT_GPIO, CONFIG_HUB75_OE_GPIO);

    hub75_write_mask(0, s_clk_mask | s_lat_mask);
    hub75_write_mask(s_oe_mask, 0);
    hub75_set_rgb(0, 0);
    hub75_set_addr(0);
}

static uint32_t hub75_on_time_us(void) {
    uint32_t on_time = 40 + ((uint32_t)s_hub75.brightness * 220U) / 255U;
    if (on_time < 40) on_time = 40;
    if (on_time > 260) on_time = 260;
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
            display_hub75_gpio_pixel((int16_t)x, (int16_t)y, (uint8_t)(x < filled));
        }
    }
}

static void display_hub75_refresh_task(void *arg) {
    (void)arg;
    const int row_pairs = display_hub75_row_pairs();
    const TickType_t min_delay_ticks = 1;

    while (1) {
        for (int row = 0; row < row_pairs; row++) {
            GPIO.out_w1ts = s_oe_mask;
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
                GPIO.out_w1tc = s_oe_mask;
                esp_rom_delay_us(hub75_on_time_us());
                GPIO.out_w1ts = s_oe_mask;
            }
        }

        // pdMS_TO_TICKS(1) can become 0 on low tick rates (e.g. 100 Hz),
        // which would prevent the task from ever blocking and can trip task_wdt (IDLE0).
        TickType_t delay_ticks = pdMS_TO_TICKS(1);
        if (delay_ticks < min_delay_ticks) delay_ticks = min_delay_ticks;
        vTaskDelay(delay_ticks);
    }
}

esp_err_t display_hub75_gpio_init(void) {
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

void display_hub75_gpio_clear(void) {
    memset(s_hub75.mono, 0, sizeof(s_hub75.mono));
}

void display_hub75_gpio_render(void) {
#if CONFIG_DISPLAY_DEBUG_CORNER_MARKER
    int marker_w = (DISPLAY_PANEL_WIDTH_PX < 4) ? DISPLAY_PANEL_WIDTH_PX : 4;
    int marker_h = (DISPLAY_PANEL_HEIGHT_PX < 4) ? DISPLAY_PANEL_HEIGHT_PX : 4;
    int right_x0 = DISPLAY_PANEL_WIDTH_PX - marker_w;
    int bottom_y0 = DISPLAY_PANEL_HEIGHT_PX - marker_h;

    for (int y = 0; y < marker_h; y++) {
        for (int x = 0; x < marker_w; x++) {
            // Physical panel corners (ignore viewport mapping on purpose).
            s_hub75.mono[y][x] = 1U;                               // top-left
            s_hub75.mono[y][right_x0 + x] = 1U;                    // top-right
            s_hub75.mono[bottom_y0 + y][x] = 1U;                   // bottom-left
            s_hub75.mono[bottom_y0 + y][right_x0 + x] = 1U;        // bottom-right
        }
    }
#endif
}

void display_hub75_gpio_pixel(int16_t x, int16_t y, uint8_t point) {
    if (x < 0 || y < 0) return;
    if (x >= DISPLAY_VIEW_WIDTH_PX || y >= DISPLAY_VIEW_HEIGHT_PX) return;

    int panel_x = display_hub75_map_x(x);
    int panel_y = display_hub75_map_y(y);
    if (panel_x < 0 || panel_x >= DISPLAY_PANEL_WIDTH_PX) return;
    if (panel_y < 0 || panel_y >= DISPLAY_PANEL_HEIGHT_PX) return;

    s_hub75.mono[panel_y][panel_x] = point ? 1U : 0U;
}

void display_hub75_gpio_set_brightness(uint8_t value) {
    s_hub75.brightness = value;
}

void display_hub75_gpio_set_percent(uint8_t percent) {
    if (percent > 100) {
        percent = 100;
    }
    s_hub75.percent = percent;
    display_hub75_draw_percent_bar(percent);
}
