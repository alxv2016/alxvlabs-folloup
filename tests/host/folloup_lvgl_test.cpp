// Host test of folloup's own feature file (components/folloup/folloup.cpp) on LVGL's real objects, the real widgets and the real router, on the
// computer with no board: Install() registers Home's two steps and two console words, `mock` and auto-sleep's `sleep`, with app_hooks, and the shell's Seal(), root and read of the
// word then work as on the board; the word `mock p1|p2|p3|e|n` takes the router to Home, applies that variant's data and status and holds the LVGL lock
// across it; a word that is not one of the five, a bare `mock` and a longer word that merely begins with `mock` change nothing, and the lock is
// never taken for them; and a lock that cannot be had leaves Home as it was.
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/app_shell/screen_home.cpp components/folloup/folloup.cpp components/folloup/followups.cpp components/folloup/notes.cpp components/folloup/todos.cpp components/folloup/timeline_page.cpp components/folloup/news.cpp components/folloup/home.cpp components/folloup/footer.cpp components/folloup/sticky.cpp components/folloup/card.cpp components/folloup/summary.cpp components/folloup/details.cpp components/folloup/empty_block.cpp components/folloup/vibe.cpp components/folloup/request_button.cpp components/folloup/record.cpp components/folloup/settings.cpp components/folloup/wifi.cpp components/folloup/network_details.cpp components/folloup/time_page.cpp components/folloup/mock_model.cpp components/folloup/welcome.cpp components/folloup/power_off.cpp components/folloup/auto_sleep.cpp
// Build and run: bash tests/host/run.sh folloup_lvgl

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "app_hooks.h"
#include "design_tokens.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/details.h"
#include "../../components/folloup/followups.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/mock_model.h"
#include "../../components/folloup/network_details.h"
#include "../../components/folloup/notes.h"
#include "../../components/folloup/settings.h"
#include "../../components/folloup/wifi.h"
#include "../../components/folloup/sticky.h"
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
int s_full_requests = 0;
int s_locks = 0, s_unlocks = 0;
bool s_lock_fails = false;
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
    Check(app_hooks::ConsoleWordCount() == 2, "two console words are registered");
    Check(app_hooks::ConsoleWordCount() == 2 && std::strcmp(app_hooks::ConsoleWord(0), "mock") == 0 &&
              std::strcmp(app_hooks::ConsoleWord(1), "sleep") == 0,
          "the words are `mock` and auto-sleep's `sleep`");
    app_hooks::Seal();
    // Seal() is the shell's: a second Install() after it is logged and ignored, so the table does not grow.
    folloup::Install();
    Check(app_hooks::ConsoleWordCount() == 2, "an Install() after Seal() adds no word");
    // The boot's routes, as the shell's `kBoardUp` step adds them: Welcome's push needs its route, and Install() alone must have wired the step that pushes it.
    app_hooks::RunBoot(app_hooks::Phase::kBoardUp);
    TestFirstRunWiring();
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

// The route and the words for Follow-ups and the Sticky: the boot step registers `followups`; `mock f1` to `f7` builds the screen afresh in that variant and
// `mock s1` to `s6` opens the overlay in its variant, closing the one that was up; each takes the lock once.
void TestFollowupsAndSticky()
{
    std::printf("the route `followups` and the words f1 to f7 and s1 to s6\n");
    Check(router::FindRoute("followups") != nullptr, "the boot step (run in TestInstall) registers the `followups` route");
    struct Follow {
        const char *line;
        int rows;
        bool card;
    };
    const Follow follows[] = {{"mock f1", 12, true}, {"mock f2", 0, true}, {"mock f3", 0, false}, {"mock f4", 4, true},
                              {"mock f5", 12, true}, {"mock f6", 12, true}, {"mock f7", 12, true}};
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

// How many recordings a list holds across its days.
int Total(const folloup::FollowupsData &data)
{
    int total = 0;
    for (int d = 0; d < data.day_count; ++d) {
        total += data.days[d].count;
    }
    return total;
}

// A list as one string: the card, each day's label and each recording's id and the flags a write changes, so two lists are equal only when nothing moved.
std::string DeckOf(const folloup::FollowupsData &data)
{
    std::string out = data.card ? "card;" : "nocard;";
    for (int d = 0; d < data.day_count; ++d) {
        out += std::string(data.days[d].label) + ":";
        for (int i = 0; i < data.days[d].count; ++i) {
            const folloup::FollowupItem &it = data.days[d].items[i];
            out += std::string(it.recording_id) + (it.pinned ? "P" : "p") + (it.checked ? "C" : "c") + (it.audio_only ? "A" : "a") + std::to_string(static_cast<int>(it.body)) +
                   ",";
        }
        out += ";";
    }
    return out;
}

// The route `notes` and the words for Notes: `mock n1` to `n12` build the screen afresh in that variant, `ntok|ntfail|ntlimit` land the outcome of the transcription a
// note waits on (N5), and `mock n` alone is still Home's no-card variant; each takes the lock once.
void TestNotesWords()
{
    std::printf("the route `notes` and the words n1 to n12, ntok, ntfail and ntlimit\n");
    Check(router::FindRoute("notes") != nullptr, "the boot step registers the `notes` route");
    using W = folloup::NoteWrite;
    struct Variant {
        const char *line;
        int rows;
        bool card;
        W delete_answer, follow_answer, todo_answer;  // what each write answers to a recording that is there
    };
    const Variant variants[] = {
        {"mock n1", 11, true, W::kDone, W::kDone, W::kDone},     {"mock n2", 1, true, W::kDone, W::kDone, W::kDone},
        {"mock n3", 11, true, W::kDone, W::kDone, W::kDone},     {"mock n4", 3, true, W::kDone, W::kDone, W::kDone},
        {"mock n5", 11, true, W::kDone, W::kDone, W::kDone},     {"mock n6", 0, true, W::kDone, W::kDone, W::kDone},
        {"mock n7", 0, false, W::kDone, W::kDone, W::kDone},     {"mock n8", 4, true, W::kDone, W::kDone, W::kDone},
        {"mock n9", 11, true, W::kFailed, W::kDone, W::kDone},   {"mock n10", 11, true, W::kDone, W::kFailed, W::kDone},
        {"mock n11", 11, true, W::kDone, W::kDone, W::kFailed},  {"mock n12", 11, true, W::kNoCard, W::kNoCard, W::kNoCard}};
    for (const Variant &v : variants) {
        const int locks = s_locks, unlocks = s_unlocks;
        Check(app_hooks::RunConsoleWord(v.line), std::string(v.line) + ": a registered word runs");
        Settle();
        Check(router::Depth() == 2 && folloup::notes::Root() != nullptr, std::string(v.line) + ": Notes is on top of Home");
        const folloup::NotesData &d = folloup::Notes();
        Check(Total(d.list) == v.rows && d.list.card == v.card, std::string(v.line) + ": the model holds that variant");
        Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, std::string(v.line) + ": the lock is taken once and given back");
        // The variants that refuse a write answer as the row says; a refused write changes nothing. The writes the variant allows are left alone here, as each changes
        // the working copy (the next variant loads it afresh).
        if (v.delete_answer != W::kDone || v.follow_answer != W::kDone || v.todo_answer != W::kDone) {
            const std::string before = DeckOf(d.list);
            if (v.delete_answer != W::kDone) {
                Check(folloup::DeleteNote("note-01") == v.delete_answer, std::string(v.line) + ": Delete answers as the variant says");
            }
            if (v.follow_answer != W::kDone) {
                Check(folloup::SetNoteFollowUp("note-01", true) == v.follow_answer, std::string(v.line) + ": Follow up answers as the variant says");
            }
            if (v.todo_answer != W::kDone) {
                Check(folloup::MakeNoteATodo("note-01") == v.todo_answer, std::string(v.line) + ": Make it a to-do answers as the variant says");
            }
            Check(DeckOf(folloup::Notes().list) == before, std::string(v.line) + ": a refused write changes nothing");
        }
    }
}

