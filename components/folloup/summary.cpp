#include "summary.h"

#include "card.h"
#include "design_tokens.h"
#include "footer.h"
#include "request_button.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"
#include "words.h"

namespace folloup::summary {
namespace dt = design_tokens;

namespace {

// The words only Summary says (toast_and_summary_strings1); the ones other screens share are words.h's. A curly apostrophe is \xE2\x80\x99 and the
// ellipsis \xE2\x80\xA6.
constexpr const char *kTitle = "Summaries";
constexpr const char *kSegmentWords[2] = {"Notes", "To-dos"};
constexpr const char *kSummarize = "Summarize";
constexpr const char *kSummarizing = "Summarizing\xE2\x80\xA6";
constexpr const char *kNoSummary[2] = {"No summary of your notes yet", "No summary of your to-dos yet"};
constexpr const char *kNothing[2] = {"No notes to summarize yet", "No to-dos to summarize yet"};
constexpr const char *kNeedWifi = "Summaries need Wi-Fi. Connect to a network to get one.";
constexpr const char *kNeedGemini = "Summaries need Gemini. Add its key on the FolloUp setup page.";
constexpr const char *kWaiting[2] = {"Summarizing your notes\xE2\x80\xA6", "Summarizing your to-dos\xE2\x80\xA6"};
constexpr const char *kDone[2] = {"Notes summarized", "To-dos summarized"};
constexpr const char *kFailed[2] = {"Couldn\xE2\x80\x99t summarize your notes. Try again.", "Couldn\xE2\x80\x99t summarize your to-dos. Try again."};
constexpr const char *kLimit = "Couldn\xE2\x80\x99t summarize: Gemini\xE2\x80\x99s at its limit. Try later.";
constexpr const char *kNotStarted = "Couldn\xE2\x80\x99t start the summary. Try again.";

// The column is the glass less Home's `md` either side, as Follow-ups' and the Sticky's are; the title `md` under the bar, then `lg` to the segment, `lg` to
// the view. The view holds whole lines of `caption-loose` (a 40 px line at the 26 px scale) and ends `md` over the button, which stands on the footer's room.
constexpr int32_t kColumnX = dt::kSpacingMd;
constexpr int32_t kColumnW = 448;
constexpr int32_t kTitleY = dt::kSpacingStatusBar + dt::kSpacingMd;
constexpr int32_t kSegmentY = kTitleY + dt::kTypographyHeadline.line_px + dt::kSpacingLg;
constexpr int32_t kViewY = kSegmentY + dt::kSpacingTarget + dt::kSpacingLg;
constexpr int32_t kViewLines = 9;
constexpr int32_t kButtonY = kGlassH - dt::kSpacingFooter - dt::kSpacingTarget;
// The view stands `md` over Summarize, as the approved draft has it (FOLLOUP_UI_PORT §9): it is the nine lines and `sm` round them, and the 28 px the lines leave
// stay inside it, blank, under the last line, with the view's ring reaching to its foot. A page is still nine whole lines.
constexpr int32_t kViewH = kButtonY - dt::kSpacingMd - kViewY;
constexpr int32_t kLinesH = kViewLines * dt::kTypographyCaptionLoose.line_px + 2 * dt::kSpacingSm;
constexpr int32_t kViewSpare = kViewH - kLinesH;
// The empty block stands where the words did, not in the spare.
constexpr int32_t kEmptyH = kLinesH;
// The words' lane stands inside the view's right edge: 4 px in, 8 clear of the ring, and takes 12 px from the words beside it (as the Sticky's).
constexpr int32_t kLaneBeyond = -dt::kSpacingXs;
constexpr int32_t kLaneRoom = dt::kSpacingScrollThumb + dt::kSpacingXs;
// The empty block's line wraps in the view's width less `md` either side.
constexpr int32_t kEmptyWordsW = kColumnW - 2 * dt::kSpacingMd;

struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *segment = nullptr;
    widgets::TextView view{};
    lv_obj_t *empty = nullptr, *star = nullptr, *empty_words = nullptr;
    lv_obj_t *button = nullptr;
    lv_obj_t *footer = nullptr;
    SummaryKind kind = SummaryKind::kNotes;
    bool generation_seen = false;  // this screen has looked at the request's `generation` (the model's `told` is another thing: the outcome was shown)
    uint32_t generation = 0;
    lv_obj_t *parked = nullptr;  // the segment's half the ring waits on while Summarize is busy; nullptr when it was not ringed on Summarize
};
Parts s;

size_t At(SummaryKind kind)
{
    return kind == SummaryKind::kTodos ? 1 : 0;
}

const SummaryText &TextOf(const SummaryData &data, SummaryKind kind)
{
    return kind == SummaryKind::kTodos ? data.todos : data.notes;
}

// Why a request cannot be made, in the words the view's line says it in, in the order the person can act on them: Wi-Fi, then Gemini, then nothing to
// feed it. nullptr when none of the three holds.
const char *CauseOf(const SummaryData &data, SummaryKind kind)
{
    if (!data.wifi) {
        return kNeedWifi;
    }
    if (!data.gemini) {
        return kNeedGemini;
    }
    if (TextOf(data, kind).sources == 0) {
        return kNothing[At(kind)];
    }
    return nullptr;
}

// Why there is no summary to show, said as what is true: the cause above, then the card, then simply none yet. nullptr when there is a summary.
const char *ReasonOf(const SummaryData &data, SummaryKind kind)
{
    const SummaryText &text = TextOf(data, kind);
    if (text.text != nullptr) {
        return nullptr;
    }
    if (const char *cause = CauseOf(data, kind)) {
        return cause;
    }
    if (!data.card) {
        return words::kNoCard;
    }
    return kNoSummary[At(kind)];
}

// With no summary showing and a cause the request cannot be made for, Summarize is disabled and the view's line is its reason (DESIGN → States → Disabled).
// With a summary showing the view has no line for a reason, so Summarize stays enabled and a press shows the cause as an error toast (FOLLOUP_UI_PORT §9, §5).
bool Blocked(const SummaryData &data, SummaryKind kind)
{
    return TextOf(data, kind).text == nullptr && CauseOf(data, kind) != nullptr;
}

bool Busy(const SummaryData &data)
{
    return data.request.phase == SummaryPhase::kStarted;
}

void StandEmpty(const char *words)
{
    lv_label_set_text(s.empty_words, words);
    lv_obj_update_layout(s.empty);
    const int32_t star_h = lv_obj_get_height(s.star);
    const int32_t words_h = lv_obj_get_height(s.empty_words);
    const int32_t stack = star_h + dt::kSpacingStepGap + words_h;
    const int32_t top = (kEmptyH - stack) / 2;
    lv_obj_set_pos(s.star, (kColumnW - static_cast<int32_t>(lv_obj_get_width(s.star))) / 2, top);
    lv_obj_set_pos(s.empty_words, (kColumnW - kEmptyWordsW) / 2, top + star_h + dt::kSpacingStepGap);
}

// The view for the segment's kind: its summary, or the line that says why there is none.
void ShowKind(const SummaryData &data)
{
    const SummaryText &text = TextOf(data, s.kind);
    const char *reason = ReasonOf(data, s.kind);
    if (text.text != nullptr) {
        widgets::SetTextView(s.view, text.text);
        router::SetHiddenHandingFocus(s.view.frame, false, nullptr);
        lv_obj_add_flag(s.empty, LV_OBJ_FLAG_HIDDEN);
    } else {
        StandEmpty(reason);
        // Focus on the view goes to Summarize, or to the segment's chosen half when Summarize is disabled and never focused.
        const bool off = Busy(data) || Blocked(data, s.kind);
        router::SetHiddenHandingFocus(s.view.frame, true, off ? lv_obj_get_child(s.segment, static_cast<int32_t>(At(s.kind))) : s.button);
        lv_obj_remove_flag(s.empty, LV_OBJ_FLAG_HIDDEN);
    }
}

// Summarize is disabled while a summary is being made, and while the view's line says there is a cause (FOLLOUP_UI_PORT §9, §5). Disabled, it is never
// focused: the ring moves to the segment's chosen half, and returns to Summarize only when a request ends, if it was on Summarize when the press started and
// the person has not moved it since. A button disabled for a cause, or by a request that ended into one, gets no ring back.
void ShowButton(const SummaryData &data)
{
    lv_label_set_text(lv_obj_get_child(s.button, 0), Busy(data) ? kSummarizing : kSummarize);
    // Only a ring that was showing on Summarize waits on the half (SetButtonOff).
    SetButtonOff(s.button, Busy(data) || Blocked(data, s.kind), Busy(data), lv_obj_get_child(s.segment, static_cast<int32_t>(At(s.kind))), s.parked, /*park_unringed=*/false);
}

// Why Summarize is disabled, said in words the screen already shows and linked to it: the wait toast while a summary is being made, the view's line
// while it says the cause. Nothing when Summarize is enabled. Called after the toast is told, so the wait's words exist.
void LinkReason(const SummaryData &data)
{
    lv_obj_t *reason = Busy(data) ? widgets::ToastNow().words : nullptr;
    if (reason == nullptr && Blocked(data, s.kind)) {
        reason = s.empty_words;
    }
    widgets::LinkDisabledReason(s.button, reason);
}

// The request's news as the Toast: a wait, a done or an error in the words the string table gives, told once for each change of generation.
void Tell(const SummaryRequest &request)
{
    const size_t at = At(request.kind);
    switch (request.phase) {
    case SummaryPhase::kIdle:
        break;
    case SummaryPhase::kStarted:
        widgets::ShowToast(s.root, widgets::ToastKind::kWait, kWaiting[at], kButtonY);
        break;
    case SummaryPhase::kSucceeded:
        widgets::ShowToast(s.root, widgets::ToastKind::kDone, kDone[at], kButtonY);
        break;
    case SummaryPhase::kFailed: {
        const char *words = request.failure == SummaryFailure::kLimit        ? kLimit
                            : request.failure == SummaryFailure::kNotStarted ? kNotStarted
                                                                             : kFailed[at];
        widgets::ShowToast(s.root, widgets::ToastKind::kError, words, kButtonY);
        break;
    }
    }
}

// News once: a wait shows whenever the screen is built while it lasts; an outcome shows once, the first time any screen is built or open after it, and a screen
// built again after that shows nothing and sounds nothing (FOLLOUP_UI_PORT §9). The model keeps `told`, so it outlives the screen.
void TellNews(const SummaryRequest &request)
{
    const bool outcome = request.phase == SummaryPhase::kSucceeded || request.phase == SummaryPhase::kFailed;
    if (outcome && request.told) {
        return;
    }
    Tell(request);
    if (outcome) {
        MarkSummaryTold();
    }
}

// A press on Summarize: the request starts when it can. With a summary showing and a cause, Summarize is enabled and the press says the cause as an error
// toast, in the view's own line for it. Busy or blocked (disabled) asks nothing, and the press has only ticked.
void OnSummarize(lv_event_t *)
{
    if (s.root == nullptr) {
        return;
    }
    const SummaryData &data = Summary();
    if (Busy(data) || Blocked(data, s.kind)) {
        return;
    }
    if (const char *cause = CauseOf(data, s.kind)) {
        widgets::ShowToast(s.root, widgets::ToastKind::kError, cause, kButtonY, s.button);  // raised by Summarize: a second OK says it again and draws nothing
        return;
    }
    if (RequestSummary(s.kind)) {
        Apply(Summary(), Status());
    }
}

// Notes or To-dos chosen: the other kind's summary stands in the view, in place. The Toast says what the request did, whichever kind is showing.
void OnSegment(lv_event_t *)
{
    if (s.root == nullptr) {
        return;
    }
    s.kind = widgets::SegmentChosen(s.segment) == 1 ? SummaryKind::kTodos : SummaryKind::kNotes;
    ShowKind(Summary());
    ShowButton(Summary());
    LinkReason(Summary());
}

void OnRootDelete(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.root) {
        s = Parts{};
    }
}

