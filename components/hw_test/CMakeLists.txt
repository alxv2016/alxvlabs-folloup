# hw_test is the bench feature: a list of rows, the route `hw`, one per part of the board, and a screen that exercises it on V1.0 and V2.0
# alike, each a route on the router's stack. It meets the shell only through app_hooks (APP_ARCHITECTURE §2).
# Its Storage screen reads the card through storage_service while the service holds it (FOLLOUP_UI_PORT §19).
idf_component_register(SRCS "hw_test.cpp"
                       PRIV_REQUIRES app_hooks board devices design_tokens lvgl_display router ui widgets lvgl__lvgl esp_app_format esp_hw_support esp_timer
                                     esp_psram spi_flash esp_driver_uart freertos log storage_service mbedtls)
