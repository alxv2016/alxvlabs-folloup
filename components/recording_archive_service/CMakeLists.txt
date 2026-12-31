# recording_archive_service is the earlier firmware's archive of recordings on the card, ported with its logic kept
# (FOLLOUP_UI_PORT §19). A shared component the folloup feature requires; it names no feature. cJSON is not ESP-IDF 6's own any more:
# it comes from the component manager, declared in this component's idf_component.yml. index_cache keeps a copy of the
# archive's index in the flash's idxcache partition (APP_ARCHITECTURE §12).
idf_component_register(SRCS "recording_archive_service.cpp" "index_cache.cpp" "index_cache_flash.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES recording_service
                       PRIV_REQUIRES storage_service esp_timer log freertos esp_partition esp_rom heap)
