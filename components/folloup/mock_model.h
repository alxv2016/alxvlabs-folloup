// The model Home shows, mocked: what the original firmware's logic will give once it is ported, held here so the screens are built and
// shown first (FOLLOUP_UI_PORT §4). The logic replaces this file's data; the screens read only what is declared
// here, so a screen never changes when it does.

#pragma once

#include "widgets/status_bar.h"

namespace folloup {

// The banner that takes the tracker's place.
enum class Banner : uint8_t { kNone, kFirstCapture, kNoCard };

struct HomeData {
    bool date_set;         // false: the date line says it is not set
    const char *weekday;   // "Sunday"
    const char *date;      // "Nov 29, 2026"
    int todos_done, todos_total;  // the tracker; a total of 0 says there are none yet
    int followups, notes, todos;  // the rows' counts; -1 shows none
    Banner banner;         // the first capture, or no card: the tracker gives way
    int greeting;          // an index into kGreetings the data forces (a two-line one for a test), or -1: Home picks one
};

// The variants the glass is shown in: P1 populated, P2 partial (no to-dos yet), P3 the extremes (the date unset, 12 of 128 done,
// counts at 99 and 128, a two-line greeting), E empty (the first-capture banner), N no card.
enum class Variant : uint8_t { kP1, kP2, kP3, kE, kN };

const HomeData &Home();
// The device status in the bar: B1 normal, B2 low and offline, B3 charging on phone setup, B4 unset, B5 widest. Each variant has its own
// (P1 B1, P2 B2, P3 B4, E B3, N B1); UseStatus sets one by hand, for B5, which no variant has.
const widgets::DeviceStatus &Status();
void Use(Variant variant);
enum class Bar : uint8_t { kB1, kB2, kB3, kB4, kB5 };
void UseStatus(Bar bar);

}  // namespace folloup
