// Host test of folloup's own feature file (components/folloup/folloup.cpp) on LVGL's real objects, the real widgets and the real router, on the
// computer with no board: Install() registers Home's two steps, the routes' boot step and auto-sleep's console word `sleep` with app_hooks, and the
// shell's Seal(), root and first entry then work as on the board — the first run leaves Welcome on top of Home. A screen's late delete, as the router
// frees a screen it replaced, leaves the toast callback of the screen that replaced it.
// With the services' headers folloup.cpp installs the live model, auto-sleep's board side (live_sleep) and the bench's
// `mic` word too; the live model runs over the world's stand-ins (tests/host/stand_ins/world.h), and each screen's wait
// is a request the person starts: Transcribe on Vibe check and Details, a recording saved as a note or a to-do with
// Gemini ready for Notes and To-dos, Save with Wi-Fi joined for Time (FOLLOUP_UI_PORT §6, step 3b). The microphone, the
// IMU, the chip's light sleep and the display's touch and tick calls live_sleep and mic_bench reach are stood in below.
// host-sources: @tests/host/stand_ins/live.sources
// host-sources: components/folloup/folloup.cpp components/folloup/live_sleep.cpp components/folloup/mic_bench.cpp
// host-sources: components/folloup/live_voice.cpp
// Build and run: bash tests/host/run.sh folloup_lvgl

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <regex>
#include <string>

#include "app_hooks.h"
#include "design_tokens.h"
#include "esp_log.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/details.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/notes.h"
#include "../../components/folloup/time_page.h"
#include "../../components/folloup/todos.h"
#include "../../components/folloup/vibe.h"
#include "../../components/folloup/welcome.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "board.h"
#include "devices.h"
#include "microphone_service.h"
#include "router/router.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace folloup {
void Install();  // folloup.cpp's, which main's generated list calls
}

using recording_archive_service::RecordingTag;

// --- What live_sleep and mic_bench reach on the board, which no screen here drives -------------------------------------------------
namespace board {
esp_err_t LightSleepUntilOk() { return ESP_OK; }
}  // namespace board
namespace devices {
esp_err_t ReadMotion(Motion *) { return ESP_ERR_NOT_FOUND; }
}  // namespace devices
namespace microphone_service {
esp_err_t Init() { return ESP_OK; }
bool IsInitialized() { return true; }
esp_err_t Enable() { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t Disable() { return ESP_OK; }
esp_err_t ReadSamples(int16_t *, size_t, size_t *samples_read, uint32_t)
{
    *samples_read = 0;
    return ESP_ERR_NOT_SUPPORTED;
}
uint8_t CalculateLevelPercent(const int16_t *, size_t) { return 0; }
uint8_t LastInputLevelPercent() { return 0; }
uint16_t SwingAboutMean(const int16_t *, size_t) { return 0; }
uint16_t LastInputSwing() { return 0; }
void LogDebugStatus() {}
bool IsEnabled() { return false; }
esp_err_t DiscardMs(uint32_t) { return ESP_OK; }
}  // namespace microphone_service
namespace recording_service {
void LogDebugStatus() {}
void RecordedClip::ForEachChunk(const std::function<void(const int16_t *, size_t)> &) const {}
}  // namespace recording_service
namespace recording_archive_service {
recording_service::RecordedClipPtr LoadClip(const std::string &) { return nullptr; }
}  // namespace recording_archive_service
uint32_t esp_rom_crc32_le(uint32_t crc, const uint8_t *, uint32_t) { return crc; }  // the bench's `mic dump` is not run here
// The wake word's listener, which live_voice reaches: a fake that never listens (FOLLOUP_UI_PORT §20).
// TestHandOver holds the microphone for s_held_polls of MicHeld's polls, as a listener finishing its block would.
namespace {
int s_held_polls = 0;
}  // namespace
namespace wake_word {
const char *Phrase() { return ""; }
bool StartListening() { return false; }
void StopListening() {}
bool MicHeld()
{
    if (s_held_polls < 0) {
        return true;  // never let go
    }
    if (s_held_polls > 0) {
        --s_held_polls;
        return true;
    }
    return false;
}
bool TakeHeard() { return false; }
}  // namespace wake_word
// The bench word `wake`, its registration alone: its trial and lines are wake_bench_test.cpp's.
namespace folloup::wake_bench {
void Install() {}
}  // namespace folloup::wake_bench

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
}  // namespace

