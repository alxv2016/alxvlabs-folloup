// The setup page's bench word (FOLLOUP_UI_PORT §19, The setup page's writes on the bench): the page's time writes made
// from inside the Sticky, through web_portal's own route work (web_portal::BenchTimeWrite) — the limit, the parse,
// DecideTime, the save on portal_save, and the outcome told to the live model, which lands it on LVGL's task and sounds
// its cue — with only the HTTP hop skipped. The access point need not be up: the route's work reads none of it.
//
//   page zone <index>                            the zone alone, by timezone_service's index, 0 to kZoneCount - 1
//   page time phone <YYYY-MM-DDTHH:MM:SS>        the moment as Sync time sends it: network time stays on
//   page time hand <YYYY-MM-DDTHH:MM:SS>         the moment as Set by hand sends it: it holds against network time
//   page zone <index> time phone|hand <moment>   both, as one write, the zone first
//   page time bad                                a body the route refuses, bad_value, so the error cue is heard
//
// The moment is handed on as typed, and the route judges it: one out of form or of the calendar is refused bad_value
// and sounds the error. The word answers one line: `@page <status>` for a write kept, `@page <status> <code>` for a
// refusal, and `@page error <why> (try: …)` for a line it cannot read, which writes nothing. The cue is the live
// model's `page cue:` log line.
//
// Only the time's writes, by the person's choice (2026-12-27): a join, a disconnect, a forget, a scan or a key would
// touch the live network or a secret, and the bench makes none of them. It runs on the console's task (internal
// stack); the save runs on portal_save, and the outcome is told on the console's task, which hands it to LVGL's.
#include "page_bench.h"

#ifdef CONFIG_FOLLOUP_BENCH_PAGE_WORD

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "app_hooks.h"
#include "timezone_service.h"
#include "web_portal.h"

