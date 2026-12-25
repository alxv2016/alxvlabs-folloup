// A stand-in for ESP-IDF's esp_netif.h, for the host tests: the station's netif, the got-address event and the address's
// printing, with ESP-IDF's signatures and macros. A test that compiles a source using them defines the calls.
#pragma once
#include <cstdint>

#include "esp_err.h"
#include "esp_event.h"

typedef struct esp_netif_obj esp_netif_t;

typedef struct {
    uint32_t addr;  // network order, as lwIP keeps it
} esp_ip4_addr_t;

typedef struct {
    esp_ip4_addr_t ip;
    esp_ip4_addr_t netmask;
    esp_ip4_addr_t gw;
} esp_netif_ip_info_t;

typedef struct {
    esp_netif_t *esp_netif;
    esp_netif_ip_info_t ip_info;
    bool ip_changed;
} ip_event_got_ip_t;

inline constexpr esp_event_base_t IP_EVENT = "IP_EVENT";
typedef enum { IP_EVENT_STA_GOT_IP = 0, IP_EVENT_STA_LOST_IP } ip_event_t;

#define esp_ip4_addr_get_byte(ipaddr, idx) (((const uint8_t *)(&(ipaddr)->addr))[idx])
#define IP2STR(ipaddr)                                                                                                 \
    esp_ip4_addr_get_byte(ipaddr, 0), esp_ip4_addr_get_byte(ipaddr, 1), esp_ip4_addr_get_byte(ipaddr, 2),             \
        esp_ip4_addr_get_byte(ipaddr, 3)
#define IPSTR "%d.%d.%d.%d"

esp_err_t esp_netif_init();
esp_netif_t *esp_netif_create_default_wifi_sta();
esp_netif_t *esp_netif_create_default_wifi_ap();
