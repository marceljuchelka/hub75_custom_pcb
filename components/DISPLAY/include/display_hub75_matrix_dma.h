#ifndef DISPLAY_HUB75_MATRIX_DMA_H_
#define DISPLAY_HUB75_MATRIX_DMA_H_

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t display_hub75_matrix_dma_init(void);
void display_hub75_matrix_dma_clear(void);
void display_hub75_matrix_dma_render(void);
void display_hub75_matrix_dma_pixel(int16_t x, int16_t y, uint8_t point);
void display_hub75_matrix_dma_set_brightness(uint8_t value);
void display_hub75_matrix_dma_set_percent(uint8_t percent);

#ifdef __cplusplus
}
#endif

#endif
