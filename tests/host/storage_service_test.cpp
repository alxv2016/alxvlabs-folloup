// Host test of the storage service (components/storage_service/storage_service.cpp) on the computer, with no board:
// card detect (GPIO11, low with a card in), the FAT mount and the shared bus's lock are fakes the test sets, and the
// service's own code decides when to mount, unmount, retry and tell (FOLLOUP_UI_PORT §19). It checks Init with a card
// and without one, the card-detect poll (a card in at boot, taken out and put back is mounted again; one that will not
// mount is tried once on arrival, not on every poll), RunWithMountedFilesystem's one retry after a remount when a
// handler fails with ESP_FAIL and the card is still in, GetStorageStats with and without a mount, and that every bus
// lock is released. Format SD on its worker, run inline: the default folders made below the mount point and never the
// mount point itself, which ESP-IDF 6.1's FAT driver refuses with EINVAL, and a folder refused failing the format; and
// a format read as running, and the card as busy, until its own outcome, whatever operation ends beside it.
// ListFolder's one pass over a folder's entries on FatFS's fake, with the first and last file found again by name, and
// the folder calls a handler makes — each file's entry visited, one file's stamp — refused outside the handler and from
// any task but its own. CachedReads: a row of handlers reading a folder's sectors once, ESP-IDF's own disk back under
// FatFs after each, and nothing kept answering for a card another operation had, a remount or a write. Init runs once a
// process, so each boot is a scenario in a child process of its own.
// host-sources: components/storage_service/storage_service.cpp components/storage_service/sector_cache.cpp
// Build and run: bash tests/host/run.sh storage_service

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include "board.h"
#include "board_config.h"
#include "diskio_impl.h"
#include "diskio_sdmmc.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_vfs_fat.h"
#include "ff.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "storage_service.h"

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

// --- The fakes ------------------------------------------------------------------------------------------------------

bool s_card_in = false;    // card detect: GPIO11 reads low
bool s_mount_works = true;  // esp_vfs_fat_sdspi_mount succeeds
int s_mounts = 0;           // mount attempts
int s_unmounts = 0;
int s_bus_depth = 0;        // the shared bus's lock, held while above 0
int s_bus_locks = 0;
void (*s_on_bus_free)() = nullptr;  // runs each time the bus is let go, as another task waiting for it would
int s_deselects = 0;        // GPIO8, the card's chip select, driven high
uint64_t s_total_bytes = 1000;
uint64_t s_free_bytes = 250;
sdmmc_card_t s_card = {.cid = {.mfg_id = 3, .oem_id = 0x5344, .name = "SN32G", .revision = 0x80, .serial = 12345,
                                .date = 0x16a},
                        .csd = {.capacity = 62333952, .sector_size = 512}};
int s_events = 0;
storage_service::Snapshot s_last_event = {};

void OnEvent(const storage_service::Event &event, void *)
{
    ++s_events;
    s_last_event = event.snapshot;
}

// A handler that fails `fail_times` times with `fail_with`, then succeeds; it notes the mount point and the bus.
struct Handler {
    int calls = 0;
    int fail_times = 0;
    esp_err_t fail_with = ESP_FAIL;
    bool bus_held = true;  // and the card read as busy
    std::string mount_point;
};

esp_err_t RunHandler(const char *mount_point, void *context)
{
    auto *handler = static_cast<Handler *>(context);
    ++handler->calls;
    handler->mount_point = mount_point;
    handler->bus_held = handler->bus_held && s_bus_depth > 0 && storage_service::IsWriteBusy();
    return handler->calls <= handler->fail_times ? handler->fail_with : ESP_OK;
}

}  // namespace

int gpio_get_level(gpio_num_t gpio_num)
{
    return gpio_num == board_config::kSdDetect && s_card_in ? 0 : 1;
}

esp_err_t gpio_set_level(gpio_num_t gpio_num, uint32_t level)
{
    if (gpio_num == board_config::kSdD3 && level == 1) {
        ++s_deselects;
    }
    return ESP_OK;
}

namespace board {
void LockSharedBus()
{
    ++s_bus_depth;
    ++s_bus_locks;
}
void UnlockSharedBus()
{
    --s_bus_depth;
    if (s_bus_depth == 0 && s_on_bus_free != nullptr) {
        void (*const run)() = s_on_bus_free;
        s_on_bus_free = nullptr;  // what it runs takes the bus and lets it go too
        run();
        s_on_bus_free = run;
    }
}
}  // namespace board

esp_err_t esp_vfs_fat_sdspi_mount(const char *, const sdmmc_host_t *host, const sdspi_device_config_t *slot,
                                  const esp_vfs_fat_sdmmc_mount_config_t *mount, sdmmc_card_t **out_card)
{
    ++s_mounts;
    // The card is mounted on the shared bus's host, by its own chip select, and never formatted unasked.
    Check(host->slot == board_config::kSharedSpiHost && slot->gpio_cs == board_config::kSdD3,
          "the card mounts on the shared host by GPIO8");
    Check(!mount->format_if_mount_failed, "a mount never formats the card");
    Check(s_bus_depth > 0, "the mount runs with the shared bus held");
    if (!s_mount_works) {
        return ESP_FAIL;
    }
    *out_card = &s_card;
    return ESP_OK;
}

esp_err_t esp_vfs_fat_sdcard_unmount(const char *, sdmmc_card_t *)
{
    ++s_unmounts;
    return ESP_OK;
}

namespace {
DWORD s_volume_serial = 0x1A2B3C4D;  // the volume's serial number, which each format makes anew
bool s_serial_reads = true;
std::string s_label;                 // the label the last f_setlabel gave
}  // namespace

esp_err_t esp_vfs_fat_sdcard_format(const char *, sdmmc_card_t *)
{
    ++s_volume_serial;
    return ESP_OK;
}

