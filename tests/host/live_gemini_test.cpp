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
    folloup::live_gemini::Start(OnBar);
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
    folloup::live_gemini::Start(OnBar);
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
    folloup::live_gemini::Start(OnBar);
    Check(s_bar.size() == bars + 2 && !s_bar[bars] && s_bar.back(),
          "a service already ready and joined: Start hands the bar no star, then the star, with no event");
    Check(s_async_calls == calls && s_async == nullptr, "and asks nothing of LVGL for it");
    Check(s_locks == s_unlocks, "every lock is released");
}

}  // namespace

int main()
{
    TestStart();
    TestStar();
    TestWords();
    TestInitRefused();
    TestStartReady();
    std::printf("live_gemini: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
