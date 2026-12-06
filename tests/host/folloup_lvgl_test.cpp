// Host test of folloup's own feature file (components/folloup/folloup.cpp) on LVGL's real objects, the real widgets and the real router, on the
// computer with no board: Install() registers Home's two steps and one console word with app_hooks, and the shell's Seal(), root and read of the
// word then work as on the board; the word `mock p1|p2|p3|e|n` takes the router to Home, applies that variant's data and status and holds the LVGL lock
// across it; a word that is not one of the five, a bare `mock` and a longer word that merely begins with `mock` change nothing, and the lock is
// never taken for them; and a lock that cannot be had leaves Home as it was.
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/app_shell/screen_home.cpp components/folloup/folloup.cpp components/folloup/followups.cpp components/folloup/home.cpp components/folloup/footer.cpp components/folloup/sticky.cpp components/folloup/card.cpp components/folloup/summary.cpp components/folloup/vibe.cpp components/folloup/request_button.cpp components/folloup/mock_model.cpp
// Build and run: bash tests/host/run.sh folloup_lvgl

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "app_hooks.h"
#include "design_tokens.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/followups.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/mock_model.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/vibe.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace folloup {
void Install();  // folloup.cpp's, which main's generated list calls
}

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
int s_full_requests = 0;
int s_locks = 0, s_unlocks = 0;
bool s_lock_fails = false;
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
void SetKeyReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetTouchReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() { ++s_full_requests; }
void PlayCue(Cue) {}
bool Lock(uint32_t) { ++s_locks; return !s_lock_fails; }
void Unlock() { ++s_unlocks; }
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

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *) { lv_display_flush_ready(display); }
uint32_t Ticks() { return s_ms; }

void Settle()
{
    for (int i = 0; i < 8; ++i) {
        s_ms += 20;
        lv_timer_handler();
    }
    lv_obj_update_layout(lv_screen_active());
}

// What the word did: the data Home now holds, by the field each variant sets differently.
struct Seen {
    bool banner_first_capture, banner_none, date_set;
    int followups;
};

Seen Now()
{
    const folloup::HomeData &d = folloup::Home();
    return {d.banner == folloup::Banner::kFirstCapture, d.banner == folloup::Banner::kNone, d.date_set, d.followups};
}

void TestInstall()
{
    std::printf("Install registers Home's steps and the word\n");
    folloup::Install();
    Check(app_hooks::ConsoleWordCount() == 1, "one console word is registered");
    Check(app_hooks::ConsoleWordCount() == 1 && std::strcmp(app_hooks::ConsoleWord(0), "mock") == 0, "the word is `mock`");
    app_hooks::Seal();
    // Seal() is the shell's: a second Install() after it is logged and ignored, so the table does not grow.
    folloup::Install();
    Check(app_hooks::ConsoleWordCount() == 1, "an Install() after Seal() adds no word");
    Check(router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) == ESP_OK, "the root builds with Home's registered content");
    Settle();
    Check(folloup::home::Row(0) != nullptr, "Home's rows are there: OnHomeBuilt ran Build");
    Check(lv_obj_get_child_count(lv_screen_active()) > 0, "the screen holds Home");
}