namespace lvgl_display {
lv_group_t *Group() { return s_bound; }
void SetGroup(lv_group_t *group)
{
    s_bound = group;
    lv_indev_set_group(s_keys, group);
    lv_group_set_default(group);
}
void ClearGroup()
{
    lv_group_set_editing(s_bound, false);
    lv_group_remove_all_objs(s_bound);
}
void SetKeyReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_key_hook = hook; }
void SetTouchReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue) {}
esp_err_t SuspendTick(bool) { return ESP_OK; }
esp_err_t RestartTouch() { return ESP_OK; }
void HoldTouch(bool) {}
void PressButton(Button, bool, uint32_t) {}
}  // namespace lvgl_display

namespace {

constexpr int kW = 480, kH = 800;
uint8_t s_l8[kW * kH];
int s_failures = 0, s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

int s_flushes = 0;  // the glass's refreshes, for the first run's "nothing drawn before Welcome"
void Flush(lv_display_t *display, const lv_area_t *, uint8_t *)
{
    ++s_flushes;
    lv_display_flush_ready(display);
}
uint32_t Ticks() { return s_ms; }

void Settle()
{
    for (int i = 0; i < 8; ++i) {
        s_ms += 20;
        lv_timer_handler();
    }
    lv_obj_update_layout(lv_screen_active());
}

// A button goes down and up, as the router's key read sees it: the press observer runs, as a person's press does.
void KeyDown()
{
    lv_indev_data_t down{}, up{};
    down.state = LV_INDEV_STATE_PRESSED;
    up.state = LV_INDEV_STATE_RELEASED;
    s_key_hook(s_keys, &down);
    s_key_hook(s_keys, &up);
}

// A screen opened afresh over Home, as Home's row opens it: the one on top is replaced, and the router frees it late.
void Open(const char *route, const char *param = nullptr)
{
    router::PopToRoot();
    Check(router::PushRoute(route, param) == ESP_OK, std::string(route) + " opens");
    Settle();
}
// The world the screens are drawn from: Sunday 29 November 2026 at 10:42 AM, a card holding an idea and a note with no
// transcript yet and a to-do and a note with theirs, and the session saving a clip to the card and starting its
// transcription with the save, as it does with Gemini ready. Wi-Fi joins and Gemini's key is accepted once the screens
// are up (JoinNetwork).
constexpr const char *kAudioIdea = "20261129-091500-ab01";
constexpr const char *kAudioNote = "20261129-081000-ab02";
void SetWorld()
{
    world::Reset();
    world::onboarded_stored = false;  // the first run: Welcome was never finished
    world::clock_valid = true;
    world::now = world::At(2026, 11, 29, 10, 42);
    world::percent = 82;
    world::listing = {
        world::Recording(kAudioIdea, RecordingTag::kIdea, world::At(2026, 11, 29, 9, 15), 4000, ""),
        world::Recording(kAudioNote, RecordingTag::kNote, world::At(2026, 11, 29, 8, 10), 3000, ""),
        world::Recording("20261128-180000-ab03", RecordingTag::kTask, world::At(2026, 11, 28, 18, 0), 6000,
                         "Send Maya the revised budget"),
        world::Recording("20261128-170000-ab04", RecordingTag::kNote, world::At(2026, 11, 28, 17, 0), 5000,
                         "Water the plants"),
    };
    world::gemini_ready = true;
    world::tag_writes_card = true;
    world::tag_transcribes = true;
}

void JoinNetwork()
{
    world::wifi.connected = true;
    world::wifi.ssid = "Home";
    world::wifi.saved_ssid = "Home";
    world::wifi.has_saved_credentials = true;
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.20");
    world::GeminiEvent();
    Settle();
}

// The transcription running ends with no words, as a failed one does: the recording stays audio only, and the next
// screen's request may start (one runs at a time).
void EndTranscription()
{
    if (world::transcription_in_flight) {
        world::TranscriptionEnds("", "UNAVAILABLE");
        Settle();
    }
}

// A control is chosen, as a tap on it is.
void Tap(lv_obj_t *control)
{
    Check(control != nullptr, "the control is there to tap");
    if (control != nullptr) {
        lv_obj_send_event(control, LV_EVENT_CLICKED, nullptr);
        Settle();
    }
}

// A recording made over the screen on top and saved as `option` (0 Note, 1 To-do) on the "Save recording as" sheet:
// OK held, the session holding a clip to tag at the release, the sheet's row chosen, the wait's frame drawn and the
// write landing — the session starts its transcription with the save, the deck's own request.
void RecordAndSave(int option)
{
    world::ok_hold_start();
    Settle();
    world::session.phase = recording_session_service::Phase::kAwaitingTagSelection;  // a clip long enough to keep
    world::ok_hold_end();
    Settle();
    Check(widgets::SelectSheetOpen(), "the release opens \"Save recording as\"");
    lv_group_t *g = lvgl_display::Group();
    for (int i = 0; i < option; ++i) {
        lv_group_focus_next(g);
    }
    Tap(lv_group_get_focused(g));
    world::DrawFrame();  // "Saving…" is whole on the glass: the clip is written
    Settle();
}

constexpr folloup::TranscribePhase kStarted = folloup::TranscribePhase::kStarted;

void OpenIdeas()
{
    EndTranscription();
    Open("vibe-check");
    Tap(folloup::vibe::PartsNow().transcribe);  // Transcribe on the idea with no transcript
    Check(folloup::Ideas().transcribe.phase == kStarted && world::transcribing_id == kAudioIdea,
          "Vibe check's Transcribe began the idea's transcription through the session");
}
void OpenNotes()
{
    EndTranscription();
    Open("notes");
    RecordAndSave(0);
    Check(folloup::Notes().transcribe.phase == kStarted && world::transcription_in_flight,
          "a recording saved as a note: Notes' request runs, as the session began it with the save");
}
void OpenTodos()
{
    EndTranscription();
    Open("todos");
    RecordAndSave(1);
    Check(folloup::Todos().transcribe.phase == kStarted && world::transcription_in_flight,
          "a recording saved as a to-do: To-dos' request runs, as the session began it with the save");
}
void OpenDetails()
{
    EndTranscription();
    Open("details", kAudioNote);
    Tap(folloup::details::PartsNow().transcribe);  // Transcribe on the note with no transcript
    Check(folloup::Details().transcribe.phase == kStarted && world::transcribing_id == kAudioNote,
          "Details' Transcribe began the note's transcription through the session");
}
// Sync with Wi-Fi joined asks the network for the time; a sync that still runs is shown by a Time built afresh.
void OpenTime()
{
    Open("settings.time");
    if (folloup::Time().sync.phase != folloup::TimePhase::kStarted) {
        Tap(folloup::time_page::PartsNow().sync);
    }
}

// The first run, as the shell starts it and with no step registered by hand: after `Install()` and `Seal()`, SetRoot with the flag unset makes Home's first entry, which leaves Welcome on top
// of Home at depth 2 before any refresh (FOLLOUP_UI_PORT §18). Deleting `OnHomeEntered(welcome::OpenAtFirstEntry)` from `Install()` fails it. Welcome is left, the flag set, as the other tests expect.
void TestFirstRunWiring()
{
    Check(!folloup::Welcome().seen, "NVS holds no onboarded flag: the live model reads the first run");
    const int flushes = s_flushes;
    Check(router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) == ESP_OK, "the root builds with Home's registered content");
    Check(router::Depth() == 2 && folloup::welcome::Root() != nullptr && lv_screen_active() == folloup::welcome::Root(), "at the first run Install()'s Home-entered step leaves Welcome on top of Home");
    // A guard, not the proof of the order: SetRoot never refreshes on the host. The depth check above proves Welcome is loaded first, and
    // welcome_lvgl_test's TestBoot compares the first refresh with card 1.
    Check(s_flushes == flushes, "SetRoot draws nothing itself");
    Check(folloup::welcome::Root() != nullptr && widgets::CarouselIndex(folloup::welcome::PartsNow().carousel) == 0, "Welcome opens on card 1");
    router::PopToRoot();
    folloup::MarkWelcomeSeen();  // Welcome finished, as its Done or Skip marks it
    Check(world::onboarded_stored && world::onboarded_value == 1 && folloup::Welcome().seen,
          "Welcome finished: the flag is kept in NVS, and the live model reads it seen");
}

