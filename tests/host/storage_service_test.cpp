// Host test of the storage service (components/storage_service/storage_service.cpp) on the computer, with no board:
// card detect (GPIO11, low with a card in), the FAT mount and the shared bus's lock are fakes the test sets, and the
// service's own code decides when to mount, unmount, retry and tell (FOLLOUP_UI_PORT §19). It checks Init with a card
// and without one, the card-detect poll (a card in at boot, taken out and put back is mounted again; one that will not
// mount is tried once on arrival, not on every poll), RunWithMountedFilesystem's one retry after a remount when a
// handler fails with ESP_FAIL and the card is still in, GetStorageStats with and without a mount, and that every bus
// lock is released. Format SD on its worker, run inline: the default folders made below the mount point and never the
// mount point itself, which ESP-IDF 6.1's FAT driver refuses with EINVAL, and a folder refused failing the format.
// Init runs once a process, so each boot is a scenario in a child process of its own.
// host-sources: components/storage_service/storage_service.cpp
// Build and run: bash tests/host/run.sh storage_service

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "board.h"
#include "board_config.h"
#include "diskio_sdmmc.h"
#include "driver/gpio.h"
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
    bool bus_held = true;
    std::string mount_point;
};

esp_err_t RunHandler(const char *mount_point, void *context)
{
    auto *handler = static_cast<Handler *>(context);
    ++handler->calls;
    handler->mount_point = mount_point;
    handler->bus_held = handler->bus_held && s_bus_depth > 0;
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

esp_err_t esp_vfs_fat_sdcard_format(const char *, sdmmc_card_t *)
{
    return ESP_OK;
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
std::string s_listed_path;                // the path the last f_opendir was given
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

FRESULT f_opendir(FF_DIR *dp, const TCHAR *path)
{
    s_listed_path = path;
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

// A card at boot, formatted: the folders are made below the mount point, the mount point never, and the outcome told.
void FormatMakesFolders()
{
    host_stub::g_task_create = NoteWorker;
    host_stub::g_queue_create = MakeQueue;
    host_stub::g_queue_send = Enqueue;
    host_stub::g_queue_receive = Dequeue;
    ss::SetEventHandler(OnEvent, nullptr);
    s_card_in = true;
    Check(ss::Init() == ESP_OK && ss::GetSnapshot().mounted, "a card at boot");
    const uint32_t generation = ss::MountGeneration();
    Check(ss::RequestFormatSdCard() == ESP_OK && s_worker != nullptr, "Format SD queued on the worker");
    Check(s_last_event.phase == ss::OperationPhase::kStarted && ss::GetSnapshot().mode == ss::Mode::kFormatting,
          "its start told, the card formatting");
    RunWorker();
    Check(ss::MountGeneration() == generation + 2,
          "formatted: unmounted and mounted again, the mount count moved twice");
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
    Check(s_listed_path == "1:/recordings", "on the card's own drive, not the mount point: " + s_listed_path);
    Check(listing.files == 3 && listing.sized == 2 && listing.dated == 2,
          "three files, the folder skipped; two sized, two dated");
    Check(listing.sample_size == 48044 && listing.sample_date == date && listing.sample_time == time &&
              std::strcmp(listing.sample_name, "rec_1_2.wav") == 0,
          "the first file's size, date, time and name");
    Check(s_listed_with_bus && s_open_dirs == 0, "listed with the bus held, the folder closed");

    s_folder_exists = false;
    Check(ss::ListFolder("todos", &listing) == ESP_ERR_NOT_FOUND, "a missing folder is not found");
    Check(listing.files == 0, "and counts nothing");
    s_folder_exists = true;

    s_readdir_fails_at = 1;
    const int mounts = s_mounts;
    Check(ss::ListFolder("recordings", &listing) == ESP_FAIL, "a read that fails mid-folder fails");
    Check(s_mounts == mounts + 1 && s_open_dirs == 0, "after the one retry's remount, each folder closed");
    s_readdir_fails_at = -1;

    // A first name longer than the listing keeps is cut to 47 characters and ended.
    const std::string long_name(60, 'x');
    s_entries = {{long_name.c_str(), 10, date, time, 0}};
    Check(ss::ListFolder("recordings", &listing) == ESP_OK && listing.files == 1, "a long name listed");
    Check(std::string(listing.sample_name) == long_name.substr(0, sizeof listing.sample_name - 1),
          "and cut to fit: " + std::string(listing.sample_name));
    s_entries.clear();
    Check(ss::ListFolder("todos", &listing) == ESP_OK && listing.files == 0 && listing.sample_name[0] == '\0',
          "an empty folder lists no files and no first name");

    Check(ss::ListFolder(nullptr, &listing) == ESP_ERR_INVALID_ARG && ss::ListFolder("todos", nullptr) ==
              ESP_ERR_INVALID_ARG,
          "no folder or no listing is refused");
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
    InChild(NoCardAtBoot, "no card at boot");
    InChild(CardAtBoot, "a card at boot");
    InChild(BadCardAtBoot, "a bad card at boot");
    InChild(FormatMakesFolders, "Format SD makes the folders");
    InChild(ListFolderReadsEntries, "a folder listed by FatFs");
    std::printf("storage service test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
