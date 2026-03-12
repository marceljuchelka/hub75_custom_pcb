#include <string.h>

#include "display.h"
#include "display_hub75_matrix_dma.h"

#include "ESP32-HUB75-MatrixPanel-I2S-DMA.h"
#include "esp_log.h"

#ifndef CONFIG_HUB75_MATRIX_DMA_LATCH_BLANKING
#define CONFIG_HUB75_MATRIX_DMA_LATCH_BLANKING 2
#endif

#ifndef CONFIG_HUB75_MATRIX_DMA_CLK_PHASE
#define CONFIG_HUB75_MATRIX_DMA_CLK_PHASE 1
#endif

#ifndef CONFIG_HUB75_MATRIX_DMA_DOUBLE_BUFFER
#define CONFIG_HUB75_MATRIX_DMA_DOUBLE_BUFFER 1
#endif

#ifndef CONFIG_HUB75_MATRIX_DMA_COLOR_DEPTH
#define CONFIG_HUB75_MATRIX_DMA_COLOR_DEPTH 6
#endif

#ifndef CONFIG_HUB75_MATRIX_DMA_MIN_REFRESH
#define CONFIG_HUB75_MATRIX_DMA_MIN_REFRESH 120
#endif

#ifndef CONFIG_HUB75_MATRIX_DMA_X_SHIFT
#define CONFIG_HUB75_MATRIX_DMA_X_SHIFT 1
#endif

typedef struct {
    MatrixPanel_I2S_DMA *panel;
    uint8_t initialized;
    uint8_t brightness;
    uint8_t percent;
    uint8_t double_buffer;
} display_hub75_matrix_dma_state_t;

static display_hub75_matrix_dma_state_t s_matrix_dma;
static const char *TAG = "HUB75_MATRIX_DMA";

static HUB75_I2S_CFG::clk_speed display_hub75_matrix_dma_clock_cfg(void) {
#if defined(CONFIG_HUB75_MATRIX_DMA_CLK_20MHZ) && CONFIG_HUB75_MATRIX_DMA_CLK_20MHZ
    return HUB75_I2S_CFG::HZ_20M;
#elif defined(CONFIG_HUB75_MATRIX_DMA_CLK_16MHZ) && CONFIG_HUB75_MATRIX_DMA_CLK_16MHZ
    return HUB75_I2S_CFG::HZ_16M;
#else
    return HUB75_I2S_CFG::HZ_8M;
#endif
}

static int display_hub75_matrix_dma_map_x(int16_t x) {
    int mapped = x;
#if defined(CONFIG_DISPLAY_VIEW_FLIP_X) && CONFIG_DISPLAY_VIEW_FLIP_X
    mapped = (DISPLAY_VIEW_WIDTH_PX - 1) - mapped;
#endif
    // Tato korekce je az na fyzicke vrstve panelu. Resi pripad,
    // kdy Matrix DMA backend posouva obraz o pevny pocet sloupcu.
    // Delame wrap pres sirku panelu, aby se neztratil posledni sloupec.
    mapped += DISPLAY_VIEW_OFFSET_X + CONFIG_HUB75_MATRIX_DMA_X_SHIFT;
    while (mapped < 0) {
        mapped += DISPLAY_PANEL_WIDTH_PX;
    }
    while (mapped >= DISPLAY_PANEL_WIDTH_PX) {
        mapped -= DISPLAY_PANEL_WIDTH_PX;
    }
    return mapped;
}

static int display_hub75_matrix_dma_map_y(int16_t y) {
    int mapped = y;
#if defined(CONFIG_DISPLAY_VIEW_FLIP_Y) && CONFIG_DISPLAY_VIEW_FLIP_Y
    mapped = (DISPLAY_VIEW_HEIGHT_PX - 1) - mapped;
#endif
    return mapped + DISPLAY_VIEW_OFFSET_Y;
}

static void display_hub75_matrix_dma_color_from_point(uint8_t point, uint8_t *r, uint8_t *g, uint8_t *b) {
    uint8_t rr = 0;
    uint8_t gg = 0;
    uint8_t bb = 0;

    switch (point) {
        case 1:
            rr = 255;
            gg = 255;
            bb = 255;
            break;
        case 2:
            rr = 255;
            break;
        case 3:
            bb = 255;
            break;
        case 4:
            gg = 255;
            break;
        default:
            break;
    }

    *r = rr;
    *g = gg;
    *b = bb;
}