// The hand-over's two lines, from live_voice's Release through the model, matched by the stress walk's own patterns,
// read from tests/bench/wake_walk.py: a reworded line fails here, not as a walk that silently counts none (WAKE_WORD §11.3).
std::string s_log;
void CaptureLog(const char *, const char *line) { s_log += line; }

std::string WalkPattern(const char *name)
{
    std::FILE *f = std::fopen("tests/bench/wake_walk.py", "r");
    std::string text;
    if (f != nullptr) {
        char buf[4096];
        for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) {
            text.append(buf, n);
        }
        std::fclose(f);
    }
    std::smatch m;
    const std::regex line(std::string(name) + R"re( = re\.compile\(r"([^"]+)"\))re");
    return std::regex_search(text, m, line) ? m[1].str() : std::string();
}

void TestHandOver()
{
    std::printf("A hold's stop logs the hand-over in the walk's words\n");
    const std::string released = WalkPattern("RELEASED");
    const std::string kept = WalkPattern("KEPT");
    Check(!released.empty() && !kept.empty(), "the walk's RELEASED and KEPT patterns are in tests/bench/wake_walk.py");
    host_stub::g_log_hook = CaptureLog;
    std::smatch m;
    s_log.clear();
    s_held_polls = 2;  // two 5 ms polls, then free
    folloup::ReleaseWakeWordMic();
    Check(std::regex_search(s_log, m, std::regex(released)) && m[1] == "10", "let go after two polls: the walk reads 10 ms (" + s_log + ")");
    s_log.clear();
    s_held_polls = -1;
    folloup::ReleaseWakeWordMic();
    Check(std::regex_search(s_log, m, std::regex(kept)) && m[1] == "400" && !std::regex_search(s_log, std::regex(released)),
          "never let go: the walk reads kept past 400 ms, and no hand-over (" + s_log + ")");
    s_held_polls = 0;
    host_stub::g_log_hook = nullptr;
}

