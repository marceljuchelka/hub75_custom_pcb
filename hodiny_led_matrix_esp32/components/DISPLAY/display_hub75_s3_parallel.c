#include <string.h>
#include <stdint.h>

#include "display.h"
#include "display_hub75_s3_parallel.h"
#include "soc/soc_caps.h"

#if CONFIG_IDF_TARGET_ESP32S3 && SOC_LCDCAM_I80_LCD_SUPPORTED
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_lcd_io_i80.h"
#include "esp_lcd_panel_io.h"
#include "esp_log.h"
#include "esp_rom_gpio.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/gpio_sig_map.h"
#include "soc/lcd_periph.h"

#define HUB75_S3_PAR_DATA_WIDTH 16
#if defined(CONFIG_HUB75_S3_PAR_CLK_2MHZ) && CONFIG_HUB75_S3_PAR_CLK_2MHZ
#define HUB75_S3_PAR_CLOCK_HZ   (2 * 1000 * 1000)
#elif defined(CONFIG_HUB75_S3_PAR_CLK_10MHZ) && CONFIG_HUB75_S3_PAR_CLK_10MHZ
#define HUB75_S3_PAR_CLOCK_HZ   (10 * 1000 * 1000)
#else
#define HUB75_S3_PAR_CLOCK_HZ   (5 * 1000 * 1000)
#endif
#define HUB75_S3_PAR_SELFTEST   0
#define HUB75_S3_PAR_LAT_GUARD_CLKS  2
#define HUB75_S3_PAR_TX_ALIGN_BYTES  64
#define HUB75_S3_PAR_TX_ALIGN_WORDS  (HUB75_S3_PAR_TX_ALIGN_BYTES / 2)
#if defined(CONFIG_HUB75_S3_PAR_PCLK_ACTIVE_NEG) && CONFIG_HUB75_S3_PAR_PCLK_ACTIVE_NEG
#define HUB75_S3_PAR_PCLK_ACTIVE_NEG 1
#else
#define HUB75_S3_PAR_PCLK_ACTIVE_NEG 0
#endif
#if defined(CONFIG_HUB75_S3_PAR_PCLK_IDLE_LOW) && CONFIG_HUB75_S3_PAR_PCLK_IDLE_LOW
#define HUB75_S3_PAR_PCLK_IDLE_LOW 1
#else
#define HUB75_S3_PAR_PCLK_IDLE_LOW 0
#endif

#if defined(CONFIG_HUB75_S3_PAR_ROWSCAN_DMA) && CONFIG_HUB75_S3_PAR_ROWSCAN_DMA
#define HUB75_S3_PAR_ROWSCAN_DMA 1
#else
#define HUB75_S3_PAR_ROWSCAN_DMA 0
#endif
#if CONFIG_HUB75_E_GPIO >= 0
#define HUB75_E_GPIO_EFFECTIVE CONFIG_HUB75_E_GPIO
#else
#define HUB75_E_GPIO_EFFECTIVE CONFIG_HUB75_R1_GPIO
#endif

#define HUB75_BIT_R1  (1U << 0)
#define HUB75_BIT_G1  (1U << 1)
#define HUB75_BIT_B1  (1U << 2)
#define HUB75_BIT_R2  (1U << 3)
#define HUB75_BIT_G2  (1U << 4)
#define HUB75_BIT_B2  (1U << 5)
#define HUB75_BIT_LAT (1U << 6)
#define HUB75_BIT_OE  (1U << 7)
#define HUB75_BIT_A   (1U << 8)
#define HUB75_BIT_B   (1U << 9)
#define HUB75_BIT_C   (1U << 10)
#define HUB75_BIT_D   (1U << 11)
#define HUB75_BIT_E   (1U << 12)

