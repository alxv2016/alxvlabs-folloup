// Host test of the card-detect poll (components/storage_service/include/card_detect.h), on the computer with no board:
// a card that goes is dropped, one that arrives is mounted once, one whose mount failed is not tried again on every
// poll, and a card taken out and put back is mounted again (FOLLOUP_UI_PORT §19). Each sequence drives the CardDetect
// storage_service::ReconcileCard keeps, the mount following each action. Build and run:
// bash tests/host/run.sh card_detect

#include <cstdio>

#include "../../components/storage_service/include/card_detect.h"

using storage_service::CardAction;
using storage_service::CardDetect;
using storage_service::DecideCard;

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

// The card as ReconcileCard sees it: its detector and whether /sdcard is mounted, which a mount that fails leaves off.
struct Card {
    CardDetect detect;
    bool mounted;
    bool mount_works;

    CardAction Poll(bool inserted)
    {
        const CardAction action = detect.Read(inserted, mounted);
        if (action == CardAction::kMount) {
            mounted = mount_works;
        } else if (action == CardAction::kDrop) {
            mounted = false;
        }
        return action;
    }
};

void TestSingleReadings()
{
    Check(DecideCard(false, false, false) == CardAction::kNone, "no card, none before: nothing");
    Check(DecideCard(false, true, true) == CardAction::kDrop, "a mounted card went: drop");
    Check(DecideCard(true, false, false) == CardAction::kMount, "a card arrived: mount");
    Check(DecideCard(true, true, true) == CardAction::kNone, "a mounted card stays: nothing");
    Check(DecideCard(true, true, false) == CardAction::kNone, "a card whose mount failed stays: no retry");
    Check(DecideCard(true, false, true) == CardAction::kNone, "an arrival already mounted by another path: nothing");
    Check(DecideCard(false, false, true) == CardAction::kDrop, "mounted with no card read before or now: drop");
}

void TestOutAndBackIn()
{
    // In at boot and mounted, taken out, put back: mounted again. The card's leaving must be stored, so its return is
    // an arrival.
    Card card{CardDetect(true), true, true};
    Check(card.Poll(true) == CardAction::kNone, "in at boot: nothing");
    Check(card.Poll(false) == CardAction::kDrop, "taken out: drop");
    Check(card.Poll(false) == CardAction::kNone, "still out: nothing");
    Check(card.Poll(true) == CardAction::kMount, "put back: mount again");
    Check(card.mounted, "put back: mounted");
}

void TestUnmountableCard()
{
    // A card that will not mount is tried once on arrival, never on the polls after; out and back in tries once more.
    Card card{CardDetect(false), false, false};
    Check(card.Poll(true) == CardAction::kMount, "a bad card arrives: one try");
    Check(card.Poll(true) == CardAction::kNone, "a bad card stays: no retry");
    Check(card.Poll(true) == CardAction::kNone, "a bad card stays: still no retry");
    Check(card.Poll(false) == CardAction::kNone, "a bad card taken out: nothing mounted, nothing to drop");
    Check(card.Poll(true) == CardAction::kMount, "a bad card put back: one more try");
}

void TestUnmountableAtBoot()
{
    // In at boot, its mount failed in Init: the polls after never retry it.
    Card card{CardDetect(true), false, false};
    Check(card.Poll(true) == CardAction::kNone, "a bad card in at boot: no retry");
    Check(card.Poll(false) == CardAction::kNone, "taken out: nothing");
    Check(card.Poll(true) == CardAction::kMount, "put back: one try");
}

void TestOutDuringFormat()
{
    // A format whose remount failed dropped the mount (CardFormat unmounts and mounts again); the card was taken out
    // while it ran, when storage_service's poll may only note it, and put back after: an arrival, mounted. Without
    // the note the stored reading stays "in" and the card is never mounted. Checked on the class alone:
    // storage_service_test has no format worker, so the host cannot drive ReconcileCard through a format.
    CardDetect detect(true);
    detect.Note(true);
    detect.Note(false);
    Check(detect.Read(true, false) == CardAction::kMount, "out during a format, back after: mounted");
    // Noted in throughout: no arrival.
    CardDetect stayed(true);
    stayed.Note(true);
    Check(stayed.Read(true, false) == CardAction::kNone, "in throughout a format: no arrival");
}

}  // namespace

int main()
{
    TestSingleReadings();
    TestOutAndBackIn();
    TestUnmountableCard();
    TestUnmountableAtBoot();
    TestOutDuringFormat();
    std::printf("card detect test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