void TestInstall()
{
    std::printf("Install registers Home's steps and the word\n");
    folloup::Install();
    // The stress walk's `route` first, then auto-sleep's `sleep`, the live model's words and the bench's `mic`, which
    // folloup.cpp installs with the services' headers.
    const char *const kWords[] = {"route", "sleep", "clock", "welcome", "gemini", "wifi", "mic"};
    const size_t words = app_hooks::ConsoleWordCount();
    bool all = words == sizeof kWords / sizeof kWords[0];
    for (size_t i = 0; all && i < words; ++i) {
        all = std::strcmp(app_hooks::ConsoleWord(i), kWords[i]) == 0;
    }
    Check(all, "the console words are the stress walk's `route`, auto-sleep's `sleep`, the live model's clock, welcome, gemini and wifi, and the bench's mic (" + std::to_string(words) + ")");
    // live_voice's Install registers its step and reads nothing: Mic and Wake word come from NVS at `kBoardUp` (FOLLOUP_UI_PORT §20).
    Check(world::voice_reads == 0, "Install() reads no voice setting: it only registers");
    app_hooks::Seal();
    // Seal() is the shell's: a second Install() after it is logged and ignored, so the table does not grow.
    folloup::Install();
    Check(app_hooks::ConsoleWordCount() == words, "an Install() after Seal() adds no word");
    // The boot's steps over the world, as the shell runs them: the routes at `kBoardUp` (Welcome's push needs its route, and Install() alone must have wired the step that pushes it),
    // the clock, the card and the first-run flag read, then `kReady`'s.
    SetWorld();
    world::LiveInstalled();
    world::Boot();
    Check(world::voice_reads == 1, "the boot's `kBoardUp` step reads Mic and Wake word once");
    Check(folloup::Voice().mic && folloup::Voice().wake_word, "none kept yet: a new Sticky's, both on");
    TestHandOver();
    TestFirstRunWiring();
    Settle();
    Check(folloup::home::Row(0) != nullptr, "Home's rows are there: OnHomeBuilt ran Build");
    Check(lv_obj_get_child_count(lv_screen_active()) > 0, "the screen holds Home");
    Check(router::FindRoute("welcome") != nullptr, "the boot step registers the `welcome` route");
    // `route` pushes a route by id, pops it and goes home, on LVGL's task at its next pass; an id nobody registered is
    // refused, and a bare `route` answers its usage instead of faulting.
    const size_t before = router::Depth();
    app_hooks::RunConsoleWord("route settings");
    Check(router::Depth() == before, "route waits for LVGL's task, never pushing on the console's");
    Settle();
    Check(router::Depth() == before + 1, "route settings pushes Settings");
    app_hooks::RunConsoleWord("route back");
    Settle();
    Check(router::Depth() == before, "route back pops it");
    app_hooks::RunConsoleWord("route settings");
    app_hooks::RunConsoleWord("route settings.time");
    app_hooks::RunConsoleWord("route home");
    Settle();
    Check(router::Depth() == before, "route home goes back to Home from two screens deep");
    app_hooks::RunConsoleWord("route nowhere");
    Settle();
    Check(router::Depth() == before, "an id nobody registered pushes nothing");
    app_hooks::RunConsoleWord("route");
    app_hooks::RunConsoleWord("route ");
    Settle();
    Check(router::Depth() == before, "a bare route, with or without a space, pushes nothing and does not fault");
}