typedef struct {
    uint8_t buf_a[DISPLAY_PANEL_HEIGHT_PX][DISPLAY_PANEL_WIDTH_PX];
    uint8_t buf_b[DISPLAY_PANEL_HEIGHT_PX][DISPLAY_PANEL_WIDTH_PX];
    uint8_t (*draw)[DISPLAY_PANEL_WIDTH_PX];
    uint8_t (*scan)[DISPLAY_PANEL_WIDTH_PX];
    uint8_t brightness;
    uint8_t percent;
    uint8_t initialized;
    TaskHandle_t refresh_task;
    esp_lcd_i80_bus_handle_t i80_bus;
    esp_lcd_panel_io_handle_t i80_io;
    uint16_t *tx_words;
    size_t tx_word_count;
    size_t hold_clocks_on;
    size_t hold_clocks_max;
    uint16_t row_hold_us;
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

static inline uint16_t display_hub75_s3_parallel_row_addr_bits(int row) {
    uint16_t row_bits = 0;
    if ((row >> 0) & 0x01) row_bits |= HUB75_BIT_A;
    if ((row >> 1) & 0x01) row_bits |= HUB75_BIT_B;
    if ((row >> 2) & 0x01) row_bits |= HUB75_BIT_C;
    if ((row >> 3) & 0x01) row_bits |= HUB75_BIT_D;
    if (CONFIG_HUB75_E_GPIO >= 0 && ((row >> 4) & 0x01)) row_bits |= HUB75_BIT_E;
    return row_bits;
}

static inline void display_hub75_s3_parallel_push_word(size_t *idx, uint16_t word) {
    if (*idx < s_hub75_s3.tx_word_count) {
        s_hub75_s3.tx_words[*idx] = word;
    }
    (*idx)++;
}

static inline void display_hub75_s3_parallel_gpio_set_level_if_valid(int gpio, int level) {
    if (gpio < 0) return;
    gpio_set_level(gpio, level ? 1 : 0);
}

static void display_hub75_s3_parallel_gpio_set_row(int row) {
    display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_A_GPIO, (row >> 0) & 1);
    display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_B_GPIO, (row >> 1) & 1);
    display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_C_GPIO, (row >> 2) & 1);
    display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_D_GPIO, (row >> 3) & 1);
    if (CONFIG_HUB75_E_GPIO >= 0) {
        display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_E_GPIO, (row >> 4) & 1);
    }
}

static inline uint16_t display_hub75_s3_parallel_color_bits(int top_half, uint8_t color_sel) {
    // color_sel: 0=off, 1=white, 2=red, 3=blue, 4=green
    if (color_sel == 0) return 0;
    if (top_half) {
        if (color_sel == 2) return HUB75_BIT_R1;
        if (color_sel == 3) return HUB75_BIT_B1;
        if (color_sel == 4) return HUB75_BIT_G1;
        return HUB75_BIT_R1 | HUB75_BIT_G1 | HUB75_BIT_B1;
    }
    if (color_sel == 2) return HUB75_BIT_R2;
    if (color_sel == 3) return HUB75_BIT_B2;
    if (color_sel == 4) return HUB75_BIT_G2;
    return HUB75_BIT_R2 | HUB75_BIT_G2 | HUB75_BIT_B2;
}

static inline uint8_t display_hub75_s3_parallel_clamp_color(uint8_t c) {
    // 0..4 je podporovano, cokoli jineho preved na "white" (1).
    return (c <= 4U) ? c : 1U;
}

static inline void display_hub75_s3_parallel_swap_buffers(void) {
    uint8_t (*tmp)[DISPLAY_PANEL_WIDTH_PX] = s_hub75_s3.scan;
    s_hub75_s3.scan = s_hub75_s3.draw;
    s_hub75_s3.draw = tmp;
}

static inline uint8_t display_hub75_s3_parallel_selftest_color(int x, int y) {
    // Ctverce 4x4 po cele plose: R, G, B (opakujici se vzor).
    // To je dobre na kontrolu zarovnani (posun o 1 px je hned videt).
    int bx = x / 4;
    int by = y / 4;
    int sel = (bx + by) % 3;
    return (sel == 0) ? 2U : (sel == 1) ? 4U : 3U; // R, G, B
}

