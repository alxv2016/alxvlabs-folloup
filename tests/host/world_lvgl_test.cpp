// Host test of the stand-ins every screen test draws from (tests/host/stand_ins/world.h): the live model boots over
// them with every FolloUp screen linked, and what the world holds reaches the accessors the screens read — Home's
// badges, tracker and banners from the card's recordings, the bar from the clock and the gauge, Follow-ups' days from
// the listing, a write landing on the card, the card taken out (FOLLOUP_UI_PORT §6, step 3b).
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh world_lvgl

#include <cstdio>
#include <cstring>
#include <string>

#include "../../components/folloup/mock_model.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "stand_ins/world.h"

namespace archive = recording_archive_service;
using archive::RecordingTag;

// --- The display's side the screens reach, as every screen test stands in for it -----------------------------------
namespace lvgl_display {
lv_group_t *Group() { return nullptr; }
void SetGroup(lv_group_t *) {}
void ClearGroup() {}
void SetKeyReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetTouchReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue) {}
}  // namespace lvgl_display

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

void TestHome()
{
    world::Reset();
    world::clock_valid = true;
    world::now = world::At(2026, 11, 29, 10, 42);
    world::percent = 82;
    world::listing = {
        world::Recording("20261129-091500-aa01", RecordingTag::kTask, world::At(2026, 11, 29, 9, 15), 4000, "Buy milk",
                         true),
        world::Recording("20261129-081000-aa02", RecordingTag::kTask, world::At(2026, 11, 29, 8, 10), 3000, "Call Sam",
                         false, true),
        world::Recording("20261128-180000-aa03", RecordingTag::kNote, world::At(2026, 11, 28, 18, 0), 6000, "A note"),
        world::Recording("20261128-170000-aa04", RecordingTag::kIdea, world::At(2026, 11, 28, 17, 0), 2000, ""),
    };
    world::Boot();
    const folloup::HomeData &home = folloup::Home();
    Check(home.banner == folloup::Banner::kNone, "recordings on the card: no banner");
    Check(home.todos == 2 && home.todos_total == 2 && home.todos_done == 1, "the to-dos and the one done");
    Check(home.notes == 2, "a note and an idea count as Notes");
    Check(home.followups == 1, "one follow-up");
    Check(home.date_set && std::strcmp(home.weekday, "Sunday") == 0, "the date line from the clock");
    Check(folloup::Status().battery_percent == 82, "the bar's level from the gauge");

    const folloup::FollowupsData &followups = folloup::Followups();
    Check(followups.card && followups.day_count == 1 && followups.days[0].count == 1,
          "Follow-ups lists the one follow-up, under its day");

    // A write lands on the card and reaches the lists.
    world::listing[1].metadata.follow_up = true;
    world::ArchiveChanged();
    world::Poll();
    Check(folloup::Home().followups == 2, "a second follow-up, after the archive told the change");

    // The card taken out.
    world::mounted = false;
    world::Boot();
    Check(folloup::Home().banner == folloup::Banner::kNoCard, "no card: the no-card banner");
    Check(!folloup::Followups().card, "no card: Follow-ups' no-card state");

    // An empty card.
    world::mounted = true;
    world::listing.clear();
    world::Boot();
    Check(folloup::Home().banner == folloup::Banner::kFirstCapture, "an empty card: the first-capture banner");
}

}  // namespace

int main()
{
    lv_init();
    TestHome();
    std::printf("%s  world_lvgl_test: %d checks, %d failed\n", s_failures == 0 ? "PASS" : "FAIL", s_checks,
                s_failures);
    return s_failures == 0 ? 0 : 1;
}
