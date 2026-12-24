// Host test of folloup's own feature file (components/folloup/folloup.cpp) on LVGL's real objects, the real widgets and the real router, on the
// computer with no board: Install() registers Home's two steps, the routes' boot step and auto-sleep's console word `sleep` with app_hooks, and the
// shell's Seal(), root and first entry then work as on the board — the first run leaves Welcome on top of Home. A screen's late delete, as the router
// frees a screen it replaced, leaves the toast callback of the screen that replaced it.
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/app_shell/screen_home.cpp components/folloup/folloup.cpp components/folloup/followups.cpp components/folloup/notes.cpp components/folloup/todos.cpp components/folloup/timeline_page.cpp components/folloup/news.cpp components/folloup/home.cpp components/folloup/footer.cpp components/folloup/sticky.cpp components/folloup/card.cpp components/folloup/summary.cpp components/folloup/details.cpp components/folloup/vibe.cpp components/folloup/request_button.cpp components/folloup/record.cpp components/folloup/settings.cpp components/folloup/wifi.cpp components/folloup/network_details.cpp components/folloup/time_page.cpp components/folloup/mock_model.cpp components/folloup/welcome.cpp components/folloup/power_off.cpp components/folloup/auto_sleep.cpp
// Build and run: bash tests/host/run.sh folloup_lvgl

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "app_hooks.h"
#include "design_tokens.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/details.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/mock_model.h"
#include "../../components/folloup/notes.h"
#include "../../components/folloup/time_page.h"
#include "../../components/folloup/todos.h"
#include "../../components/folloup/vibe.h"
#include "../../components/folloup/welcome.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace folloup {
void Install();  // folloup.cpp's, which main's generated list calls
}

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
void SetOkHoldHandlers(void (*)(), void (*)()) {}
void SetUpOkChordHandler(void (*)()) {}
void AfterNextFrame(void (*)()) {}
void HoldInput(bool) {}
void SetPressGate(bool (*)(Press)) {}
esp_err_t SleepPanel() { return ESP_OK; }
void HoldGlass(bool) {}
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue) {}
bool Lock(uint32_t) { return true; }
void Unlock() {}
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
void OpenIdeas()
{
    folloup::Use(folloup::IdeasVariant::kV5);
    Open("vibe-check");
}
void OpenNotes()
{
    folloup::Use(folloup::NotesVariant::kN5);
    Open("notes");
}
void OpenTodos()
{
    folloup::Use(folloup::TodosVariant::kD5);
    Open("todos");
}
void OpenDetails()
{
    folloup::Use(folloup::DetailsVariant::kI4);
    Open("details", folloup::Details().item.recording_id);
}
void OpenTime()
{
    folloup::Use(folloup::TimeVariant::kT4);
    Open("settings.time");
}

// The first run, as the shell starts it and with no step registered by hand: after `Install()` and `Seal()`, SetRoot with the flag unset makes Home's first entry, which leaves Welcome on top
// of Home at depth 2 before any refresh (FOLLOUP_UI_PORT §18). Deleting `OnHomeEntered(welcome::OpenAtFirstEntry)` from `Install()` fails it. Welcome is left, the flag set, as the other tests expect.
void TestFirstRunWiring()
{
    folloup::Use(folloup::WelcomeVariant::kO1);
    const int flushes = s_flushes;
    Check(router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) == ESP_OK, "the root builds with Home's registered content");
    Check(router::Depth() == 2 && folloup::welcome::Root() != nullptr && lv_screen_active() == folloup::welcome::Root(), "at the first run Install()'s Home-entered step leaves Welcome on top of Home");
    // A guard, not the proof of the order: SetRoot never refreshes on the host. The depth check above proves Welcome is loaded first, and
    // welcome_lvgl_test's TestBoot compares the first refresh with card 1.
    Check(s_flushes == flushes, "SetRoot draws nothing itself");
    Check(folloup::welcome::Root() != nullptr && widgets::CarouselIndex(folloup::welcome::PartsNow().carousel) == 0, "Welcome opens on card 1");
    router::PopToRoot();
    folloup::MarkWelcomeSeen();
}

void TestInstall()
{
    std::printf("Install registers Home's steps and the word\n");
    folloup::Install();
    Check(app_hooks::ConsoleWordCount() == 1 && std::strcmp(app_hooks::ConsoleWord(0), "sleep") == 0, "the one console word is auto-sleep's `sleep`");
    app_hooks::Seal();
    // Seal() is the shell's: a second Install() after it is logged and ignored, so the table does not grow.
    folloup::Install();
    Check(app_hooks::ConsoleWordCount() == 1, "an Install() after Seal() adds no word");
    // The boot's routes, as the shell's `kBoardUp` step adds them: Welcome's push needs its route, and Install() alone must have wired the step that pushes it.
    app_hooks::RunBoot(app_hooks::Phase::kBoardUp);
    TestFirstRunWiring();
    Settle();
    Check(folloup::home::Row(0) != nullptr, "Home's rows are there: OnHomeBuilt ran Build");
    Check(lv_obj_get_child_count(lv_screen_active()) > 0, "the screen holds Home");
    Check(router::FindRoute("welcome") != nullptr, "the boot step registers the `welcome` route");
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
    TestToastGoneAcrossScreens();
    TestToastGoneDetails();
    TestToastGoneTime();
    std::printf("folloup: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