// A number out of range, or not written in plain digits, is no variant: nothing is built and the lock is never taken.
void TestNotesRefused()
{
    Check(app_hooks::RunConsoleWord("mock n1"), "mock n1: runs");
    Settle();
    const std::string deck = DeckOf(folloup::Notes().list);
    const int locks = s_locks;
    for (const char *line : {"mock n0", "mock n13", "mock n99", "mock n01", "mock n1x", "mock n-1"}) {
        Check(app_hooks::RunConsoleWord(line), std::string("\"") + line + "\": the word `mock` runs and says it does not know the variant");
        Settle();
        Check(router::Depth() == 2 && folloup::notes::Root() != nullptr && DeckOf(folloup::Notes().list) == deck, std::string("\"") + line + "\": Notes is as it was");
    }
    Check(s_locks == locks, "an unknown Notes variant does not take the lock");
}

// The outcome of the transcription a note waits on lands once, and only for Notes' request.
void TestNotesOutcomes()
{
    struct Outcome {
        const char *line;
        folloup::TranscribePhase phase;
        folloup::TranscribeFailure failure;
    };
    const Outcome outcomes[] = {{"mock ntok", folloup::TranscribePhase::kSucceeded, folloup::TranscribeFailure::kGeneric},
                                {"mock ntfail", folloup::TranscribePhase::kFailed, folloup::TranscribeFailure::kGeneric},
                                {"mock ntlimit", folloup::TranscribePhase::kFailed, folloup::TranscribeFailure::kLimit}};
    for (const Outcome &o : outcomes) {
        Check(app_hooks::RunConsoleWord("mock n5"), "mock n5: runs");
        Settle();
        Check(folloup::Notes().transcribe.phase == folloup::TranscribePhase::kStarted, std::string(o.line) + ": N5 holds a transcription in flight");
        const int before = s_locks;
        Check(app_hooks::RunConsoleWord(o.line), std::string(o.line) + ": a registered word runs");
        Settle();
        const folloup::TranscribeRequest &t = folloup::Notes().transcribe;
        Check(t.phase == o.phase && (o.phase != folloup::TranscribePhase::kFailed || t.failure == o.failure), std::string(o.line) + ": the outcome lands");
        Check(s_locks == before + 1, std::string(o.line) + ": the lock is taken once");
        // It has landed: a second word finds nothing in flight and changes nothing.
        const uint32_t generation = t.generation;
        Check(app_hooks::RunConsoleWord("mock ntfail") && folloup::Notes().transcribe.phase == o.phase && folloup::Notes().transcribe.generation == generation,
              std::string(o.line) + ": a word after the outcome changes nothing");
    }
    // With no note being transcribed (N1) the words change nothing, and Vibe check's `tok` does not land Notes' request.
    Check(app_hooks::RunConsoleWord("mock n1"), "mock n1 again: runs");
    Settle();
    const uint32_t generation = folloup::Notes().transcribe.generation;
    for (const char *line : {"mock ntok", "mock ntfail", "mock ntlimit"}) {
        const int before = s_locks;
        Check(app_hooks::RunConsoleWord(line) && s_locks == before + 1, std::string(line) + ": with no note being transcribed it runs");
        Check(folloup::Notes().transcribe.phase == folloup::TranscribePhase::kIdle && folloup::Notes().transcribe.generation == generation &&
                  !widgets::ToastShowing(),
              std::string(line) + ": with no note being transcribed nothing changes and no toast shows");
    }
    Check(app_hooks::RunConsoleWord("mock n5"), "mock n5 for `tok`: runs");
    Settle();
    Check(app_hooks::RunConsoleWord("mock tok") && folloup::Notes().transcribe.phase == folloup::TranscribePhase::kStarted, "`tok` does not land Notes' transcription");
}

// `mock n` alone is Home's no-card variant, as ever: Home is the root again and Notes is gone.
void TestNotesBareWord()
{
    Check(app_hooks::RunConsoleWord("mock n"), "mock n: runs");
    Settle();
    Check(router::Depth() == 1 && folloup::Home().banner == folloup::Banner::kNoCard && folloup::notes::Root() == nullptr,
          "mock n alone is still Home's no-card variant, not Notes");
}

