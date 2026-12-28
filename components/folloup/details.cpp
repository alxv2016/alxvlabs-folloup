#include "details.h"

#include "card.h"
#include "design_tokens.h"
#include "footer.h"
#include "lvgl_display.h"
#include "news.h"
#include "request_button.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace folloup::details {
namespace dt = design_tokens;

namespace {

// The words only Details says (settings_record_details_strings1's section 3 and strings2); the ones the screens share are words.h's. A curly apostrophe is \xE2\x80\x99.
constexpr const char *kNoDate = "Details";
constexpr const char *kNoTime = "Time not set";
constexpr const char *kNoTranscriptYet = "No transcript yet";
constexpr const char *kBack = "Back";
constexpr const char *kTranscribe = "Transcribe";
// Why Transcribe cannot work with Gemini not ready: one line for a missing key and a rejected one, the empty block's line and Transcribe's linked reason (never a toast).
constexpr const char *kNeedsGemini = "Transcribing needs Gemini. Check its key on the FolloUp setup page.";
// Why Transcribe waits while another recording is being transcribed (the ux-content-writer's option A, FOLLOUP_UI_PORT §5): the table has no line for it. The same place and
// type as Gemini's, and as linked a reason.
constexpr const char *kOtherBusy = "Another recording is being transcribed. Try again when it\xE2\x80\x99s done.";

// The column is the glass less Home's `md` either side, as Follow-ups', Summary and Vibe check are. From the top: the title `md` under the bar, the header line `md` under the
// title, the words `step-gap` under the line, Back `lg` under the words, standing on the footer's room (FOLLOUP_UI_PORT §13).
constexpr int32_t kColumnX = widgets::ColumnX(widgets::SideMargin::kPort);
constexpr int32_t kColumnW = card::kW;
// The header line is the kit's record line, `spacing.xl` high (record_line.h).
constexpr int32_t kLineH = dt::kSpacingXl;
constexpr int32_t kTitleY = widgets::TitleY(widgets::TitleSpot::kPort);
constexpr int32_t kLineY = kTitleY + dt::kTypographyHeadline.line_px + dt::kSpacingMd;
constexpr int32_t kViewY = kLineY + kLineH + dt::kSpacingStepGap;
// Twelve whole lines of `title`, the reading role, with `sm` round them: 448 tall, ending `lg` over Back.
constexpr int32_t kViewLines = 12;
constexpr int32_t kViewH = kViewLines * dt::kTypographyTitle.line_px + 2 * dt::kSpacingSm;
constexpr int32_t kFootY = kViewY + kViewH + dt::kSpacingLg;
constexpr int32_t kHalfW = (kColumnW - dt::kSpacingMd) / 2;  // Back and Transcribe beside each other, `md` apart
static_assert(kFootY + dt::kSpacingTarget == kGlassH - dt::kSpacingFooter, "Back stands on the footer's room, as Summary's button does");
// A toast stands over the foot, its own foot on Back's: `lg` over `lowest_top`.
constexpr int32_t kToastLowest = kFootY + dt::kSpacingTarget + dt::kSpacingLg;

struct State {
    Parts p;
    bool generation_seen = false;   // this screen has looked at the request's `generation` (the model's `told` is another thing: the outcome was shown)
    uint32_t generation = 0;
    lv_obj_t *parked = nullptr;     // Back, where the focus waits while Transcribe is busy, to go back to Transcribe when the request ends
    bool audio_shown = false;       // the page last showed the empty block, so a transcript that arrives now is news to the focus
};
State s;

bool AudioOnly(const DetailsData &data)
{
    return !data.item.has_transcript;
}

bool Busy(const DetailsData &data)
{
    return data.transcribe.phase == TranscribePhase::kStarted;
}

// Transcribe is disabled while this recording's transcription is being made, while another recording's is (one runs at a time) and while Gemini is not ready (FOLLOUP_UI_PORT §13).
bool TranscribeOff(const DetailsData &data)
{
    return AudioOnly(data) && (Busy(data) || data.other_busy || !data.gemini);
}

// The empty block's line: "No transcript yet", or the cause that disables Transcribe when there is one and no toast says it.
const char *EmptyLine(const DetailsData &data)
{
    if (!data.gemini) {
        return kNeedsGemini;
    }
    return data.other_busy ? kOtherBusy : kNoTranscriptYet;
}

// Why Transcribe is disabled, said in words the screen already shows and linked to it: the toast showing while this recording's transcription is made, the line in the empty block
// for a cause. Nothing when it is enabled or hidden. Called after every toast is shown, since a new toast deletes the words of the one it replaces and the link goes with them, and
// again at the end of Apply.
void LinkReason(const DetailsData &data)
{
    lv_obj_t *reason = nullptr;
    if (TranscribeOff(data)) {
        reason = Busy(data) ? widgets::ToastNow().words : s.p.empty_words;
    }
    widgets::LinkDisabledReason(s.p.transcribe, reason);
}

// Where the focus goes when it has to leave Transcribe: Back, beside it.
lv_obj_t *BackBeside()
{
    return s.p.back_half;
}

// Shows or hides the foot's controls, handing focus to a stop that stays when the one it was on goes: Back alone for a transcript; Back beside Transcribe for audio only.
void ShowFoot(bool audio_only)
{
    if (audio_only) {
        router::SetHiddenHandingFocus(s.p.back_half, false, nullptr);
        router::SetHiddenHandingFocus(s.p.transcribe, false, nullptr);
        router::SetHiddenHandingFocus(s.p.back, true, s.p.back_half);
    } else {
        router::SetHiddenHandingFocus(s.p.back, false, nullptr);
        router::SetHiddenHandingFocus(s.p.transcribe, true, s.p.back);
        router::SetHiddenHandingFocus(s.p.back_half, true, s.p.back);
    }
}

// Transcribe is disabled, in the kit's disabled face, while a transcription is made and while Gemini is not ready. Disabled it is never focused: the focus moves to Back beside it,
// and while the request is made it waits there and goes back to Transcribe when it ends, if the person has not moved it. A button disabled for a cause gets no focus back when
// the cause clears (Vibe check's Transcribe and Summary's Summarize do the same).
void ShowTranscribe(const DetailsData &data)
{
    // The focus waits whether or not the ring shows on it: a ring off under a toast is shown again when the toast goes, by its 5 s or a press (SetButtonOff).
    SetButtonOff(s.p.transcribe, TranscribeOff(data), Busy(data), BackBeside(), s.parked, /*park_unringed=*/true);
}

// The focus is on one of Details' own controls (the words, Back or Transcribe), not on a footer tile.
bool FocusIsDetails()
{
    lv_group_t *group = lvgl_display::Group();
    lv_obj_t *focused = group != nullptr ? lv_group_get_focused(group) : nullptr;
    return focused != nullptr && (focused == s.p.words.root || focused == s.p.back || focused == s.p.back_half || focused == s.p.transcribe);
}

// The recording on show: its date as the title, its header line with the kind's tag at the right end, and its words or the empty block.
void ShowRecording(const DetailsData &data)
{
    const DetailsItem &item = data.item;
    lv_label_set_text(s.p.title, item.date != nullptr ? item.date : kNoDate);
    widgets::SetRecordLine(s.p.line, {.audio_only = AudioOnly(data),
                                      .time = item.time != nullptr ? item.time : kNoTime,
                                      .duration = item.duration,
                                      .tag = item.tag,
                                      .pinned = item.pinned});
    if (item.has_transcript) {
        widgets::SetTextView(s.p.words, item.words);
        router::SetHiddenHandingFocus(s.p.words.frame, false, nullptr);
        lv_obj_add_flag(s.p.empty, LV_OBJ_FLAG_HIDDEN);
        if (s.audio_shown && FocusIsDetails()) {
            // A transcript arrives on a page that showed none: the focus moves to the words and the ring shows on them, as the approved draw has it, but only from Details' own
            // controls: a footer tile the person moved to keeps its focus (FOLLOUP_UI_PORT §5, §13).
            router::Ring(s.p.words.root);
        }
    } else {
        widgets::SetEmptyBlockWords(s.p.empty, EmptyLine(data));
        // Focus on the words goes to Back, beside Transcribe, or to Transcribe itself when it can work.
        router::SetHiddenHandingFocus(s.p.words.frame, true, TranscribeOff(data) ? s.p.back_half : s.p.transcribe);
        lv_obj_remove_flag(s.p.empty, LV_OBJ_FLAG_HIDDEN);
    }
    s.audio_shown = AudioOnly(data);
    ShowFoot(AudioOnly(data));
    ShowTranscribe(data);
}

// An outcome toast that replaced the wait has gone, at a press or after its 5 s, and the transcription still runs: the wait shows again, as Notes' and To-dos' does. Details owns the callback while
// it is on top, so the list under it never tells its news on Details' root.
void OnToastGone()
{
    if (s.p.root != nullptr) {
        TellWaitAgain(s.p.root, kToastLowest, Details().transcribe);
    }
}

void OnRootDelete(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.p.root) {
        widgets::ClearToastGone(OnToastGone);  // only its own: the next screen may have set its callback already
        s = State{};
    }
}