#if HUB75_S3_PAR_ROWSCAN_DMA
static void display_hub75_s3_parallel_build_row_words(int row) {
    const int row_pairs = DISPLAY_PANEL_HEIGHT_PX / 2;
    size_t idx = 0;

    // Shiftujeme od praveho okraje (stejne jako v puvodnim stream builderu).
    for (int x = DISPLAY_PANEL_WIDTH_PX - 1; x >= 0; x--) {
        uint16_t word = 0;

        uint8_t top_color = display_hub75_s3_parallel_clamp_color(s_hub75_s3.scan[row][x]);
        uint8_t bot_color = display_hub75_s3_parallel_clamp_color(
            ((row + row_pairs) < DISPLAY_PANEL_HEIGHT_PX) ? s_hub75_s3.scan[row + row_pairs][x] : 0U
        );
#if HUB75_S3_PAR_SELFTEST
        top_color = display_hub75_s3_parallel_selftest_color(x, row);
        bot_color = display_hub75_s3_parallel_selftest_color(x, row + row_pairs);
#endif
        word |= display_hub75_s3_parallel_color_bits(1, top_color);
        word |= display_hub75_s3_parallel_color_bits(0, bot_color);

        display_hub75_s3_parallel_push_word(&idx, word);
    }
}
#endif

static void display_hub75_s3_parallel_build_stream(void) {
    const int row_pairs = DISPLAY_PANEL_HEIGHT_PX / 2;
    size_t idx = 0;

    for (int row = 0; row < row_pairs; row++) {
        // Nektere panely chteji drzet adresu radku stabilni az do LAT pulsu.
        // Inspirace: tetris/leddisplay DMA driver (addr hold do latch).
        int shift_row = row;
#if defined(CONFIG_HUB75_S3_PAR_ADDR_HOLD_UNTIL_LATCH) && CONFIG_HUB75_S3_PAR_ADDR_HOLD_UNTIL_LATCH
        shift_row = (row == 0) ? (row_pairs - 1) : (row - 1);
#endif
        uint16_t row_addr_shift = display_hub75_s3_parallel_row_addr_bits(shift_row);
        uint16_t row_addr_latch = display_hub75_s3_parallel_row_addr_bits(row);

        for (int x = DISPLAY_PANEL_WIDTH_PX - 1; x >= 0; x--) {
            // Behem shiftovani drz adresu podle row_addr_shift, na poslednim taktu prepneme na row_addr_latch a pulsneme LAT.
            uint16_t addr = (x == 0) ? row_addr_latch : row_addr_shift;
            uint16_t word = addr | HUB75_BIT_OE;

            uint8_t top_color = display_hub75_s3_parallel_clamp_color(s_hub75_s3.scan[row][x]);
            uint8_t bot_color = display_hub75_s3_parallel_clamp_color(
                ((row + row_pairs) < DISPLAY_PANEL_HEIGHT_PX) ? s_hub75_s3.scan[row + row_pairs][x] : 0U
            );
#if HUB75_S3_PAR_SELFTEST
            top_color = display_hub75_s3_parallel_selftest_color(x, row);
            bot_color = display_hub75_s3_parallel_selftest_color(x, row + row_pairs);
#endif
            word |= display_hub75_s3_parallel_color_bits(1, top_color);
            word |= display_hub75_s3_parallel_color_bits(0, bot_color);

            // LAT pulse na poslednim datovem taktu, aby se neposouval obraz.
            if (x == 0) word |= HUB75_BIT_LAT;

            display_hub75_s3_parallel_push_word(&idx, word);
        }

        // Po LAT drzime OE=1 par taktu, aby se neprojevily prechodove jevy na LAT/OE.
        for (int g = 0; g < HUB75_S3_PAR_LAT_GUARD_CLKS; g++) {
            display_hub75_s3_parallel_push_word(&idx, row_addr_latch | HUB75_BIT_OE);
        }

        // Hold faze: konstantni delka; jas resime OE=0 jen na zacatku.
        for (size_t hold = 0; hold < s_hub75_s3.hold_clocks_max; hold++) {
            uint16_t hold_word = row_addr_latch;
            if (hold >= s_hub75_s3.hold_clocks_on) hold_word |= HUB75_BIT_OE;
            display_hub75_s3_parallel_push_word(&idx, hold_word);
        }

        // Na konci radku blank.
        display_hub75_s3_parallel_push_word(&idx, row_addr_latch | HUB75_BIT_OE);
    }

    // Dorovnej velikost prenosu na pozadovane zarovnani (esp_lcd kontroluje size alignment).
    while ((idx % HUB75_S3_PAR_TX_ALIGN_WORDS) != 0) {
        display_hub75_s3_parallel_push_word(&idx, HUB75_BIT_OE);
    }
    // Pokud zbyva misto, vypln blank.
    while (idx < s_hub75_s3.tx_word_count) {
        s_hub75_s3.tx_words[idx++] = HUB75_BIT_OE;
    }
}