// While a format runs `route` is dropped as a press is, and answers busy: nothing leaves Settings or covers it until the outcome ("This should not be
// possible during a SD format", the person, 2026-12-28; FOLLOUP_UI_PORT §19, Settings' storage and Format SD). From Home, after TestInstall.
void TestRouteWhileFormatting()
{
    std::printf("`route` leaves Settings on top while a format runs\n");
    const size_t before = router::Depth();
    app_hooks::RunConsoleWord("route settings");
    Settle();
    const size_t on_settings = router::Depth();
    const lv_obj_t *settings_screen = lv_screen_active();
    Check(on_settings == before + 1 && folloup::StartFormat() && folloup::Formatting(), "on Settings, a format starts as its dialog's Format starts it");
    world::DrawFrame();  // the wait whole on the glass: the card is asked
    Settle();
    for (const char *word : {"route back", "route home", "route settings.time"}) {
        app_hooks::RunConsoleWord(word);
        Settle();
        Check(router::Depth() == on_settings && lv_screen_active() == settings_screen && !router::OverlayOpen(),
              std::string("while it runs, `") + word + "` leaves Settings on top, uncovered");
    }
    world::formatting = false;
    world::FormatStep(storage_service::OperationPhase::kFailed, ESP_FAIL);  // a failure scans the card again, so the checks after keep its recordings
    world::Poll();
    Settle();
    Check(!folloup::Formatting(), "the format's outcome lands");
    app_hooks::RunConsoleWord("route home");
    Settle();
    Check(router::Depth() == before, "then route home goes back to Home");
}

// While the card is scanned `route` is dropped as a press is, too (APP_ARCHITECTURE §12, Scan files). From Home.
void TestRouteWhileScanning()
{
    std::printf("`route` leaves Settings on top while the card is scanned\n");
    const size_t before = router::Depth();
    app_hooks::RunConsoleWord("route settings");
    Settle();
    const size_t on_settings = router::Depth();
    const lv_obj_t *settings_screen = lv_screen_active();
    Check(on_settings == before + 1 && folloup::StartFileScan() && folloup::FileScanning(),
          "on Settings, a scan starts as Scan files starts it");
    world::DrawFrame();
    Settle();
    for (const char *word : {"route back", "route home", "route settings.time"}) {
        app_hooks::RunConsoleWord(word);
        Settle();
        Check(router::Depth() == on_settings && lv_screen_active() == settings_screen && !router::OverlayOpen(),
              std::string("while it scans, `") + word + "` leaves Settings on top, uncovered");
    }
    world::ScanEnds(recording_archive_service::ScanOutcome::kDone, 1);
    world::Poll();
    Settle();
    Check(!folloup::FileScanning(), "the scan's outcome lands");
    app_hooks::RunConsoleWord("route home");
    Settle();
    Check(router::Depth() == before, "then route home goes back to Home");
}

