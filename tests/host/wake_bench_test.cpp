// The wake word's bench word `wake` on the host (components/folloup/wake_bench.cpp; FOLLOUP_UI_PORT §20), compiled as
// it is, through app_hooks' real console words, with the detector, the listener and the microphone faked and the
// trial's task run inline: the FreeRTOS stand-in hands the test the task's function. It checks the usage line, the
// listener held and let go before the trial builds the shared detector, each refusal's line (no model, the listener
// keeping the microphone, no detector, no task, a trial already running, the microphone, the settle), `measure`'s
// cutoff over 1, `wake stop`, `wake hold` and `wake free`, and that every line the stress walk reads
// (tests/bench/wake_walk.py) matches the walk's own patterns, as `key value` pairs with the keys it looks up.
// host-sources: components/folloup/wake_bench.cpp components/app_hooks/app_hooks.cpp
// Run: bash tests/host/run.sh wake_bench

#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

#include "app_hooks.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "microphone_service.h"
#include "wake_word.h"
#include "../../components/folloup/wake_bench.h"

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

// The fakes' answers and what they heard.
bool g_available = true;
bool g_listening = true;
int g_held_polls = 0;          // MicHeld() stays true for this many of the listener's 20 ms polls after a hold
std::vector<bool> g_holds;     // each Hold(), in order
bool g_start_ok = true;
std::vector<float> g_cutoffs;  // each Start()'s cutoff
int g_stops = 0;
std::function<bool(int)> g_on_feed;  // the n-th Feed() (1-based): heard?
int g_feeds = 0;
uint32_t g_inferences = 0;
esp_err_t g_enable_result = ESP_OK;
esp_err_t g_discard_result = ESP_OK;
std::vector<int> g_read_fails;  // the reads (1-based) that fail
int g_reads = 0;
int g_enables = 0;
int g_disables = 0;

// The trial's task: its function kept and run by the test, its deletion heard.
void (*g_trial)(void *) = nullptr;
bool g_create_fails = false;
int g_deleted = 0;
BaseType_t MakeTask(void (*task)(void *), const char *, void *)
{
    if (g_create_fails) {
        return pdFAIL;
    }
    g_trial = task;
    return pdPASS;
}
void Delay(TickType_t) { g_held_polls = g_held_polls > 0 ? g_held_polls - 1 : 0; }
void Deleted(TaskHandle_t) { ++g_deleted; }

// Runs `what` and returns what it printed to stdout.
std::string Capture(const std::function<void()> &what)
{
    std::fflush(stdout);
    char path[] = "/tmp/wake_bench_test_XXXXXX";
    const int fd = mkstemp(path);
    const int saved = dup(STDOUT_FILENO);
    dup2(fd, STDOUT_FILENO);
    what();
    std::fflush(stdout);
    dup2(saved, STDOUT_FILENO);
    close(saved);
    std::string out;
    char buf[4096];
    lseek(fd, 0, SEEK_SET);
    for (ssize_t n; (n = read(fd, buf, sizeof buf)) > 0;) {
        out.append(buf, static_cast<size_t>(n));
    }
    close(fd);
    unlink(path);
    return out;
}
std::string Word(const char *line)
{
    return Capture([line] { app_hooks::RunConsoleWord(line); });
}
// Runs the trial's task to its end, as its own task would.
std::string RunTrial()
{
    return Capture([] { g_trial(nullptr); });
}
std::vector<std::string> Lines(const std::string &text)
{
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        out.push_back(line);
    }
    return out;
}
bool Has(const std::string &text, const std::string &line)
{
    for (const std::string &l : Lines(text)) {
        if (l == line) {
            return true;
        }
    }
    return false;
}

// The walk's own patterns (tests/bench/wake_walk.py), and its `key value …` reading of what follows them.
const std::regex kListening(R"(wake: model 1 .*listening (\d))");
const std::regex kSec(R"(wake: sec (\d+) (.*))");
const std::regex kHeard(R"(wake: heard (.*))");
const std::regex kTotals(R"(wake: totals (.*))");
std::map<std::string, std::string> Pairs(const std::string &text, bool *even)
{
    std::istringstream in(text);
    std::vector<std::string> words;
    for (std::string w; in >> w;) {
        words.push_back(w);
    }
    *even = words.size() % 2 == 0;
    std::map<std::string, std::string> out;
    for (size_t i = 0; i + 1 < words.size(); i += 2) {
        out[words[i]] = words[i + 1];
    }
    return out;
}
bool HasKeys(const std::map<std::string, std::string> &p, std::initializer_list<const char *> keys)
{
    for (const char *k : keys) {
        if (p.count(k) == 0) {
            return false;
        }
    }
    return true;
}

