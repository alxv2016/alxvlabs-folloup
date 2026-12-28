// Host test of the live Gemini (components/folloup/live_gemini.cpp), slice 5, on the computer with no network:
// gemini_service is a stand-in the test sets and whose events it sends, as the service's tasks do; the display's lock
// and LVGL's async call are stand-ins too, and nothing of LVGL is linked (FOLLOUP_UI_PORT §19, slice 5). It checks that
// Start hands the bar no star and hears the service before starting it, and shows the star at once over a service already
// ready and joined, with no event; that the star shows only while Gemini is ready
// and Wi-Fi joined, the old's rule; that an event draws nothing on its own task, only asks LVGL's next pass, once per
// pass however many events come, and the bar hears only a change; that a lock refused changes nothing; that `gemini`
// reads the state and `gemini check` asks for a check. The host builds as a shipped image does, without
// CONFIG_FOLLOUP_BENCH_GEMINI_KEY: `gemini key <key>` and `gemini forget` then store and erase nothing, and are answered
// as unknown words. The bench build's words are live_gemini_bench_test's, and walked on the board by
// tests/bench/gemini_key.py.
// host-sources: components/folloup/live_gemini.cpp
// Build and run: bash tests/host/run.sh live_gemini

#include <cstdio>
#include <string>
#include <vector>

#include "../../components/folloup/live_gemini.h"
#include "gemini_service.h"
#include "lvgl.h"
#include "lvgl_display.h"

namespace gs = gemini_service;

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

// The service.
gs::EventHandler s_handler = nullptr;
bool s_handler_before_init = false;
int s_inits = 0;
esp_err_t s_init_err = ESP_OK;
gs::Snapshot s_snapshot;
int s_checks_asked = 0;
bool s_check_starts = true;
int s_key_sets = 0;
int s_key_clears = 0;

// The display and LVGL.
bool s_lock_ok = true;
int s_locks = 0;
int s_unlocks = 0;
lv_async_cb_t s_async = nullptr;
int s_async_calls = 0;

// The bar.
std::vector<bool> s_bar;

void OnBar(bool star) { s_bar.push_back(star); }

// The status message the service sets when it stores a key; the news reads the count of stores, never this.
constexpr const char *kStoredStatus = "Gemini API key stored";

// The key's news: each time the hook is called, the record as it stood then.
std::vector<folloup::KeyNews> s_news_raised;
bool s_news_held = false;  // what the hook answers: Settings, on top, holds the news behind a toast standing on it
bool OnNews()
{
    s_news_raised.push_back(folloup::live_gemini::News());
    return s_news_held;
}

}  // namespace

namespace gemini_service {
esp_err_t Init()
{
    s_handler_before_init = s_handler != nullptr;
    ++s_inits;
    return s_init_err;
}
void SetEventHandler(EventHandler handler, void *) { s_handler = handler; }
Snapshot GetSnapshot() { return s_snapshot; }
KeyResult SetApiKey(const char *)
{
    ++s_key_sets;
    return KeyResult::kStored;
}
bool ClearStoredApiKey()
{
    ++s_key_clears;
    return true;
}
bool BeginAuthentication()
{
    ++s_checks_asked;
    return s_check_starts;
}
}  // namespace gemini_service

namespace lvgl_display {
bool Lock(uint32_t)
{
    if (!s_lock_ok) {
        return false;
    }
    ++s_locks;
    return true;
}
void Unlock() { ++s_unlocks; }
}  // namespace lvgl_display

extern "C" lv_result_t lv_async_call(lv_async_cb_t cb, void *)
{
    s_async = cb;
    ++s_async_calls;
    return LV_RESULT_OK;
}