static bool display_hub75_s3_parallel_tx_done_cb(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_io_event_data_t *edata, void *user_ctx) {
    (void)panel_io;
    (void)edata;
    display_hub75_s3_parallel_state_t *st = (display_hub75_s3_parallel_state_t *)user_ctx;
    if (!st || !st->refresh_task) return false;
    BaseType_t high_task_wakeup = pdFALSE;
    vTaskNotifyGiveFromISR(st->refresh_task, &high_task_wakeup);
    return high_task_wakeup == pdTRUE;
}

static void display_hub75_s3_parallel_fix_gpio_matrix(void) {
    // Poznamka: esp_lcd i80 driver vyzaduje 16 datovych GPIO v konfiguraci, ale HUB75 pouziva jen 13.
    // Trik: pri vytvareni busu dame "duplicitni" piny, aby prosla validace, a hned potom prepojime GPIO matrix tak,
    // aby data[0..12] byly na spravnych pinech a data[13..15] nebyly pripojene nikam.
    //
    // Na ESP32-S3 je SOC_LCDCAM_I80_NUM_BUSES=1, takze bus_id je vzdy 0.
    const int bus_id = 0;

    const struct {
        int idx;
        int gpio;
    } map[] = {
        {0,  CONFIG_HUB75_R1_GPIO},
        {1,  CONFIG_HUB75_G1_GPIO},
        {2,  CONFIG_HUB75_B1_GPIO},
        {3,  CONFIG_HUB75_R2_GPIO},
        {4,  CONFIG_HUB75_G2_GPIO},
        {5,  CONFIG_HUB75_B2_GPIO},
#if !HUB75_S3_PAR_ROWSCAN_DMA
        {6,  CONFIG_HUB75_LAT_GPIO},
        {7,  CONFIG_HUB75_OE_GPIO},
        {8,  CONFIG_HUB75_A_GPIO},
        {9,  CONFIG_HUB75_B_GPIO},
        {10, CONFIG_HUB75_C_GPIO},
        {11, CONFIG_HUB75_D_GPIO},
        {12, CONFIG_HUB75_E_GPIO},
#endif
    };

    for (size_t i = 0; i < (sizeof(map) / sizeof(map[0])); i++) {
        if (map[i].gpio < 0) continue;
        esp_rom_gpio_pad_select_gpio(map[i].gpio);
        gpio_set_direction(map[i].gpio, GPIO_MODE_OUTPUT);
        esp_rom_gpio_connect_out_signal(map[i].gpio, lcd_periph_i80_signals.buses[bus_id].data_sigs[map[i].idx], false, false);
    }

#if HUB75_S3_PAR_ROWSCAN_DMA
    // LAT/OE/A..E chceme ridit jako normalni GPIO (mimo data bus), takze je odpojime od LCD_CAM.
    // Tim umoznime udelat LAT pulz bez extra CLK (reseni posunu/chybejicich sloupcu).
    const int ctrl_gpios[] = {
        CONFIG_HUB75_LAT_GPIO,
        CONFIG_HUB75_OE_GPIO,
        CONFIG_HUB75_A_GPIO,
        CONFIG_HUB75_B_GPIO,
        CONFIG_HUB75_C_GPIO,
        CONFIG_HUB75_D_GPIO,
        CONFIG_HUB75_E_GPIO,
    };
    for (size_t i = 0; i < (sizeof(ctrl_gpios) / sizeof(ctrl_gpios[0])); i++) {
        int gpio = ctrl_gpios[i];
        if (gpio < 0) continue;
        esp_rom_gpio_pad_select_gpio(gpio);
        gpio_set_direction(gpio, GPIO_MODE_OUTPUT);
        esp_rom_gpio_connect_out_signal(gpio, SIG_GPIO_OUT_IDX, false, false);
    }

    // Default stavy: OE=1 (blank), LAT=0.
    display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_OE_GPIO, 1);
    display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_LAT_GPIO, 0);
