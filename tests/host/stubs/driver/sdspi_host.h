// A stand-in for ESP-IDF's driver/sdspi_host.h, for the host tests: the SDSPI host and device the storage service
// fills before it mounts the card, with the fields it sets. No SPI: the mount is the test's esp_vfs_fat_sdspi_mount.
#pragma once
#include <cstdint>
#include "driver/gpio.h"
#define SDMMC_FREQ_DEFAULT 20000
typedef int spi_host_device_t;
typedef struct {
    int slot;
    int max_freq_khz;
} sdmmc_host_t;
typedef struct {
    spi_host_device_t host_id;
    gpio_num_t gpio_cs;
} sdspi_device_config_t;
// The registers the storage service reads a card's identity from, under ESP-IDF's names (sd_protocol_types.h).
typedef struct {
    int mfg_id;
    int oem_id;
    char name[8];
    int revision;
    int serial;
    int date;
} sdmmc_cid_t;
typedef struct {
    int capacity;
    int sector_size;
} sdmmc_csd_t;
typedef struct {
    sdmmc_cid_t cid;
    sdmmc_csd_t csd;
} sdmmc_card_t;
#define SDSPI_HOST_DEFAULT() (sdmmc_host_t{0, SDMMC_FREQ_DEFAULT})
#define SDSPI_DEVICE_CONFIG_DEFAULT() (sdspi_device_config_t{0, GPIO_NUM_NC})
