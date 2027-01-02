# timezone_service is the earlier firmware's time service, ported with its names kept (FOLLOUP_APP §19, The clock):
# the zone NVS keeps is applied, the RTC read at boot sets the system clock, and a saved date and time is written to
# both; the network's time (FOLLOUP_APP §19, The clock from the network) comes from SNTP through esp_netif. A shared component the folloup feature
# requires; it names no feature.
idf_component_register(SRCS "timezone_service.cpp"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES devices esp_netif esp_timer log nvs_flash)