// Back goes to the list it was opened from: the screen under this one.
void OnBack(lv_event_t *)
{
    if (s.p.root != nullptr) {
        router::Pop();
    }
}

// Transcribe: the request starts, and the wait is the toast. One at a time, as the earlier firmware's guard has it: while one runs Transcribe is disabled and a press never
// reaches here.
void OnTranscribe(lv_event_t *)
{
    if (s.p.root != nullptr && StartDetailsTranscription()) {
        Apply(Details(), Status());
    }
}

lv_obj_t *Foot(lv_obj_t *root, const char *words, widgets::ButtonVariant variant, int32_t width, int32_t x, lv_event_cb_t cb)
{
    lv_obj_t *button = widgets::MakeButton(root, words, variant, width);
    lv_obj_add_flag(button, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(button, x, kFootY);
    lv_obj_add_event_cb(button, cb, LV_EVENT_CLICKED, nullptr);
    return button;
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    s = State{};
    s.p.root = root;
    widgets::SetToastGone(OnToastGone);
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.p.bar = widgets::MakeStatusBar(root);

    s.p.title = MakeTitle(root, kNoDate);
    s.p.line = widgets::MakeRecordLine(root, kColumnW, widgets::RecordLineLook::kRow);
    lv_obj_add_flag(s.p.line.root, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.line.root, kColumnX, kLineY);

    // The words: no box, `title`, twelve whole lines, the lane inside the ring (the Sticky's spec); and in their place, for audio only, the star over its line.
    widgets::TextViewSpec spec{};
    spec.role = widgets::TextRole::kTitle;
    spec.width = kColumnW;
    spec.lane_room = card::kLaneRoom;
    spec.lane_beyond = card::kLaneBeyond;
    spec.centre_lines = true;
    spec.lane_by_lines = true;
    s.p.words = widgets::MakeTextView(root, kViewLines, "", spec);
    lv_obj_add_flag(s.p.words.frame, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(s.p.words.frame, kColumnX, kViewY);
    s.p.empty = widgets::MakeEmptyBlock(root, kColumnX, kViewY, kColumnW, kViewH, widgets::Glyph::kStarEmpty, ui::Type::kCaption);
    s.p.empty_words = widgets::EmptyBlockWords(s.p.empty);
    lv_obj_add_flag(s.p.empty, LV_OBJ_FLAG_HIDDEN);

    // The foot, in the walk's order: Back alone, or Back beside Transcribe, the black action last. Back is the outline either way.
    s.p.back = Foot(root, kBack, widgets::ButtonVariant::kOutline, kColumnW, kColumnX, OnBack);
    s.p.back_half = Foot(root, kBack, widgets::ButtonVariant::kOutline, kHalfW, kColumnX, OnBack);
    s.p.transcribe = Foot(root, kTranscribe, widgets::ButtonVariant::kAction, kHalfW, kColumnX + kHalfW + dt::kSpacingMd, OnTranscribe);

    s.p.footer = MakeFooterAtFoot(root);

    Apply(Details(), Status());
    // The screen opens with no ring: on the words of a transcript, on Transcribe for audio only, and on Back beside it while Transcribe is disabled.
    const DetailsData &data = Details();
    lv_obj_t *entry = s.p.words.root;
    if (AudioOnly(data)) {
        entry = lv_obj_has_state(s.p.transcribe, LV_STATE_DISABLED) ? s.p.back_half : s.p.transcribe;
    }
    lv_group_focus_obj(entry);
}

}  // namespace

std::unique_ptr<router::Screen> Make(const char *param)
{
    if (param == nullptr || param[0] == '\0' || !OpenDetails(param)) {
        return nullptr;
    }
    return router::MakeScreen(Create);
}

void Apply(const DetailsData &data, const widgets::DeviceStatus &status)
{
    if (s.p.root == nullptr) {
        return;
    }
    widgets::SetStatusBar(s.p.bar, status);
    ShowRecording(data);
    if (!s.generation_seen || data.transcribe.generation != s.generation) {
        s.generation_seen = true;
        s.generation = data.transcribe.generation;
        TellTranscription(s.p.root, kToastLowest, data.transcribe, MarkDetailsTold);
    }
    LinkReason(data);
}

Parts PartsNow()
{
    return s.p;
}

lv_obj_t *Root()
{
    return s.p.root;
}

}  // namespace folloup::details
