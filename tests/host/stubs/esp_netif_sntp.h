// A stand-in for ESP-IDF's esp_netif_sntp.h, for the host tests: the config with its one server, the default config's
// macro, and the three calls the time service makes, with ESP-IDF's signatures. A test that compiles a source using them
// defines the calls.
#pragma once
#include "esp_err.h"
#include "freertos/FreeRTOS.h"

typedef struct {
    const char *server;  // ESP-IDF keeps an array of servers; the time service names one
} esp_sntp_config_t;

#define ESP_NETIF_SNTP_DEFAULT_CONFIG(name) {name}

esp_err_t esp_netif_sntp_init(const esp_sntp_config_t *config);
esp_err_t esp_netif_sntp_sync_wait(TickType_t ticks);
void esp_netif_sntp_deinit(void);
