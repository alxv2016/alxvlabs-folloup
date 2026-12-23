// Host test of the bench build's Gemini words (components/folloup/live_gemini.cpp with CONFIG_FOLLOUP_BENCH_GEMINI_KEY
// on, as sdkconfig.bench builds it), slice 5, on the computer: gemini_service is a stand-in that keeps the key it is
// handed and answers as the test sets it. It checks that `gemini key <key>` hands the service exactly the key and
// answers only the outcome, saved, refused or not saved, then the console's stack room; that `gemini key` with nothing
// after it hands an empty key; that `gemini forget` erases and says whether it did; that a word only starting with
// "key" is unknown; and that no line the words log holds the key (FOLLOUP_UI_PORT §19, Gemini's key at the bench).
// host-sources: tests/host/stubs/bench/live_gemini.cpp
// Build and run: bash tests/host/run.sh live_gemini_bench

#include <cstdio>
#include <string>
#include <vector>

#include "../../components/folloup/live_gemini.h"
#include "esp_log.h"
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

// Made up: 53 characters, not AIza, as BYTE-90 measured a working AI Studio key (SECRETS §4).
const std::string kKey = "Ab3." + std::string(48, 'k') + "_";

std::vector<std::string> s_log;
std::vector<std::string> s_keys_set;
gs::KeyResult s_key_result = gs::KeyResult::kStored;
bool s_clear_ok = true;
int s_clears = 0;

void Logged(const char *, const char *line) { s_log.emplace_back(line); }

bool LastLogged(const std::string &text) { return !s_log.empty() && s_log.back().find(text) != std::string::npos; }

bool Logged(const std::string &text)
{
    for (const std::string &line : s_log) {
        if (line.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

namespace gemini_service {
esp_err_t Init() { return ESP_OK; }
void SetEventHandler(EventHandler, void *) {}
Snapshot GetSnapshot() { return Snapshot{}; }
KeyResult SetApiKey(const char *api_key)
{
    s_keys_set.emplace_back(api_key);
    return s_key_result;
}
bool ClearStoredApiKey()
{
    ++s_clears;
    return s_clear_ok;
}
bool BeginAuthentication() { return true; }
}  // namespace gemini_service

namespace lvgl_display {
bool Lock(uint32_t) { return true; }
void Unlock() {}
}  // namespace lvgl_display

extern "C" lv_result_t lv_async_call(lv_async_cb_t, void *) { return LV_RESULT_OK; }

namespace {

void TestKey()
{
    const std::string word = "key " + kKey;
    folloup::live_gemini::Console(word.c_str());
    Check(s_keys_set.size() == 1 && s_keys_set.back() == kKey, "`gemini key <key>` hands the service exactly the key");
    Check(Logged("gemini: key saved"), "and says the key was saved");
    Check(LastLogged("gemini: the console's stack has"), "then the console's stack room");

    s_key_result = gs::KeyResult::kRefused;
    folloup::live_gemini::Console(word.c_str());
    Check(Logged("gemini: key refused: not 1 to 128 characters of printable ASCII with no space"),
          "a key the service refuses: refused, with what a key may be");
    s_key_result = gs::KeyResult::kNotStored;
    folloup::live_gemini::Console(word.c_str());
    Check(Logged("gemini: key not saved: NVS refused it"), "a key NVS refuses: not saved");
    s_key_result = gs::KeyResult::kStored;

    folloup::live_gemini::Console("key");
    Check(s_keys_set.size() == 4 && s_keys_set.back().empty(), "`gemini key` with nothing after it hands an empty key");

    const size_t keys = s_keys_set.size();
    folloup::live_gemini::Console("keyboard");
    Check(s_keys_set.size() == keys, "a word only starting with key stores nothing");
    Check(LastLogged("gemini: unknown word (try: gemini, gemini check, gemini key <key>, gemini forget)"),
          "and is an unknown word, the bench words named");
}

void TestForget()
{
    folloup::live_gemini::Console("forget");
    Check(s_clears == 1 && LastLogged("gemini: key forgotten"), "`gemini forget` erases the key and says so");
    s_clear_ok = false;
    folloup::live_gemini::Console("forget");
    Check(s_clears == 2 && LastLogged("gemini: key not forgotten: NVS refused it"), "an erase NVS refuses says so");
    s_clear_ok = true;
}

void TestNoKeyLogged()
{
    Check(s_log.size() >= 8, "the words' lines were heard");
    bool key_logged = false;
    for (const std::string &line : s_log) {
        key_logged = key_logged || line.find(kKey.substr(0, 8)) != std::string::npos ||
                     line.find("keyboard") != std::string::npos;
    }
    Check(!key_logged, "no line holds the key, its start or an unknown word's text");
}

}  // namespace

int main()
{
    host_stub::g_log_hook = Logged;
    TestKey();
    TestForget();
    TestNoKeyLogged();
    std::printf("live_gemini_bench: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
