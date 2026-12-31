// A stand-in for ESP-IDF's sdmmc_cmd.h, for the host tests: the card's details, printed after a mount, print nothing;
// its sectors are read and written by the test that compiles the storage service.
#pragma once
#include <cstddef>
#include <cstdio>
#include "driver/sdspi_host.h"
#include "esp_err.h"
inline void sdmmc_card_print_info(FILE *, const sdmmc_card_t *) {}
esp_err_t sdmmc_read_sectors(sdmmc_card_t *card, void *dst, size_t start_sector, size_t sector_count);
esp_err_t sdmmc_write_sectors(sdmmc_card_t *card, const void *src, size_t start_sector, size_t sector_count);