// The route `todos` and the words for To-dos: `mock d1` to `d12` build the screen afresh in that variant, `dtok|dtfail|dtlimit` land the outcome of the transcription a to-do
// waits on (D5), and `mock d` alone is no word; each takes the lock once.
void TestTodosWords()
{
    std::printf("the route `todos` and the words d1 to d12, dtok, dtfail and dtlimit\n");
    Check(router::FindRoute("todos") != nullptr, "the boot step registers the `todos` route");
    using W = folloup::TodoWrite;
    struct Variant {
        const char *line;
        int rows;
        bool card;
        W delete_answer, follow_answer, complete_answer;  // what each write answers to a recording that is there
    };
    const Variant variants[] = {
        {"mock d1", 9, true, W::kDone, W::kDone, W::kDone},     {"mock d2", 1, true, W::kDone, W::kDone, W::kDone},
        {"mock d3", 9, true, W::kDone, W::kDone, W::kDone},     {"mock d4", 3, true, W::kDone, W::kDone, W::kDone},
        {"mock d5", 9, true, W::kDone, W::kDone, W::kDone},     {"mock d6", 0, true, W::kDone, W::kDone, W::kDone},
        {"mock d7", 0, false, W::kDone, W::kDone, W::kDone},    {"mock d8", 4, true, W::kDone, W::kDone, W::kDone},
        {"mock d9", 9, true, W::kFailed, W::kDone, W::kDone},   {"mock d10", 9, true, W::kDone, W::kFailed, W::kDone},
        {"mock d11", 9, true, W::kDone, W::kDone, W::kFailed},  {"mock d12", 9, true, W::kNoCard, W::kNoCard, W::kNoCard}};
    for (const Variant &v : variants) {
        const int locks = s_locks, unlocks = s_unlocks;
        Check(app_hooks::RunConsoleWord(v.line), std::string(v.line) + ": a registered word runs");
        Settle();
        Check(router::Depth() == 2 && folloup::todos::Root() != nullptr, std::string(v.line) + ": To-dos is on top of Home");
        const folloup::TodosData &d = folloup::Todos();
        Check(Total(d.list) == v.rows && d.list.card == v.card, std::string(v.line) + ": the model holds that variant");
        Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, std::string(v.line) + ": the lock is taken once and given back");
        // The variants that refuse a write answer as the row says; a refused write changes nothing. The writes the variant allows are left alone here, as each changes
        // the working copy (the next variant loads it afresh).
        if (v.delete_answer != W::kDone || v.follow_answer != W::kDone || v.complete_answer != W::kDone) {
            const std::string before = DeckOf(d.list);
            if (v.delete_answer != W::kDone) {
                Check(folloup::DeleteTodo("todo-01") == v.delete_answer, std::string(v.line) + ": Delete answers as the variant says");
            }
            if (v.follow_answer != W::kDone) {
                Check(folloup::SetTodoFollowUp("todo-01", true) == v.follow_answer, std::string(v.line) + ": Follow up answers as the variant says");
            }
            if (v.complete_answer != W::kDone) {
                Check(folloup::SetTodoCompleted("todo-01", true) == v.complete_answer, std::string(v.line) + ": Mark complete answers as the variant says");
            }
            Check(DeckOf(folloup::Todos().list) == before, std::string(v.line) + ": a refused write changes nothing");
        }
        // An unknown recording is refused in every variant, for no reason the logic knows.
        Check(folloup::SetTodoCompleted("no-such", true) == W::kFailed && folloup::SetTodoFollowUp("no-such", true) == W::kFailed && folloup::DeleteTodo("no-such") == W::kFailed,
              std::string(v.line) + ": a write on an unknown recording answers kFailed");
    }
}

// A number out of range, or not written in plain digits, is no variant: nothing is built and the lock is never taken.
void TestTodosRefused()
{
    Check(app_hooks::RunConsoleWord("mock d1"), "mock d1: runs");
    Settle();
    const std::string deck = DeckOf(folloup::Todos().list);
    const int locks = s_locks;
    for (const char *line : {"mock d0", "mock d13", "mock d99", "mock d01", "mock d1x", "mock d-1", "mock d", "mock dt", "mock dok"}) {
        Check(app_hooks::RunConsoleWord(line), std::string("\"") + line + "\": the word `mock` runs and says it does not know the variant");
        Settle();
        Check(router::Depth() == 2 && folloup::todos::Root() != nullptr && DeckOf(folloup::Todos().list) == deck, std::string("\"") + line + "\": To-dos is as it was");
    }
    Check(s_locks == locks, "an unknown To-dos variant does not take the lock");
}

// The outcome of the transcription a to-do waits on lands once, and only for To-dos' request.
void TestTodosOutcomes()
{
    struct Outcome {
        const char *line;
        folloup::TranscribePhase phase;
        folloup::TranscribeFailure failure;
    };
    const Outcome outcomes[] = {{"mock dtok", folloup::TranscribePhase::kSucceeded, folloup::TranscribeFailure::kGeneric},
                                {"mock dtfail", folloup::TranscribePhase::kFailed, folloup::TranscribeFailure::kGeneric},
                                {"mock dtlimit", folloup::TranscribePhase::kFailed, folloup::TranscribeFailure::kLimit}};
    for (const Outcome &o : outcomes) {
        Check(app_hooks::RunConsoleWord("mock d5"), "mock d5: runs");
        Settle();
        Check(folloup::Todos().transcribe.phase == folloup::TranscribePhase::kStarted, std::string(o.line) + ": D5 holds a transcription in flight");
        const int before = s_locks;
        Check(app_hooks::RunConsoleWord(o.line), std::string(o.line) + ": a registered word runs");
        Settle();
        const folloup::TranscribeRequest &t = folloup::Todos().transcribe;
        Check(t.phase == o.phase && (o.phase != folloup::TranscribePhase::kFailed || t.failure == o.failure), std::string(o.line) + ": the outcome lands");
        Check(s_locks == before + 1, std::string(o.line) + ": the lock is taken once");
        // It has landed: a second word finds nothing in flight and changes nothing.
        const uint32_t generation = t.generation;
        Check(app_hooks::RunConsoleWord("mock dtfail") && folloup::Todos().transcribe.phase == o.phase && folloup::Todos().transcribe.generation == generation,
              std::string(o.line) + ": a word after the outcome changes nothing");
    }
    // With no to-do being transcribed (D1) the words change nothing, and the other screens' words do not land To-dos' request.
    Check(app_hooks::RunConsoleWord("mock d1"), "mock d1 again: runs");
    Settle();
    const uint32_t generation = folloup::Todos().transcribe.generation;
    for (const char *line : {"mock dtok", "mock dtfail", "mock dtlimit"}) {
        const int before = s_locks;
        Check(app_hooks::RunConsoleWord(line) && s_locks == before + 1, std::string(line) + ": with no to-do being transcribed it runs");
        Check(folloup::Todos().transcribe.phase == folloup::TranscribePhase::kIdle && folloup::Todos().transcribe.generation == generation && !widgets::ToastShowing(),
              std::string(line) + ": with no to-do being transcribed nothing changes and no toast shows");
    }
    Check(app_hooks::RunConsoleWord("mock d5"), "mock d5 for `tok` and `ntok`: runs");
    Settle();
    Check(app_hooks::RunConsoleWord("mock tok") && folloup::Todos().transcribe.phase == folloup::TranscribePhase::kStarted, "`tok` does not land To-dos' transcription");
    Check(app_hooks::RunConsoleWord("mock ntok") && folloup::Todos().transcribe.phase == folloup::TranscribePhase::kStarted, "`ntok` does not land To-dos' transcription");
    // And To-dos' word does not land Notes': each screen's request is its own.
    Check(app_hooks::RunConsoleWord("mock n5"), "mock n5: runs");
    Settle();
    Check(app_hooks::RunConsoleWord("mock dtok") && folloup::Notes().transcribe.phase == folloup::TranscribePhase::kStarted, "`dtok` does not land Notes' transcription");
}

