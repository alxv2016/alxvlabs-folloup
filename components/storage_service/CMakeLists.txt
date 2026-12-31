# storage_service is the earlier firmware's storage service, ported with its logic kept (FOLLOUP_UI_PORT §19): the
# MicroSD card mounted before the panel and kept mounted, every operation with the shared SPI bus held, Format SD on a
# worker of its own; sector_cache.cpp keeps the card's sectors through a scan. A shared component the folloup feature
# requires; it names no feature.
idf_component_register(SRCS "storage_service.cpp" "sector_cache.cpp"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES board board_config esp_driver_gpio esp_driver_sdspi sdmmc fatfs esp_timer log)