void TestToastGoneAcrossScreens()
{
    std::printf("a retired screen's late delete keeps the next screen's toast callback\n");
    constexpr int32_t kLowest = 700;
    const auto wait_returns = [](lv_obj_t *root, const std::string &who) {
        Check(widgets::ToastShowing() && lv_label_get_text(widgets::ToastNow().words) == std::string("Transcribing\xE2\x80\xA6"), who + ": the wait shows");
        widgets::ShowToast(root, widgets::ToastKind::kError, "Try again.", kLowest);
        Check(lv_label_get_text(widgets::ToastNow().words) == std::string("Try again."), who + ": an outcome replaces the wait");
        KeyDown();
        Settle();
        Check(widgets::ToastShowing() && lv_label_get_text(widgets::ToastNow().words) == std::string("Transcribing\xE2\x80\xA6"),
              who + ": at the press the wait comes back while the transcription runs");
    };

    // Vibe check, then Notes over Home: PopToRoot, PushRoute, then the router's deferred free of Vibe check.
    OpenIdeas();
    Check(folloup::vibe::PartsNow().root != nullptr, "Vibe check is up");
    OpenNotes();
    Check(folloup::vibe::PartsNow().root == nullptr && folloup::notes::Root() != nullptr, "Vibe check was freed late and Notes is up");
    wait_returns(folloup::notes::Root(), "Notes after Vibe check");

    // The reverse: Notes, then Vibe check.
    OpenIdeas();
    Check(folloup::notes::Root() == nullptr && folloup::vibe::PartsNow().root != nullptr, "Notes was freed late and Vibe check is up");
    wait_returns(folloup::vibe::PartsNow().root, "Vibe check after Notes");

    // To-dos after Notes, after Vibe check, and the reverses: each screen's late delete leaves the next one's callback, and a to-do's wait comes back.
    OpenNotes();
    OpenTodos();
    Check(folloup::notes::Root() == nullptr && folloup::todos::Root() != nullptr, "Notes was freed late and To-dos is up");
    wait_returns(folloup::todos::Root(), "To-dos after Notes");
    OpenNotes();
    Check(folloup::todos::Root() == nullptr && folloup::notes::Root() != nullptr, "To-dos was freed late and Notes is up");
    wait_returns(folloup::notes::Root(), "Notes after To-dos");
    OpenIdeas();
    OpenTodos();
    Check(folloup::vibe::PartsNow().root == nullptr && folloup::todos::Root() != nullptr, "Vibe check was freed late and To-dos is up");
    wait_returns(folloup::todos::Root(), "To-dos after Vibe check");
    OpenIdeas();
    Check(folloup::todos::Root() == nullptr && folloup::vibe::PartsNow().root != nullptr, "To-dos was freed late and Vibe check is up");
    wait_returns(folloup::vibe::PartsNow().root, "Vibe check after To-dos");
}

// Details owns its callback too: after Notes, and Notes after it, each late delete leaves the next screen's callback.
void TestToastGoneDetails()
{
    const auto wait_returns = [](lv_obj_t *root, const std::string &who) {
        Check(widgets::ToastShowing() && lv_label_get_text(widgets::ToastNow().words) == std::string("Transcribing\xE2\x80\xA6"), who + ": the wait shows");
        widgets::ShowToast(root, widgets::ToastKind::kError, "Try again.", 700);
        KeyDown();
        Settle();
        Check(widgets::ToastShowing() && lv_label_get_text(widgets::ToastNow().words) == std::string("Transcribing\xE2\x80\xA6"), who + ": at the press the wait comes back");
    };
    OpenNotes();
    OpenDetails();
    Check(folloup::notes::Root() == nullptr && folloup::details::PartsNow().root != nullptr, "Notes was freed late and Details is up");
    wait_returns(folloup::details::PartsNow().root, "Details after Notes");
    OpenNotes();
    Check(folloup::details::PartsNow().root == nullptr && folloup::notes::Root() != nullptr, "Details was freed late and Notes is up");
    wait_returns(folloup::notes::Root(), "Notes after Details");
}