// The route `details` and the words for Details: `mock i1` to `i8` open it on the variant's recording over Home, `itok|itfail|itlimit` land the outcome of the transcription
// it waits on (I4), and a number out of range is no variant; each word takes the lock once and a refused one never.
void TestDetailsWords()
{
    std::printf("the route `details` and the words i1 to i8, itok, itfail and itlimit\n");
    Check(router::FindRoute("details") != nullptr, "the boot step registers the `details` route");
    for (int n = 1; n <= 8; ++n) {
        const std::string line = "mock i" + std::to_string(n);
        const int locks = s_locks, unlocks = s_unlocks;
        Check(app_hooks::RunConsoleWord(line.c_str()), line + ": a registered word runs");
        Settle();
        Check(router::Depth() == 2 && folloup::details::PartsNow().root != nullptr, line + ": Details is on top of Home");
        Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, line + ": the lock is taken once and given back");
        Check(folloup::Details().item.recording_id != nullptr && folloup::Details().item.recording_id[0] != '\0', line + ": the model holds a recording");
    }
    const std::string from_details = folloup::Details().item.recording_id;
    const int locks = s_locks;
    for (const char *line : {"mock i0", "mock i9", "mock i99", "mock i01", "mock i1x", "mock i-1", "mock i", "mock it", "mock iok"}) {
        Check(app_hooks::RunConsoleWord(line), std::string("\"") + line + "\": the word `mock` runs and says it does not know the variant");
        Settle();
        Check(router::Depth() == 2 && folloup::details::PartsNow().root != nullptr && from_details == folloup::Details().item.recording_id,
              std::string("\"") + line + "\": Details is as it was");
    }
    Check(s_locks == locks, "an unknown Details variant does not take the lock");

    struct Outcome {
        const char *line;
        folloup::TranscribePhase phase;
        folloup::TranscribeFailure failure;
    };
    const Outcome outcomes[] = {{"mock itok", folloup::TranscribePhase::kSucceeded, folloup::TranscribeFailure::kGeneric},
                                {"mock itfail", folloup::TranscribePhase::kFailed, folloup::TranscribeFailure::kGeneric},
                                {"mock itlimit", folloup::TranscribePhase::kFailed, folloup::TranscribeFailure::kLimit}};
    for (const Outcome &o : outcomes) {
        Check(app_hooks::RunConsoleWord("mock i4"), "mock i4: runs");
        Settle();
        Check(folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted, std::string(o.line) + ": I4 holds a transcription in flight");
        const int before = s_locks;
        Check(app_hooks::RunConsoleWord(o.line), std::string(o.line) + ": a registered word runs");
        Settle();
        const folloup::TranscribeRequest &t = folloup::Details().transcribe;
        Check(t.phase == o.phase && (o.phase != folloup::TranscribePhase::kFailed || t.failure == o.failure), std::string(o.line) + ": the outcome lands");
        Check(s_locks == before + 1, std::string(o.line) + ": the lock is taken once");
        const uint32_t generation = t.generation;
        Check(app_hooks::RunConsoleWord("mock itfail") && folloup::Details().transcribe.phase == o.phase && folloup::Details().transcribe.generation == generation,
              std::string(o.line) + ": a word after the outcome changes nothing");
    }
    // Another screen's words do not land Details' request, and Details' do not land theirs.
    Check(app_hooks::RunConsoleWord("mock i4"), "mock i4 for the other words: runs");
    Settle();
    for (const char *line : {"mock tok", "mock ntok", "mock dtok"}) {
        Check(app_hooks::RunConsoleWord(line) && folloup::Details().transcribe.phase == folloup::TranscribePhase::kStarted, std::string("`") + line + "` does not land Details' transcription");
    }
    Check(app_hooks::RunConsoleWord("mock d5"), "mock d5: runs");
    Settle();
    Check(app_hooks::RunConsoleWord("mock itok") && folloup::Todos().transcribe.phase == folloup::TranscribePhase::kStarted, "`itok` does not land To-dos' transcription");
}

// The route `settings` and the words for Settings: `mock g1` to `g7` open it on the variant over Home, `gok|gfail|gnocard` land the outcome of the format G5 holds in flight, and a number
// out of range is no variant; each word takes the lock once and a refused one never.
void TestSettingsWords()
{
    std::printf("the route `settings` and the words g1 to g7, gok, gfail and gnocard\n");
    Check(router::FindRoute("settings") != nullptr, "the boot step registers the `settings` route");
    for (int n = 1; n <= 7; ++n) {
        const std::string line = "mock g" + std::to_string(n);
        const int locks = s_locks, unlocks = s_unlocks;
        Check(app_hooks::RunConsoleWord(line.c_str()), line + ": a registered word runs");
        Settle();
        Check(router::Depth() == 2 && folloup::settings::Root() != nullptr, line + ": Settings is on top of Home");
        Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, line + ": the lock is taken once and given back");
    }
    Check(app_hooks::RunConsoleWord("mock g6") && widgets::DialogOpen(), "mock g6 opens Format SD card? over the page");
    widgets::CloseDialog();
    const int locks = s_locks;
    for (const char *line : {"mock g0", "mock g8", "mock g9", "mock g10", "mock g99", "mock g01", "mock g1x", "mock g-1", "mock g", "mock go", "mock gx"}) {
        Check(app_hooks::RunConsoleWord(line), std::string("\"") + line + "\": the word `mock` runs and says it does not know the variant");
        Settle();
        Check(router::Depth() == 2 && folloup::settings::Root() != nullptr, std::string("\"") + line + "\": Settings is as it was");
    }
    Check(s_locks == locks, "an unknown Settings variant does not take the lock");

    struct Outcome {
        const char *line;
        bool succeeded;
        folloup::FormatFailure failure;
    };
    const Outcome outcomes[] = {{"mock gok", true, folloup::FormatFailure::kGeneric}, {"mock gfail", false, folloup::FormatFailure::kGeneric}, {"mock gnocard", false, folloup::FormatFailure::kNoCard}};
    for (const Outcome &o : outcomes) {
        Check(app_hooks::RunConsoleWord("mock g5"), "mock g5: runs");
        Settle();
        Check(folloup::Settings().format.phase == folloup::FormatPhase::kStarted, std::string(o.line) + ": G5 holds a format in flight");
        const int before = s_locks;
        Check(app_hooks::RunConsoleWord(o.line), std::string(o.line) + ": a registered word runs");
        Settle();
        const folloup::FormatRequest &f = folloup::Settings().format;
        Check(f.phase == (o.succeeded ? folloup::FormatPhase::kSucceeded : folloup::FormatPhase::kFailed) && (o.succeeded || f.failure == o.failure), std::string(o.line) + ": the outcome lands");
        Check(folloup::settings::PartsNow().format != nullptr && f.told, std::string(o.line) + ": the screen told it, once");
        Check(s_locks == before + 1, std::string(o.line) + ": the lock is taken once");
        const uint32_t generation = f.generation;
        Check(app_hooks::RunConsoleWord("mock gfail") && folloup::Settings().format.generation == generation, std::string(o.line) + ": a word after the outcome changes nothing");
    }
    // Another screen's words do not land Settings' format.
    Check(app_hooks::RunConsoleWord("mock g5"), "mock g5 for the other words: runs");
    Settle();
    for (const char *line : {"mock tok", "mock ntok", "mock dtok", "mock itok"}) {
        Check(app_hooks::RunConsoleWord(line) && folloup::Settings().format.phase == folloup::FormatPhase::kStarted, std::string("`") + line + "` does not land Settings' format");
    }
}

