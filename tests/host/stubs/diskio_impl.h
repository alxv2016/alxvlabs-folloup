// A stand-in for ESP-IDF's diskio_impl.h and FatFs' diskio.h, for the host tests: the disk calls FatFs makes of a drive,
// and their registration, which a test that compiles the storage service defines.
#pragma once
#include "ff.h"
typedef unsigned int UINT;
typedef BYTE DSTATUS;
typedef enum { RES_OK = 0, RES_ERROR } DRESULT;
#define CTRL_SYNC 0
typedef struct {
    DSTATUS (*init)(unsigned char pdrv);
    DSTATUS (*status)(unsigned char pdrv);
    DRESULT (*read)(unsigned char pdrv, unsigned char *buff, uint32_t sector, UINT count);
    DRESULT (*write)(unsigned char pdrv, const unsigned char *buff, uint32_t sector, UINT count);
    DRESULT (*ioctl)(unsigned char pdrv, unsigned char cmd, void *buff);
} ff_diskio_impl_t;
void ff_diskio_register(BYTE pdrv, const ff_diskio_impl_t *discio_impl);