void TestWords()
{
    std::printf("the word `mock`\n");
    struct Case {
        const char *line;
        bool banner_first_capture, date_set;
    };
    // E is the first-capture banner; P3 the unset date; P1 and N set; N has no card (banner none, but a card is the banner kNoCard).
    const Case cases[] = {{"mock e", true, true}, {"mock p3", false, false}, {"mock p1", false, true}, {"mock p2", false, true}};
    for (const Case &c : cases) {
        const int locks = s_locks;
        Check(app_hooks::RunConsoleWord(c.line), std::string(c.line) + ": a registered word runs");
        Settle();
        const Seen s = Now();
        Check(s.banner_first_capture == c.banner_first_capture && s.date_set == c.date_set, std::string(c.line) + ": Home holds that variant's data");
        Check(s_locks == locks + 1 && s_unlocks == s_locks, std::string(c.line) + ": the LVGL lock is taken once and given back");
        Check(router::Depth() == 1, std::string(c.line) + ": Home is the root");
    }
    {
        Check(app_hooks::RunConsoleWord("mock n"), "mock n: runs");
        Settle();
        Check(folloup::Home().banner == folloup::Banner::kNoCard, "mock n: the no-card banner");
    }

    // Words that are not one of the five change nothing and never take the lock.
    Check(app_hooks::RunConsoleWord("mock p1"), "back to P1");
    Settle();
    const Seen before = Now();
    const int locks = s_locks;
    for (const char *line : {"mock zz", "mock", "mock ", "mock P1", "mock p1x", "mock  p1"}) {
        Check(app_hooks::RunConsoleWord(line), std::string("\"") + line + "\": the word `mock` runs and says it does not know the variant");
        const Seen now = Now();
        Check(now.banner_first_capture == before.banner_first_capture && now.banner_none == before.banner_none && now.date_set == before.date_set &&
                  now.followups == before.followups,
              std::string("\"") + line + "\": Home is as it was");
    }
    Check(s_locks == locks, "an unknown variant does not take the lock");
    Check(!app_hooks::RunConsoleWord("mockery p1") && !app_hooks::RunConsoleWord("other p1"), "a longer word that begins with `mock`, and another word, run nothing");

    // A lock that cannot be had leaves Home as it was.
    s_lock_fails = true;
    const int unlocks = s_unlocks;
    Check(app_hooks::RunConsoleWord("mock e"), "mock e with no lock: runs");
    s_lock_fails = false;
    const Seen now = Now();
    Check(now.banner_first_capture == before.banner_first_capture && s_unlocks == unlocks, "a lock that fails changes nothing and gives nothing back");
}

// The route and the words for Follow-ups and the Sticky: the boot step registers `followups`; `mock f1|f2|f3|f4` builds the screen afresh in that variant and
// `mock s1` to `s6` opens the overlay in its variant, closing the one that was up; each takes the lock once.
void TestFollowupsAndSticky()
{
    std::printf("the route `followups` and the words f1 to f4 and s1 to s6\n");
    app_hooks::RunBoot(app_hooks::Phase::kBoardUp);
    Check(router::FindRoute("followups") != nullptr, "the boot step registers the `followups` route");
    struct Follow {
        const char *line;
        int rows;
        bool card;
    };
    const Follow follows[] = {{"mock f1", 12, true}, {"mock f2", 0, true}, {"mock f3", 0, false}, {"mock f4", 4, true}};
    for (const Follow &f : follows) {
        const int locks = s_locks, unlocks = s_unlocks;
        Check(app_hooks::RunConsoleWord(f.line), std::string(f.line) + ": a registered word runs");
        Settle();
        Check(router::Depth() == 2 && folloup::followups::Root() != nullptr, std::string(f.line) + ": Follow-ups is on top of Home");
        Check(folloup::Followups().card == f.card, std::string(f.line) + ": the model holds that variant");
        const widgets::Timeline *t = folloup::followups::TimelineParts();
        Check(t != nullptr && widgets::TimelineRows(*t) == f.rows, std::string(f.line) + ": the timeline holds " + std::to_string(f.rows) + " recordings");
        Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, std::string(f.line) + ": the lock is taken once and given back");
    }
    struct Note {
        const char *line;
        int count;
        bool no_card;
    };
    const Note notes[] = {{"mock s1", 5, false}, {"mock s2", 1, false}, {"mock s3", 0, false}, {"mock s4", 0, true}, {"mock s5", 5, false}, {"mock s6", 99, false}};
    for (const Note &n : notes) {
        const int locks = s_locks, unlocks = s_unlocks;
        Check(app_hooks::RunConsoleWord(n.line), std::string(n.line) + ": a registered word runs");
        Settle();
        Check(folloup::sticky::IsOpen() && router::OverlayOpen(), std::string(n.line) + ": the overlay is open");
        Check(folloup::Sticky().count == n.count && folloup::Sticky().no_card == n.no_card, std::string(n.line) + ": the model holds that variant");
        Check(folloup::sticky::Index() == (n.count > 0 ? 0 : -1), std::string(n.line) + ": it opens on the first follow-up, or on none");
        Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, std::string(n.line) + ": the lock is taken once and given back");
    }
    folloup::sticky::Close();
    Settle();
    Check(!router::OverlayOpen(), "Close closes the overlay");
    Check(app_hooks::RunConsoleWord("mock f9") && router::Depth() == 2, "an unknown variant changes nothing");
}