// Time owns its callback too: its late delete leaves the next screen's, a screen that covers it leaves it Time's again on return, and the sync's wait comes back at a press after an outcome replaced it.
void TestToastGoneTime()
{
    std::printf("Time's late delete keeps the next screen's toast callback, and its wait comes back after a cover\n");
    const auto wait_returns = [](lv_obj_t *root, const std::string &who, const char *wait) {
        Check(widgets::ToastShowing() && lv_label_get_text(widgets::ToastNow().words) == std::string(wait), who + ": the wait shows");
        widgets::ShowToast(root, widgets::ToastKind::kError, "Try again.", 700);
        Check(lv_label_get_text(widgets::ToastNow().words) == std::string("Try again."), who + ": an outcome replaces the wait");
        KeyDown();
        Settle();
        Check(widgets::ToastShowing() && lv_label_get_text(widgets::ToastNow().words) == std::string(wait), who + ": at the press the wait comes back while the request runs");
    };
    const char *const kSync = "Syncing time\xE2\x80\xA6";
    OpenTime();
    Check(folloup::time_page::Root() != nullptr && folloup::Time().sync.phase == folloup::TimePhase::kStarted, "Time is up with a sync running");
    wait_returns(folloup::time_page::Root(), "Time", kSync);
    // Notes covers Time and Time is back: the callback is Time's again.
    Check(router::PushRoute("notes") == ESP_OK, "Notes opens over Time");
    Settle();
    Check(router::Depth() == 3, "Time is covered, not freed");
    router::Pop();
    Settle();
    Check(router::Depth() == 2 && folloup::time_page::Root() != nullptr, "Time is back on top");
    wait_returns(folloup::time_page::Root(), "Time after Notes covered it", kSync);
    // Notes replaces Time: the late delete of Time's root leaves Notes' callback.
    OpenNotes();
    Check(folloup::time_page::Root() == nullptr && folloup::notes::Root() != nullptr, "Time was freed late and Notes is up");
    const auto notes_wait = [](lv_obj_t *root) {
        Check(widgets::ToastShowing() && lv_label_get_text(widgets::ToastNow().words) == std::string("Transcribing\xE2\x80\xA6"), "Notes after Time: the wait shows");
        widgets::ShowToast(root, widgets::ToastKind::kError, "Try again.", 700);
        KeyDown();
        Settle();
        Check(widgets::ToastShowing() && lv_label_get_text(widgets::ToastNow().words) == std::string("Transcribing\xE2\x80\xA6"), "Notes after Time: at the press the wait comes back");
    };
    notes_wait(folloup::notes::Root());
    // The reverse: Time replaces Notes.
    OpenTime();
    Check(folloup::notes::Root() == nullptr && folloup::time_page::Root() != nullptr, "Notes was freed late and Time is up");
    wait_returns(folloup::time_page::Root(), "Time after Notes", kSync);
}

}  // namespace

int main()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("folloup test: LVGL took no more memory\n");
            return 1;
        }
    }
    lv_tick_set_cb(Ticks);
    lv_display_t *display = lv_display_create(kW, kH);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, s_l8, nullptr, sizeof s_l8, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, Flush);
    lv_display_set_theme(display, nullptr);
    s_keys = lv_indev_create();
    lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(s_keys, [](lv_indev_t *, lv_indev_data_t *data) { data->state = LV_INDEV_STATE_RELEASED; });
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("folloup test: ui or the router did not start\n");
        return 1;
    }
    TestInstall();
    TestRouteWhileFormatting();
    TestRouteWhileScanning();
    JoinNetwork();  // Transcribe and the time's sync need Wi-Fi joined and Gemini's key accepted
    Check(folloup::Status().wifi == widgets::WifiState::kConnected && folloup::Status().gemini_ready,
          "Wi-Fi joined and Gemini ready, as the services told the live model");
    TestToastGoneAcrossScreens();
    TestToastGoneDetails();
    TestToastGoneTime();
    std::printf("folloup: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
