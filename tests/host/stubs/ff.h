// A stand-in for FatFs' ff.h, for the host tests: the folder and file calls the storage service's listing and stamps
// make, and the volume's label and serial number, all of which a test that compiles it defines. FatFs labels are on,
// as sdkconfig.defaults sets them.
#pragma once
#include <cstdint>
#define CONFIG_FATFS_USE_LABEL 1
typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef char TCHAR;
typedef enum { FR_OK = 0, FR_DISK_ERR, FR_NO_FILE = 4, FR_NO_PATH = 5 } FRESULT;
#define AM_DIR 0x10
typedef struct {
    int position;  // the test's own cursor; FatFs' FF_DIR is opaque to its callers
} FF_DIR;
typedef struct {
    uint64_t fsize;
    WORD fdate;
    WORD ftime;
    BYTE fattrib;
    TCHAR fname[256];
} FILINFO;
FRESULT f_opendir(FF_DIR *dp, const TCHAR *path);
FRESULT f_readdir(FF_DIR *dp, FILINFO *fno);
FRESULT f_closedir(FF_DIR *dp);
FRESULT f_stat(const TCHAR *path, FILINFO *fno);
FRESULT f_getlabel(const TCHAR *path, TCHAR *label, DWORD *vsn);
FRESULT f_setlabel(const TCHAR *label);