namespace folloup::page_bench {
namespace {

constexpr const char *kUsage =
    "page zone <index>, page time phone|hand <YYYY-MM-DDTHH:MM:SS>, page zone <index> time phone|hand <moment>, "
    "page time bad";
constexpr size_t kMaxTokens = 6;    // one more than the longest line takes, so a longer one is told
constexpr size_t kMaxMoment = 32;   // longer than any moment, so the route judges one a few characters off
constexpr size_t kMaxIndex = 2;     // kZoneCount's digits
// The body the route refuses: a moment in no form, with a source, so the decision itself refuses it (DecideTime).
constexpr const char *kBadBody = "{\"local\":\"bad\",\"source\":\"phone\"}";
static_assert(timezone_service::kZoneCount == 15 && kMaxIndex == 2, "the zone's refusal names 0 to 14");

struct Token {
    const char *at;
    size_t len;
};

bool Is(const Token &t, const char *word)
{
    return t.len == std::strlen(word) && std::strncmp(t.at, word, t.len) == 0;
}

// The line split at spaces, at most kMaxTokens; the count, or kMaxTokens + 1 for a line with more.
size_t Split(const char *line, Token *tokens)
{
    size_t n = 0;
    for (const char *p = line; *p != '\0';) {
        while (*p == ' ') {
            ++p;
        }
        if (*p == '\0') {
            break;
        }
        const char *start = p;
        while (*p != '\0' && *p != ' ') {
            ++p;
        }
        if (n == kMaxTokens) {
            return kMaxTokens + 1;
        }
        tokens[n++] = {start, static_cast<size_t>(p - start)};
    }
    return n;
}

// A zone's index, 0 to kZoneCount - 1, in digits alone; -1 for any other.
int ZoneOf(const Token &t)
{
    if (t.len == 0 || t.len > kMaxIndex) {
        return -1;
    }
    int index = 0;
    for (size_t i = 0; i < t.len; ++i) {
        if (t.at[i] < '0' || t.at[i] > '9') {
            return -1;
        }
        index = index * 10 + (t.at[i] - '0');
    }
    return index < timezone_service::kZoneCount ? index : -1;
}

// A moment the body can carry: digits, '-', ':' and 'T' alone, so it never ends or escapes the JSON string; its form
// and the calendar are the route's to judge.
bool MomentText(const Token &t)
{
    if (t.len == 0 || t.len > kMaxMoment) {
        return false;
    }
    for (size_t i = 0; i < t.len; ++i) {
        const char c = t.at[i];
        if ((c < '0' || c > '9') && c != '-' && c != ':' && c != 'T') {
            return false;
        }
    }
    return true;
}

void Refuse(const char *why)
{
    std::printf("@page error %s (try: %s)\n", why, kUsage);
    std::fflush(stdout);
}

enum class TimePart : uint8_t { kMoment, kBad, kRefused };

// The time's words at `t` — `time phone|hand <moment>`, or `time bad` — the moment and its source appended to `body`
// after `sep`. kRefused, with the reason in `why`, for words that are neither.
TimePart ReadTime(const Token *t, size_t n, const char *sep, char *body, size_t cap, const char **why)
{
    if (n == 2 && Is(t[1], "bad")) {
        return TimePart::kBad;  // the caller sends kBadBody whole
    }
    if (n != 3 || !(Is(t[1], "phone") || Is(t[1], "hand"))) {
        *why = "time takes phone or hand and a moment, or bad";
        return TimePart::kRefused;
    }
    if (!MomentText(t[2])) {
        *why = "a moment is digits, '-', ':' and 'T'";
        return TimePart::kRefused;
    }
    const size_t used = std::strlen(body);
    std::snprintf(body + used, cap - used, "%s\"local\":\"%.*s\",\"source\":\"%.*s\"", sep,
                  static_cast<int>(t[2].len), t[2].at, static_cast<int>(t[1].len), t[1].at);
    return TimePart::kMoment;
}

// `page …`: the body built from the line, the route's work run on it, its answer printed.
void ConsolePage(const char *arg)
{
    Token t[kMaxTokens];
    const size_t n = arg != nullptr ? Split(arg, t) : 0;
    if (n == 0 || n > kMaxTokens) {
        Refuse(n == 0 ? "no write" : "too many words");
        return;
    }
    char body[128] = "{";
    const char *why = "unknown write";
    bool bad = false;
    bool ok = false;
    if (Is(t[0], "time")) {
        const TimePart part = ReadTime(t, n, "", body, sizeof body, &why);
        ok = part != TimePart::kRefused;
        bad = part == TimePart::kBad;
    } else if (Is(t[0], "zone")) {
        const int zone = n >= 2 ? ZoneOf(t[1]) : -1;
        if (zone < 0) {
            why = "zone takes an index from 0 to 14";
        } else {
            std::snprintf(body + 1, sizeof body - 1, "\"zone\":\"%s\"", timezone_service::ZoneName(zone));
            if (n == 2) {
                ok = true;
            } else if (Is(t[2], "time")) {
                const TimePart part = ReadTime(t + 2, n - 2, ",", body, sizeof body, &why);
                ok = part == TimePart::kMoment;
                why = part == TimePart::kBad ? "time bad goes alone" : why;
            } else {
                why = "after the zone, only time";
            }
        }
    }
    if (!ok) {
        Refuse(why);
        return;
    }
    const size_t used = std::strlen(body);
    std::snprintf(body + used, sizeof body - used, "}");
    const web_portal::BenchAnswer answer = web_portal::BenchTimeWrite(bad ? kBadBody : body);
    if (answer.refusal != nullptr) {
        std::printf("@page %u %s\n", static_cast<unsigned>(answer.status), answer.refusal);
    } else {
        std::printf("@page %u\n", static_cast<unsigned>(answer.status));
    }
    std::fflush(stdout);
}

}  // namespace

void Install()
{
    app_hooks::OnConsoleWord("page", ConsolePage);
}

}  // namespace folloup::page_bench

#endif  // CONFIG_FOLLOUP_BENCH_PAGE_WORD
