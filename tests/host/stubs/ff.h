// A stand-in for FatFs' ff.h, for the host tests: the result type the storage service's label call names. FatFs labels
// are off on the host (no CONFIG_FATFS_USE_LABEL), so f_setlabel is never called.
#pragma once
typedef enum { FR_OK = 0, FR_DISK_ERR } FRESULT;