#endif

    // WR/PCLK = HUB75 CLK
    esp_rom_gpio_pad_select_gpio(CONFIG_HUB75_CLK_GPIO);
    gpio_set_direction(CONFIG_HUB75_CLK_GPIO, GPIO_MODE_OUTPUT);
    esp_rom_gpio_connect_out_signal(CONFIG_HUB75_CLK_GPIO, lcd_periph_i80_signals.buses[bus_id].wr_sig, false, false);
}

static void display_hub75_s3_parallel_refresh_task(void *arg) {
    (void)arg;
    while (1) {
#if HUB75_S3_PAR_ROWSCAN_DMA
        const int row_pairs = DISPLAY_PANEL_HEIGHT_PX / 2;
        for (int row = 0; row < row_pairs; row++) {
            // Blank, nastav adresu, odshiftuj data, LAT, pak OE=0 na dobu podle jasu.
            display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_OE_GPIO, 1);
            display_hub75_s3_parallel_gpio_set_row(row);
            display_hub75_s3_parallel_build_row_words(row);

            ulTaskNotifyTake(pdTRUE, 0);
            esp_err_t err = esp_lcd_panel_io_tx_color(
                s_hub75_s3.i80_io, -1,
                s_hub75_s3.tx_words,
                (size_t)DISPLAY_PANEL_WIDTH_PX * sizeof(uint16_t)
            );
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "i80 tx failed: %s", esp_err_to_name(err));
                vTaskDelay(pdMS_TO_TICKS(10));
                break;
            }
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

            // Kratka prodleva po DMA, at se ustali data/CLK pred LAT.
            esp_rom_delay_us(1);

            display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_LAT_GPIO, 1);
            // LAT pulz - delsi kvuli panelum, ktere obcas "minou" kratky pulz.
            esp_rom_delay_us(2);
            display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_LAT_GPIO, 0);

            // Kratka prodleva po LAT pred zapnutim OE.
            esp_rom_delay_us(1);

            display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_OE_GPIO, 0);
            if (s_hub75_s3.row_hold_us) {
                esp_rom_delay_us(s_hub75_s3.row_hold_us);
            }
            display_hub75_s3_parallel_gpio_set_level_if_valid(CONFIG_HUB75_OE_GPIO, 1);

            // Pust scheduler/IDLE. OE uz je blank, takze pripadny prepinani tasku nema byt videt jako bliknuti celeho obrazu.
            taskYIELD();
        }
#else
        display_hub75_s3_parallel_build_stream();
        ulTaskNotifyTake(pdTRUE, 0);
        esp_err_t err = esp_lcd_panel_io_tx_color(s_hub75_s3.i80_io, -1, s_hub75_s3.tx_words, s_hub75_s3.tx_word_count * sizeof(uint16_t));
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "i80 tx failed: %s", esp_err_to_name(err));
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
#endif
    }
}

