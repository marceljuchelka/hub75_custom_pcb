idf_component_register(SRCS "display_layout.c" "display_emoji.c" "display_font_max7219.c" "display_font_tiny4x6.c" "display_font_tiny3x5.c" "scroll_font_9x12_idf.c" "display.c" "display_text.c" "display_hub75.c" "display_hub75_gpio.c" "display_hub75_s3_parallel.c" "display_hub75_matrix_dma.cpp" "display_palette.c" "display_framebuffer.c" "display_scene.c" "display_renderer_clock.c" "scroll_font_fixedisk_9x12_idf.c"
	                    REQUIRES "MY_MAX7219" "esp_lcd" "ESP32-HUB75-MatrixPanel-DMA" "COMMAND" "CONFIG"
	                    INCLUDE_DIRS "include")