FRESULT f_getlabel(const TCHAR *path, TCHAR *label, DWORD *vsn)
{
    Check(std::strcmp(path, "1:") == 0 && label == nullptr, "the serial is read from the card's own drive");
    Check(s_bus_depth > 0, "the serial is read with the bus held");
    if (!s_serial_reads) {
        return FR_DISK_ERR;
    }
    *vsn = s_volume_serial;
    return FR_OK;
}

FRESULT f_setlabel(const TCHAR *label)
{
    s_label = label;
    return FR_OK;
}

esp_err_t esp_vfs_fat_info(const char *, uint64_t *out_total_bytes, uint64_t *out_free_bytes)
{
    *out_total_bytes = s_total_bytes;
    *out_free_bytes = s_free_bytes;
    return ESP_OK;
}

namespace {
// The card's folders as FatFs reads them: a folder's path, as "<drive>:/<name>", and its entries in order.
struct FakeEntry {
    const char *name;
    uint64_t size;
    WORD date;
    WORD time;
    BYTE attrib;
};
std::string s_listed_path;                // the path the last f_opendir or f_stat was given
std::string s_opened_path;                // the path the last f_opendir was given
std::vector<FakeEntry> s_entries;         // what the folder holds
bool s_folder_exists = true;
int s_readdir_fails_at = -1;              // f_readdir answers FR_DISK_ERR at this entry; -1 for never
bool s_listed_with_bus = true;            // every folder call ran with the bus held
int s_open_dirs = 0;                      // opened and not yet closed
}  // namespace

BYTE ff_diskio_get_pdrv_card(const sdmmc_card_t *card)
{
    return card == &s_card ? 1 : 0xFF;  // the card on drive 1, so a path that assumed drive 0 shows
}

namespace {
// The disk under FatFs' drive 1: ESP-IDF's own until another is registered, and the card's sectors below both.
ff_diskio_impl_t s_disk = {};
bool s_own_disk = true;
int s_card_reads = 0;            // each read of the card, of any number of sectors
bool s_card_dead = false;        // the card is in and answers no read
uint8_t s_card_version = 0;      // written into every sector read, so what was kept of an older card shows
constexpr uint32_t kSector = 512;
}  // namespace

void ff_diskio_register(BYTE pdrv, const ff_diskio_impl_t *impl)
{
    Check(pdrv == 1 && s_bus_depth > 0, "the disk is changed on the card's own drive, with the bus held");
    s_disk = *impl;
    s_own_disk = false;
}

void ff_diskio_register_sdmmc(unsigned char pdrv, sdmmc_card_t *card)
{
    Check(pdrv == 1 && card == &s_card && s_bus_depth > 0, "ESP-IDF's disk goes back on the card's own drive");
    s_own_disk = true;
}

esp_err_t sdmmc_read_sectors(sdmmc_card_t *, void *dst, size_t start_sector, size_t sector_count)
{
    ++s_card_reads;
    if (s_card_dead) {
        return ESP_FAIL;
    }
    auto *out = static_cast<uint8_t *>(dst);
    for (size_t i = 0; i < sector_count; ++i) {
        std::memset(out + i * kSector, static_cast<int>((start_sector + i) & 0xFF), kSector);
        out[i * kSector] = s_card_version;
    }
    return ESP_OK;
}

esp_err_t sdmmc_write_sectors(sdmmc_card_t *, const void *, size_t, size_t)
{
    ++s_card_version;
    return ESP_OK;
}

FRESULT f_opendir(FF_DIR *dp, const TCHAR *path)
{
    s_listed_path = path;
    s_opened_path = path;
    s_listed_with_bus = s_listed_with_bus && s_bus_depth > 0;
    if (!s_folder_exists) {
        return FR_NO_PATH;
    }
    dp->position = 0;
    ++s_open_dirs;
    return FR_OK;
}

FRESULT f_readdir(FF_DIR *dp, FILINFO *fno)
{
    s_listed_with_bus = s_listed_with_bus && s_bus_depth > 0;
    if (dp->position == s_readdir_fails_at) {
        return FR_DISK_ERR;
    }
    if (dp->position >= static_cast<int>(s_entries.size())) {
        fno->fname[0] = '\0';  // the end of the folder
        return FR_OK;
    }
    const FakeEntry &entry = s_entries[dp->position++];
    std::snprintf(fno->fname, sizeof fno->fname, "%s", entry.name);
    fno->fsize = entry.size;
    fno->fdate = entry.date;
    fno->ftime = entry.time;
    fno->fattrib = entry.attrib;
    return FR_OK;
}

FRESULT f_closedir(FF_DIR *)
{
    --s_open_dirs;
    return FR_OK;
}

// A file's entry, found by its name after the path's last "/" among the folder's entries.
FRESULT f_stat(const TCHAR *path, FILINFO *fno)
{
    s_listed_path = path;
    s_listed_with_bus = s_listed_with_bus && s_bus_depth > 0;
    const char *slash = std::strrchr(path, '/');
    const char *name = slash != nullptr ? slash + 1 : path;
    for (const FakeEntry &entry : s_entries) {
        if (std::strcmp(entry.name, name) == 0) {
            std::snprintf(fno->fname, sizeof fno->fname, "%s", entry.name);
            fno->fsize = entry.size;
            fno->fdate = entry.date;
            fno->ftime = entry.time;
            fno->fattrib = entry.attrib;
            return FR_OK;
        }
    }
    return FR_NO_FILE;
}

namespace {
std::vector<std::string> s_made;  // the folders mkdir made, in order
int s_mkdir_fails = 0;            // the errno a folder's mkdir answers; 0 for none
}  // namespace

