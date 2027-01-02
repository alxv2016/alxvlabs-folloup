#include "welcome.h"

#include <cstdio>
#include <cstring>

#include "card.h"
#include "design_tokens.h"
#include "language/strings.h"
#include "language_change.h"
#include "model.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace folloup::welcome {
namespace dt = design_tokens;

namespace {

constexpr int kCards = 6;

// An illustration's description: its accessible name, never drawn.
constexpr const char *kAlt[kCards] = {
    "FolloUp, by ALXV Labs",
    "The OK button on the Sticky\xE2\x80\x99s right edge, with a microphone",
    "The Sticky\xE2\x80\x99s three buttons, from the top: OK, UP, DOWN",
    "The power button",
    "A recording becomes a transcript, then a summary",
    "FolloUp, by ALXV Labs, with a check",
};

// The words over each illustration, in `caption` (FOLLOUP_UI_PORT §18): x from the picture's left edge, y the middle of the block. LVGL never wraps a label, so each line break is in the words.
// `TestLabels` fails a label whose ink passes the card's inset, or a gap under `spacing.sm` (card 3's is exactly `spacing.md`); `TestLabelPlaces` measures each against its button or arrow.
// The words are FillWords', read at each build.
widgets::CarouselLabel s_record_labels[] = {{"", 210, 106}, {"", 210, 196}};
widgets::CarouselLabel s_buttons_labels[] = {{"", 195, 48}, {"", 195, 112}, {"", 195, 176}, {"", 195, 240}};
widgets::CarouselLabel s_power_labels[] = {{"", 224, 116}, {"", 224, 188}};
widgets::CarouselLabel s_summaries_labels[] = {{"", 210, 198}, {"", 210, 262}};

// Card 1 carries the Language field under its words, and its picture stands 52 px lower to keep the field's room (APP_ARCHITECTURE §13).
constexpr int16_t kLanguageCardDrop = 52;

constexpr widgets::CarouselIllustration kIllustrations[kCards] = {
    {widgets::Illustration::kWelcome, true, nullptr, 0, kLanguageCardDrop},
    {widgets::Illustration::kRecord, false, s_record_labels, 2},
    // Card 3's six lines of words end 5 px lower since "p" and "q" went a cell deeper (DESIGN → Typography → Face), so its picture stands 5 px
    // lower to keep `pair-lg` under them (the person, 2026-12-25, "Lower picture 5 px"; DESIGN → Exceptions → Welcome).
    {widgets::Illustration::kButtons, false, s_buttons_labels, 4, 5},
    {widgets::Illustration::kPower, false, s_power_labels, 2},
    {widgets::Illustration::kSummaries, false, s_summaries_labels, 2},
    {widgets::Illustration::kLists, true, nullptr, 0},
};

// Card 1's Language field: the card's words wide, its top 183 px down from the words' top, its name over it.
constexpr int32_t kLanguageY = 183;
constexpr int32_t kLanguageW = dt::kSpacingContent - 2 * dt::kSpacingCardInset;
constexpr int32_t kLanguageH = dt::kTypographyCaption.line_px + dt::kSpacingPairSm + dt::kSpacingTarget;

// The six cards, their words FillWords'. The word on screen is "focus", never "ring" (FOLLOUP_UI_PORT §5, §18).
widgets::CarouselCard s_cards[kCards];

void FillWords()
{
    static constexpr const language::Text *kTitles[kCards] = {&tr::kWelcomeTitle1, &tr::kWelcomeTitle2, &tr::kWelcomeTitle3,
                                                              &tr::kWelcomeTitle4, &tr::kWelcomeTitle5, &tr::kWelcomeTitle6};
    static constexpr const language::Text *kBodies[kCards] = {&tr::kWelcomeBody1, &tr::kWelcomeBody2, &tr::kWelcomeBody3,
                                                              &tr::kWelcomeBody4, &tr::kWelcomeBody5, &tr::kWelcomeBody6};
    for (int i = 0; i < kCards; ++i) {
        s_cards[i] = {*kTitles[i], *kBodies[i], &kIllustrations[i]};
    }
    s_record_labels[0].words = tr::kWelcomeLabelRecord;
    s_record_labels[1].words = tr::kWelcomeLabelLock;
    s_buttons_labels[0].words = tr::kWelcomeLabelOk;
    s_buttons_labels[1].words = tr::kWelcomeLabelRecord;
    s_buttons_labels[2].words = tr::kWelcomeLabelUp;
    s_buttons_labels[3].words = tr::kWelcomeLabelDown;
    s_power_labels[0].words = tr::kWelcomeLabelOn;
    s_power_labels[1].words = tr::kWelcomeLabelOff;
    s_summaries_labels[0].words = tr::kDetailsTranscribe;
    s_summaries_labels[1].words = tr::kWelcomeLabelSumUp;
}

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

// A language picked in card 1's list (language_change.h): one the Sticky saved puts the focus on Next, so OK goes on to
// card 2 and DOWN does not meet Skip first; the redraw keeps that place (FOLLOUP_UI_PORT §18). A refusal's toast stands
// over Back and Next, the focus left on the field.
void OnLanguage(lv_event_t *)
{
    if (s.p.root != nullptr) {
        lv_area_t next;
        lv_obj_get_coords(s.p.carousel.next, &next);
        if (language_change::Picked(s.p.language, next.y1)) {
            router::Focus(s.p.carousel.next);  // ringed when keys picked, not when a finger did
        }
    }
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
    // Card 1's Language field, made before the carousel so it is the walk's first stop, then put in the card. The
    // screen still opens on Next.
    lv_obj_t *language_host = widgets::MakePlaced(root, 0, kLanguageY, kLanguageW, kLanguageH, true);
    s.p.language = language_change::MakeField(language_host, widgets::DropdownName::kAbove);
    lv_obj_add_event_cb(s.p.language->field, OnLanguage, LV_EVENT_READY, nullptr);
    FillWords();
    // It opens on the card the model names: the first.
    const widgets::CarouselOptions options = {kTitleRole, kBodyRole, dt::kSpacingPairMd, Welcome().card};
    s.p.carousel = widgets::MakeCarousel(root, s.p.content, s_cards, kCards, OnLeave, nullptr, options);
    widgets::AttachToCarouselCard(s.p.carousel, 0, language_host);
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
