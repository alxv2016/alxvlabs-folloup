// Host test of wifi_service's drop rule (components/wifi_service/wifi_rules.h), on the computer with no radio: the
// person's join stops at its first failure, its leave of the network it was on is no failure, the saved network that
// drops is retried up to ten times and then left, and a scan, a Disconnect or the radio off stands the retrying down
// (FOLLOUP_UI_PORT §19, Wi-Fi); and the access point's password, made from random bytes in its alphabet and taken back
// from NVS only in its shape.
// Build and run: bash tests/host/run.sh wifi_rules

#include <cstdio>
#include <cstring>

#include "../../components/wifi_service/wifi_rules.h"

using wifi_service::rules::Drop;
using wifi_service::rules::DropAction;
using wifi_service::rules::kMaxReconnects;
using wifi_service::rules::OnDrop;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const char *what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what);
    }
}

// The saved network joined, then dropped: nothing in flight, the radio on.
constexpr Drop kSavedDropped = {false, false, false, true, true, false, false, 0};

void TestJoin()
{
    Drop d = kSavedDropped;
    d.join_pending = true;
    Check(OnDrop(d) == DropAction::kJoinEnded, "a join the person started ends at its first failure");
    d.attempts = 0;
    d.stood_down = true;
    Check(OnDrop(d) == DropAction::kJoinEnded, "it ends even with the retrying stood down");
    d.assoc_leave = true;
    Check(OnDrop(d) == DropAction::kIgnore, "its leave of the network it was on is no failure");
    d.join_pending = false;
    d.stood_down = false;
    Check(OnDrop(d) == DropAction::kRetry, "with no join in flight, the same reason is a drop like any other");
}

void TestQuiet()
{
    Drop d = kSavedDropped;
    d.told_quiet = true;
    Check(OnDrop(d) == DropAction::kIgnore, "the service's own leaving is not news");
    d.join_pending = true;
    Check(OnDrop(d) == DropAction::kIgnore, "not even with a join in flight");
}

void TestRetry()
{
    Drop d = kSavedDropped;
    for (int attempts = 0; attempts < kMaxReconnects; ++attempts) {
        d.attempts = attempts;
        Check(OnDrop(d) == DropAction::kRetry, "the saved network is retried while attempts are left");
    }
    d.attempts = kMaxReconnects;
    Check(OnDrop(d) == DropAction::kGiveUp, "the tenth failed retry gives up");
    Check(kMaxReconnects == 10, "ten retries, as the earlier firmware");
}

void TestStoodDown()
{
    Drop d = kSavedDropped;
    d.stood_down = true;
    Check(OnDrop(d) == DropAction::kTell, "a scan, a Disconnect or a join's end stands the retrying down");
    d = kSavedDropped;
    d.radio_on = false;
    Check(OnDrop(d) == DropAction::kTell, "the radio off retries nothing");
    d = kSavedDropped;
    d.has_network = false;
    Check(OnDrop(d) == DropAction::kTell, "no network saved retries nothing");
    d = kSavedDropped;
    d.reconnecting = true;
    Check(OnDrop(d) == DropAction::kTell, "a retry already queued is not queued twice");
}

// The access point's password (the person, 2026-12-24, Byte 90's): twelve characters, each byte's low five bits into the
// alphabet with no l, o, 0 or 1 and no capitals; only that shape is taken back from NVS.
void TestApPassword()
{
    using wifi_service::rules::ApPasswordOf;
    using wifi_service::rules::ApPasswordValid;
    using wifi_service::rules::kApAlphabet;
    Check(std::strlen(kApAlphabet) == 32 && std::strpbrk(kApAlphabet, "lo01ABCXYZ") == nullptr,
          "32 symbols, none a phone's keyboard makes ambiguous, no capitals");
    unsigned char random[12] = {0, 1, 2, 31, 32, 63, 64, 255, 128, 10, 11, 12};
    char out[13] = {};
    ApPasswordOf(random, out);
    Check(std::strcmp(out, "abc9a9a9akmn") == 0, "each byte modulo 32 into the alphabet, 0 a, 31 and 255 '9'");
    Check(ApPasswordValid(out), "a password the rule made is valid");
    Check(!ApPasswordValid("abcdefghijk") && !ApPasswordValid("abcdefghijkmn"), "eleven or thirteen are not");
    Check(!ApPasswordValid("abcdefghijk0") && !ApPasswordValid("Abcdefghijkm") && !ApPasswordValid(""),
          "a character outside the alphabet is not, nor an empty one");
}

}  // namespace

int main()
{
    TestJoin();
    TestQuiet();
    TestRetry();
    TestStoodDown();
    TestApPassword();
    std::printf("wifi_rules: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
