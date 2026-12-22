#pragma once

// What wifi_service does when the station drops (FOLLOUP_UI_PORT §19, Wi-Fi), as one pure decision with no ESP-IDF in
// it, so the host tests can hold it (tests/host/wifi_rules_test.cpp). The person's rules, 2026-12-22: a join they
// started tells its first failure and stops; only the saved network, dropped, is retried, at most kMaxReconnects times
// in a row; a scan, a Disconnect or the radio's toggle stands the retrying down.

namespace wifi_service::rules {

inline constexpr int kMaxReconnects = 10;

// The service's state as the drop finds it, read under its lock.
struct Drop {
    bool told_quiet;     // the service is leaving the network itself, and said the drop is not news
    bool join_pending;   // a join the person started is in flight
    bool assoc_leave;    // the reason is WIFI_REASON_ASSOC_LEAVE: the station leaving its network for another
    bool radio_on;       // the person's Wi-Fi switch
    bool has_network;    // a network to rejoin: the one joining, else the saved one
    bool reconnecting;   // a retry is already queued
    bool stood_down;     // a scan, a Disconnect or the end of a join stood the retrying down
    int attempts;        // retries since the last join landed
};

enum class DropAction {
    kIgnore,     // not news: the service's own leaving, or a join's leave of the network it was on
    kJoinEnded,  // the person's join failed: tell it, and stop
    kRetry,      // queue another try for the saved network
    kGiveUp,     // the retries are spent: tell it, and stand down
    kTell,       // tell the drop, and do nothing more
};

constexpr DropAction OnDrop(const Drop &d)
{
    if (d.told_quiet || (d.join_pending && d.assoc_leave)) {
        return DropAction::kIgnore;
    }
    if (d.join_pending) {
        return DropAction::kJoinEnded;
    }
    if (!d.radio_on || !d.has_network || d.reconnecting || d.stood_down) {
        return DropAction::kTell;
    }
    return d.attempts >= kMaxReconnects ? DropAction::kGiveUp : DropAction::kRetry;
}

}  // namespace wifi_service::rules
