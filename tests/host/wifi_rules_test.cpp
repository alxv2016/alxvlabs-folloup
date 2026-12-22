// Host test of wifi_service's drop rule (components/wifi_service/wifi_rules.h), on the computer with no radio: the
// person's join stops at its first failure, its leave of the network it was on is no failure, the saved network that
// drops is retried up to ten times and then left, and a scan, a Disconnect or the radio off stands the retrying down
// (FOLLOUP_UI_PORT §19, Wi-Fi).
// Build and run: bash tests/host/run.sh wifi_rules

#include <cstdio>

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

}  // namespace

int main()
{
    TestJoin();
    TestQuiet();
    TestRetry();
    TestStoodDown();
    std::printf("wifi_rules: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