extern "C" esp_err_t display_hub75_matrix_dma_init(void) {
    memset(&s_matrix_dma, 0, sizeof(s_matrix_dma));

    HUB75_I2S_CFG::i2s_pins pins = {
        .r1 = (int8_t)CONFIG_HUB75_R1_GPIO,
        .g1 = (int8_t)CONFIG_HUB75_G1_GPIO,
        .b1 = (int8_t)CONFIG_HUB75_B1_GPIO,
        .r2 = (int8_t)CONFIG_HUB75_R2_GPIO,
        .g2 = (int8_t)CONFIG_HUB75_G2_GPIO,
        .b2 = (int8_t)CONFIG_HUB75_B2_GPIO,
        .a = (int8_t)CONFIG_HUB75_A_GPIO,
        .b = (int8_t)CONFIG_HUB75_B_GPIO,
        .c = (int8_t)CONFIG_HUB75_C_GPIO,
        .d = (int8_t)CONFIG_HUB75_D_GPIO,
        .e = (int8_t)CONFIG_HUB75_E_GPIO,
        .lat = (int8_t)CONFIG_HUB75_LAT_GPIO,
        .oe = (int8_t)CONFIG_HUB75_OE_GPIO,
        .clk = (int8_t)CONFIG_HUB75_CLK_GPIO,
    };

    HUB75_I2S_CFG cfg(
        DISPLAY_PANEL_WIDTH_PX,
        DISPLAY_PANEL_HEIGHT_PX,
        1,
        pins,
        HUB75_I2S_CFG::SHIFTREG,
        HUB75_I2S_CFG::TYPE_DIRECT,
        CONFIG_HUB75_MATRIX_DMA_DOUBLE_BUFFER,
        display_hub75_matrix_dma_clock_cfg(),
        CONFIG_HUB75_MATRIX_DMA_LATCH_BLANKING,
        CONFIG_HUB75_MATRIX_DMA_CLK_PHASE,
        CONFIG_HUB75_MATRIX_DMA_MIN_REFRESH,
        CONFIG_HUB75_MATRIX_DMA_COLOR_DEPTH
    );

    s_matrix_dma.panel = new MatrixPanel_I2S_DMA(cfg);
    if (!s_matrix_dma.panel) {
        ESP_LOGE(TAG, "alloc panel failed");
        return ESP_ERR_NO_MEM;
    }

    if (!s_matrix_dma.panel->begin()) {
        ESP_LOGE(TAG, "begin failed");
        delete s_matrix_dma.panel;
        s_matrix_dma.panel = NULL;
        return ESP_FAIL;
    }

    // Double buffer nechavame ridit z menuconfig, at se da ladit tearing
    // bez zasahu do adapteru.
    s_matrix_dma.double_buffer = CONFIG_HUB75_MATRIX_DMA_DOUBLE_BUFFER ? 1U : 0U;
    s_matrix_dma.initialized = 1;
    display_hub75_matrix_dma_set_brightness(64);
    display_hub75_matrix_dma_clear();
    display_hub75_matrix_dma_render();

    ESP_LOGI(TAG, "init done panel=%dx%d viewport=%dx%d@(%d,%d) xshift=%d dbl=%u latblk=%u clkphase=%u depth=%u refresh=%u",
        DISPLAY_PANEL_WIDTH_PX, DISPLAY_PANEL_HEIGHT_PX,
        DISPLAY_VIEW_WIDTH_PX, DISPLAY_VIEW_HEIGHT_PX,
        DISPLAY_VIEW_OFFSET_X, DISPLAY_VIEW_OFFSET_Y,
        CONFIG_HUB75_MATRIX_DMA_X_SHIFT,
        (unsigned)s_matrix_dma.double_buffer,
        (unsigned)CONFIG_HUB75_MATRIX_DMA_LATCH_BLANKING,
        (unsigned)CONFIG_HUB75_MATRIX_DMA_CLK_PHASE,
        (unsigned)CONFIG_HUB75_MATRIX_DMA_COLOR_DEPTH,
        (unsigned)CONFIG_HUB75_MATRIX_DMA_MIN_REFRESH);
    return ESP_OK;
}

extern "C" void display_hub75_matrix_dma_clear(void) {
    if (!s_matrix_dma.panel) return;
    s_matrix_dma.panel->clearScreen();
}

extern "C" void display_hub75_matrix_dma_render(void) {
    if (!s_matrix_dma.panel) return;
#if CONFIG_DISPLAY_DEBUG_CORNER_MARKER
    int marker_w = (DISPLAY_PANEL_WIDTH_PX < 4) ? DISPLAY_PANEL_WIDTH_PX : 4;
    int marker_h = (DISPLAY_PANEL_HEIGHT_PX < 4) ? DISPLAY_PANEL_HEIGHT_PX : 4;
    int right_x0 = DISPLAY_PANEL_WIDTH_PX - marker_w;
    int bottom_y0 = DISPLAY_PANEL_HEIGHT_PX - marker_h;

    for (int y = 0; y < marker_h; y++) {
        for (int x = 0; x < marker_w; x++) {
            s_matrix_dma.panel->drawPixelRGB888(x, y, 255, 255, 255);
            s_matrix_dma.panel->drawPixelRGB888(right_x0 + x, y, 255, 255, 255);
            s_matrix_dma.panel->drawPixelRGB888(x, bottom_y0 + y, 255, 255, 255);
            s_matrix_dma.panel->drawPixelRGB888(right_x0 + x, bottom_y0 + y, 255, 255, 255);
        }
    }
#endif
    if (s_matrix_dma.double_buffer) {
        s_matrix_dma.panel->flipDMABuffer();
    }
}

extern "C" void display_hub75_matrix_dma_pixel(int16_t x, int16_t y, uint8_t point) {
    if (!s_matrix_dma.panel) return;
    if (x < 0 || y < 0) return;
    if (x >= DISPLAY_VIEW_WIDTH_PX || y >= DISPLAY_VIEW_HEIGHT_PX) return;

    int panel_x = display_hub75_matrix_dma_map_x(x);
    int panel_y = display_hub75_matrix_dma_map_y(y);
    if (panel_x < 0 || panel_x >= DISPLAY_PANEL_WIDTH_PX) return;
    if (panel_y < 0 || panel_y >= DISPLAY_PANEL_HEIGHT_PX) return;

    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    display_hub75_matrix_dma_color_from_point(point, &r, &g, &b);
    s_matrix_dma.panel->drawPixelRGB888(panel_x, panel_y, r, g, b);
}

extern "C" void display_hub75_matrix_dma_set_brightness(uint8_t value) {
    if (!s_matrix_dma.panel) {
        s_matrix_dma.brightness = value;
        return;
    }
    s_matrix_dma.brightness = value;
    s_matrix_dma.panel->setBrightness8(value);
}

extern "C" void display_hub75_matrix_dma_set_percent(uint8_t percent) {
    if (percent > 100) percent = 100;
    s_matrix_dma.percent = percent;
    display_hub75_matrix_dma_set_brightness((uint8_t)((percent * 255U) / 100U));
}
