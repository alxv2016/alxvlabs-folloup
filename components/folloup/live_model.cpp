// The live model, slice 1 (FOLLOUP_UI_PORT §19): the card and the archive behind Home's counts, tracker and banners,
// and the battery in the status bar. Ported from the earlier firmware's dashboard coordinator, which mapped the
// archive's snapshot onto Home the same way.

#include "live_model.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <string>

#include "app_hooks.h"
#include "devices.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "home.h"
#include "live_rules.h"
#include "lvgl_display.h"
#include "mock_model.h"
#include "recording_archive_service.h"
#include "recording_service.h"
#include "storage_service.h"

namespace folloup::live_model {
namespace {

namespace archive = recording_archive_service;

constexpr const char *kTag = "live";
// The battery is read once a minute: the gauge's level moves slower than that, and a changed one is a partial refresh
// of Home.
constexpr uint32_t kStatusPeriodMs = 60 * 1000;
// Card detect is read this often: one GPIO read, and the bus only when the card came or went — a card that will not
// mount is tried once, not on every read.
constexpr uint32_t kCardPollMs = 2000;
// It mounts a card, scans the archive and runs home::Apply, which lays out and draws Home: 6144 bytes, a guess until
// the high-water mark it logs after a card comes or goes is read on the board (FOLLOUP_UI_PORT §19).
constexpr uint32_t kStatusStackBytes = 6144;
constexpr UBaseType_t kStatusPriority = 2;  // under LVGL's task and the input watcher
// The microphone's rate, which the seeded clips share so they read as the old's (16 kHz mono,
// STICKY_HARDWARE_SPECS §4).
constexpr uint32_t kSeedSampleRate = 16000;
constexpr int kSeedMax = 64;

// The data Home() and Status() return once SetLive has them. Written under the display's lock, or at boot before Home
// is built, so a screen never reads half of a change.
HomeData s_home = {.weekday = "", .date = "", .todos_done = 0, .todos_total = 0, .followups = -1, .notes = -1,
                   .todos = -1, .greeting = -1, .date_set = false, .banner = Banner::kNone};
// The clock and the date are slice 2's (the time zone); Wi-Fi is off until slice 4, Gemini until slice 5; charging is
// read from the gauge's current until slice 6 brings the charger's status.
widgets::DeviceStatus s_status = {nullptr, widgets::WifiState::kOff, false, -1, false};
// Seeding saves many recordings; Home is told once at the end, not once a save. Set on the console's task and read on
// whichever task changed the archive.
std::atomic<bool> s_quiet = false;
// Whether the warning that a mounted card's archive was not read has been logged since it last was.
std::atomic<bool> s_unread_logged = false;
// Whether the archive's counts are the mounted card's: false from a boot or a card coming or going until a scan of it
// reads, which tells OnArchiveChanged. The archive keeps its last good counts through a failed scan, so a card swapped
// for one whose scan fails would otherwise show the old card's counts (FOLLOUP_UI_PORT §19). Last writer wins across
// the tasks that scan or save; it marks the counts, and guards nothing.
std::atomic<bool> s_archive_read = false;

// A failed scan on a mounted card leaves Home with no counts and no banner, which the glass cannot tell from an empty
// archive: the log says so, once until a scan reads it (FOLLOUP_UI_PORT §19, the known gaps).
void WarnIfUnread(bool mounted, bool available)
{
    if (!mounted || available) {
        s_unread_logged = false;
        return;
    }
    if (!s_unread_logged.exchange(true)) {
        ESP_LOGW(kTag, "the card is mounted but its archive was not read: Home shows no counts");
    }
}

// The old's mapping, in live_rules.h so the host tests it (FOLLOUP_UI_PORT §19).
void FillHome()
{
    const storage_service::Snapshot card = storage_service::GetSnapshot();
    const archive::Snapshot counts = archive::GetSnapshot();
    const live_rules::HomeCounts home = live_rules::FromArchive(
        card.mounted, counts.available && s_archive_read, counts.recording_count, counts.notes_recording_count,
        counts.todo_recording_count, counts.completed_todo_count, counts.follow_up_recording_count);
    s_home.banner = home.banner;
    s_home.followups = home.followups;
    s_home.notes = home.notes;
    s_home.todos = home.todos;
    s_home.todos_done = home.todos_done;
    s_home.todos_total = home.todos_total;
}

// The battery's level and whether it charges, by live_rules::Charging.
void ReadBattery(int *percent, bool *charging)
{
    devices::Battery battery;
    if (!devices::Found().gauge || devices::ReadBattery(&battery) != ESP_OK) {
        *percent = -1;
        *charging = false;
        return;
    }
    *percent = battery.percent < 0 ? 0 : (battery.percent > 100 ? 100 : battery.percent);
    *charging = live_rules::Charging(battery.current_ma);
}

// Home stands under every screen and is redrawn in place: a change while another screen is on top waits on the glass
// until Home is. Before Home is built (the scan at kBoardUp) there is nothing to draw: its first build reads the data.
void ShowOnHome()
{
    if (MockForced() || home::Footer() == nullptr) {
        return;
    }
    if (!lvgl_display::Lock()) {
        return;
    }
    home::Apply(Home(), Status());
    lvgl_display::Unlock();
}

void OnArchiveChanged(const archive::Event &event, void *)
{
    s_archive_read = true;
    if (s_quiet) {
        return;
    }
    WarnIfUnread(storage_service::GetSnapshot().mounted, event.snapshot.available);
    // FillHome writes what Home() returns, so it takes the lock a screen reads under — unless Home is not built yet,
    // at boot.
    if (home::Footer() == nullptr) {
        FillHome();
        return;
    }
    if (lvgl_display::Lock()) {
        FillHome();
        lvgl_display::Unlock();
    }
    ShowOnHome();
}

// A card put in or taken out after boot: mounted and scanned, or dropped, and Home redrawn (FOLLOUP_UI_PORT §19, the
// person's yes of 2026-12-21). A scan's event redraws Home itself; a removal changes no count, so it is drawn here.
// A scan that fails sends no event, so Home is drawn here too: no banner and no counts, as live_rules has it.
bool ReconcileCard()
{
    if (!storage_service::ReconcileCard()) {
        return false;
    }
    s_archive_read = false;
    const bool mounted = storage_service::GetSnapshot().mounted;
    if (mounted && archive::Refresh()) {
        return true;
    }
    s_archive_read = false;  // again: an event of the old card's, late on another task, may have set it meanwhile
    WarnIfUnread(mounted, false);
    if (home::Footer() != nullptr && lvgl_display::Lock()) {
        FillHome();
        lvgl_display::Unlock();
    }
    ShowOnHome();
    return true;
}

void StatusTask(void *)
{
    uint32_t since_battery_ms = 0;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(kCardPollMs));
        if (ReconcileCard()) {
            // Bytes of this task's stack never used, after its deepest work: a mount, a scan and Home's redraw. A card
            // comes or goes rarely, so this is logged at info each time, to size the stack from (FOLLOUP_UI_PORT §19).
            ESP_LOGI(kTag, "live_status: %u bytes of stack never used",
                     static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
        }
        since_battery_ms += kCardPollMs;
        if (since_battery_ms < kStatusPeriodMs) {
            continue;
        }
        since_battery_ms = 0;
        int percent = -1;
        bool charging = false;
        ReadBattery(&percent, &charging);
        if (percent == s_status.battery_percent && charging == s_status.charging) {
            continue;
        }
        if (lvgl_display::Lock()) {
            s_status.battery_percent = percent;
            s_status.charging = charging;
            lvgl_display::Unlock();
        }
        ShowOnHome();
    }
}

// kBoardUp, after the core's devices::Init and before the panel: the card is mounted first and stays mounted
// (STICKY_HARDWARE_SPECS §7); the archive is scanned here, on the main task, so Home's first frame has its counts with
// no second refresh (no NVS cache, FOLLOUP_UI_PORT §19).
void StartCard()
{
    if (const esp_err_t err = storage_service::Init(); err != ESP_OK) {
        ESP_LOGE(kTag, "storage did not start: %s; Home shows no card", esp_err_to_name(err));
    }
    archive::Init();
    archive::SetEventHandler(OnArchiveChanged, nullptr);
    const int64_t start = esp_timer_get_time();
    s_archive_read = false;
    if (storage_service::IsMounted()) {
        archive::Refresh();
    }
    FillHome();
    ReadBattery(&s_status.battery_percent, &s_status.charging);
    const archive::Snapshot counts = archive::GetSnapshot();
    WarnIfUnread(storage_service::GetSnapshot().mounted, counts.available);
    ESP_LOGI(kTag, "card %s; %d recordings (%d notes, %d to-dos, %d done, %d follow-ups), scanned in %lld ms",
             storage_service::IsMounted() ? "mounted" : "absent", counts.recording_count, counts.notes_recording_count,
             counts.todo_recording_count, counts.completed_todo_count, counts.follow_up_recording_count,
             static_cast<long long>((esp_timer_get_time() - start) / 1000));
    SetLive(&s_home, &s_status);
}

void StartStatus()
{
    if (xTaskCreate(StatusTask, "live_status", kStatusStackBytes, nullptr, kStatusPriority, nullptr) != pdPASS) {
        ESP_LOGE(kTag, "the status task did not start: the battery stays as read at boot");
    }
}

// `archive seed <n>` saves n recordings through the archive's own save path — a second of silence each — the tags in
// turn (Note, To-do, Idea), every other one with a transcript, every third a follow-up and every other To-do done, so
// the lists hold each kind of row before slice 3 records any (FOLLOUP_UI_PORT §19). Each of those writes rescans the
// archive before it returns, as the old's did, so the bus-held lines a seed logs are each a write and its scan, not a
// single scan's.
void Seed(int n)
{
    if (!storage_service::IsMounted()) {
        ESP_LOGW(kTag, "archive seed: no card");
        return;
    }
    static constexpr archive::RecordingTag kTags[] = {archive::RecordingTag::kNote, archive::RecordingTag::kTask,
                                                      archive::RecordingTag::kIdea};
    const recording_service::RecordedClipPtr clip = recording_service::MakeSilentClip(kSeedSampleRate, 1000);
    s_quiet = true;
    int saved = 0;
    for (int i = 0; i < n; ++i) {
        const archive::RecordingTag tag = kTags[i % 3];
        archive::SaveOptions options;
        options.tag = tag;
        const archive::SaveResult result = archive::SaveClip(*clip, options);
        if (!result.success) {
            ESP_LOGW(kTag, "archive seed: save %d failed: %s %s", i + 1, result.error_code.c_str(),
                     result.error_message.c_str());
            break;
        }
        ++saved;
        if (i % 2 == 0) {
            const std::string words = "Seeded " + std::string(archive::TagName(tag)) + " " + std::to_string(i + 1) +
                                      ": a line of words the bench saved, long enough to wrap once on the glass.";
            archive::SaveTranscript(result.recording_id, words);
        }
        if (i % 3 == 2) {
            archive::MarkRecordingFollowUp(result.recording_id, true, false);
        }
        if (tag == archive::RecordingTag::kTask && (i / 3) % 2 == 1) {
            archive::MarkRecordingCompleted(result.recording_id, true);
        }
    }
    s_quiet = false;
    archive::Refresh();  // one event for the whole seed: Home is redrawn once
    ESP_LOGI(kTag, "archive seed: %d of %d saved", saved, n);
}

void ConsoleArchive(const char *arg)
{
    // `seed` alone or `seed <n>`: the word is compared whole, so `seedfoo` is unknown.
    if (arg != nullptr && std::strncmp(arg, "seed", 4) == 0 && (arg[4] == '\0' || arg[4] == ' ')) {
        const int n = arg[4] == ' ' ? std::atoi(arg + 5) : 6;
        Seed(n < 1 ? 1 : (n > kSeedMax ? kSeedMax : n));
    } else if (arg != nullptr && std::strcmp(arg, "scan") == 0) {
        archive::Refresh();
    } else if (arg != nullptr) {
        ESP_LOGW(kTag, "archive: unknown \"%s\" (try: archive, archive scan, archive seed <1..%d>)", arg, kSeedMax);
        return;
    }
    const archive::Snapshot c = archive::GetSnapshot();
    ESP_LOGI(kTag, "archive: available=%d recordings=%d notes=%d todos=%d done=%d open=%d followups=%d",
             c.available ? 1 : 0, c.recording_count, c.notes_recording_count, c.todo_recording_count,
             c.completed_todo_count, c.incomplete_todo_count, c.follow_up_recording_count);
}

void ConsoleCard(const char *)
{
    storage_service::LogDebugStatus();
}

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, StartCard);
    app_hooks::OnBoot(app_hooks::Phase::kReady, StartStatus);
    app_hooks::OnConsoleWord("archive", ConsoleArchive);
    app_hooks::OnConsoleWord("card", ConsoleCard);
}

}  // namespace folloup::live_model
