// A stand-in for ESP-IDF's esp_mac.h, for the host tests: the one read wifi_service makes, with ESP-IDF's signature. A
// test that compiles a source using it defines it.
#pragma once
#include <cstdint>

#include "esp_err.h"

typedef enum {
    ESP_MAC_WIFI_STA,
    ESP_MAC_WIFI_SOFTAP,
    ESP_MAC_BT,
    ESP_MAC_ETH,
} esp_mac_type_t;

esp_err_t esp_read_mac(uint8_t *mac, esp_mac_type_t type);
