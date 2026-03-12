idf_component_register(SRCS "display.c" "display_text.c" "display_hub75.c" "display_hub75_gpio.c" "display_hub75_s3_parallel.c" "display_hub75_matrix_dma.cpp"
	                    REQUIRES "MY_MAX7219" "esp_lcd" "ESP32-HUB75-MatrixPanel-DMA"
	                    INCLUDE_DIRS "include")