namespace {

// The service tells its state, as one of its tasks does.
void Tell(bool ready, bool connected)
{
    s_snapshot.runtime.ready = ready;
    s_snapshot.runtime.network_connected = connected;
    s_snapshot.settings.configured = ready;
    if (s_handler != nullptr) {
        s_handler(gs::Event{s_snapshot}, nullptr);
    }
}

// LVGL's next pass runs what was asked of it.
void Pass()
{
    const lv_async_cb_t cb = s_async;
    s_async = nullptr;
    if (cb != nullptr) {
        cb(nullptr);
    }
}

void TestStart()
{
    folloup::live_gemini::Start(OnBar, OnNews);
    Check(s_bar.size() == 1 && !s_bar.back(), "Start hands the bar no star");
    Check(s_inits == 1 && s_handler_before_init, "the service is heard before it starts");
}

void TestStar()
{
    Tell(true, false);
    Check(s_async_calls == 1 && s_bar.size() == 1, "an event draws nothing on its own task: it asks LVGL's next pass");
    Tell(false, true);
    Tell(true, true);
    Check(s_async_calls == 1, "one pass asked, however many events come before it");
    Pass();
    Check(s_bar.size() == 2 && s_bar.back(), "ready and Wi-Fi joined: the star shows");
    Tell(true, true);
    Pass();
    Check(s_bar.size() == 2, "the bar hears only a change");
    Tell(true, false);
    Pass();
    Check(s_bar.size() == 3 && !s_bar.back(), "Wi-Fi left: no star, though the key is still good");
    Tell(true, true);
    Pass();
    Tell(false, true);
    Pass();
    Check(s_bar.size() == 5 && !s_bar.back(), "not ready: no star");

    // Two tasks' events arrive out of order: the older one, not joined, lands after the state became ready and joined.
    Tell(true, true);
    gs::Event stale;
    stale.snapshot.runtime.ready = true;
    stale.snapshot.runtime.network_connected = false;
    s_handler(stale, nullptr);
    Pass();
    Check(s_bar.size() == 6 && s_bar.back(), "an event's older snapshot does not win: the pass reads the state now");

    s_lock_ok = false;
    const int calls = s_async_calls;
    Tell(true, true);
    s_lock_ok = true;
    Check(s_async_calls == calls && s_async == nullptr, "no lock: nothing is asked of LVGL");
}

void TestWords()
{
    s_snapshot.runtime.last_error_code = "INVALID_ARGUMENT";
    folloup::live_gemini::Console(nullptr);
    Check(s_key_sets == 0 && s_checks_asked == 0, "`gemini` reads and changes nothing");
    folloup::live_gemini::Console("check");
    Check(s_checks_asked == 1, "`gemini check` asks for a check");
    s_check_starts = false;
    folloup::live_gemini::Console("check");
    Check(s_checks_asked == 2, "and says when none starts");

    const std::string key = "key AIza" + std::string(35, 'x');
    folloup::live_gemini::Console(key.c_str());
    folloup::live_gemini::Console("key");
    folloup::live_gemini::Console("forget");
    Check(s_key_sets == 0 && s_key_clears == 0, "a shipped build stores and erases nothing from the console");
    Check(s_locks == s_unlocks, "every lock is released");
}

void TestInitRefused()
{
    // A second Start, as a service that would not start: the star stays off and the bar is told so.
    s_init_err = ESP_FAIL;
    const size_t bars = s_bar.size();
    folloup::live_gemini::Start(OnBar, OnNews);
    Check(s_bar.size() == bars + 1 && !s_bar.back(), "a service that does not start leaves the star off");
}

void TestStartReady()
{
    // A Start over a service that is ready and joined already, as after a key checked on an earlier join: Start reads its state
    // after Init, so the star shows at once, with no event sent and no pass asked of LVGL.
    s_init_err = ESP_OK;
    s_snapshot.runtime.ready = true;
    s_snapshot.runtime.network_connected = true;
    s_async = nullptr;
    const int calls = s_async_calls;
    const size_t bars = s_bar.size();
    folloup::live_gemini::Start(OnBar, OnNews);
    Check(s_bar.size() == bars + 2 && !s_bar[bars] && s_bar.back(),
          "a service already ready and joined: Start hands the bar no star, then the star, with no event");
    Check(s_async_calls == calls && s_async == nullptr, "and asks nothing of LVGL for it");
    Check(s_locks == s_unlocks, "every lock is released");
}

// The service's state as it stands when a key is stored, erased or answered for, and the event it sends.
void KeyState(bool configured, bool refused, const char *status, bool store = false)
{
    s_snapshot.settings.configured = configured;
    s_snapshot.settings.stores += store ? 1 : 0;
    s_snapshot.runtime.key_refused = refused;
    s_snapshot.runtime.last_status_message = status;
    if (s_handler != nullptr) {
        s_handler(gs::Event{s_snapshot}, nullptr);
    }
}

// A key stored: the service counts it, as SetApiKey does, and says so.
void Store()
{
    KeyState(true, false, kStoredStatus, true);
}

folloup::KeyNewsKind Raised()
{
    Pass();
    return s_news_raised.empty() ? folloup::KeyNewsKind::kNone : s_news_raised.back().kind;
}

// The key's news (FOLLOUP_UI_PORT §19, The Gemini key's news): raised once for each change, on LVGL's pass, from the
// state the pass reads; a key stored at the boot is none. The parts run in order, each from where the last left off.
void TestKeyNewsBoot()
{
    // A service holding a key at the boot, refused before: no news at Start.
    s_init_err = ESP_OK;
    s_snapshot = {};
    s_snapshot.settings.configured = true;
    s_snapshot.runtime.key_refused = true;
    s_snapshot.runtime.last_status_message = "Gemini API key available";
    s_news_raised.clear();
    folloup::live_gemini::Start(OnBar, OnNews);
    s_async = nullptr;
    Check(s_news_raised.empty() && folloup::live_gemini::News().kind == folloup::KeyNewsKind::kNone, "a key stored and refused at the boot is no news");
    KeyState(true, true, "Authentication failed");
    Check(Raised() == folloup::KeyNewsKind::kNone && s_news_raised.empty(), "an event over the same key and the same refusal is no news");

    // Erased: deleted. Stored: saved. Both once, each with its own generation, untold until Settings tells it.
    KeyState(false, false, "Gemini API key cleared");
    Check(s_news_raised.empty(), "an event asks LVGL's pass and raises nothing on its own task");
    Check(Raised() == folloup::KeyNewsKind::kDeleted && s_news_raised.size() == 1, "the key erased: deleted news, once");
    const folloup::KeyNews deleted = folloup::live_gemini::News();
    Check(deleted.kind == folloup::KeyNewsKind::kDeleted && !s_news_raised.back().told, "the record holds it, untold when the hook is called");
    Check(deleted.told, "and a deleted Settings did not take is dropped as the hook returns: told");
    KeyState(false, false, "Gemini API key cleared");
    Check(Raised() == folloup::KeyNewsKind::kDeleted && s_news_raised.size() == 1, "the same state again is no new news");
    Store();
    Check(Raised() == folloup::KeyNewsKind::kSaved && s_news_raised.size() == 2, "a key stored: saved news");
    Check(folloup::live_gemini::News().generation == deleted.generation + 1 && folloup::live_gemini::News().told, "its generation is the next, and a saved not taken is dropped");
}

void TestKeyNewsStores()
{
    // A key stored over a key stored: the service's count of stores moves, whatever its status says, and it is saved again.
    KeyState(true, false, "Authenticating with Gemini");
    Check(Raised() == folloup::KeyNewsKind::kSaved && s_news_raised.size() == 2, "the check's own events are no news");
    Store();
    KeyState(true, false, "Authenticating with Gemini");  // the check starts before LVGL's pass: the earlier event kept what the store said
    Check(Raised() == folloup::KeyNewsKind::kSaved && s_news_raised.size() == 3, "a key stored over a key stored is saved again, though the check began before LVGL's pass");
    Store();
    Check(Raised() == folloup::KeyNewsKind::kSaved && s_news_raised.size() == 4, "a key stored over a key stored, the check not yet begun: saved again");
    KeyState(true, false, kStoredStatus);  // a Wi-Fi event while the status still says stored, no store counted
    Check(Raised() == folloup::KeyNewsKind::kSaved && s_news_raised.size() == 4, "an event while the status still says stored is not a second store");
    Store();  // offline, a key stored over a key stored and unchecked: nothing but the count of stores changes
    Check(Raised() == folloup::KeyNewsKind::kSaved && s_news_raised.size() == 5, "a key stored over an unchecked one, offline, is saved again");
}

void TestKeyNewsRefusal()
{
    // Google's answer: a refusal is news, once, and held (untold) for Settings; accepting is none.
    KeyState(true, false, "Gemini 2.5 Flash");  // accepted: the star's alone
    Check(Raised() == folloup::KeyNewsKind::kSaved && s_news_raised.size() == 5, "Google accepting the key is no news");
    KeyState(true, true, "Authentication failed");
    Check(Raised() == folloup::KeyNewsKind::kRefused && s_news_raised.size() == 6, "Google refusing the key: refused news");
    Check(!folloup::live_gemini::News().told && !s_news_raised.back().told, "a refusal Settings did not take is held, untold");
    KeyState(true, true, "Authentication failed");
    Check(Raised() == folloup::KeyNewsKind::kRefused && s_news_raised.size() == 6, "the same refusal is not told twice");
    folloup::live_gemini::MarkNewsTold();
    Check(folloup::live_gemini::News().told, "Settings marks it told");

    // The refusal clears at a join and returns with the next check: news again. A no-answer is none (the service leaves key_refused false).
    KeyState(true, false, "Authenticating with Gemini");
    Pass();
    KeyState(true, false, "Authentication failed");  // 429, 5xx or no answer: key_refused false
    Check(Raised() == folloup::KeyNewsKind::kRefused && s_news_raised.size() == 6, "a no-answer, a 429 or a 5xx is no news");
    KeyState(true, true, "Authentication failed");
    Check(Raised() == folloup::KeyNewsKind::kRefused && s_news_raised.size() == 7, "a refusal after Wi-Fi joined again is news again");
    Check(!folloup::live_gemini::News().told, "held, untold, for Settings");
    KeyState(true, false, "Authenticating with Gemini");  // Wi-Fi joined again: the service clears the refusal
    Check(Raised() == folloup::KeyNewsKind::kRefused && s_news_raised.size() == 7 && folloup::live_gemini::News().told,
          "a held refusal that clears before Settings tells it is dropped, and raises nothing");
}

void TestKeyNewsReplaced()
{
    // Stored over a refused key, and refused again before LVGL's pass: the refusal is the news.
    folloup::live_gemini::MarkNewsTold();
    Store();
    KeyState(true, true, "Authentication failed");
    Check(Raised() == folloup::KeyNewsKind::kRefused && s_news_raised.size() == 8 && !folloup::live_gemini::News().told,
          "a key stored and refused before LVGL's pass: the refusal is the news, once");

    // Erased while a refusal is held: deleted replaces it, since the key it was about is gone.
    KeyState(false, false, "Gemini API key cleared");
    Check(Raised() == folloup::KeyNewsKind::kDeleted && s_news_raised.size() == 9 && folloup::live_gemini::News().kind == folloup::KeyNewsKind::kDeleted, "erasing the key replaces the held refusal");

    // A lock refused: nothing is asked, and nothing is raised until an event does.
    s_lock_ok = false;
    const size_t raised = s_news_raised.size();
    KeyState(true, false, kStoredStatus, true);
    s_lock_ok = true;
    Check(Raised() == folloup::KeyNewsKind::kDeleted && s_news_raised.size() == raised, "no lock: nothing raised");
    Check(s_locks == s_unlocks, "every lock is released");
}

// Settings on top holds a saved or a deleted behind a toast standing on it ("Show it after", the person, 2026-12-28): the hook says so, and the news
// is kept untold for Settings to tell, not dropped. The latest still replaces it.
void TestKeyNewsHeld()
{
    s_news_held = true;
    Store();
    Check(Raised() == folloup::KeyNewsKind::kSaved && !folloup::live_gemini::News().told, "a saved Settings holds is kept, untold");
    KeyState(false, false, "Gemini API key cleared");
    Check(Raised() == folloup::KeyNewsKind::kDeleted && !folloup::live_gemini::News().told, "a deletion after it replaces it, kept untold too");
    folloup::live_gemini::MarkNewsTold();
    Check(folloup::live_gemini::News().told, "Settings marks it told when it tells it");
    s_news_held = false;
    Store();
    Check(Raised() == folloup::KeyNewsKind::kSaved && folloup::live_gemini::News().told, "not held: a saved is dropped as the hook returns");
}

}  // namespace

int main()
{
    TestStart();
    TestStar();
    TestWords();
    TestInitRefused();
    TestStartReady();
    TestKeyNewsBoot();
    TestKeyNewsStores();
    TestKeyNewsRefusal();
    TestKeyNewsReplaced();
    TestKeyNewsHeld();
    std::printf("live_gemini: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