esp_err_t display_hub75_s3_parallel_init(void) {
    memset(&s_hub75_s3, 0, sizeof(s_hub75_s3));
    s_hub75_s3.draw = s_hub75_s3.buf_a;
    s_hub75_s3.scan = s_hub75_s3.buf_b;
    memset(s_hub75_s3.draw, 0, sizeof(s_hub75_s3.buf_a));
    memset(s_hub75_s3.scan, 0, sizeof(s_hub75_s3.buf_b));
    s_hub75_s3.hold_clocks_max = 1U + (size_t)DISPLAY_PANEL_WIDTH_PX;
    display_hub75_s3_parallel_set_brightness(64);

    const int row_pairs = DISPLAY_PANEL_HEIGHT_PX / 2;
#if HUB75_S3_PAR_ROWSCAN_DMA
    s_hub75_s3.tx_word_count = (size_t)DISPLAY_PANEL_WIDTH_PX;
#else
    size_t words_per_row = (size_t)DISPLAY_PANEL_WIDTH_PX + (size_t)HUB75_S3_PAR_LAT_GUARD_CLKS + s_hub75_s3.hold_clocks_max + 1U;
    s_hub75_s3.tx_word_count = (size_t)row_pairs * words_per_row;
    // Zarovnej na 64B.
    s_hub75_s3.tx_word_count = ((s_hub75_s3.tx_word_count + HUB75_S3_PAR_TX_ALIGN_WORDS - 1) / HUB75_S3_PAR_TX_ALIGN_WORDS) * HUB75_S3_PAR_TX_ALIGN_WORDS;
#endif

    esp_lcd_i80_bus_config_t bus_cfg = {
        // DC pin je povinny pro esp_lcd validaci, ale pro HUB75 ho nepouzivame (po initu je odpojen premapovanim).
        .dc_gpio_num = CONFIG_HUB75_OE_GPIO,
        .wr_gpio_num = CONFIG_HUB75_CLK_GPIO,
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .data_gpio_nums = {
            CONFIG_HUB75_R1_GPIO,
            CONFIG_HUB75_G1_GPIO,
            CONFIG_HUB75_B1_GPIO,
            CONFIG_HUB75_R2_GPIO,
            CONFIG_HUB75_G2_GPIO,
            CONFIG_HUB75_B2_GPIO,
            CONFIG_HUB75_LAT_GPIO,
            CONFIG_HUB75_OE_GPIO,
            CONFIG_HUB75_A_GPIO,
            CONFIG_HUB75_B_GPIO,
            CONFIG_HUB75_C_GPIO,
            CONFIG_HUB75_D_GPIO,
            HUB75_E_GPIO_EFFECTIVE,
            // D13..D15 - duplicitni piny jen kvuli validaci, po initu budou premapovane pryc
            CONFIG_HUB75_R1_GPIO,
            CONFIG_HUB75_R1_GPIO,
            CONFIG_HUB75_R1_GPIO,
        },
        .bus_width = HUB75_S3_PAR_DATA_WIDTH,
        .max_transfer_bytes = s_hub75_s3.tx_word_count * sizeof(uint16_t),
        .dma_burst_size = 64,
    };

    esp_err_t err = esp_lcd_new_i80_bus(&bus_cfg, &s_hub75_s3.i80_bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_lcd_new_i80_bus failed: %s", esp_err_to_name(err));
        return err;
    }

    esp_lcd_panel_io_i80_config_t io_cfg = {
        .cs_gpio_num = -1,
        .pclk_hz = HUB75_S3_PAR_CLOCK_HZ,
        .trans_queue_depth = 2,
        .on_color_trans_done = display_hub75_s3_parallel_tx_done_cb,
        .user_ctx = &s_hub75_s3,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .dc_levels = {
            // V ROWSCAN_DMA nechceme, aby esp_lcd "omylem" pulzovalo OE (dc_gpio_num) mezi transakcemi.
            // Takze nastavime vsechny DC urovne na 1 (stale blank) a OE si ridime rucne.
            .dc_idle_level = HUB75_S3_PAR_ROWSCAN_DMA ? 1 : 0,
            .dc_cmd_level = HUB75_S3_PAR_ROWSCAN_DMA ? 1 : 0,
            .dc_dummy_level = HUB75_S3_PAR_ROWSCAN_DMA ? 1 : 0,
            .dc_data_level = HUB75_S3_PAR_ROWSCAN_DMA ? 1 : 0,
        },
        .flags = {
            .cs_active_high = 0,
            .reverse_color_bits = 0,
            .swap_color_bytes = 0,
            .pclk_active_neg = HUB75_S3_PAR_PCLK_ACTIVE_NEG,
            .pclk_idle_low = HUB75_S3_PAR_PCLK_IDLE_LOW,
        },
    };
    err = esp_lcd_new_panel_io_i80(s_hub75_s3.i80_bus, &io_cfg, &s_hub75_s3.i80_io);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_lcd_new_panel_io_i80 failed: %s", esp_err_to_name(err));
        return err;
    }

    display_hub75_s3_parallel_fix_gpio_matrix();

    s_hub75_s3.tx_words = (uint16_t *)esp_lcd_i80_alloc_draw_buffer(
        s_hub75_s3.i80_io,
        s_hub75_s3.tx_word_count * sizeof(uint16_t),
        MALLOC_CAP_INTERNAL
    );
    if (!s_hub75_s3.tx_words) {
        ESP_LOGE(TAG, "DMA buffer alloc failed (%u words)", (unsigned)s_hub75_s3.tx_word_count);
        return ESP_ERR_NO_MEM;
    }

    s_hub75_s3.initialized = 1;

    // V ROWSCAN_DMA rezimu je vic "bigbang" a bez delay by mohl starvovat IDLE task a spustit WDT.
    int core_id = HUB75_S3_PAR_ROWSCAN_DMA ? 1 : 0;
    int prio = HUB75_S3_PAR_ROWSCAN_DMA ? 1 : 2;
    xTaskCreatePinnedToCore(display_hub75_s3_parallel_refresh_task, "hub75_s3_par", 4096, NULL, prio, &s_hub75_s3.refresh_task, core_id);

    ESP_LOGI(TAG,
        "init done (LCD_CAM i80+DMA) mode=%s clk=%dHz R1=%d G1=%d B1=%d R2=%d G2=%d B2=%d A=%d B=%d C=%d D=%d E=%d CLK=%d LAT=%d OE=%d",
        HUB75_S3_PAR_ROWSCAN_DMA ? "ROWSCAN_DMA" : "FULLSTREAM",
        HUB75_S3_PAR_CLOCK_HZ,
        CONFIG_HUB75_R1_GPIO, CONFIG_HUB75_G1_GPIO, CONFIG_HUB75_B1_GPIO,
        CONFIG_HUB75_R2_GPIO, CONFIG_HUB75_G2_GPIO, CONFIG_HUB75_B2_GPIO,
        CONFIG_HUB75_A_GPIO, CONFIG_HUB75_B_GPIO, CONFIG_HUB75_C_GPIO,
        CONFIG_HUB75_D_GPIO, CONFIG_HUB75_E_GPIO, CONFIG_HUB75_CLK_GPIO,
        CONFIG_HUB75_LAT_GPIO, CONFIG_HUB75_OE_GPIO);
    return ESP_OK;
}

