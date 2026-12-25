#pragma once

// What wifi_service does when the station drops (FOLLOUP_UI_PORT §19, Wi-Fi), and how its access point's password is
// made, as pure rules with no ESP-IDF in them, so the host tests can hold them (tests/host/wifi_rules_test.cpp). The person's rules, 2026-12-22: a join they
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

// The access point's password, Byte 90's (the person, 2026-12-24: "yes password like byte 90"): twelve characters from
// lower case and digits less the four a phone's keyboard makes ambiguous (l, o, 0, 1), since it is read off the glass and
// typed by hand. 32 symbols is 5 bits each, 60 bits in all, and 32 divides 256, so a random byte's modulo has no bias.
inline constexpr char kApAlphabet[] = "abcdefghijkmnpqrstuvwxyz23456789";
inline constexpr int kApPasswordLength = 12;
static_assert(sizeof(kApAlphabet) - 1 == 32, "the modulo below assumes 32 symbols");

// The password from kApPasswordLength random bytes, into `out`, which holds kApPasswordLength + 1.
constexpr void ApPasswordOf(const unsigned char (&random)[kApPasswordLength], char (&out)[kApPasswordLength + 1])
{
    for (int i = 0; i < kApPasswordLength; ++i) {
        out[i] = kApAlphabet[random[i] % 32];
    }
    out[kApPasswordLength] = '\0';
}

// A password NVS gave back is used only when it is one ApPasswordOf could have made; anything else is made again.
constexpr bool ApPasswordValid(const char *text)
{
    int n = 0;
    for (; text[n] != '\0'; ++n) {
        bool known = false;
        for (int k = 0; k < 32; ++k) {
            known = known || text[n] == kApAlphabet[k];
        }
        if (!known || n >= kApPasswordLength) {
            return false;
        }
    }
    return n == kApPasswordLength;
}

}  // namespace wifi_service::rules