void TestWifiOutcomes();
void TestNetworkWords();

// The route `settings.wifi` and the words for Wi-Fi: `mock w1` to `w10` open it on the variant over Home, a number out of range is no variant, and each word takes the lock once and a
// refused one never; then the outcome words (TestWifiOutcomes).
void TestWifiWords()
{
    std::printf("the route `settings.wifi` and the words w1 to w10, wok, wauth, wgone, wfail, wsok, wsnone and wsfail\n");
    Check(router::FindRoute("settings.wifi") != nullptr, "the boot step registers the `settings.wifi` route");
    for (int n = 1; n <= 10; ++n) {
        const std::string line = "mock w" + std::to_string(n);
        const int locks = s_locks, unlocks = s_unlocks;
        Check(app_hooks::RunConsoleWord(line.c_str()), line + ": a registered word runs");
        Settle();
        Check(router::Depth() == 2 && folloup::wifi::Root() != nullptr, line + ": Wi-Fi is on top of Home");
        Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, line + ": the lock is taken once and given back");
    }
    const int locks = s_locks;
    for (const char *line : {"mock w0", "mock w11", "mock w99", "mock w01", "mock w1x", "mock w-1", "mock w", "mock wx", "mock wo", "mock wsx"}) {
        Check(app_hooks::RunConsoleWord(line), std::string("\"") + line + "\": the word `mock` runs and says it does not know the variant");
        Settle();
        Check(router::Depth() == 2 && folloup::wifi::Root() != nullptr, std::string("\"") + line + "\": Wi-Fi is as it was");
    }
    Check(s_locks == locks, "an unknown Wi-Fi variant does not take the lock");
    TestWifiOutcomes();
    TestNetworkWords();
}

// `wnet` opens the network details page over Wi-Fi in W1, `wdrop` drops its network in place and silently, and `wdeny` makes the next Forget refused; the route is `settings.wifi.network`.
void TestNetworkWords()
{
    Check(router::FindRoute("settings.wifi.network") != nullptr, "the boot step registers the `settings.wifi.network` route");
    const int locks = s_locks, unlocks = s_unlocks;
    Check(app_hooks::RunConsoleWord("mock wnet"), "mock wnet: a registered word runs");
    Settle();
    Check(router::Depth() == 3 && lv_screen_active() == folloup::network_details::Root() && folloup::wifi::Root() != nullptr, "mock wnet: the page is on top of Wi-Fi, over Home");
    Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, "mock wnet: the lock is taken once and given back");
    lv_obj_t *value = lv_obj_get_child(folloup::network_details::PartsNow().rows[folloup::network_details::kStatus], 1);
    Check(std::string(lv_label_get_text(value)) == "Connected", "mock wnet: Home Studio is connected");
    value = lv_obj_get_child(folloup::network_details::PartsNow().rows[folloup::network_details::kStatus], 1);
    Check(app_hooks::RunConsoleWord("mock wdrop"), "mock wdrop: a registered word runs");
    Settle();
    Check(std::string(lv_label_get_text(value)) == "Not connected" && lv_screen_active() == folloup::network_details::Root() && !widgets::ToastShowing(),
          "mock wdrop: the page says Not connected in place, with no toast");
    Check(app_hooks::RunConsoleWord("mock wdrop") && lv_screen_active() == folloup::network_details::Root(), "mock wdrop again: no network to drop, the page as it was");
    Check(app_hooks::RunConsoleWord("mock wnet"), "mock wnet again: runs");
    Settle();
    value = lv_obj_get_child(folloup::network_details::PartsNow().rows[folloup::network_details::kStatus], 1);
    Check(router::Depth() == 3 && std::string(lv_label_get_text(value)) == "Connected", "mock wnet again: the page stands afresh, connected");
    Check(app_hooks::RunConsoleWord("mock wdeny") && !folloup::Forget("Home Studio") && folloup::Wifi().in_use == 0, "mock wdeny: the next Forget is refused");
    for (const char *line : {"mock wn", "mock wnetx", "mock wd", "mock wdropx"}) {
        Check(app_hooks::RunConsoleWord(line) && router::Depth() == 3, std::string("\"") + line + "\": not a word, the page stays");
    }
    Check(app_hooks::RunConsoleWord("mock w1"), "mock w1 puts the list back, which resets the refusal");
    Settle();
    Check(folloup::Forget("Home Studio"), "and Forget goes through again");
    Check(app_hooks::RunConsoleWord("mock w1"), "w1 again");
    Settle();
}

// `wok|wauth|wgone|wfail` land the join W8 holds, `wsok|wsnone|wsfail` the scan W3 holds, and no other screen's word lands either.
void TestWifiOutcomes()
{
    struct Join {
        const char *line;
        bool succeeded;
        folloup::ConnectFailure failure;
    };
    const Join joins[] = {{"mock wok", true, folloup::ConnectFailure::kGeneric}, {"mock wauth", false, folloup::ConnectFailure::kPassword},
                          {"mock wgone", false, folloup::ConnectFailure::kNotFound}, {"mock wfail", false, folloup::ConnectFailure::kGeneric}};
    for (const Join &j : joins) {
        Check(app_hooks::RunConsoleWord("mock w8"), "mock w8: runs");
        Settle();
        Check(folloup::Wifi().connect.phase == folloup::ConnectPhase::kStarted, std::string(j.line) + ": W8 holds a join in flight");
        const int before = s_locks;
        Check(app_hooks::RunConsoleWord(j.line), std::string(j.line) + ": a registered word runs");
        Settle();
        const folloup::ConnectRequest &c = folloup::Wifi().connect;
        Check(c.phase == (j.succeeded ? folloup::ConnectPhase::kSucceeded : folloup::ConnectPhase::kFailed) && (j.succeeded || c.failure == j.failure), std::string(j.line) + ": the outcome lands");
        Check(folloup::wifi::PartsNow().connect != nullptr && c.told, std::string(j.line) + ": the screen told it, once");
        Check(s_locks == before + 1, std::string(j.line) + ": the lock is taken once");
        const uint32_t generation = c.generation;
        Check(app_hooks::RunConsoleWord("mock wfail") && folloup::Wifi().connect.generation == generation, std::string(j.line) + ": a word after the outcome changes nothing");
    }
    struct Scan {
        const char *line;
        int rows;
        folloup::ScanPhase phase;
    };
    const Scan scans[] = {{"mock wsok", 6, folloup::ScanPhase::kDone}, {"mock wsnone", 0, folloup::ScanPhase::kDone}, {"mock wsfail", 0, folloup::ScanPhase::kFailed}};
    for (const Scan &sc : scans) {
        Check(app_hooks::RunConsoleWord("mock w3"), "mock w3: runs");
        Settle();
        Check(app_hooks::RunConsoleWord(sc.line), std::string(sc.line) + ": a registered word runs");
        Settle();
        Check(folloup::Wifi().scan == sc.phase && folloup::wifi::PartsNow().row_count == sc.rows, std::string(sc.line) + ": the scan lands and the page shows it");
    }
    // Another screen's words do not land Wi-Fi's join.
    Check(app_hooks::RunConsoleWord("mock w8"), "mock w8 for the other words: runs");
    Settle();
    for (const char *line : {"mock tok", "mock ntok", "mock dtok", "mock itok", "mock gok"}) {
        Check(app_hooks::RunConsoleWord(line) && folloup::Wifi().connect.phase == folloup::ConnectPhase::kStarted, std::string("`") + line + "` does not land Wi-Fi's join");
    }
}

