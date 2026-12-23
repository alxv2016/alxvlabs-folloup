// folloup — FolloUp's own screens. Install() registers what the feature does with app_hooks; the shell names no feature.

#include <cstring>

#include "app_hooks.h"
#include "details.h"
#include "esp_log.h"
#include "followups.h"
#include "home.h"
#include "lvgl_display.h"
#include "mock_model.h"
#include "network_details.h"
// The live model is the device's: the host builds this file without the ported services, and its frames draw the mock's
// (FOLLOUP_UI_PORT §19).
#if __has_include("recording_archive_service.h")
#include "live_model.h"
#include "live_sleep.h"
#include "mic_bench.h"
#define FOLLOUP_LIVE_MODEL 1
#endif
#include "auto_sleep.h"
#include "notes.h"
#include "power_off.h"
#include "record.h"
#include "router/router.h"
#include "settings.h"
#include "sticky.h"
#include "summary.h"
#include "time_page.h"
#include "todos.h"
#include "vibe.h"
#include "welcome.h"
#include "wifi.h"

namespace folloup {
namespace {

constexpr const char *kTag = "folloup";

// Follow-ups, Summary, Vibe check, Notes and To-dos are routes, `followups`, `summary`, `vibe-check`, `notes` and `todos`, which Home's five rows open once they are registered;
// `details` takes a recording's id, and the Open action of Follow-ups, Notes and To-dos pushes it; `settings`, `settings.wifi` and `settings.time` are the footer's Settings, Wi-Fi and Time tiles'; `settings.wifi.network` is the page the Wi-Fi list opens on the network in use; `welcome` is Settings' Setup guide's
// and the first run's (FOLLOUP_UI_PORT §2). A kBoardUp step, before anything is drawn: the routes are reachable by the time Home is (APP_ARCHITECTURE §3).
constexpr router::Route kRoutes[] = {{"followups", router::NoParam<followups::Make>},
                                     {"summary", router::NoParam<summary::Make>},
                                     {"vibe-check", router::NoParam<vibe::Make>},
                                     {"notes", router::NoParam<notes::Make>},
                                     {"todos", router::NoParam<todos::Make>},
                                     {"details", details::Make},
                                     {"settings", router::NoParam<settings::Make>},
                                     {"settings.wifi", router::NoParam<wifi::Make>},
                                     {"settings.wifi.network", router::NoParam<network_details::Make>},
                                     {"settings.time", router::NoParam<time_page::Make>},
                                     {"welcome", router::NoParam<welcome::Make>}};

void AddRoutes()
{
    if (router::AddRoutes({kRoutes, sizeof(kRoutes) / sizeof(kRoutes[0])}) != ESP_OK) {
        ESP_LOGE(kTag, "FolloUp's routes were refused: Home's rows open nothing");
    }
}

// --- The bench word `mock` ---------------------------------------------------------------------------------------------------------------
//
// The words for every screen, of two kinds. A numbered word is a family's letter and a variant's number from 1 (`f2`, `u14`), the number less one the variant of
// the family's enum; a named word is one of a table's (Home's variants, and the outcomes of the requests a button started), its value the variant or an index into
// the family's outcome table. Each kind has a runner, and a word is run under the display's lock.

struct Numbered {
    char letter;
    int count;
    void (*run)(int value);
};
struct Word {
    const char *word;
    int value;
};
struct Family {
    const Word *words;
    size_t count;
    void (*run)(int value);
};
template <typename E>
constexpr int V(E variant)
{
    return static_cast<int>(variant);
}

constexpr Word kHomeWords[] = {{"p1", V(Variant::kP1)}, {"p2", V(Variant::kP2)}, {"p3", V(Variant::kP3)}, {"e", V(Variant::kE)}, {"n", V(Variant::kN)}};

// The words that land the outcome of a request a button started, as the logic will: `ok`, `fail`, `limit` (Gemini's) and, for Summary, `queue` (never queued).
struct SummaryOutcome {
    bool succeeded;
    SummaryFailure failure;
};
constexpr SummaryOutcome kSummaryOutcomes[] = {{true, SummaryFailure::kGeneric},
                                               {false, SummaryFailure::kGeneric},
                                               {false, SummaryFailure::kLimit},
                                               {false, SummaryFailure::kNotStarted}};
constexpr Word kSummaryOutcomeWords[] = {{"ok", 0}, {"fail", 1}, {"limit", 2}, {"queue", 3}};
struct TranscribeOutcome {
    bool succeeded;
    TranscribeFailure failure;
};
constexpr TranscribeOutcome kTranscribeOutcomes[] = {{true, TranscribeFailure::kGeneric}, {false, TranscribeFailure::kGeneric}, {false, TranscribeFailure::kLimit}};
constexpr Word kTranscribeOutcomeWords[] = {{"tok", 0}, {"tfail", 1}, {"tlimit", 2}};

// A card up belongs to the screen it stands on, so each runner closes it; a routed screen is built afresh from its variant.
void RunHome(int value)
{
    Use(static_cast<Variant>(value));
    sticky::Close();
    router::PopToRoot();
    home::Apply(Home(), Status());
}
void RunFollowups(int value)
{
    Use(static_cast<FollowupsVariant>(value));
    sticky::Close();
    router::PopToRoot();
    router::PushRoute("followups");
}
void RunSticky(int value)
{
    sticky::Close();
    Use(static_cast<StickyVariant>(value));
    sticky::Open();
}
void RunSummary(int value)
{
    Use(static_cast<SummaryVariant>(value));
    sticky::Close();
    router::PopToRoot();
    router::PushRoute("summary");
}
void RunSummaryOutcome(int index)
{
    const SummaryOutcome &outcome = kSummaryOutcomes[index];
    if (FinishSummary(outcome.succeeded, outcome.failure)) {
        summary::Apply(Summary(), Status());
    } else {
        ESP_LOGW(kTag, "mock: no summary request is in flight (press Summarize, or mock u6)");
    }
}
void RunIdeas(int value)
{
    Use(static_cast<IdeasVariant>(value));
    sticky::Close();
    router::PopToRoot();
    router::PushRoute("vibe-check");
}
void RunTranscribeOutcome(int index)
{
    const TranscribeOutcome &outcome = kTranscribeOutcomes[index];
    if (FinishTranscribe(outcome.succeeded, outcome.failure)) {
        vibe::Apply(Ideas(), Status());
    } else {
        ESP_LOGW(kTag, "mock: no transcription is in flight (press Transcribe, or mock v5)");
    }
}

void RunNotes(int value)
{
    Use(static_cast<NotesVariant>(value));
    sticky::Close();
    router::PopToRoot();
    router::PushRoute("notes");
}
// `ntok`, `ntfail` and `ntlimit` land the outcome of the transcription a note is waiting on (N5), as `tok`, `tfail` and `tlimit` do for Vibe check's.
void RunNoteTranscriptionOutcome(int index)
{
    const TranscribeOutcome &outcome = kTranscribeOutcomes[index];
    if (FinishNoteTranscription(outcome.succeeded, outcome.failure)) {
        notes::Apply(Notes(), Status());
    } else {
        ESP_LOGW(kTag, "mock: no note is being transcribed (try mock n5)");
    }
}
constexpr Word kNoteOutcomeWords[] = {{"ntok", 0}, {"ntfail", 1}, {"ntlimit", 2}};

void RunTodos(int value)
{
    Use(static_cast<TodosVariant>(value));
    sticky::Close();
    router::PopToRoot();
    router::PushRoute("todos");
}
// `dtok`, `dtfail` and `dtlimit` land the outcome of the transcription a to-do is waiting on (D5), as `ntok`, `ntfail` and `ntlimit` do for Notes'.
void RunTodoTranscriptionOutcome(int index)
{
    const TranscribeOutcome &outcome = kTranscribeOutcomes[index];
    if (FinishTodoTranscription(outcome.succeeded, outcome.failure)) {
        todos::Apply(Todos(), Status());
    } else {
        ESP_LOGW(kTag, "mock: no to-do is being transcribed (try mock d5)");
    }
}
constexpr Word kTodoOutcomeWords[] = {{"dtok", 0}, {"dtfail", 1}, {"dtlimit", 2}};

// `mock i1`..`i8` open Details on the variant's own recording, over Home.
void RunDetails(int value)
{
    const DetailsVariant variant = static_cast<DetailsVariant>(value);
    Use(variant);
    sticky::Close();
    router::PopToRoot();
    router::PushRoute("details", Details().item.recording_id);
}
// `itok`, `itfail` and `itlimit` land the outcome of the transcription Details started (press Transcribe on I3, or open I4), as `tok` does for Vibe check's.
void RunDetailsOutcome(int index)
{
    const TranscribeOutcome &outcome = kTranscribeOutcomes[index];
    if (FinishDetailsTranscription(outcome.succeeded, outcome.failure)) {
        details::Apply(Details(), Status());
    } else {
        ESP_LOGW(kTag, "mock: no recording is being transcribed (press Transcribe, or mock i4)");
    }
}
constexpr Word kDetailsOutcomeWords[] = {{"itok", 0}, {"itfail", 1}, {"itlimit", 2}};

// `mock r1`..`r12` leave Record in the variant's state over Home, Summary (r3) or Notes (r12), under the lock; the screen is built afresh and the state replayed through the model's writes.
void RunRecord(int value)
{
    const RecordVariant variant = static_cast<RecordVariant>(value);
    sticky::Close();
    router::PopToRoot();
    Use(variant == RecordVariant::kR7 ? Variant::kN : Variant::kP1);
    if (variant == RecordVariant::kR3) {
        Use(SummaryVariant::kU1);
        router::PushRoute("summary");
    } else if (variant == RecordVariant::kR12) {
        Use(NotesVariant::kN1);
        router::PushRoute("notes");
    }
    Use(variant);
    home::Apply(Home(), Status());
    record::Apply();
}
// `rok` and `rfail` land the write of the recording a row of the sheet started (r5); `rtok`, `rtfail` and `rtlimit` land the transcription that follows a save (r6).
void RunRecordSave(int index)
{
    if (!record::LandSave(index == 0)) {
        ESP_LOGW(kTag, "mock: no recording is being saved (choose a row of the sheet, or mock r5)");
    }
}
void RunRecordTranscription(int index)
{
    const TranscribeOutcome &outcome = kTranscribeOutcomes[index];
    if (!record::LandTranscription(outcome.succeeded, outcome.failure)) {
        ESP_LOGW(kTag, "mock: no saved recording is being transcribed (save one with Gemini ready, or mock r6)");
    }
}
constexpr Word kRecordSaveWords[] = {{"rok", 0}, {"rfail", 1}};
constexpr Word kRecordTranscriptionWords[] = {{"rtok", 0}, {"rtfail", 1}, {"rtlimit", 2}};

// `mock g1`..`g7` open Settings in the variant's state over Home: the Format SD dialog (g6) is the screen's own, opened after it is built.
void RunSettings(int value)
{
    const SettingsVariant variant = static_cast<SettingsVariant>(value);
    Use(variant);
    sticky::Close();
    router::PopToRoot();
    router::PushRoute("settings");
    if (variant == SettingsVariant::kG6) {
        settings::OpenFormatDialog();
    }
}
// `gok`, `gfail` and `gnocard` land the outcome of the format Format SD started (press it and confirm, or mock g5): done, failed for no reason the logic knows, or failed because the card was taken out.
struct FormatOutcome {
    bool succeeded;
    FormatFailure failure;
};
constexpr FormatOutcome kFormatOutcomes[] = {{true, FormatFailure::kGeneric}, {false, FormatFailure::kGeneric}, {false, FormatFailure::kNoCard}};
constexpr Word kFormatOutcomeWords[] = {{"gok", 0}, {"gfail", 1}, {"gnocard", 2}};
void RunFormatOutcome(int index)
{
    const FormatOutcome &outcome = kFormatOutcomes[index];
    if (FinishFormat(outcome.succeeded, outcome.failure)) {
        const SettingsData &data = Settings();
        settings::Apply(data, Status());
    } else {
        ESP_LOGW(kTag, "mock: no SD card is being formatted (press Format SD and confirm, or mock g5)");
    }
}

// `mock w1`..`w10` open Wi-Fi in the variant's state over Home (w8 the wait toast, w9 the done toast, w10 the refused password's error toast).
void RunWifi(int value)
{
    Use(static_cast<WifiVariant>(value));
    sticky::Close();
    router::PopToRoot();
    router::PushRoute("settings.wifi");
}
// `wok`, `wauth`, `wgone` and `wfail` land the outcome of the join a press on Connect (or w8) started: joined, the password refused, the network not found, or failed for no reason the logic knows.
struct JoinOutcome {
    bool succeeded;
    ConnectFailure failure;
};
constexpr JoinOutcome kJoinOutcomes[] = {{true, ConnectFailure::kGeneric}, {false, ConnectFailure::kPassword}, {false, ConnectFailure::kNotFound}, {false, ConnectFailure::kGeneric}};
constexpr Word kJoinOutcomeWords[] = {{"wok", 0}, {"wauth", 1}, {"wgone", 2}, {"wfail", 3}};
void RunJoinOutcome(int index)
{
    const JoinOutcome &outcome = kJoinOutcomes[index];
    if (FinishConnect(outcome.succeeded, outcome.failure)) {
        wifi::Apply(Wifi(), Status());
    } else {
        ESP_LOGW(kTag, "mock: no join is running (press Connect on a network, or mock w8)");
    }
}
// `wsok`, `wsnone` and `wsfail` land the scan a press on Scan started: the networks found, none, or the scan failed.
constexpr ScanResult kScanResults[] = {ScanResult::kFound, ScanResult::kNone, ScanResult::kFailed};
constexpr Word kScanResultWords[] = {{"wsok", 0}, {"wsnone", 1}, {"wsfail", 2}};
void RunScanResult(int index)
{
    if (FinishScan(kScanResults[index])) {
        wifi::Apply(Wifi(), Status());
    } else {
        ESP_LOGW(kTag, "mock: no scan is running (press Scan, or mock w3)");
    }
}

// `wnet` opens the network details page over Wi-Fi in W1 (Home Studio in use); `wdrop` drops that network as a lost signal does, with no Disconnect toast: the page keeps its name and
// status and loses the rest; `wdeny` makes the next Forget refused, the page's error frame.
constexpr Word kNetworkWords[] = {{"wnet", 0}, {"wdrop", 1}, {"wdeny", 2}};
void RunNetwork(int index)
{
    if (index == 0) {
        Use(WifiVariant::kW1);
        sticky::Close();
        router::PopToRoot();
        router::PushRoute("settings.wifi");
        router::PushRoute("settings.wifi.network");
    } else if (index == 1) {
        if (Disconnect()) {  // with the live model on, a real Disconnect: the network is left, its password kept
            MarkDisconnectTold();
            wifi::Apply(Wifi(), Status());
        } else {
            ESP_LOGW(kTag, "mock: no network is in use to drop (try mock wnet)");
        }
    } else {
        RefuseForgets(true);
        ESP_LOGI(kTag, "mock: the next Forget is refused (the mock's; the live model's goes to the service)");
    }
}

// `mock t1`..`t10` open Time in the variant's state over Home (t4 the wait toast and Save disabled, t5 the synced toast, t6 the failed sync's, t7 the saved toast, t8 the failed save's). The numbered
// `t` words are a letter and a digit; Vibe check's `tok`, `tfail` and `tlimit` are named words, so the two never meet.
void RunTime(int value)
{
    Use(static_cast<TimeVariant>(value));
    sticky::Close();
    router::PopToRoot();
    router::PushRoute("settings.time");
}
// `tsok` and `tsfail` arm the next Save with no Wi-Fi to succeed or to fail: a save lands at once, so there is no wait for a word to land.
void RunTimeSave(int index)
{
    SetNextSaveFails(index == 1);
    ESP_LOGI(kTag, "mock: the next Save with no Wi-Fi %s", index == 1 ? "fails" : "succeeds");
}
// `tyok` and `tyfail` land the sync Save started with Wi-Fi connected (or t4): the network answered, or it did not.
void RunTimeSync(int index)
{
    if (FinishTimeSync(index == 0)) {
        const TimeData &data = Time();
        time_page::Apply(data, Status());
    } else {
        ESP_LOGW(kTag, "mock: no time sync is running (press Save with Wi-Fi connected, or mock t4)");
    }
}
// `tnet` is the network's time arriving with no press, as a reconnect's sync gives it: the rollers follow it and no toast shows.
void RunTimeNetwork(int)
{
    if (NetworkTime()) {
        const TimeData &data = Time();
        time_page::Apply(data, Status());
    } else {
        ESP_LOGW(kTag, "mock: Wi-Fi is not connected, so no network time arrives (try mock t1)");
    }
}
// `mock o1`..`o8` open Welcome in the variant's state over Home (o1 to o6 the first run on card 1 to 6, the flag unset), or over Settings (o7 and o8 Setup guide on card 1 and card 6). The numbered
// `o` words are a letter and a digit; the named `ok` is Summary's, so the two never meet.
void RunWelcome(int value)
{
    const WelcomeVariant variant = static_cast<WelcomeVariant>(value);
    Use(variant);
    sticky::Close();
    router::PopToRoot();
    if (Welcome().from_settings) {
        router::PushRoute("settings");
    }
    router::PushRoute("welcome");
}
constexpr Word kTimeSaveWords[] = {{"tsok", 0}, {"tsfail", 1}};
constexpr Word kTimeSyncWords[] = {{"tyok", 0}, {"tyfail", 1}};
constexpr Word kTimeNetworkWords[] = {{"tnet", 0}};

template <size_t N>
constexpr Family Of(const Word (&words)[N], void (*run)(int value))
{
    return {.words = words, .count = N, .run = run};
}
constexpr Family kFamilies[] = {Of(kHomeWords, RunHome), Of(kSummaryOutcomeWords, RunSummaryOutcome), Of(kTranscribeOutcomeWords, RunTranscribeOutcome),
                                   Of(kNoteOutcomeWords, RunNoteTranscriptionOutcome), Of(kTodoOutcomeWords, RunTodoTranscriptionOutcome),
                                   Of(kDetailsOutcomeWords, RunDetailsOutcome), Of(kRecordSaveWords, RunRecordSave),
                                   Of(kRecordTranscriptionWords, RunRecordTranscription), Of(kFormatOutcomeWords, RunFormatOutcome),
                                   Of(kJoinOutcomeWords, RunJoinOutcome), Of(kScanResultWords, RunScanResult), Of(kNetworkWords, RunNetwork), Of(kTimeSaveWords, RunTimeSave),
                                   Of(kTimeSyncWords, RunTimeSync), Of(kTimeNetworkWords, RunTimeNetwork)};
constexpr Numbered kNumbered[] = {{'f', V(FollowupsVariant::kF7) + 1, RunFollowups},
                                  {'s', V(StickyVariant::kS6) + 1, RunSticky},
                                  {'u', V(SummaryVariant::kU14) + 1, RunSummary},
                                  {'v', V(IdeasVariant::kV13) + 1, RunIdeas},
                                  {'n', V(NotesVariant::kN12) + 1, RunNotes},
                                  {'d', V(TodosVariant::kD12) + 1, RunTodos},
                                  {'i', V(DetailsVariant::kI8) + 1, RunDetails},
                                  {'r', V(RecordVariant::kR12) + 1, RunRecord},
                                  {'g', V(SettingsVariant::kG7) + 1, RunSettings},
                                  {'w', V(WifiVariant::kW10) + 1, RunWifi},
                                  {'t', V(TimeVariant::kT10) + 1, RunTime},
                                  {'o', V(WelcomeVariant::kO8) + 1, RunWelcome}};

// The variant a numbered word names, as an index: `letter`, then a number from 1 to `count` in plain digits ("u7", "u14"; never "u07", "u0" or "u15"). -1 when it is not one.
int NumberOf(const char *arg, char letter, int count)
{
    if (arg == nullptr || arg[0] != letter || arg[1] < '1' || arg[1] > '9') {
        return -1;
    }
    int number = 0;
    for (const char *digit = arg + 1; *digit != '\0'; ++digit) {
        if (*digit < '0' || *digit > '9' || number > count) {
            return -1;
        }
        number = number * 10 + (*digit - '0');
    }
    return number <= count ? number - 1 : -1;
}

// Runs a word's runner under the display's lock; when the lock is not taken it logs that and shows nothing. A mock word
// puts the mock's variants in front of the live data only once the lock is held, so a refused lock forces nothing.
void Locked(const char *word, void (*run)(int value), int value, bool force_mock = false)
{
    if (!lvgl_display::Lock()) {
        ESP_LOGW(kTag, "mock: the display's lock was not taken; %s not shown", word);
        return;
    }
    if (force_mock) {
        ForceMock(true);
    }
    run(value);
    lvgl_display::Unlock();
}

// The bench word `mock p1|p2|p3|e|n|f1..f7|s1|s2|s3|s4|s5|s6|u1..u14|ok|fail|limit|queue|v1..v13|tok|tfail|tlimit|n1..n12|ntok|ntfail|ntlimit|d1..d12|dtok|dtfail|dtlimit|i1..i8|itok|itfail|itlimit|r1..r12|rok|rfail|rtok|rtfail|rtlimit|g1..g7|gok|gfail|gnocard|w1..w10|wok|wauth|wgone|wfail|wsok|wsnone|wsfail|wnet|wdrop|wdeny|t1..t10|tsok|tsfail|tyok|tyfail|tnet|o1..o8`:
// shows Home, Follow-ups, the Sticky, Summary, Vibe check, Notes, To-dos, Details, Record, Settings, Wi-Fi, Time or Welcome in one of the mock model's variants, so the glass can be photographed in each; `tyok` and `tyfail` land
// the sync Time's Save started with Wi-Fi connected (or t4), `tnet` is the network's time arriving with no press, and `tsok` and `tsfail` arm the next Save with no Wi-Fi to succeed or fail; `gok`, `gfail` and `gnocard` land
// the outcome of the format Settings' Format SD started (press it and confirm, or g5); `wok`, `wauth`, `wgone` and `wfail` land the outcome of the join Wi-Fi's Connect started (or w8), and `wsok`, `wsnone` and
// `wsfail` that of the scan its Scan started (or w3); `wnet` opens the network details page over Wi-Fi, `wdrop` drops its network and `wdeny` refuses its next Forget; `rok` and `rfail` land
// the write of a recording being saved and `rtok`, `rtfail` and `rtlimit` the transcription after it; `ok`, `fail`,
// `limit` and `queue` land the outcome of the request Summary's button started, `tok`, `tfail` and `tlimit` that of the transcription Vibe check's Transcribe started,
// `ntok`, `ntfail` and `ntlimit` that of the one Notes shows in n5, `dtok`, `dtfail` and `dtlimit` that of the one To-dos shows in d5, and `itok`, `itfail` and `itlimit` that of the
// one Details shows in i4 or starts from i3. Goes with the mock model when the logic is ported (FOLLOUP_UI_PORT §4).
void ConsoleMock(const char *arg)
{
    // `mock live` gives the screens the live data back: every screen above Home goes, and Home is redrawn from it
    // (FOLLOUP_UI_PORT §19).
    if (arg != nullptr && std::strcmp(arg, "live") == 0) {
        if (!HasLive()) {
            ESP_LOGW(kTag, "mock live: no live data on this build");
            return;
        }
        Locked(arg, [](int) {
            ForceMock(false);
            sticky::Close();
            router::PopToRoot();
            home::Apply(Home(), Status());
        }, 0);
        return;
    }
    // Any other word shows the mock's variants in front of the live data until `mock live` or the next boot.
    for (const Numbered &family : kNumbered) {
        if (const int variant = NumberOf(arg, family.letter, family.count); variant >= 0) {
            Locked(arg, family.run, variant, true);
            return;
        }
    }
    for (const Family &family : kFamilies) {
        for (size_t i = 0; i < family.count; ++i) {
            if (arg != nullptr && std::strcmp(arg, family.words[i].word) == 0) {
                Locked(arg, family.run, family.words[i].value, true);
                return;
            }
        }
    }
    ESP_LOGW(kTag,
             "mock: unknown variant \"%s\" (try: mock p1|p2|p3|e|n|f1..f7|s1|s2|s3|s4|s5|s6|u1..u14|ok|fail|limit|queue|v1..v13|tok|tfail|tlimit|n1..n12|ntok|ntfail|ntlimit|d1..d12|dtok|dtfail|dtlimit|i1..i8|itok|itfail|itlimit|r1..r12|rok|rfail|rtok|rtfail|rtlimit|g1..g7|gok|gfail|gnocard|w1..w10|wok|wauth|wgone|wfail|wsok|wsnone|wsfail|wnet|wdrop|wdeny|t1..t10|tsok|tsfail|tyok|tyfail|tnet|o1..o8)",
             arg != nullptr ? arg : "");
}

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, AddRoutes);
    app_hooks::OnHomeBuilt(home::Build);
    app_hooks::OnHomeEntered(home::Enter);
    // The first run shows Welcome instead of Home: Home's first entry is inside the shell's SetRoot, before the first refresh (FOLLOUP_UI_PORT §18).
    app_hooks::OnHomeEntered(welcome::OpenAtFirstEntry);
    record::Install();
    power_off::Install();
    app_hooks::OnConsoleWord("mock", ConsoleMock);
    auto_sleep::Install();
#ifdef FOLLOUP_LIVE_MODEL
    live_model::Install();
    live_sleep::Install();  // slice 6: auto-sleep's board side (FOLLOUP_UI_PORT §19)
    mic_bench::Install();   // slice 3: the bench word `mic`, on the device with the live model (FOLLOUP_UI_PORT §19)
#endif
}

}  // namespace folloup
