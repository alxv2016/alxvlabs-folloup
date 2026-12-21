// A stand-in for ESP-IDF's esp_vfs_fat.h, for the host tests: the mount, unmount, format and free-space calls the
// storage service makes, which a test that compiles it defines — so the test decides whether a card mounts.
#pragma once
#include <cstddef>
#include <cstdint>
#include "driver/sdspi_host.h"
#include "esp_err.h"
typedef struct {
    bool format_if_mount_failed;
    int max_files;
    size_t allocation_unit_size;
} esp_vfs_fat_sdmmc_mount_config_t;
esp_err_t esp_vfs_fat_sdspi_mount(const char *base_path, const sdmmc_host_t *host,
                                  const sdspi_device_config_t *slot_config,
                                  const esp_vfs_fat_sdmmc_mount_config_t *mount_config, sdmmc_card_t **out_card);
esp_err_t esp_vfs_fat_sdcard_unmount(const char *base_path, sdmmc_card_t *card);
esp_err_t esp_vfs_fat_sdcard_format(const char *base_path, sdmmc_card_t *card);
esp_err_t esp_vfs_fat_info(const char *base_path, uint64_t *out_total_bytes, uint64_t *out_free_bytes);