// The route `settings.time` and the words for Time: `mock t1` to `t10` open it on the variant over Home, a number out of range is no variant, `tsok|tsfail` arm the next Save with no Wi-Fi,
// `tyok|tyfail` land the sync T4 holds and `tnet` brings the network's time; each word takes the lock once and a refused one never. Vibe check's `tok|tfail|tlimit` are not Time's.
void TestTimeWords()
{
    std::printf("the route `settings.time` and the words t1 to t10, tsok, tsfail, tyok, tyfail and tnet\n");
    Check(router::FindRoute("settings.time") != nullptr, "the boot step registers the `settings.time` route");
    for (int n = 1; n <= 10; ++n) {
        const std::string line = "mock t" + std::to_string(n);
        const int locks = s_locks, unlocks = s_unlocks;
        Check(app_hooks::RunConsoleWord(line.c_str()), line + ": a registered word runs");
        Settle();
        Check(router::Depth() == 2 && folloup::time_page::Root() != nullptr, line + ": Time is on top of Home");
        Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, line + ": the lock is taken once and given back");
    }
    const int locks = s_locks;
    for (const char *line : {"mock t0", "mock t11", "mock t99", "mock t01", "mock t1x", "mock t-1", "mock t", "mock tx", "mock to", "mock tsx", "mock tyx"}) {
        Check(app_hooks::RunConsoleWord(line), std::string("\"") + line + "\": the word `mock` runs and says it does not know the variant");
        Settle();
        Check(router::Depth() == 2 && folloup::time_page::Root() != nullptr, std::string("\"") + line + "\": Time is as it was");
    }
    Check(s_locks == locks, "an unknown Time variant does not take the lock");

    // The sync T4 holds lands either way, once.
    for (const char *line : {"mock tyok", "mock tyfail"}) {
        Check(app_hooks::RunConsoleWord("mock t4"), "mock t4: runs");
        Settle();
        Check(folloup::Time().sync.phase == folloup::TimePhase::kStarted, std::string(line) + ": T4 holds a sync in flight");
        const int before = s_locks;
        Check(app_hooks::RunConsoleWord(line), std::string(line) + ": a registered word runs");
        Settle();
        const bool ok = std::string(line) == "mock tyok";
        Check(folloup::Time().sync.phase == (ok ? folloup::TimePhase::kSucceeded : folloup::TimePhase::kFailed) && folloup::Time().sync.told, std::string(line) + ": the outcome lands and the screen told it, once");
        Check(s_locks == before + 1, std::string(line) + ": the lock is taken once");
        const uint32_t generation = folloup::Time().sync.generation;
        Check(app_hooks::RunConsoleWord("mock tyfail") && folloup::Time().sync.generation == generation, std::string(line) + ": a word after the outcome changes nothing");
    }
    // The save words arm the next Save with no Wi-Fi.
    Check(app_hooks::RunConsoleWord("mock t2") && app_hooks::RunConsoleWord("mock tsfail"), "mock t2 then tsfail: runs");
    Settle();
    Check(folloup::SaveTime(2, folloup::Time().clock, true) && folloup::Time().save.phase == folloup::TimePhase::kFailed, "tsfail fails the next Save");
    Check(app_hooks::RunConsoleWord("mock tsok") && folloup::SaveTime(2, folloup::Time().clock, true) && folloup::Time().save.phase == folloup::TimePhase::kSucceeded, "tsok lets the next Save land");
    // The network's time arrives with Wi-Fi connected only.
    Check(app_hooks::RunConsoleWord("mock t1") && app_hooks::RunConsoleWord("mock tnet"), "mock t1 then tnet: runs");
    Settle();
    Check(folloup::Time().clock.hour == 3 && folloup::Time().clock.minute == 7 && folloup::Time().clock.pm, "tnet brings the network's time, 3:07 PM");
    Check(app_hooks::RunConsoleWord("mock t2") && app_hooks::RunConsoleWord("mock tnet") && folloup::Time().clock.hour == 10, "with Wi-Fi off tnet changes nothing");
    // Another screen's words do not land Time's sync, and Time's do not land theirs.
    Check(app_hooks::RunConsoleWord("mock t4"), "mock t4 for the other words: runs");
    Settle();
    for (const char *line : {"mock tok", "mock tfail", "mock ntok", "mock dtok", "mock itok", "mock gok", "mock wok"}) {
        Check(app_hooks::RunConsoleWord(line) && folloup::Time().sync.phase == folloup::TimePhase::kStarted, std::string("`") + line + "` does not land Time's sync");
    }
    Check(app_hooks::RunConsoleWord("mock v1") && app_hooks::RunConsoleWord("mock tyok") && folloup::Ideas().transcribe.phase != folloup::TranscribePhase::kSucceeded, "Time's `tyok` does not land Vibe check's transcription");
}

