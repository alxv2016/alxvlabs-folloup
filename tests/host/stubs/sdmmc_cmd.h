// A stand-in for ESP-IDF's sdmmc_cmd.h, for the host tests: the card's details, printed after a mount, print nothing.
#pragma once
#include <cstdio>
#include "driver/sdspi_host.h"
inline void sdmmc_card_print_info(FILE *, const sdmmc_card_t *) {}
