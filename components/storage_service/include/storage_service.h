// The MicroSD card as FolloUp uses it: mounted once at boot, before the panel, and kept mounted
// (STICKY_HARDWARE_SPECS §7), every operation on it run with the shared SPI bus held, and Format SD on a worker task of
// its own. Ported from the earlier firmware's storage_service with its logic kept (FOLLOUP_UI_PORT §19); the card's
// layout is the old's, so a card it wrote reads as it is.
//
// Threads: Init() from one task at boot; the rest from any task but an interrupt. RunWithMountedFilesystem holds the
// shared bus for the whole handler, so a handler is short — never a refresh's length — and never takes the LVGL lock.

#pragma once

#include <cstdint>
#include <memory>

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
// True while any RunWithMountedFilesystem, or a format its worker has begun, is on the card or waits for it. A format
// still queued shows only in the snapshot's mode.
bool IsWriteBusy();
// Its mode is kFormatting from RequestFormatSdCard to the format's own outcome, whatever other operation ends
// meanwhile; such an operation's end sends no event.
Snapshot GetSnapshot();
bool GetStorageStats(StorageStats *stats);
// Mounts the card if it is not, then runs `handler` with the shared bus held; a failure with the card still in is
// retried once after a remount, as the old did.
esp_err_t RunWithMountedFilesystem(MountedFilesystemHandler handler, void *context);

class SectorCache;
// Runs handlers that between them read every file of a folder, for Scan files (APP_ARCHITECTURE §12). The card's sectors
// they read stay in PSRAM from one Run to the next, so a file found by name does not read its folder again. Run is
// RunWithMountedFilesystem in all else, and other operations may run between two of its calls: what is kept is then
// dropped, as the card may have changed. It holds 512 KB of PSRAM and 4 KB of internal RAM until destroyed; with no
// memory for them, Run reads the card each time. One task at a time.
class CachedReads {
public:
    CachedReads();
    ~CachedReads();
    CachedReads(const CachedReads &) = delete;
    CachedReads &operator=(const CachedReads &) = delete;
    esp_err_t Run(MountedFilesystemHandler handler, void *context);

private:
    std::unique_ptr<SectorCache> cache_;
};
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
// The mounted card's identity, from its CID register (maker, product name, revision, serial number and date), its size
// and its FAT volume's serial number: 0 with no card mounted, or when the serial did not read. The same card reads the
// same after any mount; another card reads differently, and so does a card formatted since, here or on a computer: a
// format makes the serial from its date and time. Read under no lock, so it may be called from a handler
// RunWithMountedFilesystem runs. The archive keys its cache in the flash by it (APP_ARCHITECTURE §12).
uint64_t CardIdentity();

// A file as its folder's entry gives it, with no file opened: its size, and FAT's packed modified date and time, set
// on each write in 2 s steps of local time, so two stamps are compared as they are. Two stamps that
// differ say the file changed; equal stamps miss a write of the same size within one 2 s step, or one made while the
// clock read the same. Kept so a check of the card can tell which files changed since they were last read.
struct FileStamp {
    uint32_t size = 0;
    // Year since 1980 << 9 | month << 5 | day. FatFS dates a write from the system clock, which dates it in 1980
    // before the clock is set; 0 means the entry holds no date at all, as another writer may leave.
    uint16_t date = 0;
    uint16_t time = 0;  // hour << 11 | minute << 5 | second / 2
    bool operator==(const FileStamp &) const = default;
};

// The stamp's date and time as Unix seconds, in the zone set now: what stat gives as the file's st_mtime, with no read
// of the card. 0 for a stamp with no date.
int64_t StampSeconds(const FileStamp &stamp);

// Called for each file of a folder, its name without the folder; folders are skipped. False stops the listing.
using FolderVisitor = bool (*)(const char *name, const FileStamp &stamp, void *context);

// The next two run only inside a handler RunWithMountedFilesystem runs, on that handler's task, the bus and card
// already held: anywhere else they answer ESP_ERR_INVALID_STATE and read nothing. `folder` and `path` are below the
// mount point ("recordings", "recordings/rec_1_2.json"). ESP_ERR_NOT_FOUND when the folder or file is missing,
// ESP_FAIL when FatFS fails, which the handler may return for RunWithMountedFilesystem's one retry; ESP_ERR_INVALID_ARG
// for a null argument or a path too long, ESP_ERR_NO_MEM when FatFS's entry could not be allocated.
esp_err_t VisitFolderOnMounted(const char *folder, FolderVisitor visitor, void *context);
esp_err_t StampOnMounted(const char *path, FileStamp *stamp);

// One FatFS pass over a folder below the mount point, reading each file's name, size and modified time from the
// folder's own entries and opening no file, then the first and the last file found again by name. It times what a
// quick check of the archive's index against the card would cost, and what finding one file costs at either end of
// the folder. Kept for the bench's `index scan` (APP_ARCHITECTURE §12); nothing on the card changes.
struct FolderListing {
    int files = 0;               // entries that are files; folders are skipped
    int sized = 0;               // files whose entry gives a size above 0
    int dated = 0;               // files whose entry holds a date (FAT's packed date is not 0; 1980 counts)
    int64_t elapsed_us = 0;      // the whole listing, with the bus already held
    uint32_t sample_size = 0;    // the first file's size, in bytes
    uint16_t sample_date = 0;    // the first file's FAT date: year since 1980 << 9 | month << 5 | day
    uint16_t sample_time = 0;    // and FAT time: hour << 11 | minute << 5 | second / 2
    char sample_name[48] = {};   // and name, cut to fit
    // One file found by name, as opening it would: FatFS searches the folder from its start, so the first file is
    // found at once and the last after the whole folder. -1 when the stamp did not read, or the name was longer than
    // the 47 characters kept of it.
    int64_t first_stamp_us = -1;
    int64_t last_stamp_us = -1;
};
// ESP_ERR_NOT_FOUND when the folder is missing or no card is in, ESP_FAIL when FatFS fails mid-pass. It runs through
// RunWithMountedFilesystem, so a failed pass is tried once more after a remount, which moves MountGeneration() and so
// has the archive check the card.
esp_err_t ListFolder(const char *folder, FolderListing *listing);
const char *ModeName(Mode mode);
const char *OperationName(Operation operation);
const char *OperationPhaseName(OperationPhase phase);

}  // namespace storage_service
