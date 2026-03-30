#include "display_hub75.h"
#include "display_hub75_gpio.h"
#include "display_hub75_matrix_dma.h"
#include "display_hub75_s3_parallel.h"
#include "esp_log.h"

static const char *TAG = "DISPLAY_HUB75";

esp_err_t display_hub75_init(void) {
#if CONFIG_HUB75_IMPL_GPIO
    ESP_LOGW(TAG, "HUB75 impl = GPIO");
    return display_hub75_gpio_init();
#elif CONFIG_HUB75_IMPL_MATRIX_DMA
    // V eval vetvi chceme mit Matrix DMA jako explicitni volbu,
    // aby menuconfig odpovidal tomu, co backend skutecne dela.
    ESP_LOGW(TAG, "HUB75 impl = MATRIX_DMA");
    return display_hub75_matrix_dma_init();
#elif CONFIG_HUB75_IMPL_S3_PARALLEL
    ESP_LOGW(TAG, "HUB75 impl = LEGACY_S3_PARALLEL");
    return display_hub75_s3_parallel_init();
#else
    ESP_LOGE(TAG, "HUB75 impl = none (not supported)");
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

void display_hub75_clear(void) {
#if CONFIG_HUB75_IMPL_GPIO
    display_hub75_gpio_clear();
#elif CONFIG_HUB75_IMPL_MATRIX_DMA
    display_hub75_matrix_dma_clear();
#elif CONFIG_HUB75_IMPL_S3_PARALLEL
    display_hub75_s3_parallel_clear();
#endif
}

void display_hub75_render(void) {
#if CONFIG_HUB75_IMPL_GPIO
    display_hub75_gpio_render();
#elif CONFIG_HUB75_IMPL_MATRIX_DMA
    display_hub75_matrix_dma_render();
#elif CONFIG_HUB75_IMPL_S3_PARALLEL
    display_hub75_s3_parallel_render();
#endif
}

void display_hub75_pixel(int16_t x, int16_t y, uint8_t point) {
#if CONFIG_HUB75_IMPL_GPIO
    display_hub75_gpio_pixel(x, y, point);
#elif CONFIG_HUB75_IMPL_MATRIX_DMA
    display_hub75_matrix_dma_pixel(x, y, point);
#elif CONFIG_HUB75_IMPL_S3_PARALLEL
    display_hub75_s3_parallel_pixel(x, y, point);
#else
    (void)x;
    (void)y;
    (void)point;
#endif
}

void display_hub75_set_brightness(uint8_t value) {
#if CONFIG_HUB75_IMPL_GPIO
    display_hub75_gpio_set_brightness(value);
#elif CONFIG_HUB75_IMPL_MATRIX_DMA
    display_hub75_matrix_dma_set_brightness(value);
#elif CONFIG_HUB75_IMPL_S3_PARALLEL
    display_hub75_s3_parallel_set_brightness(value);
#else
    (void)value;
#endif
}

void display_hub75_set_percent(uint8_t percent) {
#if CONFIG_HUB75_IMPL_GPIO
    display_hub75_gpio_set_percent(percent);
#elif CONFIG_HUB75_IMPL_MATRIX_DMA
    display_hub75_matrix_dma_set_percent(percent);
#elif CONFIG_HUB75_IMPL_S3_PARALLEL
    display_hub75_s3_parallel_set_percent(percent);
#else
    (void)percent;
#endif
}
