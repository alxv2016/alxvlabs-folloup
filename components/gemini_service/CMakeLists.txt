# gemini_service is the earlier firmware's Gemini service, ported with its names kept (FOLLOUP_UI_PORT §19, slice 5):
# the person's key in plain NVS (APP_ARCHITECTURE §8), checked with Google over HTTPS once Wi-Fi joins, and a clip's
# transcription — its upload and the request naming it. A shared component the folloup feature requires; it names no
# feature. cJSON comes from the component manager, declared in this component's idf_component.yml; the certificate
# bundle is mbedtls's.
idf_component_register(SRCS "gemini_service.cpp"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES recording_service esp_http_client esp_timer mbedtls nvs_flash log freertos)