void display_hub75_s3_parallel_clear(void) {
    memset(s_hub75_s3.draw, 0, sizeof(s_hub75_s3.buf_a));
}

void display_hub75_s3_parallel_render(void) {
#if CONFIG_DISPLAY_DEBUG_CORNER_MARKER
    int marker_w = (DISPLAY_PANEL_WIDTH_PX < 4) ? DISPLAY_PANEL_WIDTH_PX : 4;
    int marker_h = (DISPLAY_PANEL_HEIGHT_PX < 4) ? DISPLAY_PANEL_HEIGHT_PX : 4;
    int right_x0 = DISPLAY_PANEL_WIDTH_PX - marker_w;
    int bottom_y0 = DISPLAY_PANEL_HEIGHT_PX - marker_h;

    for (int y = 0; y < marker_h; y++) {
        for (int x = 0; x < marker_w; x++) {
            s_hub75_s3.draw[y][x] = 1U;
            s_hub75_s3.draw[y][right_x0 + x] = 1U;
            s_hub75_s3.draw[bottom_y0 + y][x] = 1U;
            s_hub75_s3.draw[bottom_y0 + y][right_x0 + x] = 1U;
        }
    }
#endif

    // Double buffer: swap po dopsani celeho framu, aby se minimalizovalo tearing/artefakty.
    display_hub75_s3_parallel_swap_buffers();
}

