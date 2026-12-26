# bench_console is the serial console on UART0: its own words press the keys, take the glass's frame and sound the
# buzzer, and it runs every word a feature adds through app_hooks::OnConsoleWord. A feature with no screen: it meets the
# shell only through app_hooks (APP_ARCHITECTURE §2). At boot it logs what started the board.
idf_component_register(SRCS "bench_console.cpp"
                       PRIV_REQUIRES app_hooks board devices lvgl_display esp_driver_uart esp_system freertos log heap
                                     esp_hw_support mbedtls)
