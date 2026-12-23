// Host tests of what the boot logs as the board's start (components/bench_console/started_by.h), on the computer with no
// board: on a power-on the RTC's flag wins over USB, USB over the OK button; a deep-sleep wake and every other reset
// ignore both, since only a power-on from off can be the RTC's or the cable's doing.
// Build and run: bash tests/host/run.sh started_by

#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "../../components/bench_console/started_by.h"

namespace sb = bench_console::started_by;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(const char *got, const char *want, const char *what)
{
    ++s_checks;
    if (std::strcmp(got, want) != 0) {
        ++s_failures;
        std::printf("FAIL  %s: got \"%s\", want \"%s\"\n", what, got, want);
    }
}

void TestPowerOn()
{
    Check(sb::Cause(sb::Reset::kPowerOn, true, true), "RTC timer", "power-on: the RTC's flag wins over USB");
    Check(sb::Cause(sb::Reset::kPowerOn, true, false), "RTC timer", "power-on: the RTC's flag alone");
    Check(sb::Cause(sb::Reset::kPowerOn, false, true), "USB", "power-on: USB with no RTC flag");
    Check(sb::Cause(sb::Reset::kPowerOn, false, false), "OK button", "power-on: neither is the OK button");
}

void TestOtherResets()
{
    for (bool rtc : {false, true}) {
        for (bool usb : {false, true}) {
            Check(sb::Cause(sb::Reset::kDeepSleep, rtc, usb), "deep-sleep wake", "deep sleep ignores the RTC and USB");
            Check(sb::Cause(sb::Reset::kOther, rtc, usb), "restart", "any other reset is a restart");
        }
    }
}

}  // namespace

int main()
{
    TestPowerOn();
    TestOtherResets();
    std::printf("started_by: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
