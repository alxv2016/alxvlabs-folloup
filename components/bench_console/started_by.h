// What started the board, as the boot logs it for tests/bench/boot_check.py (STICKY_HARDWARE_SPECS §5.2, §6): from the
// chip's reset reason and, on a power-on from off, the RTC's flag and USB. Pure, so the host tests check every case
// (tests/host/started_by_test.cpp).

#pragma once

namespace bench_console::started_by {

// The chip's reset reason, as far as the start's cause needs it.
enum class Reset { kPowerOn, kDeepSleep, kOther };

// The RTC's flag counts only on a power-on: a power-on from off is the one start the RTC can cause. Without it, USB
// present means the cable powered the board on; neither means the OK button did.
constexpr const char *Cause(Reset reset, bool rtc_started_board, bool usb_present)
{
    switch (reset) {
    case Reset::kPowerOn: return rtc_started_board ? "RTC timer" : usb_present ? "USB" : "OK button";
    case Reset::kDeepSleep: return "deep-sleep wake";
    case Reset::kOther: break;
    }
    return "restart";
}

}  // namespace bench_console::started_by
