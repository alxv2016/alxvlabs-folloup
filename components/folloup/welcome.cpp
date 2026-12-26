#include "welcome.h"

#include <cstdio>
#include <cstring>

#include "card.h"
#include "design_tokens.h"
#include "model.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace folloup::welcome {
namespace dt = design_tokens;

namespace {

constexpr int kCards = 6;

// The six cards' words: `welcome_strings2.md`, with the person's two answers of 2026-12-07 over it — card 4 drops "or use Settings", and its "Off" label breaks in two (FOLLOUP_UI_PORT §5, §18). The word
// on screen is "focus", never "ring". A curly apostrophe is \xE2\x80\x99.
constexpr const char *kTitle[kCards] = {"Welcome to FolloUp", "Record by holding OK", "Three buttons", "Sleep and power", "Summaries with Gemini", "Notes, to-dos and follow-ups"};
constexpr const char *kBody[kCards] = {
    "Your pocket voice notebook. Say what\xE2\x80\x99s on your mind, and FolloUp keeps it organized.",
    "Hold OK and speak. Let go, then choose Note, To-do or Idea. Press OK twice to lock the screen. Recordings are kept on the SD card.",
    "UP and DOWN move the focus. OK presses what has focus. The first press only shows the focus. Hold OK to record.",
    "FolloUp sleeps when you leave it. To turn it on, hold OK. To turn it off, hold OK and UP together.",
    "Connect Gemini, and FolloUp transcribes your recordings and sums up your day.",
    "Recordings are grouped by day. Find them in Notes and To-dos. Choose Follow up on one to keep it in view.",
};
// An illustration's description: its accessible name, never drawn.
constexpr const char *kAlt[kCards] = {
    "FolloUp, by ALXV Labs",
    "The OK button on the Sticky\xE2\x80\x99s right edge, with a microphone",
    "The Sticky\xE2\x80\x99s three buttons, from the top: OK, UP, DOWN",
    "The power button",
    "A recording becomes a transcript, then a summary",
    "FolloUp, by ALXV Labs, with a check",
};

// The words over each illustration, in `caption` (FOLLOUP_UI_PORT §18): x from the picture's left edge, y the middle of the block. LVGL never wraps a label, so each line break is written `\n`.
// `TestLabels` fails a label whose ink passes the card's inset, or a gap under `spacing.sm` (card 3's is exactly `spacing.md`); `TestLabelPlaces` measures each against its button or arrow.
constexpr widgets::CarouselLabel kRecordLabels[] = {{"Hold OK:\nrecord", 210, 106}, {"Press OK\ntwice to\nlock", 210, 196}};
constexpr widgets::CarouselLabel kButtonsLabels[] = {{"OK: press", 195, 48}, {"Hold OK:\nrecord", 195, 112}, {"UP: move up", 195, 176}, {"DOWN:\nmove down", 195, 240}};
constexpr widgets::CarouselLabel kPowerLabels[] = {{"On: hold\nOK", 224, 116}, {"Off: hold\nOK + UP", 224, 188}};
constexpr widgets::CarouselLabel kSummariesLabels[] = {{"Transcribe", 210, 198}, {"Sum up\nyour day", 210, 262}};

constexpr widgets::CarouselIllustration kIllustrations[kCards] = {
    {widgets::Illustration::kWelcome, true, nullptr, 0},
    {widgets::Illustration::kRecord, false, kRecordLabels, 2},
    // Card 3's six lines of words end 5 px lower since "p" and "q" went a cell deeper (DESIGN → Typography → Face), so its picture stands 5 px
    // lower to keep `pair-lg` under them (the person, 2026-12-25, "Lower picture 5 px"; DESIGN → Exceptions → Welcome).
    {widgets::Illustration::kButtons, false, kButtonsLabels, 4, 5},
    {widgets::Illustration::kPower, false, kPowerLabels, 2},
    {widgets::Illustration::kSummaries, false, kSummariesLabels, 2},
    {widgets::Illustration::kLists, true, nullptr, 0},
};

constexpr widgets::CarouselCard kCardTable[kCards] = {
    {kTitle[0], kBody[0], &kIllustrations[0]}, {kTitle[1], kBody[1], &kIllustrations[1]}, {kTitle[2], kBody[2], &kIllustrations[2]},
    {kTitle[3], kBody[3], &kIllustrations[3]}, {kTitle[4], kBody[4], &kIllustrations[4]}, {kTitle[5], kBody[5], &kIllustrations[5]},
};

// The title in `label` and the words in `caption`, `pair-md` between them. Mock 5 set the words in `caption-loose`; at the 26 px scale six lines of it on cards 2 and 3 and five on card 6 leave
// the illustration no room (`caption-loose` is 40 px a line), so the words take `caption`'s 32 (FOLLOUP_UI_PORT §18, a forced difference for the person's look).
constexpr ui::Type kTitleRole = ui::Type::kLabel;
constexpr ui::Type kBodyRole = ui::Type::kCaption;

struct State {
    Parts p;
};
State s;

void OnRootDelete(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.p.root) {
        s = State{};
    }
}