void Fresh()
{
    g_available = true;
    g_listening = true;
    g_held_polls = 0;
    g_holds.clear();
    g_start_ok = true;
    g_cutoffs.clear();
    g_stops = 0;
    g_on_feed = [](int) { return false; };
    g_feeds = 0;
    g_inferences = 0;
    g_enable_result = ESP_OK;
    g_discard_result = ESP_OK;
    g_read_fails.clear();
    g_reads = 0;
    g_enables = g_disables = 0;
    g_trial = nullptr;
    g_create_fails = false;
    g_deleted = 0;
}

void TestStatus()
{
    Fresh();
    const std::string out = Word("wake");
    Check(Has(out, "wake: model 1 phrase \"Hey Sticky\" listening 1 mic 0 trial 0"), "`wake`: the model, the listener, the trial");
    std::smatch m;
    Check(std::regex_search(out, m, kListening) && m[1] == "1", "the walk reads the listener's state from it");
    Check(std::regex_search(out, m, kTotals), "`wake`: the last run's totals");
}

void TestUsage()
{
    Fresh();
    const char *usage = "wake: error usage: wake listen <s 1-600> [measure]";
    for (const char *bad : {"wake listen 0", "wake listen 601", "wake listen abc", "wake listen 5 loud"}) {
        Check(Has(Word(bad), usage), (std::string(bad) + ": the usage line").c_str());
    }
    Check(g_cutoffs.empty() && g_holds.empty(), "a bad word starts nothing and holds nothing");
    Check(Lines(Word("wake shout")).at(0).find("wake: error unknown \"shout\"") == 0, "an unknown word names itself");
    g_available = false;
    Check(Has(Word("wake listen 5"), "wake: error no model in this build"), "no model: said, nothing started");
    Check(g_cutoffs.empty(), "no model: no detector");
}

void TestRefusals()
{
    // The listener keeps the microphone past the wait: the trial never builds the detector it shares.
    Fresh();
    g_held_polls = 1000;
    Check(Has(Word("wake listen 5"), "wake: error listener"), "the listener keeping the microphone: said");
    Check(!g_holds.empty() && g_holds.front(), "the listener was asked to hold first");
    Check(g_cutoffs.empty(), "and no detector was built beside it");

    Fresh();
    g_start_ok = false;
    Check(Has(Word("wake listen 5"), "wake: error start"), "no detector: said");
    Check(g_trial == nullptr, "no detector: no task");

    Fresh();
    g_create_fails = true;
    Check(Has(Word("wake listen 5"), "wake: error task"), "no task: said");
    Check(g_stops == 1, "no task: the detector started is stopped");
    g_create_fails = false;
    Check(Has(Word("wake listen 5"), "wake: started"), "after no task, a trial can start: not left busy");
    Check(Has(Word("wake listen 5"), "wake: error running"), "one trial at a time");
    RunTrial();
}

void TestTrial()
{
    Fresh();
    g_held_polls = 3;  // the listener takes three polls to let go
    g_on_feed = [](int n) { return n == 60; };
    g_read_fails = {10, 11};
    const std::string started = Word("wake listen 3");
    Check(Has(started, "wake: started"), "`wake listen 3`: started at once");
    Check(g_holds.size() == 1 && g_holds[0], "the listener held before the detector");
    Check(g_cutoffs.size() == 1 && g_cutoffs[0] == 0.f, "the model's own cutoff");
    Check(Has(Word("wake"), "wake: model 1 phrase \"Hey Sticky\" listening 1 mic 0 trial 1"), "`wake` shows the trial");
    const std::string out = RunTrial();
    const std::vector<std::string> lines = Lines(out);
    Check(!lines.empty() && lines.front().find("wake: heap opened internal ") == 0, "the heap once the microphone is open");
    Check(Has(out, "wake: listening \"Hey Sticky\" for 3 s"), "the listening line, once the settle is dropped");
    int seconds = 0;
    bool sec_pairs = true;
    for (const std::string &l : lines) {
        std::smatch m;
        if (std::regex_search(l, m, kSec)) {
            ++seconds;
            bool even = false;
            const auto p = Pairs(m[2], &even);
            sec_pairs = sec_pairs && even && HasKeys(p, {"peak", "peak_mean", "inferences", "infer_mean_us", "busy_pct", "mic"});
        }
    }
    Check(seconds == 3, "a line each second, three");
    Check(sec_pairs, "each second's line is the walk's pairs: peak, peak_mean, mic and the rest");
    std::smatch m;
    Check(std::regex_search(out, m, kHeard), "the detection's line");
    bool even = false;
    const std::string heard = m[1];
    const auto hp = Pairs(heard, &even);
    Check(even && HasKeys(hp, {"mean", "at_ms", "window", "mic"}) && hp.at("window") == "812,904",
          "the detection's line is the walk's pairs, with its window");
    Check(hp.count("at_ms") && hp.at("at_ms") == "1240",
          "the detection's time from the start: the 60th block fed is the 62nd read of 20 ms, two having failed");
    Check(std::regex_search(out, m, kTotals), "the totals line");
    const std::string totals = m[1];
    const auto tp = Pairs(totals, &even);
    Check(even && HasKeys(tp, {"heard", "inferences", "read_errors", "stack_free", "arena_used", "stride"}),
          "the totals are the walk's pairs");
    Check(tp.at("read_errors") == "2", "the failed reads are counted");
    Check(lines.size() >= 2 && lines[lines.size() - 2].find("wake: heap after ") == 0 && lines.back() == "wake: done",
          "it ends with the heap after and done");
    Check(g_enables == 1 && g_disables == 1 && g_stops == 1, "the microphone taken and let go once, the detector stopped");
    Check(g_deleted == 1, "the task deletes itself");
    Check(Has(Word("wake listen 1"), "wake: started"), "done: another trial can start");
    RunTrial();
}

