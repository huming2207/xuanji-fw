idf_component_register(SRCS "hello_world_main.c" "diskman.cpp" "uart_manager.cpp" "mjson.c"
                       PRIV_REQUIRES spi_flash console fatfs sdmmc esp_wifi nvs_flash driver esp_driver_uart
                       INCLUDE_DIRS "")
