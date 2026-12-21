// The live model's rules that need no board: how the card's state and the archive's counts become Home's banner,
// badges and tracker. Pure, so tests/host checks them on the computer (FOLLOUP_UI_PORT §19); live_model.cpp fills
// HomeData from it, and mock_model.h takes the banner from here.

#pragma once

#include <cstdint>

namespace folloup {

// The banner that takes the tracker's place.
enum class Banner : uint8_t { kNone, kFirstCapture, kNoCard };

namespace live_rules {

// Home's counted part, as HomeData holds it: a badge of -1 shows none.
struct HomeCounts {
    Banner banner = Banner::kNone;
    int16_t followups = -1, notes = -1, todos = -1;
    int16_t todos_done = 0, todos_total = 0;
};

// A badge shows a count above 0.
constexpr int16_t Badge(int count)
{
    return static_cast<int16_t>(count > 0 ? count : -1);
}

// The old's mapping (dashboard_page_coordinator): an empty archive invites the first capture, else the tracker counts
// the To-dos done; a badge shows a count above 0. No card is the port's own banner (FOLLOUP_UI_PORT §5). A mounted card
// whose archive was not read shows no banner and no counts.
constexpr HomeCounts FromArchive(bool card_mounted, bool archive_available, int recordings, int notes, int todos,
                                 int done, int followups)
{
    HomeCounts home;
    if (!card_mounted) {
        home.banner = Banner::kNoCard;
        return home;
    }
    if (!archive_available) {
        return home;  // counts kept from an earlier scan, or another card's, are not this card's
    }
    home.banner = recordings == 0 ? Banner::kFirstCapture : Banner::kNone;
    home.followups = Badge(followups);
    home.notes = Badge(notes);
    home.todos = Badge(todos);
    home.todos_total = static_cast<int16_t>(todos);
    home.todos_done = static_cast<int16_t>(done);
    return home;
}

// The least current flowing in, in mA, that shows charging. The gauge's current is positive charging and negative
// discharging; 10 mA is the person's yes of 2026-12-21, chosen to sit above a full battery on USB, and not yet measured
// (FOLLOUP_UI_PORT §19). Slice 6 replaces it with the charger's own status.
constexpr int kChargingMinMa = 10;

constexpr bool Charging(int current_ma)
{
    return current_ma >= kChargingMinMa;
}

}  // namespace live_rules
}  // namespace folloup