void TestMeasureAndStop()
{
    Fresh();
    Word("wake listen 2 measure");
    Check(g_cutoffs.size() == 1 && g_cutoffs[0] > 1.f, "`measure`: a cutoff over 1, so every window is scored");
    Check(Has(RunTrial(), "wake: listening \"Hey Sticky\" for 2 s measuring"), "`measure` says so");

    Fresh();
    Word("wake listen 600");
    std::string stopping;
    g_on_feed = [&stopping](int n) {
        if (n == 10) {
            stopping = Word("wake stop");
        }
        return false;
    };
    const std::string out = RunTrial();
    Check(Has(stopping, "wake: stopping"), "`wake stop`: said");
    Check(g_feeds == 10 && out.find("wake: sec ") == std::string::npos, "`wake stop` ends the run within a block");
    Check(Has(out, "wake: done"), "a stopped run still ends with done");
}

void TestTrialFailures()
{
    Fresh();
    Word("wake listen 3");
    g_enable_result = ESP_FAIL;
    std::string out = RunTrial();
    Check(Has(out, "wake: error microphone ESP_FAIL"), "the microphone refused: said");
    Check(g_disables == 0 && g_stops == 1 && Has(out, "wake: done"), "refused: nothing to give back, the detector stopped, done");

    Fresh();
    Word("wake listen 3");
    g_discard_result = ESP_FAIL;
    out = RunTrial();
    Check(Has(out, "wake: error settle"), "the settle failed: said");
    Check(g_disables == 1 && g_feeds == 0 && Has(out, "wake: done"), "the settle failed: the microphone given back, nothing fed");
}

void TestHoldAndFree()
{
    Fresh();
    Check(Has(Word("wake hold"), "wake: held mic 0"), "`wake hold`: held, the microphone let go");
    Check(g_holds.size() == 1 && g_holds[0], "`wake hold` holds the listener");
    g_held_polls = 1000;
    Check(Has(Word("wake hold"), "wake: held mic 1"), "`wake hold` says when the listener still has the microphone");
    Check(Has(Word("wake free"), "wake: free"), "`wake free`: said");
    Check(g_holds.size() == 3 && !g_holds.back(), "`wake free` lets the listener go");
}

}  // namespace

namespace wake_word {
bool Available() { return g_available; }
const char *Phrase() { return g_available ? "Hey Sticky" : ""; }
bool Listening() { return g_listening; }
bool MicHeld() { return g_held_polls > 0; }
void Hold(bool held) { g_holds.push_back(held); }
bool Start(float cutoff)
{
    g_cutoffs.push_back(cutoff);
    return g_start_ok;
}
void Stop() { ++g_stops; }
bool Feed(const int16_t *, size_t)
{
    ++g_inferences;
    return g_on_feed(++g_feeds);
}
Stats GetStats()
{
    return Stats{g_inferences, 0, g_inferences * 3000, 4000, g_inferences * 500, 900, 26540, 30000, 3};
}
uint32_t TakePeak() { return 412; }
uint32_t TakePeakMean() { return 233; }
void HeardWindowText(char *out, size_t cap) { std::snprintf(out, cap, "812,904"); }
}  // namespace wake_word

namespace microphone_service {
esp_err_t Enable()
{
    ++g_enables;
    return g_enable_result;
}
esp_err_t Disable()
{
    ++g_disables;
    return ESP_OK;
}
esp_err_t DiscardMs(uint32_t) { return g_discard_result; }
// A 20 ms block a read, the clock moving with it.
esp_err_t ReadSamples(int16_t *, size_t count, size_t *read, uint32_t)
{
    host_stub::g_now_us += 20000;
    ++g_reads;
    for (int f : g_read_fails) {
        if (f == g_reads) {
            *read = 0;
            return ESP_FAIL;
        }
    }
    *read = count;
    return ESP_OK;
}
uint8_t LastInputLevelPercent() { return 7; }
}  // namespace microphone_service

int main()
{
    host_stub::g_task_create = MakeTask;
    host_stub::g_task_delay = Delay;
    host_stub::g_task_delete = Deleted;
    folloup::wake_bench::Install();
    app_hooks::Seal();
    TestStatus();
    TestUsage();
    TestRefusals();
    TestTrial();
    TestMeasureAndStop();
    TestTrialFailures();
    TestHoldAndFree();
    std::printf("wake_bench: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