// The toast's `gone` callback is the screen's own: a retired screen is deleted late, after the next one has set its callback, and its delete must not take the new
// one's away. Each screen's wait comes back at a press after an outcome replaced it.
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

    // Vibe check, then Notes, as `mock n5` does it from Vibe check: PopToRoot, PushRoute, then the router's deferred free of Vibe check.
    Check(app_hooks::RunConsoleWord("mock v5"), "mock v5: runs");
    Settle();
    Check(folloup::vibe::PartsNow().root != nullptr, "Vibe check is up");
    Check(app_hooks::RunConsoleWord("mock n5"), "mock n5 from Vibe check: runs");
    Settle();
    Check(folloup::vibe::PartsNow().root == nullptr && folloup::notes::Root() != nullptr, "Vibe check was freed late and Notes is up");
    wait_returns(folloup::notes::Root(), "Notes after Vibe check");

    // The reverse: Notes, then Vibe check.
    Check(app_hooks::RunConsoleWord("mock v5"), "mock v5 from Notes: runs");
    Settle();
    Check(folloup::notes::Root() == nullptr && folloup::vibe::PartsNow().root != nullptr, "Notes was freed late and Vibe check is up");
    wait_returns(folloup::vibe::PartsNow().root, "Vibe check after Notes");

    // To-dos after Notes, after Vibe check, and the reverses: each screen's late delete leaves the next one's callback, and a to-do's wait comes back.
    Check(app_hooks::RunConsoleWord("mock n5"), "mock n5: runs");
    Settle();
    Check(app_hooks::RunConsoleWord("mock d5"), "mock d5 from Notes: runs");
    Settle();
    Check(folloup::notes::Root() == nullptr && folloup::todos::Root() != nullptr, "Notes was freed late and To-dos is up");
    wait_returns(folloup::todos::Root(), "To-dos after Notes");
    Check(app_hooks::RunConsoleWord("mock n5"), "mock n5 from To-dos: runs");
    Settle();
    Check(folloup::todos::Root() == nullptr && folloup::notes::Root() != nullptr, "To-dos was freed late and Notes is up");
    wait_returns(folloup::notes::Root(), "Notes after To-dos");
    Check(app_hooks::RunConsoleWord("mock v5"), "mock v5 from Notes: runs");
    Settle();
    Check(app_hooks::RunConsoleWord("mock d5"), "mock d5 from Vibe check: runs");
    Settle();
    Check(folloup::vibe::PartsNow().root == nullptr && folloup::todos::Root() != nullptr, "Vibe check was freed late and To-dos is up");
    wait_returns(folloup::todos::Root(), "To-dos after Vibe check");
    Check(app_hooks::RunConsoleWord("mock v5"), "mock v5 from To-dos: runs");
    Settle();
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
    Check(app_hooks::RunConsoleWord("mock n5"), "mock n5 for Details: runs");
    Settle();
    Check(app_hooks::RunConsoleWord("mock i4"), "mock i4 from Notes: runs");
    Settle();
    Check(folloup::notes::Root() == nullptr && folloup::details::PartsNow().root != nullptr, "Notes was freed late and Details is up");
    wait_returns(folloup::details::PartsNow().root, "Details after Notes");
    Check(app_hooks::RunConsoleWord("mock n5"), "mock n5 from Details: runs");
    Settle();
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
    Check(app_hooks::RunConsoleWord("mock t4"), "mock t4: runs");
    Settle();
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
    Check(app_hooks::RunConsoleWord("mock n5"), "mock n5 from Time: runs");
    Settle();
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
    Check(app_hooks::RunConsoleWord("mock t4"), "mock t4 from Notes: runs");
    Settle();
    Check(folloup::notes::Root() == nullptr && folloup::time_page::Root() != nullptr, "Notes was freed late and Time is up");
    wait_returns(folloup::time_page::Root(), "Time after Notes", kSync);
}

// The route `welcome` and the words for Welcome: `mock o1` to `o8` open it on the variant (o7 and o8 over Settings, as Setup guide does), a number out of range is no variant, each word takes
// the lock once and a refused one never; Home's entered step opens it at the first entry only (the first run itself is `welcome_lvgl_test`'s).
void TestWelcomeWords()
{
    std::printf("the route `welcome` and the words o1 to o8, and Home's entered step\n");
    Check(router::FindRoute("welcome") != nullptr, "the boot step registers the `welcome` route");
    for (int n = 1; n <= 8; ++n) {
        const std::string line = "mock o" + std::to_string(n);
        const int locks = s_locks, unlocks = s_unlocks;
        Check(app_hooks::RunConsoleWord(line.c_str()), line + ": a registered word runs");
        Settle();
        Check(router::Depth() == (n <= 6 ? 2 : 3) && folloup::welcome::Root() != nullptr, line + ": Welcome is on top of Home" + (n <= 6 ? "" : " and Settings"));
        Check(widgets::CarouselIndex(folloup::welcome::PartsNow().carousel) == (n <= 6 ? n - 1 : n == 7 ? 0 : 5), line + ": it stands on the variant's card");
        Check(s_locks == locks + 1 && s_unlocks == unlocks + 1, line + ": the lock is taken once and given back");
    }
    const int locks = s_locks;
    for (const char *line : {"mock o0", "mock o9", "mock o10", "mock o99", "mock o01", "mock o1x", "mock o-1", "mock o", "mock ox", "mock oo"}) {
        Check(app_hooks::RunConsoleWord(line), std::string("\"") + line + "\": the word `mock` runs and says it does not know the variant");
        Settle();
        Check(router::Depth() == 3 && folloup::welcome::Root() != nullptr, std::string("\"") + line + "\": Welcome is as it was");
    }
    Check(s_locks == locks, "an unknown Welcome variant does not take the lock");
    // Home's entered step opens Welcome at Home's first entry only (TestFirstRunWiring's), so an entry of Home after a first-run variant opens nothing.
    router::PopToRoot();
    Settle();
    Check(router::Depth() == 1 && folloup::welcome::Root() == nullptr, "an o-word's Welcome pops back to Home, which opens nothing");
    folloup::Use(folloup::WelcomeVariant::kO1);
    router::PopToRoot();
    Settle();
    Check(!folloup::Welcome().seen && router::Depth() == 1 && folloup::welcome::Root() == nullptr, "with the flag unset a later entry of Home still shows nothing: only the first entry does");
    folloup::OpenWelcome(false);
    folloup::MarkWelcomeSeen();
}

// Notes' deck and Follow-ups' are two: a write on one leaves the other as it was, and building one screen again does not reload the other.
// `mock live` and the mock words in front of live data (FOLLOUP_UI_PORT §19): a mock word forces the mock only once the
// display's lock is held, and `mock live` lets it go, pops to Home and draws the live data — neither does anything on a
// refused lock, and `mock live` does nothing on a build with no live data.
void TestMockLive()
{
    folloup::SetLive(nullptr, nullptr);
    folloup::ForceMock(false);  // the words before left the mock forced
    const int locks = s_locks;
    Check(app_hooks::RunConsoleWord("mock live") && s_locks == locks, "mock live with no live data: runs, no lock");
    const int held = s_locks - s_unlocks;

    const folloup::HomeData live_home = {.weekday = "", .date = "", .todos_done = 2, .todos_total = 8, .followups = 7,
                                         .notes = 17, .todos = 8, .greeting = 0, .date_set = false,
                                         .banner = folloup::Banner::kNone};
    const widgets::DeviceStatus live_status = {nullptr, widgets::WifiState::kOff, false, 37, false};
    folloup::SetLive(&live_home, &live_status);
    Check(&folloup::Home() == &live_home, "live data set: Home reads it");

    s_lock_fails = true;
    Check(app_hooks::RunConsoleWord("mock p1"), "mock p1 with no lock: runs");
    Check(!folloup::MockForced() && &folloup::Home() == &live_home, "a refused lock forces no mock");
    s_lock_fails = false;

    Check(app_hooks::RunConsoleWord("mock p1"), "mock p1: runs");
    Check(folloup::MockForced() && &folloup::Home() != &live_home, "a mock word puts the mock in front of the live data");

    s_lock_fails = true;
    Check(app_hooks::RunConsoleWord("mock live"), "mock live with no lock: runs");
    Check(folloup::MockForced(), "a refused lock leaves the mock forced");
    s_lock_fails = false;

    Check(app_hooks::RunConsoleWord("mock f1") && router::Depth() == 2, "a screen above Home");
    Check(app_hooks::RunConsoleWord("mock live"), "mock live: runs");
    Check(!folloup::MockForced() && &folloup::Home() == &live_home, "mock live: the live data again");
    Check(router::Depth() == 1, "mock live: back to Home");
    // The two refused locks were never held, so they are the only takes with no give-back.
    Check(s_locks - s_unlocks == held + 2, "every lock taken is given back");

    folloup::SetLive(nullptr, nullptr);
    Check(app_hooks::RunConsoleWord("mock p1"), "the mock again for the tests after");
    folloup::ForceMock(false);
}