// The route `vibe-check` and the words for Vibe check: `mock v1` to `v13` build the screen afresh in that variant and `tok|tfail|tlimit` land a transcription's
// outcome; each takes the lock once.
void TestVibeWords()
{
    std::printf("the route `vibe-check` and the words v1 to v13, tok, tfail and tlimit\n");
    Check(router::FindRoute("vibe-check") != nullptr, "the boot step registers the `vibe-check` route");
    struct Idea {
        const char *line;
        int count;
        bool card, wifi, gemini;
    };
    const Idea ideas[] = {{"mock v1", 6, true, true, true},  {"mock v2", 1, true, true, true},  {"mock v3", 6, true, true, true},  {"mock v4", 6, true, true, true},
                          {"mock v5", 6, true, true, true},  {"mock v6", 0, true, true, true},  {"mock v7", 0, false, true, true}, {"mock v8", 99, true, true, true},
                          {"mock v9", 6, true, true, true},  {"mock v10", 6, true, true, true}, {"mock v11", 6, true, true, true}, {"mock v12", 6, true, true, false},
                          {"mock v13", 6, true, false, true}};
    for (const Idea &v : ideas) {
        const int locks = s_locks, unlocks = s_unlocks;
        Check(app_hooks::RunConsoleWord(v.line), std::string(v.line) + ": a registered word runs");
        Settle();
        Check(router::Depth() == 2 && folloup::vibe::PartsNow().root != nullptr, std::string(v.line) + ": Vibe check is on top of Home");
        const folloup::IdeasData &d = folloup::Ideas();
        Check(d.count == v.count && d.card == v.card && d.wifi == v.wifi && d.gemini == v.gemini, std::string(v.line) + ": the model holds that variant");
        Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, std::string(v.line) + ": the lock is taken once and given back");
    }
    Check(app_hooks::RunConsoleWord("mock v5"), "mock v5: runs");
    Settle();
    Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kStarted, "V5 holds a transcription in flight");
    struct Outcome {
        const char *line;
        folloup::TranscribePhase phase;
        folloup::TranscribeFailure failure;
    };
    const Outcome outcomes[] = {{"mock tok", folloup::TranscribePhase::kSucceeded, folloup::TranscribeFailure::kGeneric},
                                {"mock tfail", folloup::TranscribePhase::kFailed, folloup::TranscribeFailure::kGeneric},
                                {"mock tlimit", folloup::TranscribePhase::kFailed, folloup::TranscribeFailure::kLimit}};
    for (const Outcome &o : outcomes) {
        Check(app_hooks::RunConsoleWord("mock v5"), "mock v5 again: runs");
        Settle();
        const int locks = s_locks;
        Check(app_hooks::RunConsoleWord(o.line), std::string(o.line) + ": a registered word runs");
        Settle();
        Check(folloup::Ideas().transcribe.phase == o.phase && (o.phase != folloup::TranscribePhase::kFailed || folloup::Ideas().transcribe.failure == o.failure),
              std::string(o.line) + ": the outcome lands");
        Check(s_locks == locks + 1, std::string(o.line) + ": the lock is taken once");
    }
    Check(app_hooks::RunConsoleWord("mock tok") && folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kFailed,
          "an outcome with no transcription in flight changes nothing");
    Check(app_hooks::RunConsoleWord("mock v14") && router::Depth() == 2, "v14 is not a variant: nothing changes");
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
    TestWords();
    TestFollowupsAndSticky();
    TestVibeWords();
    std::printf("folloup: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