void display_hub75_s3_parallel_pixel(int16_t x, int16_t y, uint8_t point) {
    if (x < 0 || y < 0) return;
    if (x >= DISPLAY_VIEW_WIDTH_PX || y >= DISPLAY_VIEW_HEIGHT_PX) return;

    int panel_x = display_hub75_s3_parallel_map_x(x);
    int panel_y = display_hub75_s3_parallel_map_y(y);
    if (panel_x < 0 || panel_x >= DISPLAY_PANEL_WIDTH_PX) return;
    if (panel_y < 0 || panel_y >= DISPLAY_PANEL_HEIGHT_PX) return;

    s_hub75_s3.draw[panel_y][panel_x] = display_hub75_s3_parallel_clamp_color(point);
}

void display_hub75_s3_parallel_set_brightness(uint8_t value) {
    s_hub75_s3.brightness = value;
    size_t on_clocks = 1U + ((size_t)s_hub75_s3.brightness * DISPLAY_PANEL_WIDTH_PX) / 255U;
    if (on_clocks > s_hub75_s3.hold_clocks_max) on_clocks = s_hub75_s3.hold_clocks_max;
    s_hub75_s3.hold_clocks_on = on_clocks;
#if HUB75_S3_PAR_ROWSCAN_DMA
    size_t hold_us = ((size_t)s_hub75_s3.brightness * (size_t)CONFIG_HUB75_S3_PAR_ROW_HOLD_US) / 255U;
    if (hold_us > 65535U) hold_us = 65535U;
    s_hub75_s3.row_hold_us = (uint16_t)hold_us;
#endif
}

void display_hub75_s3_parallel_set_percent(uint8_t percent) {
    s_hub75_s3.percent = percent;
    if (percent > 100) percent = 100;
    display_hub75_s3_parallel_set_brightness((uint8_t)((percent * 255U) / 100U));
}

#else

#include "esp_log.h"

typedef struct {
    uint8_t mono[DISPLAY_PANEL_HEIGHT_PX][DISPLAY_PANEL_WIDTH_PX];
    uint8_t brightness;
    uint8_t percent;
} display_hub75_s3_parallel_state_t;

static display_hub75_s3_parallel_state_t s_hub75_s3;
static const char *TAG = "HUB75_S3_PAR";

esp_err_t display_hub75_s3_parallel_init(void) {
    memset(&s_hub75_s3, 0, sizeof(s_hub75_s3));
    s_hub75_s3.brightness = 64;
    ESP_LOGE(TAG, "SOC_PARLIO_SUPPORTED=0 on this target/IDF; S3_PARALLEL unavailable");
    return ESP_ERR_NOT_SUPPORTED;
}

void display_hub75_s3_parallel_clear(void) {
    memset(s_hub75_s3.mono, 0, sizeof(s_hub75_s3.mono));
}

void display_hub75_s3_parallel_render(void) {
}

void display_hub75_s3_parallel_pixel(int16_t x, int16_t y, uint8_t point) {
    (void)x;
    (void)y;
    (void)point;
}

void display_hub75_s3_parallel_set_brightness(uint8_t value) {
    s_hub75_s3.brightness = value;
}

void display_hub75_s3_parallel_set_percent(uint8_t percent) {
    s_hub75_s3.percent = percent;
}

#endif