// Skip, and Done on the last card, leave: the first run marks Welcome seen and returns to Home, Settings' Setup guide returns to Settings and leaves the flag (`HandleOnboardingDismissIfRequested`).
// Both are one Pop. Holding OK is not here: it records, whichever screen is up.
void OnLeave(void *)
{
    MarkWelcomeSeen();
    router::Pop();
}

// The column the card and the indicator stand in: `edge` in from the glass's sides, `md` above and below and between, as the kit's carousel asks (widgets/carousel.h).
lv_obj_t *MakeContent(lv_obj_t *root)
{
    return widgets::MakeStack(root, {.side = widgets::SideMargin::kEdge, .top = dt::kSpacingMd, .bottom = dt::kSpacingMd, .gap = dt::kSpacingMd, .fill = true, .rings_out = true});
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    s = State{};
    s.p.root = root;
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.p.bar = widgets::MakeStatusBar(root);
    widgets::SetStatusBar(s.p.bar, Status());
    s.p.content = MakeContent(root);
    // It opens on the card the model names: the first.
    const widgets::CarouselOptions options = {kTitleRole, kBodyRole, dt::kSpacingPairMd, Welcome().card};
    s.p.carousel = widgets::MakeCarousel(root, s.p.content, kCardTable, kCards, OnLeave, nullptr, options);
}

}  // namespace

std::unique_ptr<router::Screen> Make()
{
    return router::MakeScreen(Create);
}

void OpenAtFirstRun()
{
    if (Welcome().seen) {
        return;
    }
    OpenWelcome(false);
    router::PushRoute("welcome");
}

void OpenAtFirstEntry()
{
    static bool first = true;
    if (!first) {
        return;
    }
    first = false;
    OpenAtFirstRun();
}

Parts PartsNow()
{
    return s.p;
}

lv_obj_t *Root()
{
    return s.p.root;
}

const char *AccessibleName(lv_obj_t *part, char *out, size_t size)
{
    out[0] = '\0';
    if (s.p.root == nullptr || part == nullptr) {
        return out;
    }
    const widgets::Carousel &c = s.p.carousel;
    const int index = widgets::CarouselIndex(c);
    if (part == c.counter) {
        std::snprintf(out, size, "Card %d of %d", index + 1, kCards);
    } else if (part == c.skip) {
        std::snprintf(out, size, "Skip");
    } else if (part == c.back) {
        std::snprintf(out, size, "Back");
    } else if (part == c.next) {
        std::snprintf(out, size, "%s", index == kCards - 1 ? "Done" : "Next");
    } else {
        for (int i = 0; i < kCards; ++i) {
            if (part == widgets::CarouselPicture(c, i)) {
                std::snprintf(out, size, "%s", kAlt[i]);
                break;
            }
        }
    }
    return out;
}

}  // namespace folloup::welcome
