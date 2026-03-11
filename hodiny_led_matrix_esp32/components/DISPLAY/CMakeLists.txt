idf_component_register(SRCS "display.c" "display_text.c" "display_hub75.c" "display_hub75_gpio.c" "display_hub75_s3_parallel.c"
	                    REQUIRES "MY_MAX7219" "esp_lcd"
	                    INCLUDE_DIRS "include")
