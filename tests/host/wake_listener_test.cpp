// The wake word's listener on the host (components/wake_word/listener.cpp; WAKE_WORD §2, §2.1, §2.2), compiled as it
// is, its task's loop run inline on the test's thread: the FreeRTOS stand-in hands the test the task's function, and
// each wait for a notification is a step the test scripts, ending the endless loop by a throw. The microphone service
// and the detector are fakes that write what was called, in order, and what MicHeld() said then. It checks that the
// listener takes the claim before it builds the detector, drops the settle, lets the microphone go before it says the
// phrase was heard, tears the shared detector down before MicHeld() falls, waits a retry's second after any failure
// (a refused claim, a failed start, settle or read), keeps a hold's want, and drops a phrase heard once nobody asks.
// Run: bash tests/host/run.sh wake_listener
// host-sources: components/wake_word/listener.cpp

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "board_config.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "microphone_service.h"
#include "wake_word.h"

namespace {

int failures = 0;
int checks = 0;

void Check(bool ok, const char *what)
{
    ++checks;
    if (!ok) {
        ++failures;
        std::printf("FAIL  %s\n", what);
    }
}

// What the listener called, in order; "stop" and "disable" say whether MicHeld() was still true then.
std::vector<std::string> g_events;
void Note(const std::string &what) { g_events.push_back(what); }
int Count(const std::string &what)
{
    int n = 0;
    for (const std::string &e : g_events) {
        n += e == what ? 1 : 0;
    }
    return n;
}
// The index of the n-th (0-based) event `what`, or -1.
int IndexOf(const std::string &what, int nth = 0)
{
    for (size_t i = 0; i < g_events.size(); ++i) {
        if (g_events[i] == what && nth-- == 0) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// The fakes' answers.
bool g_available = true;
bool g_bench_running = false;  // the bench's trial holds the detector
bool g_start_ok = true;
std::vector<esp_err_t> g_enable_results;  // one per Enable(), then ESP_OK
esp_err_t g_discard_result = ESP_OK;
std::vector<esp_err_t> g_read_results;    // one per ReadSamples(), then ESP_OK
uint32_t g_discard_ms = 0;
bool g_listening_while_fed = false;
std::function<bool(int)> g_on_feed;       // the n-th Feed() (1-based): heard?
int g_feeds = 0;
std::function<void()> g_on_discard;       // runs during the settle, as a stop or a hold arriving then would

// The task: made once, its function kept, run by the test; its notifications counted; its waits scripted.
void (*g_run)(void *) = nullptr;
bool g_create_fails = false;
int g_tasks_made = 0;
int g_gives = 0;
struct EndRun {};
std::function<void(int)> g_on_take;       // the n-th wait (1-based) of this run; throw EndRun to end it
int g_takes = 0;
std::vector<std::string> g_lines;

BaseType_t MakeTask(void (*task)(void *), const char *, void *)
{
    if (g_create_fails) {
        return pdFAIL;
    }
    ++g_tasks_made;
    g_run = task;
    return pdPASS;
}
TaskHandle_t Handle(const char *) { return reinterpret_cast<TaskHandle_t>(0x1); }
void Give(TaskHandle_t) { ++g_gives; }
uint32_t Take()
{
    ++g_takes;
    Note("take");
    if (g_on_take) {
        g_on_take(g_takes);
    }
    return 1;
}
void HearLog(const char *tag, const char *line)
{
    if (std::strcmp(tag, "wake_listen") == 0) {
        g_lines.emplace_back(line);
    }
}

// Runs the listener's task until a wait throws: `on_take` decides each wait, and by default the first wakes it and the
// next ends the run.
void RunTask(std::function<void(int)> on_take = nullptr)
{
    g_takes = 0;
    g_on_take = on_take ? on_take : [](int n) {
        if (n > 1) {
            throw EndRun{};
        }
    };
    try {
        g_run(nullptr);
    } catch (const EndRun &) {
    }
    g_on_take = nullptr;
}

// A fresh case: nothing asked, no hold, the fakes good, the log empty.
void Fresh()
{
    wake_word::StopListening();
    wake_word::Hold(false);
    wake_word::TakeHeard();
    g_events.clear();
    g_lines.clear();
    g_available = true;
    g_bench_running = false;
    g_start_ok = true;
    g_enable_results.clear();
    g_discard_result = ESP_OK;
    g_read_results.clear();
    g_on_feed = [](int) { return false; };
    g_feeds = 0;
    g_on_discard = nullptr;
    g_gives = 0;
}

void TestNoTask()
{
    g_available = false;
    Check(!wake_word::StartListening(), "no model: StartListening() refuses");
    Check(g_tasks_made == 0, "no model: no task is made");
    g_available = true;
    g_create_fails = true;
    Check(!wake_word::StartListening(), "no memory for the task: StartListening() refuses");
    g_create_fails = false;
    Check(!wake_word::MicHeld() && !wake_word::Listening(), "nothing made: the microphone is not held");
}

void TestHeard()
{
    Fresh();
    Check(wake_word::StartListening(), "StartListening() says yes");
    Check(g_tasks_made == 1 && g_gives == 1, "the task is made once and woken");
    Check(wake_word::StartListening() && g_gives == 1 && g_tasks_made == 1, "asked again: idempotent, no second wake");
    g_on_feed = [](int n) {
        g_listening_while_fed = wake_word::Listening();
        return n == 3;
    };
    RunTask();
    Check(IndexOf("enable held=1") >= 0 && IndexOf("enable held=1") < IndexOf("start"),
          "the claim before the detector: a refused claim builds no 30 KB arena");
    Check(g_events.size() > 1 && g_events[1] == "enable held=1", "MicHeld() is up before the claim is taken");
    Check(g_discard_ms == board_config::kMicLevelSettleMs, "the power-up's settle is dropped before the detector hears");
    Check(g_listening_while_fed, "Listening() while the detector runs on the open microphone");
    Check(g_feeds == 3, "fed until the phrase");
    Check(IndexOf("disable held=1") >= 0 && IndexOf("disable held=1") < IndexOf("stop held=1"),
          "the microphone let go, then the detector torn down, both while MicHeld() is still up");
    Check(!wake_word::MicHeld() && !wake_word::Listening(), "after the phrase: the microphone is free");
    Check(wake_word::TakeHeard(), "the phrase is told once the microphone is free");
    Check(!wake_word::TakeHeard(), "and told once");
    Check(Count("enable held=1") == 1, "having heard, it stops: no second listening until asked");
    Check(!g_lines.empty() && g_lines.back().find("heard \"Hey Sticky\"") == 0, "the detection is logged");
}

void TestStop()
{
    Fresh();
    wake_word::StartListening();
    g_on_feed = [](int n) {
        if (n == 2) {
            wake_word::StopListening();
        }
        return false;
    };
    const int gives = g_gives;
    RunTask();
    Check(g_gives == gives + 1, "StopListening() wakes the task");
    Check(g_feeds == 2, "a stop is seen within a block");
    Check(Count("disable held=1") == 1 && Count("stop held=1") == 1, "a stop lets the microphone go and the detector down");
    Check(!wake_word::MicHeld() && !wake_word::TakeHeard(), "after a stop: free, nothing heard");
    const int given = g_gives;
    wake_word::StopListening();
    Check(g_gives == given, "a stop when nothing is asked wakes nothing");

    Fresh();
    wake_word::StartListening();
    g_on_feed = [](int) {
        wake_word::StopListening();  // the glass covered as the phrase completes
        return true;
    };
    RunTask();
    Check(!wake_word::TakeHeard(), "a phrase heard once nobody asks is dropped");
}

// After a failure the next try waits a retry's second, a wait for a notification between two claims; the run ends at
// the wait after `ends_at` claims.
void CheckRetries(const char *what, int tries)
{
    std::string w = what;
    for (int i = 0; i + 1 < tries; ++i) {
        const int take = IndexOf("take", i + 1);
        Check(take > IndexOf("enable held=1", i) && take < IndexOf("enable held=1", i + 1),
              (w + ": the next try waits a retry's second").c_str());
    }
    Check(!wake_word::MicHeld(), (w + ": the microphone is free between tries").c_str());
}

// The task's waits as most cases want them: the first wakes it, the `stop_at`-th stops the listening, the next ends.
std::function<void(int)> StopAt(int stop_at)
{
    return [stop_at](int n) {
        if (n == stop_at) {
            wake_word::StopListening();
        }
        if (n > stop_at) {
            throw EndRun{};
        }
    };
}

// The claim refused (a recording or a bench word holds it), twice.
void TestRetryRefusedClaim()
{
    Fresh();
    g_enable_results = {ESP_FAIL, ESP_FAIL};
    wake_word::StartListening();
    g_on_feed = [](int) { return true; };
    RunTask([](int n) {
        if (n > 3 && !wake_word::MicHeld() && wake_word::TakeHeard()) {
            throw EndRun{};
        }
    });
    Check(Count("enable held=1") == 3, "refused twice, then taken");
    Check(Count("start") == 1, "no detector built while the claim is refused");
    Check(Count("disable held=1") == 1, "a refused claim gives nothing back");
    CheckRetries("a refused claim", 3);
}

// The detector would not start: the claim is given back, and the next try waits.
void TestRetryFailedStart()
{
    Fresh();
    g_start_ok = false;
    wake_word::StartListening();
    RunTask([](int n) {
        if (n == 3) {
            g_start_ok = true;
        }
        StopAt(3)(n);
    });
    Check(IndexOf("disable held=1") > IndexOf("start"), "a failed start gives the claim back");
    CheckRetries("a failed start", 2);
}

// The settle failed: false, so the next try waits (WAKE_WORD §2.1).
void TestRetryFailedSettle()
{
    Fresh();
    g_discard_result = ESP_FAIL;
    wake_word::StartListening();
    RunTask(StopAt(3));
    Check(g_feeds == 0 && Count("stop held=1") >= 1, "a failed settle feeds nothing and tears the detector down");
    CheckRetries("a failed settle", 2);
}

// A read failed: false, so the next try waits, never a start every block (WAKE_WORD §2.1).
void TestRetryFailedRead()
{
    Fresh();
    g_read_results = {ESP_FAIL};
    g_on_feed = [](int) {
        wake_word::StopListening();  // the second try reads, then is stopped
        return false;
    };
    wake_word::StartListening();
    RunTask(StopAt(3));
    Check(Count("stop held=1") == 2, "a failed read tears the detector down, and the next try builds it again");
    CheckRetries("a failed read", 2);
}

// The bench's trial holds the detector: never borrowed, and the next try waits.
void TestRetryBenchTrial()
{
    Fresh();
    g_bench_running = true;
    wake_word::StartListening();
    RunTask(StopAt(2));
    Check(Count("enable held=1") == 0 && Count("stop held=1") == 0, "the trial's detector is neither claimed nor stopped");
    Check(!wake_word::MicHeld(), "the trial running: the microphone is not held");
}

// A hold or a stop that comes during the settle: the settle cannot be left early (WAKE_WORD §2.2), so the listener
// finishes it, feeds nothing, and lets the microphone go.
void TestDuringSettle()
{
    Fresh();
    wake_word::StartListening();
    g_on_discard = [] { wake_word::Hold(true); };
    g_on_feed = [](int) { return true; };
    bool free_at_hold = false;
    int enables_at_hold = -1;
    RunTask([&](int n) {
        if (n == 2) {
            free_at_hold = !wake_word::MicHeld();
            enables_at_hold = Count("enable held=1");
            g_on_discard = nullptr;
            wake_word::Hold(false);
        }
        if (n > 2) {
            throw EndRun{};
        }
    });
    Check(free_at_hold && enables_at_hold == 1, "a hold during the settle: the microphone let go once the settle ends");
    Check(g_feeds == 1, "a hold during the settle: nothing fed until the hold ends");
    Check(Count("enable held=1") == 2 && wake_word::TakeHeard(), "the hold ended: it listens again and hears");

    Fresh();
    wake_word::StartListening();
    g_on_discard = [] { wake_word::StopListening(); };
    RunTask();
    Check(g_feeds == 0 && Count("disable held=1") == 1 && Count("stop held=1") == 1,
          "a stop during the settle: nothing fed, the microphone and the detector let go");
    Check(!wake_word::MicHeld() && !wake_word::TakeHeard(), "a stop during the settle: free, nothing heard");
}

// A hold during a listening: the microphone let go, the want kept, and the listening back on Hold(false).
void TestHoldDuringListening()
{
    Fresh();
    wake_word::StartListening();
    g_on_feed = [](int n) {
        if (n == 2) {
            wake_word::Hold(true);
        }
        return n == 4;
    };
    int enables_at_hold = -1;
    bool free_at_hold = false;
    RunTask([&](int n) {
        if (n == 2) {
            enables_at_hold = Count("enable held=1");
            free_at_hold = !wake_word::MicHeld();
            wake_word::Hold(false);
        }
        if (n > 2) {
            throw EndRun{};
        }
    });
    Check(enables_at_hold == 1 && free_at_hold, "held: the microphone is let go and nothing is claimed");
    Check(Count("enable held=1") == 2, "freed: the want was kept, so it listens again");
    Check(wake_word::TakeHeard(), "and hears the phrase after the hold");

    // A phrase completed as the hold began is dropped.
    Fresh();
    wake_word::StartListening();
    g_on_feed = [](int) {
        wake_word::Hold(true);
        return true;
    };
    RunTask();
    Check(!wake_word::TakeHeard(), "a phrase heard as a hold begins is dropped");
}

// Asked or stopped while held: the want set during the hold is what happens when it ends.
void TestHoldWant()
{
    Fresh();
    wake_word::Hold(true);
    wake_word::StartListening();
    RunTask([](int n) {
        if (n == 1) {
            wake_word::StopListening();
            wake_word::Hold(false);
        }
        if (n > 1) {
            throw EndRun{};
        }
    });
    Check(Count("enable held=1") == 0, "asked during a hold, then stopped: nothing listens when the hold ends");

    Fresh();
    wake_word::Hold(true);
    Check(wake_word::StartListening(), "asked while held: yes");
    g_on_feed = [](int) { return true; };
    RunTask([](int n) {
        if (n == 1) {
            Check(!wake_word::MicHeld(), "held and asked: nothing is taken yet");
        }
        if (n == 2) {
            wake_word::Hold(false);
        }
        if (n > 2) {
            throw EndRun{};
        }
    });
    Check(Count("enable held=1") == 1, "the hold ended: the listening asked for starts");
    Fresh();
}

}  // namespace

// The microphone service: each call written, with MicHeld() where it matters.
namespace microphone_service {
esp_err_t Enable()
{
    Note(std::string("enable held=") + (wake_word::MicHeld() ? "1" : "0"));
    // A listener that retries with no wait claims again at once, forever: stopped here, so the case fails, not hangs.
    if (Count("enable held=1") > 20) {
        wake_word::StopListening();
    }
    if (g_enable_results.empty()) {
        return ESP_OK;
    }
    const esp_err_t r = g_enable_results.front();
    g_enable_results.erase(g_enable_results.begin());
    return r;
}
esp_err_t Disable()
{
    Note(std::string("disable held=") + (wake_word::MicHeld() ? "1" : "0"));
    return ESP_OK;
}
esp_err_t DiscardMs(uint32_t ms)
{
    g_discard_ms = ms;
    if (g_on_discard) {
        g_on_discard();
    }
    return g_discard_result;
}
esp_err_t ReadSamples(int16_t *, size_t count, size_t *read, uint32_t)
{
    esp_err_t r = ESP_OK;
    if (!g_read_results.empty()) {
        r = g_read_results.front();
        g_read_results.erase(g_read_results.begin());
    }
    *read = r == ESP_OK ? count : 0;
    return r;
}
uint8_t LastInputLevelPercent() { return 12; }
}  // namespace microphone_service

// The detector, one, shared with the bench's trial.
namespace wake_word {
bool Available() { return g_available; }
const char *Phrase() { return "Hey Sticky"; }
bool Running() { return g_bench_running; }
bool Start(float)
{
    Note("start");
    return g_start_ok;
}
void Stop() { Note(std::string("stop held=") + (MicHeld() ? "1" : "0")); }
bool Feed(const int16_t *, size_t)
{
    return g_on_feed(++g_feeds);
}
Stats GetStats() { return Stats{}; }
void HeardWindowText(char *out, size_t cap) { std::snprintf(out, cap, "-"); }
}  // namespace wake_word

int main()
{
    host_stub::g_task_create = MakeTask;
    host_stub::g_task_handle = Handle;
    host_stub::g_task_notify = Give;
    host_stub::g_task_notify_take = Take;
    host_stub::g_log_hook = HearLog;
    TestNoTask();
    TestHeard();
    TestStop();
    TestRetryRefusedClaim();
    TestRetryFailedStart();
    TestRetryFailedSettle();
    TestRetryFailedRead();
    TestRetryBenchTrial();
    TestDuringSettle();
    TestHoldDuringListening();
    TestHoldWant();
    std::printf("wake_listener: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
