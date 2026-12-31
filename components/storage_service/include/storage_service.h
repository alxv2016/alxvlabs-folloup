// The MicroSD card as FolloUp uses it: mounted once at boot, before the panel, and kept mounted
// (STICKY_HARDWARE_SPECS §7), every operation on it run with the shared SPI bus held, and Format SD on a worker task of
// its own. Ported from the earlier firmware's storage_service with its logic kept (FOLLOUP_UI_PORT §19); the card's
// layout is the old's, so a card it wrote reads as it is.
//
// Threads: Init() from one task at boot; the rest from any task but an interrupt. RunWithMountedFilesystem holds the
// shared bus for the whole handler, so a handler is short — never a refresh's length — and never takes the LVGL lock.

#pragma once

#include <cstdint>

#include "esp_err.h"

namespace storage_service {

enum class Mode : uint8_t {
    kAppMounted,
    kFormatting,
    kError,
};

enum class Operation : uint8_t {
    kNone,
    kFormatSd,
};

enum class OperationPhase : uint8_t {
    kIdle,
    kStarted,
    kSucceeded,
    kFailed,
};

struct Snapshot {
    bool initialized = false;
    bool inserted = false;
    bool mounted = false;
    Mode mode = Mode::kAppMounted;
    Operation operation = Operation::kNone;
    OperationPhase phase = OperationPhase::kIdle;
    esp_err_t last_error = ESP_OK;
};

struct Event {
    Snapshot snapshot = {};
};

struct StorageStats {
    bool available = false;
    uint64_t total_bytes = 0;
    uint64_t free_bytes = 0;
    int used_percent = 0;
};

// Runs on the task that changed the state — the caller's, or the format worker's — never under the LVGL lock: a handler
// that draws takes lvgl_display::Lock() itself.
using EventHandler = void (*)(const Event &event, void *context);
using MountedFilesystemHandler = esp_err_t (*)(const char *mount_point, void *context);

// Mounts a card that is in and keeps it mounted; starts no task — the format worker starts at the first
// RequestFormatSdCard. No card, or one that will not mount, is not an error: ESP_OK, on this call and any later one,
// and the snapshot says what the card is. Call at kBoardUp, before the panel (STICKY_HARDWARE_SPECS §7).
esp_err_t Init();
void SetEventHandler(EventHandler handler, void *context);
// Waits for a running scan or format to let the card go (it takes the card's mutex); GetSnapshot().mounted is the
// read that never waits.
bool IsMounted();
bool IsCardInserted();
bool IsWriteBusy();
Snapshot GetSnapshot();
bool GetStorageStats(StorageStats *stats);
// Mounts the card if it is not, then runs `handler` with the shared bus held; a failure with the card still in is
// retried once after a remount, as the old did.
esp_err_t RunWithMountedFilesystem(MountedFilesystemHandler handler, void *context);
// The SDSPI card and the shared bus lose their state across light sleep: unmounts and mounts again (slice 6 calls it).
esp_err_t RecoverAfterLightSleep();
// Matches the mount to card detect: tries once to mount a card put in after boot, unmounts one taken out. True when
// it acted, false when nothing came or went or a format is running; a card whose mount failed is tried again only
// once it is taken out and put back. Cheap when nothing changed (one GPIO read); the caller polls it. New to the
// port: the old noticed a card only at boot (FOLLOUP_UI_PORT §19, the person's yes of 2026-12-21).
bool ReconcileCard();

// Queues Format SD on the worker, which the first call starts; its start and outcome come as events.
// ESP_ERR_INVALID_STATE unless the card is mounted and idle.
esp_err_t RequestFormatSdCard();
const char *MountPoint();
// Counts every mount and unmount of the card, from any task: a reading of the card taken under one count is of the
// card mounted then. The archive's index is served only under the count it was read under (APP_ARCHITECTURE §12). A
// card swapped within one ReconcileCard poll keeps its mount, and so its count, until a read fails and remounts.
uint32_t MountGeneration();
// The mounted card's identity, from its CID register (maker, product name, revision, serial number and date) and its
// size: 0 with no card mounted. The same card reads the same after any mount, a format included; another card reads
// differently. Read under no lock, so it may be called from a handler RunWithMountedFilesystem runs. The archive keys
// its cache in the flash by it (APP_ARCHITECTURE §12).
uint64_t CardIdentity();

// One FatFS pass over a folder below the mount point, reading each file's name, size and modified time from the
// folder's own entries and opening no file. It times what a quick check of the archive's index against the card would
// cost. Kept for the bench's `index scan` (APP_ARCHITECTURE §12); nothing on the card changes.
struct FolderListing {
    int files = 0;               // entries that are files; folders are skipped
    int sized = 0;               // files whose entry gives a size above 0
    int dated = 0;               // files whose entry gives a modified date (FAT's packed date is not 0)
    int64_t elapsed_us = 0;      // from f_opendir to f_closedir, with the bus already held
    uint32_t sample_size = 0;    // the first file's size, in bytes
    uint16_t sample_date = 0;    // the first file's FAT date: year since 1980 << 9 | month << 5 | day
    uint16_t sample_time = 0;    // and FAT time: hour << 11 | minute << 5 | second / 2
    char sample_name[48] = {};   // and name, cut to fit
};
// ESP_ERR_NOT_FOUND when the folder is missing or no card is in, ESP_FAIL when FatFS fails mid-pass. It runs through
// RunWithMountedFilesystem, so a failed pass is tried once more after a remount, which moves MountGeneration() and so
// sets the archive's index aside.
esp_err_t ListFolder(const char *folder, FolderListing *listing);
const char *ModeName(Mode mode);
const char *OperationName(Operation operation);
const char *OperationPhaseName(OperationPhase phase);

}  // namespace storage_service