// mkdir as ESP-IDF 6.1's FAT driver answers it: EINVAL for the volume's root, /sdcard, and s_mkdir_fails for any
// other path (FOLLOUP_UI_PORT §19, the first V1.0 walk of Format SD).
extern "C" int mkdir(const char *path, mode_t)
{
    if (std::strcmp(path, "/sdcard") == 0) {
        errno = EINVAL;
        return -1;
    }
    s_made.push_back(path);
    if (s_mkdir_fails != 0) {
        errno = s_mkdir_fails;
        return -1;
    }
    return 0;
}

namespace {

namespace ss = storage_service;

// No card at boot; one put in later that will not mount, then a good one.
void NoCardAtBoot()
{
    Handler early;
    Check(ss::RunWithMountedFilesystem(RunHandler, &early) == ESP_ERR_INVALID_STATE && early.calls == 0,
          "before Init nothing runs");
    Check(!ss::ReconcileCard(), "before Init the poll does nothing");

    ss::SetEventHandler(OnEvent, nullptr);
    s_card_in = false;
    Check(ss::Init() == ESP_OK, "Init with no card is not an error");
    const ss::Snapshot boot = ss::GetSnapshot();
    Check(boot.initialized && !boot.inserted && !boot.mounted, "no card: initialized, not inserted, not mounted");
    Check(boot.mode == ss::Mode::kError && boot.last_error == ESP_ERR_NOT_FOUND, "no card: the error mode, not found");
    Check(s_mounts == 0, "no card: no mount tried");
    Check(s_events == 1 && !s_last_event.mounted, "Init tells the handler");
    Check(!ss::IsMounted() && !ss::IsCardInserted(), "no card: neither inserted nor mounted");

    ss::StorageStats stats;
    Check(!ss::GetStorageStats(&stats) && !stats.available, "no mount: no stats");
    Handler none;
    Check(ss::RunWithMountedFilesystem(RunHandler, &none) == ESP_ERR_NOT_FOUND && none.calls == 0,
          "no card: a handler never runs");
    Check(ss::RequestFormatSdCard() == ESP_ERR_INVALID_STATE, "no card: Format SD is refused");
    Check(!ss::ReconcileCard(), "no card, none before: the poll does nothing");

    // A card that will not mount: tried once on arrival, never on the polls after.
    s_card_in = true;
    s_mount_works = false;
    Check(ss::ReconcileCard() && s_mounts == 1, "a card arrives: one mount tried");
    Check(!ss::GetSnapshot().mounted && ss::GetSnapshot().inserted, "a bad card: inserted, not mounted");
    Check(!ss::ReconcileCard() && !ss::ReconcileCard() && !ss::ReconcileCard(), "a bad card stays: the poll rests");
    Check(s_mounts == 1, "a bad card is not retried on every poll");

    // Out, then a good card in: mounted.
    s_card_in = false;
    Check(!ss::ReconcileCard(), "a bad card taken out: nothing was mounted, nothing to drop");
    s_card_in = true;
    s_mount_works = true;
    const int events = s_events;
    Check(ss::ReconcileCard() && s_mounts == 2, "a good card arrives: mounted");
    Check(ss::GetSnapshot().mounted && ss::GetSnapshot().mode == ss::Mode::kAppMounted, "a good card: mounted mode");
    Check(s_events == events + 1 && s_last_event.mounted, "the handler hears the card arrive");
    Check(ss::Init() == ESP_OK && s_mounts == 2, "a second Init does nothing");
}

void MountedCardOutAndBackIn();

// A card in at boot that mounts: the retry, the stats, and out and back in.
void CardAtBoot()
{
    s_card_in = true;
    s_mount_works = true;
    Check(ss::Init() == ESP_OK, "Init with a card");
    const ss::Snapshot boot = ss::GetSnapshot();
    Check(boot.initialized && boot.inserted && boot.mounted && boot.mode == ss::Mode::kAppMounted,
          "a card at boot is mounted");
    Check(s_mounts == 1 && ss::IsMounted(), "one mount at boot");
    Check(std::strcmp(ss::MountPoint(), "/sdcard") == 0, "the card is at /sdcard");

    ss::StorageStats stats;
    Check(ss::GetStorageStats(&stats) && stats.available && stats.total_bytes == 1000 && stats.free_bytes == 250 &&
              stats.used_percent == 75,
          "the stats of a mounted card: 75 % used");
    s_free_bytes = 5000;
    Check(ss::GetStorageStats(&stats) && stats.free_bytes == 1000 && stats.used_percent == 0,
          "free space is held to the total");
    s_free_bytes = 250;

    Handler ok;
    Check(ss::RunWithMountedFilesystem(RunHandler, &ok) == ESP_OK && ok.calls == 1, "a handler runs once");
    Check(ok.mount_point == "/sdcard" && ok.bus_held, "a handler gets /sdcard, with the bus held");

    // ESP_FAIL with the card in: remounted, and run once more.
    Handler once;
    once.fail_times = 1;
    Check(ss::RunWithMountedFilesystem(RunHandler, &once) == ESP_OK, "a handler that fails once succeeds on the retry");
    Check(once.calls == 2 && s_unmounts == 1 && s_mounts == 2, "the retry follows an unmount and a mount");
    Check(once.bus_held, "the retry runs with the bus held");

    Handler always;
    always.fail_times = 9;
    Check(ss::RunWithMountedFilesystem(RunHandler, &always) == ESP_FAIL && always.calls == 2,
          "a handler that keeps failing is tried twice, no more");

    Handler missing;
    missing.fail_times = 9;
    missing.fail_with = ESP_ERR_NOT_FOUND;
    Check(ss::RunWithMountedFilesystem(RunHandler, &missing) == ESP_ERR_NOT_FOUND && missing.calls == 1,
          "a file not found is not retried");
    MountedCardOutAndBackIn();
}

void OutAndBackIn()
{
    s_card_in = false;
    (void)ss::ReconcileCard();
    s_card_in = true;
    (void)ss::ReconcileCard();
}

// The same card with another volume serial, as a computer's format leaves it, is another card to the archive; one whose
// serial does not read has no identity, so no copy of an index is taken for its.
void CardFormattedElsewhere(uint64_t identity)
{
    ++s_volume_serial;
    OutAndBackIn();
    Check(ss::CardIdentity() != identity && ss::CardIdentity() != 0, "formatted on a computer: another identity");
    s_serial_reads = false;
    OutAndBackIn();
    Check(ss::GetSnapshot().mounted && ss::CardIdentity() == 0, "a serial that does not read: mounted, no identity");
    s_serial_reads = true;
    --s_volume_serial;
    OutAndBackIn();
    Check(ss::CardIdentity() == identity, "its own serial again: its own identity");
}

// The rest of CardAtBoot's boot, its card mounted: taken out, put back, light sleep, Format SD refused.
void MountedCardOutAndBackIn()
{
    ss::StorageStats stats;
    // Taken out with no poll yet: the failure is not retried on a card that is gone.
    s_card_in = false;
    Handler gone;
    gone.fail_times = 9;
    const int mounts = s_mounts;
    Check(ss::RunWithMountedFilesystem(RunHandler, &gone) == ESP_FAIL && gone.calls == 1 && s_mounts == mounts,
          "a card gone is not retried");

    const int unmounts = s_unmounts;
    const uint32_t generation = ss::MountGeneration();
    const uint64_t identity = ss::CardIdentity();
    Check(identity != 0, "a mounted card has an identity");
    Check(ss::ReconcileCard() && s_unmounts == unmounts + 1, "taken out: the poll unmounts");
    Check(ss::MountGeneration() == generation + 1,
          "taken out: the mount count moves, so the archive's index is not served");
    Check(!ss::GetSnapshot().mounted && !ss::IsMounted(), "taken out: not mounted");
    Check(ss::CardIdentity() == 0, "taken out: no identity");
    Check(!ss::GetStorageStats(&stats), "taken out: no stats");
    Check(!ss::ReconcileCard(), "still out: nothing");

    s_card_in = true;
    Check(ss::ReconcileCard() && ss::GetSnapshot().mounted && s_mounts == mounts + 1, "put back: mounted again");
    Check(ss::MountGeneration() == generation + 2, "put back: the mount count moves again, the card maybe another");
    Check(ss::CardIdentity() == identity, "the same card put back reads the same identity");
    s_card.cid.serial += 1;  // another card of the same make, swapped while out
    Check(ss::ReconcileCard() == false, "a mounted card's registers are read only at a mount");
    s_card_in = false;
    (void)ss::ReconcileCard();
    s_card_in = true;
    Check(ss::ReconcileCard() && ss::CardIdentity() != identity && ss::CardIdentity() != 0,
          "another card reads another identity");
    s_card.cid.serial -= 1;
    s_card_in = false;
    (void)ss::ReconcileCard();
    s_card_in = true;
    (void)ss::ReconcileCard();
    Check(ss::CardIdentity() == identity && ss::MountGeneration() == generation + 6, "and the first again its own");
    Check(!ss::ReconcileCard() && ss::MountGeneration() == generation + 6,
          "a mounted card stays: nothing, and the count stays");
    CardFormattedElsewhere(identity);

    Check(ss::RecoverAfterLightSleep() == ESP_OK && ss::GetSnapshot().mounted, "after light sleep: mounted again");
    Check(ss::RequestFormatSdCard() == ESP_ERR_NO_MEM, "no worker on the host: Format SD is refused");
    Check(ss::GetSnapshot().mode == ss::Mode::kAppMounted && ss::GetSnapshot().phase == ss::OperationPhase::kFailed,
          "a refused format leaves the card mounted, and says it failed");
    Check(!ss::IsWriteBusy(), "no write is left busy");
}

// A card in at boot that will not mount: Init is still not an error, and the poll does not retry it.
void BadCardAtBoot()
{
    s_card_in = true;
    s_mount_works = false;
    Check(ss::Init() == ESP_OK, "Init with a card that will not mount is not an error");
    Check(s_mounts == 1 && !ss::GetSnapshot().mounted && ss::GetSnapshot().mode == ss::Mode::kError,
          "a bad card at boot: tried once, the error mode");
    Check(!ss::ReconcileCard() && !ss::ReconcileCard() && s_mounts == 1, "a bad card at boot: the poll never retries");
    s_card_in = false;
    Check(!ss::ReconcileCard(), "taken out: nothing to drop");
    s_card_in = true;
    s_mount_works = true;
    Check(ss::ReconcileCard() && ss::GetSnapshot().mounted && s_mounts == 2, "put back and good: mounted");
}

// --- Format SD on a worker run inline -------------------------------------------------------------------------------
// The worker's queue holds one request; a receive with none ends the worker's loop by throwing.
struct StopWorker {};
void (*s_worker)(void *) = nullptr;
int s_queue_tag = 0;
unsigned char s_slot[16];
size_t s_item_size = 0;
bool s_queued = false;

BaseType_t NoteWorker(void (*task)(void *), const char *, void *)
{
    s_worker = task;
    return pdPASS;
}
QueueHandle_t MakeQueue(UBaseType_t, UBaseType_t item_size)
{
    if (item_size > sizeof s_slot) {
        std::fprintf(stderr, "the worker's request is %u bytes; s_slot holds %zu\n", static_cast<unsigned>(item_size),
                     sizeof s_slot);
        std::abort();
    }
    s_item_size = item_size;
    return &s_queue_tag;
}
BaseType_t Enqueue(QueueHandle_t, const void *item)
{
    std::memcpy(s_slot, item, s_item_size);
    s_queued = true;
    return pdTRUE;
}
BaseType_t Dequeue(QueueHandle_t, void *item)
{
    if (!s_queued) {
        throw StopWorker{};
    }
    std::memcpy(item, s_slot, s_item_size);
    s_queued = false;
    return pdTRUE;
}

void RunWorker()
{
    try {
        s_worker(nullptr);
    } catch (const StopWorker &) {
    }
}

void BootWithWorker()
{
    host_stub::g_task_create = NoteWorker;
    host_stub::g_queue_create = MakeQueue;
    host_stub::g_queue_send = Enqueue;
    host_stub::g_queue_receive = Dequeue;
    ss::SetEventHandler(OnEvent, nullptr);
    s_card_in = true;
    Check(ss::Init() == ESP_OK && ss::GetSnapshot().mounted, "a card at boot");
}

// A format under way, as the callers that must wait for it read it.
bool Formatting()
{
    const ss::Snapshot card = ss::GetSnapshot();
    return card.mode == ss::Mode::kFormatting && card.operation == ss::Operation::kFormatSd &&
           card.phase == ss::OperationPhase::kStarted;
}

esp_err_t AskForFormat(const char *, void *context)
{
    *static_cast<esp_err_t *>(context) = ss::RequestFormatSdCard();
    return ESP_OK;
}

int s_reads_beside = 0;  // operations run between the format's steps
int s_lost_track = 0;    // those whose end left the format reading as over, or the card as idle

// Another task's operation, let in between two of the format's steps; every second one fails once and remounts.
void ReadBesideTheFormat()
{
    Handler read;
    read.fail_times = s_reads_beside++ % 2;
    (void)ss::RunWithMountedFilesystem(RunHandler, &read);
    s_lost_track += Formatting() && ss::IsWriteBusy() ? 0 : 1;
}

// The card's other operations end while a format runs, and the format still reads as running until its own outcome.
void FormatOutlastsOtherOperations()
{
    BootWithWorker();
    esp_err_t asked = ESP_FAIL;
    Check(ss::RunWithMountedFilesystem(AskForFormat, &asked) == ESP_OK && asked == ESP_OK,
          "Format SD asked for while an operation has the card");
    Check(Formatting(), "the operation ends: the card still reads as formatting");
    Check(s_events == 2 && s_last_event.phase == ss::OperationPhase::kStarted,
          "and its end tells nothing over the format's start");
    Check(ss::RequestFormatSdCard() == ESP_ERR_INVALID_STATE, "a second format is refused");
    Check(ss::RecoverAfterLightSleep() == ESP_OK && Formatting(), "a remount leaves the format running too");
    s_card_in = false;
    Check(ss::RecoverAfterLightSleep() == ESP_OK && Formatting() && !ss::GetSnapshot().inserted,
          "a card taken out shows as out, the format still running");
    s_card_in = true;

    s_on_bus_free = ReadBesideTheFormat;
    RunWorker();
    s_on_bus_free = nullptr;
    Check(s_reads_beside == 4, "an operation between each of the format's steps and after the last");
    Check(s_lost_track == 0, "none ends the format or leaves the card reading as idle");
    Check(s_last_event.operation == ss::Operation::kFormatSd && s_last_event.phase == ss::OperationPhase::kSucceeded,
          "the format's own outcome is told");
    Check(ss::GetSnapshot().mode == ss::Mode::kAppMounted && !ss::IsWriteBusy(), "then the card is free");
    Handler after;
    Check(ss::RunWithMountedFilesystem(RunHandler, &after) == ESP_OK &&
              ss::GetSnapshot().operation == ss::Operation::kNone,
          "and the next operation clears the outcome, as before");
}

// A card at boot, formatted: the folders are made below the mount point, the mount point never, and the outcome told.
void FormatMakesFolders()
{
    BootWithWorker();
    const uint32_t generation = ss::MountGeneration();
    const uint64_t identity = ss::CardIdentity();
    Check(ss::RequestFormatSdCard() == ESP_OK && s_worker != nullptr, "Format SD queued on the worker");
    Check(s_last_event.phase == ss::OperationPhase::kStarted && ss::GetSnapshot().mode == ss::Mode::kFormatting,
          "its start told, the card formatting");
    RunWorker();
    Check(ss::MountGeneration() == generation + 2,
          "formatted: unmounted and mounted again, the mount count moved twice");
    Check(ss::CardIdentity() != identity && ss::CardIdentity() != 0 && s_label == "FOLLOUP",
          "a format gives the card another identity, and its label");
    const std::vector<std::string> folders = {"/sdcard/recordings", "/sdcard/todos",          "/sdcard/summaries",
                                              "/sdcard/files",      "/sdcard/trash",          "/sdcard/trash/recordings",
                                              "/sdcard/trash/todos"};
    Check(s_made == folders, "the default folders, each below the mount point, parents first");
    Check(s_last_event.phase == ss::OperationPhase::kSucceeded && s_last_event.mode == ss::Mode::kAppMounted,
          "formatted: told succeeded, the card mounted");
    Check(!ss::IsWriteBusy(), "no write is left busy");

    s_mkdir_fails = EIO;
    s_made.clear();
    Check(ss::RequestFormatSdCard() == ESP_OK, "Format SD again");
    RunWorker();
    Check(s_made.size() == 1 && s_last_event.phase == ss::OperationPhase::kFailed && s_last_event.last_error == ESP_FAIL,
          "a folder the card refuses: the format fails at it, and says so");
}

// A card at boot, a folder listed by FatFs: files counted with their sizes and dates from the entries, folders skipped,
// the path on the card's own drive, the bus held throughout, and a missing folder or a failed read told apart.
void ListFolderReadsEntries()
{
    s_card_in = true;
    Check(ss::Init() == ESP_OK && ss::GetSnapshot().mounted, "a card at boot");
    // 2026-12-30 14:07:22: year 46 since 1980, month 12, day 30; hour 14, minute 7, second 22 / 2.
    const WORD date = static_cast<WORD>(46 << 9 | 12 << 5 | 30);
    const WORD time = static_cast<WORD>(14 << 11 | 7 << 5 | 11);
    s_entries = {{"rec_1_2.wav", 48044, date, time, 0},
                 {"old", 0, date, time, AM_DIR},
                 {"rec_1_2.json", 0, 0, 0, 0},
                 {"rec_1_2.txt", 312, date, time, 0}};
    ss::FolderListing listing;
    Check(ss::ListFolder("recordings", &listing) == ESP_OK, "a folder listed");
    Check(s_opened_path == "1:/recordings", "on the card's own drive, not the mount point: " + s_opened_path);
    Check(listing.files == 3 && listing.sized == 2 && listing.dated == 2,
          "three files, the folder skipped; two sized, two dated");
    Check(listing.sample_size == 48044 && listing.sample_date == date && listing.sample_time == time &&
              std::strcmp(listing.sample_name, "rec_1_2.wav") == 0,
          "the first file's size, date, time and name");
    Check(s_listed_with_bus && s_open_dirs == 0, "listed with the bus held, the folder closed");
    Check(listing.first_stamp_us >= 0 && listing.last_stamp_us >= 0 && s_listed_path == "1:/recordings/rec_1_2.txt",
          "the first and the last file found by name, the last one last: " + s_listed_path);

    s_folder_exists = false;
    Check(ss::ListFolder("todos", &listing) == ESP_ERR_NOT_FOUND, "a missing folder is not found");
    Check(listing.files == 0, "and counts nothing");
    s_folder_exists = true;

    s_readdir_fails_at = 1;
    const int mounts = s_mounts;
    Check(ss::ListFolder("recordings", &listing) == ESP_FAIL, "a read that fails mid-folder fails");
    Check(s_mounts == mounts + 1 && s_open_dirs == 0, "after the one retry's remount, each folder closed");
    s_readdir_fails_at = -1;
    s_entries.clear();
    Check(ss::ListFolder("todos", &listing) == ESP_OK && listing.files == 0 && listing.sample_name[0] == '\0',
          "an empty folder lists no files and no first name");

    Check(ss::ListFolder(nullptr, &listing) == ESP_ERR_INVALID_ARG && ss::ListFolder("todos", nullptr) ==
              ESP_ERR_INVALID_ARG,
          "no folder or no listing is refused");
}

// A card at boot, names at the length the listing keeps: a longer one cut to 47 characters and not looked up, each end
// of the folder judged by its own name, and a name of exactly 47 characters whole, so found at both ends.
void ListFolderTimesWholeNames()
{
    s_card_in = true;
    Check(ss::Init() == ESP_OK && ss::GetSnapshot().mounted, "a card at boot");
    const WORD date = static_cast<WORD>(46 << 9 | 12 << 5 | 30);
    const WORD time = static_cast<WORD>(14 << 11 | 7 << 5 | 11);
    ss::FolderListing listing;

    // A first name longer than the listing keeps is cut to 47 characters and ended.
    const std::string long_name(60, 'x');
    s_entries = {{long_name.c_str(), 10, date, time, 0}};
    Check(ss::ListFolder("recordings", &listing) == ESP_OK && listing.files == 1, "a long name listed");
    Check(std::string(listing.sample_name) == long_name.substr(0, sizeof listing.sample_name - 1),
          "and cut to fit: " + std::string(listing.sample_name));
    Check(listing.first_stamp_us == -1 && listing.last_stamp_us == -1, "a name that was cut is not timed");
    // Each end is judged by its own name: a short first name is timed while a long last one is not, and a name of
    // exactly the 47 characters kept is whole, so timed.
    s_entries = {{"rec_1_2.wav", 48044, date, time, 0}, {long_name.c_str(), 10, date, time, 0}};
    Check(ss::ListFolder("recordings", &listing) == ESP_OK && listing.first_stamp_us >= 0 &&
              listing.last_stamp_us == -1,
          "a short first name timed, a long last one not");
    // A cut first name is not looked up as what was kept of it: here that would find the other file, named so.
    const std::string kept_name(sizeof listing.sample_name - 1, 'x');
    s_entries = {{long_name.c_str(), 10, date, time, 0}, {kept_name.c_str(), 10, date, time, 0}};
    Check(ss::ListFolder("recordings", &listing) == ESP_OK && listing.first_stamp_us == -1 &&
              listing.last_stamp_us >= 0,
          "a long first name not timed, even when its cut names another file");
    const std::string whole_name(sizeof listing.sample_name - 1, 'y');
    s_entries = {{whole_name.c_str(), 10, date, time, 0}};
    Check(ss::ListFolder("recordings", &listing) == ESP_OK && listing.first_stamp_us >= 0 &&
              listing.last_stamp_us >= 0 && s_listed_path == "1:/recordings/" + whole_name,
          "a 47-character name is whole and timed at both ends");
    s_entries.clear();
}

// The folder calls a handler makes: each file's entry visited with its stamp, the listing stopped when the visitor
// says, one file's stamp by its path, and both refused outside a handler, where the card is not held.
struct Visit {
    std::vector<std::string> names;
    std::vector<ss::FileStamp> stamps;
    size_t stop_after = 99;
    esp_err_t err = ESP_OK;
    ss::FileStamp stamp;
    esp_err_t stamp_err = ESP_OK;
    const char *stamp_path = "recordings/rec_1_2.txt";
};

bool Note(const char *name, const ss::FileStamp &stamp, void *context)
{
    auto *visit = static_cast<Visit *>(context);
    visit->names.push_back(name);
    visit->stamps.push_back(stamp);
    return visit->names.size() < visit->stop_after;
}

esp_err_t VisitAndStamp(const char *, void *context)
{
    auto *visit = static_cast<Visit *>(context);
    visit->err = ss::VisitFolderOnMounted("recordings", Note, visit);
    visit->stamp_err = ss::StampOnMounted(visit->stamp_path, &visit->stamp);
    return ESP_OK;
}

// The hold belongs to the handler's task alone: another task calling while the handler runs is refused, not let in.
esp_err_t VisitFromAnotherTask(const char *, void *context)
{
    auto *visit = static_cast<Visit *>(context);
    std::thread other([visit] {
        visit->err = ss::VisitFolderOnMounted("recordings", Note, visit);
        visit->stamp_err = ss::StampOnMounted(visit->stamp_path, &visit->stamp);
    });
    other.join();
    return ESP_OK;
}

void FolderCallsInAHandler()
{
    s_card_in = true;
    Check(ss::Init() == ESP_OK && ss::GetSnapshot().mounted, "a card at boot");
    const WORD date = static_cast<WORD>(46 << 9 | 12 << 5 | 30);
    s_entries = {{"rec_1_2.json", 410, date, 100, 0},
                 {"old", 0, date, 0, AM_DIR},
                 {"rec_1_2.txt", 312, date, 101, 0},
                 {"rec_3_4.json", 398, 0, 0, 0}};

    Visit all;
    Check(ss::RunWithMountedFilesystem(VisitAndStamp, &all) == ESP_OK && all.err == ESP_OK, "a folder visited");
    Check(all.names == std::vector<std::string>{"rec_1_2.json", "rec_1_2.txt", "rec_3_4.json"},
          "each file in the folder's order, the folder skipped");
    Check(all.stamps[1] == ss::FileStamp{.size = 312, .date = date, .time = 101} && all.stamps[2].date == 0,
          "each with its size, FAT date and time; a file with no date reads 0");
    Check(all.stamp_err == ESP_OK && all.stamp == all.stamps[1], "a file's stamp is its entry's");
    Check(s_listed_path == "1:/recordings/rec_1_2.txt" && s_listed_with_bus && s_open_dirs == 0,
          "the stamp on the card's own drive, with the bus held, the folder closed");

    Visit two;
    two.stop_after = 2;
    two.stamp_path = "recordings/rec_9_9.txt";
    Check(ss::RunWithMountedFilesystem(VisitAndStamp, &two) == ESP_OK && two.names.size() == 2 && two.err == ESP_OK,
          "a visitor that says stop stops the listing");
    Check(two.stamp_err == ESP_ERR_NOT_FOUND, "a missing file's stamp is not found");
    Check(s_open_dirs == 0, "a stopped listing still closes its folder");

    Visit other;
    Check(ss::RunWithMountedFilesystem(VisitFromAnotherTask, &other) == ESP_OK &&
              other.err == ESP_ERR_INVALID_STATE && other.stamp_err == ESP_ERR_INVALID_STATE && other.names.empty(),
          "while a handler runs, another task's calls are refused");

    ss::FileStamp stamp;
    Check(ss::VisitFolderOnMounted("recordings", Note, &all) == ESP_ERR_INVALID_STATE &&
              ss::StampOnMounted("recordings/rec_1_2.txt", &stamp) == ESP_ERR_INVALID_STATE,
          "outside a handler, both are refused");
    s_entries.clear();
}

// A handler that reads a folder's 16 sectors one at a time, as FatFs does, through the disk registered for it.
struct FolderRead {
    int calls = 0;
    int fail_times = 0;
    bool own_disk = false;  // ESP-IDF's disk was under FatFs
    bool right = true;      // every sector read back as the card holds it now
    bool writes = false;    // the handler writes one of them first
};

bool ReadsAsOnCard(uint32_t sector)
{
    uint8_t out[kSector] = {};
    return s_disk.read(1, out, sector, 1) == RES_OK && out[0] == s_card_version && out[1] == (sector & 0xFF);
}

esp_err_t ReadFolder(const char *, void *context)
{
    auto *folder = static_cast<FolderRead *>(context);
    ++folder->calls;
    folder->own_disk = s_own_disk;
    if (!s_own_disk) {
        Check(s_disk.init(1) == 0 && s_disk.status(1) == 0 && s_disk.ioctl(1, CTRL_SYNC, nullptr) == RES_OK,
              "the disk answers FatFs as ready");
        if (folder->writes) {
            const uint8_t data[kSector] = {};
            folder->right = ReadsAsOnCard(803) && s_disk.write(1, data, 803, 1) == RES_OK && ReadsAsOnCard(803);
            return ESP_OK;
        }
        for (uint32_t sector = 800; sector < 816; ++sector) {
            folder->right = ReadsAsOnCard(sector) && folder->right;
        }
    }
    return folder->calls <= folder->fail_times ? ESP_FAIL : ESP_OK;
}

// One Run of the folder's handler: its reads of the card, or -1 when it did not read through the cache, a sector was
// not the card's, or ESP-IDF's disk was not put back.
int CardReadsOf(ss::CachedReads &reads, FolderRead folder = {})
{
    const int before = s_card_reads;
    const bool ran = reads.Run(ReadFolder, &folder) == ESP_OK;
    return ran && !folder.own_disk && folder.right && s_own_disk ? s_card_reads - before : -1;
}

// The card stops answering while its folder is kept: a file's read fails, of one sector or of many, and the folder's
// own sectors then fail too, so the archive tells a dead card from a file that will not read.
esp_err_t ReadDeadCard(const char *, void *context)
{
    const UINT count = *static_cast<UINT *>(context);
    uint8_t out[4 * kSector] = {};
    const bool kept = ReadsAsOnCard(800);
    s_card_dead = true;
    const bool file_fails = s_disk.read(1, out, 9000, count) == RES_ERROR;
    const bool folder_fails = s_disk.read(1, out, 800, 1) == RES_ERROR;
    s_card_dead = false;
    Check(kept && file_fails && folder_fails,
          "a dead card: nothing kept answers for it, after a read of " + std::to_string(count));
    return ESP_OK;
}

void CachedReadsKeepSectors()
{
    s_card_in = true;
    ss::CachedReads reads;
    FolderRead early;
    Check(reads.Run(ReadFolder, &early) == ESP_ERR_INVALID_STATE && early.calls == 0, "before Init nothing runs");
    Check(ss::Init() == ESP_OK && ss::GetSnapshot().mounted, "a card at boot");
    Check(reads.Run(nullptr, nullptr) == ESP_ERR_INVALID_ARG, "no handler is refused");

    Check(CardReadsOf(reads) == 3, "a folder's 16 sectors in three reads of the card");
    Check(CardReadsOf(reads) == 0, "and none in the next hold");

    // Another operation between two holds may have written the card: what was kept is not used again.
    FolderRead plain;
    Check(ss::RunWithMountedFilesystem(ReadFolder, &plain) == ESP_OK && plain.own_disk,
          "any other operation reads by ESP-IDF's disk");
    ++s_card_version;
    Check(CardReadsOf(reads) == 3, "after it, the folder is read again, as the card holds it");

    FolderRead once;
    once.fail_times = 1;
    const int mounts = s_mounts;
    Check(CardReadsOf(reads, once) == 3 && s_mounts == mounts + 1, "a handler that fails: a remount, and read again");
    FolderRead writes;
    writes.writes = true;
    Check(CardReadsOf(reads, writes) >= 0, "a sector written reads back as written");
    for (UINT count : {1U, 4U}) {
        Check(reads.Run(ReadDeadCard, &count) == ESP_OK && s_own_disk, "a handler on a card that stops answering");
    }
}

// With no memory for the cache, or a card of other sectors, the handler runs all the same, on ESP-IDF's disk.
void CachedReadsWithNoCache()
{
    s_card_in = true;
    Check(ss::Init() == ESP_OK, "a card at boot");
    host_stub::g_malloc = [](size_t, uint32_t) { return false; };
    ss::CachedReads no_memory;
    host_stub::g_malloc = nullptr;
    FolderRead folder;
    Check(no_memory.Run(ReadFolder, &folder) == ESP_OK && folder.own_disk && folder.calls == 1, "no memory: run uncached");
    s_card.csd.sector_size = 4096;
    ss::CachedReads reads;
    folder = {};
    Check(reads.Run(ReadFolder, &folder) == ESP_OK && folder.own_disk && s_own_disk, "other sectors: run uncached");
}

// A stamp's time in seconds is stat's: FAT's local time, in winter and in summer; no date is 0.
void StampsAsSeconds()
{
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();
    const auto stamp = [](int year, int month, int day, int hour, int minute, int second) {
        return ss::FileStamp{.size = 1,
                             .date = static_cast<uint16_t>((year - 1980) << 9 | month << 5 | day),
                             .time = static_cast<uint16_t>(hour << 11 | minute << 5 | second / 2)};
    };
    Check(ss::StampSeconds(stamp(2026, 12, 30, 14, 7, 22)) == 1798657642, "a winter's time, 5 h behind UTC");
    Check(ss::StampSeconds(stamp(2026, 7, 4, 9, 30, 0)) == 1783171800, "a summer's, 4 h behind");
    Check(ss::StampSeconds({.size = 9, .date = 0, .time = 100}) == 0, "no date is no time");
}

// Runs one boot in a child process and adds its checks to the parent's; a child that crashes fails.
void InChild(void (*scenario)(), const char *name)
{
    std::fflush(stdout);
    int fds[2];
    if (pipe(fds) != 0) {
        Check(false, std::string(name) + ": no pipe");
        return;
    }
    const pid_t pid = fork();
    if (pid == 0) {
        // The child starts with a copy of the parent's counts: it reports only its own.
        s_checks = 0;
        s_failures = 0;
        close(fds[0]);
        scenario();
        // Every lock taken was released, and each release deselected the card.
        Check(s_bus_depth == 0, std::string(name) + ": the bus is released");
        Check(s_bus_locks > 0 && s_deselects == s_bus_locks, std::string(name) + ": each release deselects the card");
        const int counts[2] = {s_checks, s_failures};
        std::fflush(stdout);
        _exit(write(fds[1], counts, sizeof(counts)) == static_cast<ssize_t>(sizeof(counts)) ? 0 : 1);
    }
    close(fds[1]);
    int counts[2] = {0, 0};
    const bool read_all = read(fds[0], counts, sizeof(counts)) == static_cast<ssize_t>(sizeof(counts));
    close(fds[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    s_checks += counts[0];
    s_failures += counts[1];
    Check(read_all && WIFEXITED(status) && WEXITSTATUS(status) == 0, std::string(name) + ": ran to its end");
}

}  // namespace

int main()
{
    StampsAsSeconds();
    InChild(NoCardAtBoot, "no card at boot");
    InChild(CardAtBoot, "a card at boot");
    InChild(BadCardAtBoot, "a bad card at boot");
    InChild(FormatMakesFolders, "Format SD makes the folders");
    InChild(FormatOutlastsOtherOperations, "a format outlasts the card's other operations");
    InChild(ListFolderReadsEntries, "a folder listed by FatFs");
    InChild(ListFolderTimesWholeNames, "a folder's names timed only when whole");
    InChild(FolderCallsInAHandler, "the folder calls a handler makes");
    InChild(CachedReadsKeepSectors, "a folder's sectors kept through a row of handlers");
    InChild(CachedReadsWithNoCache, "a row of handlers with no cache");
    std::printf("storage service test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