// A plain container (the card's): no style, no scrolling, no touch, placed by hand.
lv_obj_t *Host(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *obj = card::Plain(parent);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    return obj;
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    s = Parts{};
    s.root = root;
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.bar = widgets::MakeStatusBar(root);

    MakeTitle(root, kTitle);

    // The segment: each choice a stop, the ring inside its track.
    lv_obj_t *segment_host = Host(root, kColumnX, kSegmentY, kColumnW, dt::kSpacingTarget);
    ui::LetRingOut(segment_host);
    s.segment = widgets::MakeSegment(segment_host, kSegmentWords, 2, 0);
    lv_obj_add_event_cb(s.segment, OnSegment, LV_EVENT_VALUE_CHANGED, nullptr);

    // The summary: no box, `caption-loose`, the lane inside the ring; and in its place, when there is none, the star over the line that says why.
    widgets::TextViewSpec spec{};
    spec.width = kColumnW;
    spec.lane_room = kLaneRoom;
    spec.lane_beyond = kLaneBeyond;
    spec.spare_below = kViewSpare;
    s.view = widgets::MakeTextView(root, kViewLines, "", spec);
    lv_obj_add_flag(s.view.frame, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.view.frame, kColumnX, kViewY);
    s.empty = Host(root, kColumnX, kViewY, kColumnW, kEmptyH);
    s.star = widgets::MakeGlyphImage(s.empty, widgets::Glyph::kStarEmpty);
    s.empty_words = ui::NewLabel(s.empty, ui::Type::kCaptionLoose, "");
    ui::FitLineBox(s.empty_words, ui::Type::kCaptionLoose);
    lv_obj_set_width(s.empty_words, kEmptyWordsW);
    lv_obj_set_style_text_align(s.empty_words, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_add_flag(s.empty, LV_OBJ_FLAG_HIDDEN);

    // The one call to action, last of the screen's controls: the footer's five follow it.
    s.button = widgets::MakeButton(root, kSummarize, widgets::ButtonVariant::kAction, kColumnW);
    lv_obj_add_flag(s.button, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.button, kColumnX, kButtonY);
    lv_obj_add_event_cb(s.button, OnSummarize, LV_EVENT_CLICKED, nullptr);

    s.footer = MakeFooterAtFoot(root);

    Apply(Summary(), Status());
    // The screen opens on the segment's first choice, with no ring.
    lv_group_focus_obj(lv_obj_get_child(s.segment, 0));
}

}  // namespace

std::unique_ptr<router::Screen> Make()
{
    return router::MakeScreen(Create);
}

void Apply(const SummaryData &data, const widgets::DeviceStatus &status)
{
    if (s.root == nullptr) {
        return;
    }
    widgets::SetStatusBar(s.bar, status);
    ShowKind(data);
    ShowButton(data);
    // The mic says what is true: with no card recording cannot happen.
    SetFooterMic(s.footer, data.card ? widgets::MicState::kReady : widgets::MicState::kUnavailable);
    if (!s.generation_seen || data.request.generation != s.generation) {
        s.generation_seen = true;
        s.generation = data.request.generation;
        TellNews(data.request);
    }
    LinkReason(data);
}

lv_obj_t *Root() { return s.root; }
lv_obj_t *Footer() { return s.footer; }
lv_obj_t *Segment() { return s.segment; }
const widgets::TextView *View() { return s.root != nullptr ? &s.view : nullptr; }
lv_obj_t *Empty() { return s.empty; }
lv_obj_t *EmptyWords() { return s.empty_words; }
lv_obj_t *Button() { return s.button; }
SummaryKind Kind() { return s.kind; }

}  // namespace folloup::summary
