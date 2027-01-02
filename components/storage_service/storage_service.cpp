#include "storage_service.h"
#include "card_detect.h"
#include "sector_cache.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <sys/stat.h>

#include "board.h"
#include "board_config.h"
#include "driver/gpio.h"
#include "driver/sdspi_host.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "diskio_impl.h"   // both after ff.h, whose types they use
#include "diskio_sdmmc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sdmmc_cmd.h"

namespace storage_service {
namespace {

namespace bc = board_config;

constexpr const char *kTag = "storage";
constexpr const char *kMountPoint = "/sdcard";
constexpr const char *kVolumeLabel = "FOLLOUP";
constexpr size_t kAllocationUnitSize = 16 * 1024;
constexpr int kMaxFiles = 5;
constexpr uint32_t kWorkerStackBytes = 6144;
// Under LVGL's task, the input watcher (5) and the panel's scan task (3): a format waits for them, never they for it.
constexpr UBaseType_t kWorkerPriority = 2;
constexpr UBaseType_t kQueueDepth = 4;

// The folders the earlier firmware makes on a freshly formatted card (FOLLOUP_APP §19), each after its parent.
constexpr const char *kDefaultDirectories[] = {
    "recordings", "todos", "summaries", "files", "trash", "trash/recordings", "trash/todos",
};

struct QueuedRequest {
    Operation operation = Operation::kNone;
};

bool s_initialized = false;
esp_err_t s_mount_result = ESP_ERR_INVALID_STATE;
// The operations and formats now on the card: a count, as one may end while another still runs.
std::atomic<int> s_writes_busy = 0;
// Card detect as Init found it, then as ReconcileCard last read it: a card is mounted only on the change from out to
// in, so one that will not mount is not retried on every poll (card_detect.h). Written by Init at kBoardUp, then only
// by ReconcileCard's one caller, the status task started at kReady.
CardDetect s_card_detect;
// Made by EnsureWorker under s_worker_mutex, which no other lock is taken inside.
QueueHandle_t s_request_queue = nullptr;
TaskHandle_t s_worker_task = nullptr;
std::mutex s_worker_mutex;
std::mutex s_state_mutex;
// Lock order, as the old's: the shared bus, then s_card_mutex, then s_state_mutex.
std::mutex s_card_mutex;
Snapshot s_snapshot = {};
EventHandler s_event_handler = nullptr;
void *s_event_context = nullptr;
sdmmc_card_t *s_card = nullptr;
std::atomic<uint32_t> s_mount_generation = 0;  // each mount and unmount: MountGeneration()
std::atomic<uint64_t> s_card_identity = 0;     // CardIdentity(): set at a mount, 0 at an unmount
uint32_t s_card_holds = 0;  // each time the bus was taken for the card, under the bus: tells CachedReads of another's hold

// The serial number a format gives the card's volume, read from its boot sector. False when it did not read.
bool VolumeSerial(sdmmc_card_t *card, uint32_t *serial)
{
#if CONFIG_FATFS_USE_LABEL
    char drive[8];
    std::snprintf(drive, sizeof drive, "%u:", static_cast<unsigned>(ff_diskio_get_pdrv_card(card)));
    DWORD read = 0;
    const FRESULT result = f_getlabel(drive, nullptr, &read);
    if (result != FR_OK) {
        ESP_LOGW(kTag, "volume serial: FatFs error %d", static_cast<int>(result));
        return false;
    }
    *serial = static_cast<uint32_t>(read);
    return true;
#else
#error "the card's identity needs the volume's serial number: CONFIG_FATFS_USE_LABEL"
#endif
}

// FNV-1a over the CID's fields, the card's size and its volume's serial, never 0, so 0 can mean no card known.
uint64_t IdentityOf(const sdmmc_card_t &card, uint32_t volume_serial)
{
    uint64_t hash = 14695981039346656037ULL;
    const auto mix = [&](uint64_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) {
            hash ^= (value >> (8 * i)) & 0xFF;
            hash *= 1099511628211ULL;
        }
    };
    mix(static_cast<uint64_t>(card.cid.mfg_id), 4);
    mix(static_cast<uint64_t>(card.cid.oem_id), 4);
    for (const char c : card.cid.name) {
        mix(static_cast<uint8_t>(c), 1);
    }
    mix(static_cast<uint64_t>(card.cid.revision), 4);
    mix(static_cast<uint64_t>(card.cid.serial), 4);
    mix(static_cast<uint64_t>(card.cid.date), 4);
    mix(static_cast<uint64_t>(card.csd.capacity), 4);
    mix(static_cast<uint64_t>(card.csd.sector_size), 4);
    mix(volume_serial, 4);
    return hash == 0 ? 1 : hash;
}

class WriteBusyGuard {
public:
    WriteBusyGuard() { s_writes_busy.fetch_add(1, std::memory_order_relaxed); }
    ~WriteBusyGuard() { s_writes_busy.fetch_sub(1, std::memory_order_relaxed); }
    WriteBusyGuard(const WriteBusyGuard &) = delete;
    WriteBusyGuard &operator=(const WriteBusyGuard &) = delete;
};

// The panel waits while the card has the bus, and the card while the panel refreshes (STICKY_HARDWARE_SPECS §1). The
// lock is recursive, so a handler run from LVGL's task, which also sends the frames, never deadlocks on itself.
class BusGuard {
public:
    BusGuard()
    {
        board::LockSharedBus();
        ++s_card_holds;
    }
    ~BusGuard()
    {
        // Deselect, as Seeed's demo leaves it. The write takes effect only while the card's device is mounted: after an
        // unmount sdspi leaves GPIO8 an input, held high by its 10 kΩ pull-up (STICKY_HARDWARE_SPECS §3.3).
        gpio_set_level(bc::kSdD3, 1);
        board::UnlockSharedBus();
    }
    BusGuard(const BusGuard &) = delete;
    BusGuard &operator=(const BusGuard &) = delete;
};

// --- The card: the earlier firmware's SdCard, folded in --------------------------------------------------------------
// VDD_SD is the board's, switched on by board::Init and never off here: the old switched it off at each unmount, which
// the board's bring-up now owns (STICKY_HARDWARE_SPECS §7).

bool CardInserted()
{
    // Low with a card in; board::Init enables the pull-up R45 leaves out (STICKY_HARDWARE_SPECS §3.3).
    return gpio_get_level(bc::kSdDetect) == 0;
}

bool CardMounted()
{
    return s_card != nullptr;
}

esp_err_t CardMount()
{
    if (CardMounted()) {
        return ESP_OK;
    }
    if (!CardInserted()) {
        return ESP_ERR_NOT_FOUND;
    }
    esp_vfs_fat_sdmmc_mount_config_t mount = {};
    mount.format_if_mount_failed = false;  // never format someone's card unasked
    mount.max_files = kMaxFiles;
    mount.allocation_unit_size = kAllocationUnitSize;

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = bc::kSharedSpiHost;
    host.max_freq_khz = SDMMC_FREQ_DEFAULT;  // 20 MHz (STICKY_HARDWARE_SPECS §4.1)
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = static_cast<spi_host_device_t>(bc::kSharedSpiHost);
    slot.gpio_cs = bc::kSdD3;
    // The bus is board::Init's and is never freed: unmount removes only the card's device (STICKY_HARDWARE_SPECS §1.2).
    const esp_err_t err = esp_vfs_fat_sdspi_mount(kMountPoint, &host, &slot, &mount, &s_card);
    if (err != ESP_OK) {
        s_card = nullptr;
        ESP_LOGW(kTag, "mount %s: %s", kMountPoint, esp_err_to_name(err));
        return err;
    }
    s_mount_generation.fetch_add(1);
    uint32_t volume_serial = 0;
    s_card_identity.store(VolumeSerial(s_card, &volume_serial) ? IdentityOf(*s_card, volume_serial) : 0);
    sdmmc_card_print_info(stdout, s_card);
    return ESP_OK;
}

void CardUnmount()
{
    if (!CardMounted()) {
        return;
    }
    esp_vfs_fat_sdcard_unmount(kMountPoint, s_card);
    s_card = nullptr;
    s_card_identity.store(0);
    s_mount_generation.fetch_add(1);
}

esp_err_t CardFormat()
{
    if (!CardMounted()) {
        return ESP_ERR_INVALID_STATE;
    }
    const int64_t started_us = esp_timer_get_time();
    esp_err_t err = esp_vfs_fat_sdcard_format(kMountPoint, s_card);
    ESP_LOGI(kTag, "format: FAT %s in %lld ms", esp_err_to_name(err),
             static_cast<long long>((esp_timer_get_time() - started_us) / 1000));
    if (err != ESP_OK) {
        return err;
    }
    CardUnmount();
    err = CardMount();
    ESP_LOGI(kTag, "format: remount %s", esp_err_to_name(err));
    return err;
}

esp_err_t CardSetVolumeLabel(const char *label)
{
    if (!CardMounted() || label == nullptr || label[0] == '\0') {
        return ESP_ERR_INVALID_ARG;
    }
#if CONFIG_FATFS_USE_LABEL
    const FRESULT result = f_setlabel(label);
    if (result != FR_OK) {
        ESP_LOGW(kTag, "label %s: FatFs error %d", label, static_cast<int>(result));
        return ESP_FAIL;
    }
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

bool CardStats(uint64_t *total_bytes, uint64_t *free_bytes)
{
    *total_bytes = 0;
    *free_bytes = 0;
    if (!CardMounted()) {
        return false;
    }
    if (esp_vfs_fat_info(kMountPoint, total_bytes, free_bytes) != ESP_OK) {
        ESP_LOGW(kTag, "free space of %s unread", kMountPoint);
        return false;
    }
    return *total_bytes > 0;
}

// --- The snapshot and its events -------------------------------------------------------------------------------------

void RefreshSnapshotStorageLocked()
{
    s_snapshot.initialized = s_initialized;
    s_snapshot.inserted = CardInserted();
    s_snapshot.mounted = CardMounted();
}

void SetOperationLocked(Operation operation, OperationPhase phase, esp_err_t error = ESP_OK)
{
    s_snapshot.operation = operation;
    s_snapshot.phase = phase;
    s_snapshot.last_error = error;
}

struct Notice {
    Event event = {};
    EventHandler handler = nullptr;
    void *context = nullptr;
};

Notice CaptureNoticeLocked()
{
    return Notice{Event{s_snapshot}, s_event_handler, s_event_context};
}

void Dispatch(const Notice &notice)
{
    if (notice.handler != nullptr) {
        notice.handler(notice.event, notice.context);
    }
}

// Each folder is made below the mount point, one mkdir each, its parents listed before it. The old walked the whole
// path from "/", making the mount point too; ESP-IDF 6.1's FAT driver answers a mkdir of its volume's root with
// EINVAL, not EEXIST, which failed every format after the card was wiped (FOLLOUP_APP §19, Settings' storage and Format SD).
bool EnsureDefaultDirectories()
{
    for (const char *directory : kDefaultDirectories) {
        const std::string path = std::string(kMountPoint) + "/" + directory;
        if (mkdir(path.c_str(), 0775) != 0 && errno != EEXIST) {
            ESP_LOGW(kTag, "mkdir %s: errno %d", path.c_str(), errno);
            return false;
        }
    }
    return true;
}

esp_err_t MountCardLocked()
{
    if (CardMounted()) {
        s_mount_result = ESP_OK;
        return ESP_OK;
    }
    if (!CardInserted()) {
        s_mount_result = ESP_ERR_NOT_FOUND;
        return s_mount_result;
    }
    s_mount_result = CardMount();
    ESP_LOGI(kTag, "mount %s: %s", kMountPoint, esp_err_to_name(s_mount_result));
    return s_mount_result;
}

void Worker(void *);

// The format worker and its queue start at the first Format SD, not in Init(): Init() runs at kBoardUp, and tasks start
// at kReady or later (APP_ARCHITECTURE §2); most boots never format.
esp_err_t EnsureWorker()
{
    std::lock_guard<std::mutex> lock(s_worker_mutex);
    if (s_request_queue == nullptr) {
        s_request_queue = xQueueCreate(kQueueDepth, sizeof(QueuedRequest));
        ESP_RETURN_ON_FALSE(s_request_queue != nullptr, ESP_ERR_NO_MEM, kTag, "queue");
    }
    if (s_worker_task == nullptr) {
        ESP_RETURN_ON_FALSE(
            // Its stack in PSRAM: it mounts and formats the SD card, never the flash (APP_ARCHITECTURE §11).
            xTaskCreateWithCaps(Worker, "storage", kWorkerStackBytes, nullptr, kWorkerPriority, &s_worker_task,
                                MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS,
            ESP_ERR_NO_MEM, kTag, "worker");
    }
    return ESP_OK;
}

esp_err_t QueueRequest(Operation operation)
{
    ESP_RETURN_ON_ERROR(EnsureWorker(), kTag, "format worker");
    const QueuedRequest request{operation};
    if (xQueueSend(s_request_queue, &request, 0) != pdTRUE) {
        ESP_LOGW(kTag, "queue full: %s", OperationName(operation));
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}

void CompleteOperation(Operation operation, OperationPhase phase, Mode mode, esp_err_t error)
{
    Notice notice;
    {
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        std::lock_guard<std::mutex> state_lock(s_state_mutex);
        s_snapshot.mode = mode;
        RefreshSnapshotStorageLocked();
        SetOperationLocked(operation, phase, error);
        notice = CaptureNoticeLocked();
    }
    Dispatch(notice);
}

void RefreshMountedSnapshotAndNotify(esp_err_t error)
{
    Notice notice;
    {
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        std::lock_guard<std::mutex> state_lock(s_state_mutex);
        RefreshSnapshotStorageLocked();
        if (s_snapshot.mode == Mode::kFormatting) {
            // An operation that ended beside a format: only CompleteOperation ends the format, or the Sticky could
            // power off, sleep or start another in the middle of it (FOLLOUP_APP §19).
            return;
        }
        s_snapshot.mode = CardMounted() ? Mode::kAppMounted : Mode::kError;
        // A status refresh, not an operation's result: a finished format is told once by CompleteOperation, never again
        // on each later read (the old's fix for its format dialog popping on every list).
        SetOperationLocked(Operation::kNone, OperationPhase::kIdle, error);
        notice = CaptureNoticeLocked();
    }
    Dispatch(notice);
}

bool ShouldRetry(esp_err_t err)
{
    if (err == ESP_OK || !CardInserted()) {
        return false;
    }
    return err == ESP_FAIL || err == ESP_ERR_INVALID_STATE || err == ESP_ERR_TIMEOUT;
}

// The old's format: mount, format, label, the default folders, each step with the bus held and the outcome told once.
void HandleFormatRequest()
{
    WriteBusyGuard write_busy;
    esp_err_t err = ESP_OK;
    {
        BusGuard bus;
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        err = MountCardLocked();
    }
    if (err == ESP_OK) {
        BusGuard bus;
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        err = CardFormat();
    }
    if (err == ESP_OK) {
        BusGuard bus;
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        const esp_err_t label = CardSetVolumeLabel(kVolumeLabel);
        if (label == ESP_ERR_NOT_SUPPORTED) {
            ESP_LOGW(kTag, "format: no label, FatFs labels are off");
        } else {
            err = label;
        }
    }
    if (err == ESP_OK) {
        BusGuard bus;
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        if (!EnsureDefaultDirectories()) {
            err = ESP_FAIL;
        }
    }
    if (err == ESP_OK) {
        ESP_LOGI(kTag, "format: done, label %s, folders made", kVolumeLabel);
        CompleteOperation(Operation::kFormatSd, OperationPhase::kSucceeded, Mode::kAppMounted, ESP_OK);
    } else {
        ESP_LOGW(kTag, "format failed: %s", esp_err_to_name(err));
        bool mounted = false;
        {
            std::lock_guard<std::mutex> card_lock(s_card_mutex);
            mounted = CardMounted();
        }
        CompleteOperation(Operation::kFormatSd, OperationPhase::kFailed, mounted ? Mode::kAppMounted : Mode::kError,
                          err);
    }
}

void Worker(void *)
{
    QueuedRequest request = {};
    while (true) {
        if (xQueueReceive(s_request_queue, &request, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (request.operation == Operation::kFormatSd) {
            HandleFormatRequest();
        }
    }
}

// True on the task running a RunWithMountedFilesystem handler, for as long as it runs: the bus and the card's mutex are
// held for it, so the folder calls below may reach FatFS. One per task, so another task's call is refused.
thread_local bool t_in_handler = false;

struct InHandler {
    InHandler() { t_in_handler = true; }
    ~InHandler() { t_in_handler = false; }
};

// --- The disk under FatFs while CachedReads runs a handler ------------------------------------------------------------
// ESP-IDF's own (diskio_sdmmc.c) with a single sector's read taken from the cache first; ESP-IDF's is put back after
// each handler, so every other operation reaches the card as it always has. All of it runs with the card held.
SectorCache *s_cache = nullptr;

bool ReadSectors(uint8_t *out, uint32_t sector, uint32_t count)
{
    return sdmmc_read_sectors(s_card, out, sector, count) == ESP_OK;
}

DSTATUS CachedDiskStatus(BYTE)
{
    return 0;
}

DRESULT CachedDiskRead(BYTE, BYTE *out, uint32_t sector, UINT count)
{
    const bool read = count == 1 ? s_cache->Read({ReadSectors, static_cast<uint32_t>(s_card->csd.capacity)}, sector, out)
                                 : ReadSectors(out, sector, count);
    if (!read) {
        // Nothing kept answers for a card that failed: a file looked for next must reach the card, or one that stopped
        // answering would pass for a card whose files are there and will not read.
        s_cache->Clear();
        return RES_ERROR;
    }
    return RES_OK;
}

// A handler here only reads, but FatFs may still hold a sector to write from an operation before it.
DRESULT CachedDiskWrite(BYTE, const BYTE *data, uint32_t sector, UINT count)
{
    s_cache->Forget(sector, count);
    return sdmmc_write_sectors(s_card, data, sector, count) == ESP_OK ? RES_OK : RES_ERROR;
}

DRESULT CachedDiskControl(BYTE, BYTE command, void *)
{
    return command == CTRL_SYNC ? RES_OK : RES_ERROR;  // each write above has reached the card as it returns
}

class CachedDisk {
public:
    explicit CachedDisk(SectorCache *cache)
    {
        if (cache == nullptr || static_cast<uint32_t>(s_card->csd.sector_size) != SectorCache::kSectorBytes) {
            return;
        }
        static const ff_diskio_impl_t kDisk = {.init = CachedDiskStatus,
                                               .status = CachedDiskStatus,
                                               .read = CachedDiskRead,
                                               .write = CachedDiskWrite,
                                               .ioctl = CachedDiskControl};
        s_cache = cache;
        ff_diskio_register(ff_diskio_get_pdrv_card(s_card), &kDisk);
    }
    ~CachedDisk()
    {
        if (s_cache != nullptr) {
            // Its disk-status check goes back off, as CardMount leaves it.
            ff_diskio_register_sdmmc(ff_diskio_get_pdrv_card(s_card), s_card);
            s_cache = nullptr;
        }
    }
    CachedDisk(const CachedDisk &) = delete;
    CachedDisk &operator=(const CachedDisk &) = delete;
};

esp_err_t RunHandler(MountedFilesystemHandler handler, void *context, SectorCache *cache)
{
    const InHandler in_handler;
    const CachedDisk disk(cache);
    return handler(kMountPoint, context);
}

// FatFS names the volume by its drive number, not the VFS mount point: "<drive>:/<below>".
bool FatPath(const char *below, char *out, size_t size)
{
    const int n = std::snprintf(out, size, "%u:/%s", static_cast<unsigned>(ff_diskio_get_pdrv_card(s_card)), below);
    return n > 0 && static_cast<size_t>(n) < size;
}

esp_err_t FromFat(FRESULT res)
{
    if (res == FR_NO_PATH || res == FR_NO_FILE) {
        return ESP_ERR_NOT_FOUND;
    }
    return res == FR_OK ? ESP_OK : ESP_FAIL;
}

struct ListFolderContext {
    const char *folder = nullptr;
    FolderListing *listing = nullptr;
    char last_name[48] = {};
    bool first_cut = false;  // the first or last name was longer than the 47 characters kept of it
    bool last_cut = false;
};

bool CountEntry(const char *name, const FileStamp &stamp, void *context)
{
    auto *args = static_cast<ListFolderContext *>(context);
    FolderListing &out = *args->listing;
    args->last_cut = strnlen(name, sizeof args->last_name) == sizeof args->last_name;
    if (!args->last_cut) {
        std::memcpy(args->last_name, name, std::strlen(name) + 1);
    }
    if (out.files == 0) {
        args->first_cut = args->last_cut;
        out.sample_size = stamp.size;
        out.sample_date = stamp.date;
        out.sample_time = stamp.time;
        // Cut to fit by length: snprintf's cut is a build error under -Werror=format-truncation.
        const size_t length = strnlen(name, sizeof out.sample_name - 1);
        std::memcpy(out.sample_name, name, length);
        out.sample_name[length] = '\0';
    }
    ++out.files;
    out.sized += stamp.size > 0 ? 1 : 0;
    out.dated += stamp.date != 0 ? 1 : 0;
    return true;
}

// How long one file's stamp takes to read: -1 when it does not.
int64_t TimeStamp(const char *folder, const char *name)
{
    char path[112];
    FileStamp stamp;
    if (std::snprintf(path, sizeof path, "%s/%s", folder, name) >= static_cast<int>(sizeof path)) {
        return -1;
    }
    const int64_t started_us = esp_timer_get_time();
    return StampOnMounted(path, &stamp) == ESP_OK ? esp_timer_get_time() - started_us : -1;
}

esp_err_t ListFolderOnMountedFilesystem(const char *, void *context)
{
    auto *args = static_cast<ListFolderContext *>(context);
    FolderListing &out = *args->listing;
    out = {};
    const int64_t started_us = esp_timer_get_time();
    const esp_err_t err = VisitFolderOnMounted(args->folder, CountEntry, args);
    out.elapsed_us = esp_timer_get_time() - started_us;
    if (err == ESP_OK && out.files > 0) {
        out.first_stamp_us = args->first_cut ? -1 : TimeStamp(args->folder, out.sample_name);
        out.last_stamp_us = args->last_cut ? -1 : TimeStamp(args->folder, args->last_name);
    }
    return err;
}

// RunWithMountedFilesystem, the handler's reads through `cache` when one is given.
esp_err_t RunOnCard(MountedFilesystemHandler handler, void *context, SectorCache *cache)
{
    if (handler == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!s_initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    WriteBusyGuard write_busy;
    esp_err_t err = ESP_OK;
    const int64_t started_us = esp_timer_get_time();
    {
        // The bus is held for the whole operation, so no refresh runs inside it (STICKY_HARDWARE_SPECS §1); taken
        // before s_card_mutex, the order every path here keeps.
        BusGuard bus;
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        if (cache != nullptr) {
            cache->BeginHold(s_card_holds);
        }
        err = MountCardLocked();
        if (err == ESP_OK) {
            err = RunHandler(handler, context, cache);
            if (ShouldRetry(err)) {
                ESP_LOGW(kTag, "operation failed: %s; remounting and trying once more", esp_err_to_name(err));
                CardUnmount();
                if (cache != nullptr) {
                    cache->Clear();
                }
                err = MountCardLocked();
                if (err == ESP_OK) {
                    err = RunHandler(handler, context, cache);
                }
            }
        }
    }
    // How long the card held the bus: a refresh waits this long (FOLLOUP_APP §19, Settings' storage and Format SD).
    const int64_t held_ms = (esp_timer_get_time() - started_us) / 1000;
    if (held_ms >= 100) {
        ESP_LOGI(kTag, "the card held the bus %lld ms", static_cast<long long>(held_ms));
    }
    RefreshMountedSnapshotAndNotify(err);
    return err;
}

}  // namespace

esp_err_t Init()
{
    if (s_initialized) {
        return ESP_OK;  // as the first call: an absent or unmountable card is a card state, not a failed boot
    }
    {
        BusGuard bus;
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        const bool inserted = CardInserted();
        s_card_detect = CardDetect(inserted);
        ESP_LOGI(kTag, "card %s", inserted ? "inserted" : "not inserted");
        // The card stays mounted from here on: the panel starts cleanly only with the card already in SPI mode
        // (STICKY_HARDWARE_SPECS §7).
        s_mount_result = MountCardLocked();
    }
    Notice notice;
    {
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        std::lock_guard<std::mutex> state_lock(s_state_mutex);
        s_initialized = true;
        s_snapshot.mode = CardMounted() ? Mode::kAppMounted : Mode::kError;
        SetOperationLocked(Operation::kNone, OperationPhase::kIdle, s_mount_result);
        RefreshSnapshotStorageLocked();
        notice = CaptureNoticeLocked();
    }
    Dispatch(notice);
    // No card is a state the screens show, not a failed boot; a card that will not mount is logged and shown the same
    // way.
    return ESP_OK;
}

void SetEventHandler(EventHandler handler, void *context)
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    s_event_handler = handler;
    s_event_context = context;
}

bool IsMounted()
{
    std::lock_guard<std::mutex> card_lock(s_card_mutex);
    return CardMounted();
}

bool IsCardInserted()
{
    return CardInserted();
}

bool IsWriteBusy()
{
    return s_writes_busy.load(std::memory_order_relaxed) > 0;
}

Snapshot GetSnapshot()
{
    std::lock_guard<std::mutex> lock(s_state_mutex);
    return s_snapshot;
}

bool GetStorageStats(StorageStats *stats)
{
    if (stats == nullptr) {
        return false;
    }
    *stats = {};
    BusGuard bus;
    std::lock_guard<std::mutex> card_lock(s_card_mutex);
    if (!CardInserted() || !CardMounted()) {
        return false;
    }
    uint64_t total = 0;
    uint64_t free = 0;
    if (!CardStats(&total, &free) || total == 0) {
        return false;
    }
    const uint64_t clamped_free = std::min(total, free);
    stats->available = true;
    stats->total_bytes = total;
    stats->free_bytes = clamped_free;
    stats->used_percent = static_cast<int>(((total - clamped_free) * 100ULL) / total);
    return true;
}

esp_err_t RunWithMountedFilesystem(MountedFilesystemHandler handler, void *context)
{
    return RunOnCard(handler, context, nullptr);
}

CachedReads::CachedReads() : cache_(SectorCache::Make())
{
    if (cache_ == nullptr) {
        ESP_LOGW(kTag, "no memory to keep the card's sectors: each file is found on the card");
    }
}

CachedReads::~CachedReads() = default;

esp_err_t CachedReads::Run(MountedFilesystemHandler handler, void *context)
{
    return RunOnCard(handler, context, cache_.get());
}

esp_err_t RecoverAfterLightSleep()
{
    if (!s_initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    if (!CardInserted()) {
        RefreshMountedSnapshotAndNotify(ESP_ERR_NOT_FOUND);
        return ESP_OK;
    }
    esp_err_t err = ESP_OK;
    {
        BusGuard bus;
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        CardUnmount();
        err = MountCardLocked();
    }
    RefreshMountedSnapshotAndNotify(err);
    return err;
}

bool ReconcileCard()
{
    if (!s_initialized) {
        return false;
    }
    if (GetSnapshot().mode == Mode::kFormatting) {
        s_card_detect.Note(CardInserted());
        return false;
    }
    bool mounted = false;
    {
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        mounted = CardMounted();
    }
    const CardAction action = s_card_detect.Read(CardInserted(), mounted);
    if (action == CardAction::kNone) {
        return false;
    }
    esp_err_t err = ESP_OK;
    {
        BusGuard bus;
        std::lock_guard<std::mutex> card_lock(s_card_mutex);
        if (action == CardAction::kMount) {
            err = MountCardLocked();
            ESP_LOGI(kTag, "card inserted: mount %s", esp_err_to_name(err));
        } else {
            // The card is gone: its device leaves the bus and /sdcard is unregistered, so no read waits on a dead card.
            CardUnmount();
            s_mount_result = ESP_ERR_NOT_FOUND;
            err = ESP_ERR_NOT_FOUND;
            ESP_LOGI(kTag, "card removed: unmounted");
        }
    }
    RefreshMountedSnapshotAndNotify(err);
    return true;
}

esp_err_t RequestFormatSdCard()
{
    Notice notice;
    {
        std::lock_guard<std::mutex> lock(s_state_mutex);
        if (s_snapshot.mode != Mode::kAppMounted) {
            ESP_LOGW(kTag, "format refused while %s", ModeName(s_snapshot.mode));
            return ESP_ERR_INVALID_STATE;
        }
        s_snapshot.mode = Mode::kFormatting;
        SetOperationLocked(Operation::kFormatSd, OperationPhase::kStarted, ESP_OK);
        notice = CaptureNoticeLocked();
    }
    Dispatch(notice);
    const esp_err_t err = QueueRequest(Operation::kFormatSd);
    if (err != ESP_OK) {
        Notice failure;
        {
            std::lock_guard<std::mutex> lock(s_state_mutex);
            s_snapshot.mode = Mode::kAppMounted;
            SetOperationLocked(Operation::kFormatSd, OperationPhase::kFailed, err);
            failure = CaptureNoticeLocked();
        }
        Dispatch(failure);
    }
    return err;
}

const char *MountPoint()
{
    return kMountPoint;
}

uint64_t CardIdentity()
{
    return s_card_identity.load();
}

esp_err_t VisitFolderOnMounted(const char *folder, FolderVisitor visitor, void *context)
{
    char path[64];
    if (!t_in_handler || s_card == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    if (folder == nullptr || visitor == nullptr || !FatPath(folder, path, sizeof path)) {
        return ESP_ERR_INVALID_ARG;
    }
    // On the heap: FILINFO holds a whole long name, too much for a caller's stack.
    const std::unique_ptr<FF_DIR> dir(new (std::nothrow) FF_DIR());
    const std::unique_ptr<FILINFO> info(new (std::nothrow) FILINFO());
    if (dir == nullptr || info == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    FRESULT res = f_opendir(dir.get(), path);
    if (res != FR_OK) {
        return FromFat(res);
    }
    while ((res = f_readdir(dir.get(), info.get())) == FR_OK && info->fname[0] != '\0') {
        if ((info->fattrib & AM_DIR) != 0) {
            continue;
        }
        const FileStamp stamp = {.size = static_cast<uint32_t>(info->fsize), .date = info->fdate, .time = info->ftime};
        if (!visitor(info->fname, stamp, context)) {
            break;
        }
    }
    f_closedir(dir.get());
    return FromFat(res);
}

esp_err_t StampOnMounted(const char *path, FileStamp *stamp)
{
    char fat_path[96];
    if (!t_in_handler || s_card == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    if (path == nullptr || stamp == nullptr || !FatPath(path, fat_path, sizeof fat_path)) {
        return ESP_ERR_INVALID_ARG;
    }
    const std::unique_ptr<FILINFO> info(new (std::nothrow) FILINFO());
    if (info == nullptr) {
        return ESP_ERR_NO_MEM;
    }
    const FRESULT res = f_stat(fat_path, info.get());
    if (res == FR_OK) {
        *stamp = {.size = static_cast<uint32_t>(info->fsize), .date = info->fdate, .time = info->ftime};
    }
    return FromFat(res);
}

int64_t StampSeconds(const FileStamp &stamp)
{
    if (stamp.date == 0) {
        return 0;
    }
    // As ESP-IDF's FAT driver fills st_mtime: FAT keeps local time and not whether it was summer time, so mktime
    // works that out.
    std::tm local = {};
    local.tm_year = (stamp.date >> 9) + 80;
    local.tm_mon = ((stamp.date >> 5) & 0x0F) - 1;
    local.tm_mday = stamp.date & 0x1F;
    local.tm_hour = stamp.time >> 11;
    local.tm_min = (stamp.time >> 5) & 0x3F;
    local.tm_sec = (stamp.time & 0x1F) * 2;
    local.tm_isdst = -1;
    return static_cast<int64_t>(std::mktime(&local));
}

esp_err_t ListFolder(const char *folder, FolderListing *listing)
{
    if (folder == nullptr || listing == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    ListFolderContext context = {.folder = folder, .listing = listing};
    return RunWithMountedFilesystem(ListFolderOnMountedFilesystem, &context);
}

uint32_t MountGeneration()
{
    return s_mount_generation.load();
}

const char *ModeName(Mode mode)
{
    switch (mode) {
    case Mode::kAppMounted:
        return "app_mounted";
    case Mode::kFormatting:
        return "formatting";
    case Mode::kError:
        return "error";
    }
    return "unknown";
}

const char *OperationName(Operation operation)
{
    switch (operation) {
    case Operation::kNone:
        return "none";
    case Operation::kFormatSd:
        return "format_sd";
    }
    return "unknown";
}

const char *OperationPhaseName(OperationPhase phase)
{
    switch (phase) {
    case OperationPhase::kIdle:
        return "idle";
    case OperationPhase::kStarted:
        return "started";
    case OperationPhase::kSucceeded:
        return "succeeded";
    case OperationPhase::kFailed:
        return "failed";
    }
    return "unknown";
}

}  // namespace storage_service