void TestDeckIsolation()
{
    std::printf("Notes' writes and Follow-ups' leave each other's list alone\n");
    Check(app_hooks::RunConsoleWord("mock f1"), "mock f1: runs");
    Settle();
    const std::string follow_before = DeckOf(folloup::Followups());
    Check(app_hooks::RunConsoleWord("mock n1"), "mock n1: runs");
    Settle();
    Check(DeckOf(folloup::Followups()) == follow_before, "building Notes leaves Follow-ups' list as it was");
    const std::string notes_before = DeckOf(folloup::Notes().list);

    // Notes writes: a follow-up, a delete and a to-do.
    Check(folloup::SetNoteFollowUp("note-01", true) == folloup::NoteWrite::kDone, "Notes: Follow up is done");
    Check(folloup::DeleteNote("note-02") == folloup::NoteWrite::kDone, "Notes: Delete is done");
    Check(folloup::MakeNoteATodo("note-04") == folloup::NoteWrite::kDone, "Notes: Make it a to-do is done");
    const std::string notes_after = DeckOf(folloup::Notes().list);
    Check(notes_after != notes_before, "the writes changed Notes' list");
    Check(DeckOf(folloup::Followups()) == follow_before, "Notes' writes leave Follow-ups' list unchanged");

    // Follow-ups built again, and its own writes.
    Check(app_hooks::RunConsoleWord("mock f1"), "mock f1 again: runs");
    Settle();
    Check(DeckOf(folloup::Followups()) == follow_before, "mock f1 reloads Follow-ups' list");
    Check(DeckOf(folloup::Notes().list) == notes_after, "mock f1 after Notes' writes leaves Notes' list as it was");
    const folloup::FollowupItem &first = folloup::Followups().days[0].items[0];
    const std::string id_first = first.recording_id;
    const std::string id_second = folloup::Followups().days[0].items[1].recording_id;
    Check(folloup::SetFollowupCompleted(id_first.c_str(), !first.checked) == folloup::FollowupWrite::kDone, "Follow-ups: Mark complete is done");
    Check(folloup::DeleteFollowup(id_second.c_str()) == folloup::FollowupWrite::kDone, "Follow-ups: Delete is done");
    Check(DeckOf(folloup::Followups()) != follow_before, "the writes changed Follow-ups' list");
    Check(DeckOf(folloup::Notes().list) == notes_after, "Follow-ups' writes leave Notes' list unchanged");

    // To-dos' deck is a third: its writes leave Follow-ups' and Notes' alone, theirs leave it alone, and building one screen again does not reload another.
    const std::string follow_now = DeckOf(folloup::Followups());
    Check(app_hooks::RunConsoleWord("mock d1"), "mock d1: runs");
    Settle();
    Check(DeckOf(folloup::Followups()) == follow_now && DeckOf(folloup::Notes().list) == notes_after, "building To-dos leaves Follow-ups' and Notes' lists as they were");
    const std::string todos_before = DeckOf(folloup::Todos().list);
    Check(folloup::SetTodoFollowUp("todo-01", true) == folloup::TodoWrite::kDone, "To-dos: Follow up is done");
    Check(folloup::SetTodoCompleted("todo-02", true) == folloup::TodoWrite::kDone, "To-dos: Mark complete is done");
    Check(folloup::DeleteTodo("todo-04") == folloup::TodoWrite::kDone, "To-dos: Delete is done");
    const std::string todos_after = DeckOf(folloup::Todos().list);
    Check(todos_after != todos_before, "the writes changed To-dos' list");
    Check(DeckOf(folloup::Followups()) == follow_now && DeckOf(folloup::Notes().list) == notes_after, "To-dos' writes leave Follow-ups' and Notes' lists unchanged");
    // A to-do's done flag is its own: Follow-ups' completion of a recording does not set it, nor does completing a to-do set Follow-ups'.
    Check(app_hooks::RunConsoleWord("mock f1"), "mock f1 once more: runs");
    Settle();
    Check(DeckOf(folloup::Todos().list) == todos_after, "mock f1 leaves To-dos' list as it was");
    const folloup::FollowupItem &f_first = folloup::Followups().days[0].items[0];
    Check(folloup::SetFollowupCompleted(f_first.recording_id, !f_first.checked) == folloup::FollowupWrite::kDone, "Follow-ups: Mark complete is done once more");
    Check(DeckOf(folloup::Todos().list) == todos_after, "Follow-ups' writes leave To-dos' list unchanged");
    Check(app_hooks::RunConsoleWord("mock n1"), "mock n1 once more: runs");
    Settle();
    Check(folloup::SetNoteFollowUp("note-01", true) == folloup::NoteWrite::kDone && folloup::DeleteNote("note-05") == folloup::NoteWrite::kDone, "Notes: two writes are done once more");
    Check(DeckOf(folloup::Todos().list) == todos_after, "Notes' writes leave To-dos' list unchanged");
    Check(app_hooks::RunConsoleWord("mock d1"), "mock d1 again: runs");
    Settle();
    Check(DeckOf(folloup::Todos().list) == todos_before, "mock d1 reloads To-dos' list");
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
    TestNotesWords();
    TestNotesRefused();
    TestNotesOutcomes();
    TestNotesBareWord();
    TestTodosWords();
    TestTodosRefused();
    TestTodosOutcomes();
    TestDetailsWords();
    TestSettingsWords();
    TestWifiWords();
    TestTimeWords();
    TestWelcomeWords();
    TestToastGoneAcrossScreens();
    TestToastGoneDetails();
    TestToastGoneTime();
    TestDeckIsolation();
    TestMockLive();
    std::printf("folloup: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
