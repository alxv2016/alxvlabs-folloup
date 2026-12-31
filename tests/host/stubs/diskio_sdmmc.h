// A stand-in for ESP-IDF's diskio_sdmmc.h, for the host tests: the drive number FatFs gave a mounted card, and the card
// put under that drive as ESP-IDF's mount does, which a test that compiles the storage service defines.
#pragma once
#include "ff.h"
#include "sdmmc_cmd.h"
BYTE ff_diskio_get_pdrv_card(const sdmmc_card_t *card);
void ff_diskio_register_sdmmc(unsigned char pdrv, sdmmc_card_t *card);
