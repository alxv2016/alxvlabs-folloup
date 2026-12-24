# wifi_service is the earlier firmware's Wi-Fi service, its station side ported with its names kept (FOLLOUP_UI_PORT
# §19, slice 4): the scan, a join the person starts from the Wi-Fi screen, the saved network in NVS and its rejoin at
# boot, the reconnect loop for a saved network that drops, Disconnect and the radio's toggle. The access point and its
# setup page wait (the person, 2026-12-22). A shared component that names no feature; its drop rule is wifi_rules.h,
# which the host tests hold.
idf_component_register(SRCS "wifi_service.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_wifi
                       PRIV_REQUIRES esp_event esp_hw_support esp_netif esp_timer nvs_flash mbedtls log)
