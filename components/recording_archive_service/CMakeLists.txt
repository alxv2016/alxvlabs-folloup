# recording_archive_service is the earlier firmware's archive of recordings on the card, ported with its logic kept
# (FOLLOUP_UI_PORT §19). A shared component the folloup feature requires; it names no feature. cJSON is not ESP-IDF 6's own any more:
# it comes from the component manager, declared in this component's idf_component.yml.
idf_component_register(SRCS "recording_archive_service.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES recording_service
                       PRIV_REQUIRES storage_service esp_timer log freertos)
