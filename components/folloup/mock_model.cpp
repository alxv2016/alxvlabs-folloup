#include "mock_model.h"

namespace folloup {
namespace {

using widgets::DeviceStatus;
using widgets::WifiState;

constexpr HomeData kP1 = {true, "Sunday", "Nov 29, 2026", 2, 5, 3, 12, 5, Banner::kNone, -1};
constexpr HomeData kP2 = {true, "Sunday", "Nov 29, 2026", 0, 0, -1, 3, -1, Banner::kNone, -1};
// The extremes: the date unset, the widest counts, and a greeting of two lines ("What's on your mind?").
constexpr HomeData kP3 = {false, "", "", 12, 128, 99, 128, 128, Banner::kNone, 0};
constexpr HomeData kE = {true, "Sunday", "Nov 29, 2026", 0, 0, -1, -1, -1, Banner::kFirstCapture, -1};
constexpr HomeData kN = {true, "Sunday", "Nov 29, 2026", 0, 0, -1, -1, -1, Banner::kNoCard, -1};

// B1 to B5 (the brief's mock data).
const DeviceStatus kB1 = {"10:42 AM", WifiState::kConnected, true, 82, false};
const DeviceStatus kB2 = {"9:05 AM", WifiState::kOff, false, 15, false};
const DeviceStatus kB3 = {"12:00 PM", WifiState::kPhoneSetup, false, 100, true};
const DeviceStatus kB4 = {nullptr, WifiState::kNotConnected, false, -1, false};
const DeviceStatus kB5 = {"12:00 PM", WifiState::kConnected, true, 100, false};

const HomeData *s_home = &kP1;
const DeviceStatus *s_status = &kB1;

}  // namespace

const HomeData &Home()
{
    return *s_home;
}

const DeviceStatus &Status()
{
    return *s_status;
}

void Use(Variant variant)
{
    switch (variant) {
    case Variant::kP1: s_home = &kP1; s_status = &kB1; break;
    case Variant::kP2: s_home = &kP2; s_status = &kB2; break;
    case Variant::kP3: s_home = &kP3; s_status = &kB4; break;
    case Variant::kE:  s_home = &kE;  s_status = &kB3; break;
    case Variant::kN:  s_home = &kN;  s_status = &kB1; break;
    }
}

void UseStatus(Bar bar)
{
    switch (bar) {
    case Bar::kB1: s_status = &kB1; break;
    case Bar::kB2: s_status = &kB2; break;
    case Bar::kB3: s_status = &kB3; break;
    case Bar::kB4: s_status = &kB4; break;
    case Bar::kB5: s_status = &kB5; break;
    }
}

}  // namespace folloup
