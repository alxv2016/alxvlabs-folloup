#include "vibe.h"

#include <cstdio>

#include "design_tokens.h"
#include "footer.h"
#include "request_button.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"
#include "words.h"

namespace folloup::vibe {
namespace dt = design_tokens;

namespace {

// The words only Vibe check says (vibe_strings1); the ones other screens share are words.h's. A curly apostrophe is \xE2\x80\x99 and the ellipsis \xE2\x80\xA6.
constexpr const char *kTitle = "Vibe check";
constexpr const char *kNoIdeas = "No ideas to check";
constexpr const char *kDeleteTitle = "Delete this idea?";
constexpr const char *kDeleteMessage = "The recording goes for good.";
constexpr const char *kDeleteAction = "Delete";
constexpr const char *kIdeaDeleted = "Idea deleted";
constexpr const char *kDeleteFailed = "Couldn\xE2\x80\x99t delete the idea. Try again.";
constexpr const char *kDeleteNoCard = "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.";
constexpr const char *kFollowed = "Added to follow-ups";
constexpr const char *kFollowFailed = "Couldn\xE2\x80\x99t add it to follow-ups. Try again.";
constexpr const char *kFollowNoCard = "Couldn\xE2\x80\x99t add it: no SD card. Insert one and try again.";
constexpr const char *kTranscribingToast = "Transcribing\xE2\x80\xA6";
constexpr const char *kTranscriptSaved = "Transcript saved";
constexpr const char *kTranscribeFailed = "Couldn\xE2\x80\x99t transcribe. Try again.";
constexpr const char *kTranscribeLimit = "Couldn\xE2\x80\x99t transcribe: Gemini\xE2\x80\x99s at its limit. Try later.";
// The cause under "No transcript", half a line below it, while Transcribe cannot work: its linked reason (the approved strings' words box table).
constexpr const char *kNeedsGemini = "To transcribe it, add Gemini\xE2\x80\x99s key on the FolloUp setup page.";
constexpr const char *kNeedsWifi = "To transcribe it, connect to Wi-Fi.";

// The page: the card stands where the glass has room between the title and the footer, `lg` under the title, down to the footer's top, as the approved draft
// has it. Coordinates inside it are the card's own, its top-left corner the origin (card.h).
constexpr int32_t kCardX = dt::kSpacingMd;
constexpr int32_t kTitleY = dt::kSpacingStatusBar + dt::kSpacingMd;
constexpr int32_t kCardY = kTitleY + dt::kTypographyHeadline.line_px + dt::kSpacingLg;
constexpr int32_t kCardH = kGlassH - dt::kSpacingFooter - kCardY;
constexpr int32_t kFootY = card::FootY(kCardH);
// The words stand nine whole lines of `title` a page: between the header line and the foot there is room for 9.5, and the half line is left blank under
// the last, inside the view, so the view ends exactly `card-inset` over the foot (FOLLOUP_UI_PORT §10).
constexpr int32_t kWordsLines = 9;
constexpr int32_t kStep = dt::kSpacingTarget + dt::kSpacingStepGap;  // a foot button and the gap to the next
// A toast stands in the foot's place, as the approved draft has it: its foot on the card's inner foot, so its own `lg` over `lowest_top` puts that here.
constexpr int32_t kToastLowest = kCardY + kCardH - card::kInset + dt::kSpacingLg;
// How far a focused control's ring reaches beyond its box at its widest, `focus-offset` and the ring open for reading.
constexpr int32_t kRingReach = dt::kSpacingFocusOffset + dt::kSpacingStrokeEdit;

struct State {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *title = nullptr;
    card::Surface surface{};
    card::Header header{};
    widgets::TextView words{};
    lv_obj_t *reason = nullptr;  // the cause under "No transcript", half a line below it, in the same type; shown while Transcribe cannot work for want of Wi-Fi or Gemini
    lv_obj_t *empty = nullptr;
    lv_obj_t *delete_button = nullptr, *refresh = nullptr, *follow_up = nullptr, *follow_up_tonal = nullptr, *transcribe = nullptr;
    lv_obj_t *footer = nullptr;
    bool generation_seen = false;  // this screen has looked at the request's `generation` (the model's `told` is another thing: the outcome was shown)
    uint32_t generation = 0;
    bool words_body = false;  // the words box is in `body`, for the words that say there is no transcript; false: `title`, a transcript's (kept zero so the state is not in flash)
    lv_obj_t *parked = nullptr;  // the foot button the focus waits on while Transcribe is busy, to go back to Transcribe when the request ends
};
State s;

// An idea with no transcript is audio only: the audio glyph and a Transcribe action.
bool AudioOnly(const IdeaItem &idea)
{
    return idea.words_state != IdeaWords::kTranscript;
}

// A transcription is being made.
bool Busy(const IdeasData &data)
{
    return data.transcribe.phase == TranscribePhase::kStarted;
}

// Why Transcribe cannot work, in the words the box says under "No transcript": no Wi-Fi first, as Summary's causes are ordered, then no Gemini. nullptr when it can.
const char *CauseOf(const IdeasData &data)
{
    if (!data.wifi) {
        return kNeedsWifi;
    }
    return data.gemini ? nullptr : kNeedsGemini;
}

// Transcribe is disabled while a transcription is being made and while Wi-Fi or Gemini is missing (FOLLOUP_UI_PORT §10).
bool TranscribeOff(const IdeasData &data, const IdeaItem &idea)
{
    return AudioOnly(idea) && (Busy(data) || CauseOf(data) != nullptr);
}

// The words box's text: the transcript, "Transcribing…" or "No transcript". The cause under "No transcript" is a block of its own (`s.reason`).
const char *WordsOf(const IdeaItem &idea)
{
    switch (idea.words_state) {
    case IdeaWords::kTranscript:
        return idea.words;
    case IdeaWords::kPending:
        return words::kTranscribing;
    case IdeaWords::kNone:
        break;
    }
    return words::kNoTranscript;
}

bool Showing(const IdeasData &data)
{
    return data.card && data.count > 0 && data.shown >= 0;
}

// The idea on show, or nullptr.
const IdeaItem *Shown()
{
    const IdeasData &data = Ideas();
    return Showing(data) ? &IdeaAt(data, data.shown) : nullptr;
}

// Why Transcribe is disabled, said in words the screen already shows and linked to it: the toast showing while a transcription is made, the cause under "No
// transcript" while Wi-Fi or Gemini is missing. Nothing when it is enabled or hidden. Called after every toast is shown (Toast), since a new toast deletes the words
// of the one it replaces and the link goes with them, and again at the end of Apply.
void LinkReason(const IdeasData &data)
{
    lv_obj_t *reason = nullptr;
    const IdeaItem *idea = Showing(data) ? &IdeaAt(data, data.shown) : nullptr;
    if (idea != nullptr && TranscribeOff(data, *idea)) {
        reason = Busy(data) ? widgets::ToastNow().words : s.reason;
    }
    widgets::LinkDisabledReason(s.transcribe, reason);
}

// Shows the news. The toast covers what is under it, and a ring left showing round a control it hides would peek out above it, so the ring comes off while a
// toast covers the focused control, which keeps the focus; the next press takes the toast away and shows the ring again (FOLLOUP_UI_PORT §10).
void Toast(widgets::ToastKind kind, const char *words)
{
    widgets::ShowToast(s.root, kind, words, kToastLowest);
    LinkReason(Ideas());  // the toast it replaced took its words, and Transcribe's reason with them
    const widgets::ToastParts toast = widgets::ToastNow();
    lv_obj_t *focused = lv_group_get_focused(lv_obj_get_group(s.refresh));
    if (toast.box == nullptr || focused == nullptr) {
        return;
    }
    lv_obj_update_layout(s.root);
    lv_area_t under{}, ring{};
    lv_obj_get_coords(toast.box, &under);
    lv_obj_get_coords(focused, &ring);
    const bool overlaps = ring.x1 - kRingReach <= under.x2 && ring.x2 + kRingReach >= under.x1 && ring.y1 - kRingReach <= under.y2 &&
                          ring.y2 + kRingReach >= under.y1;
    if (overlaps) {
        router::ClearRing();
    }
}

// The transcription's news as the Toast: a wait, a done or an error in the words the string table gives, told once for each change of generation.
void Tell(const TranscribeRequest &request)
{
    switch (request.phase) {
    case TranscribePhase::kIdle:
        break;
    case TranscribePhase::kStarted:
        Toast(widgets::ToastKind::kWait, kTranscribingToast);
        break;
    case TranscribePhase::kSucceeded:
        Toast(widgets::ToastKind::kDone, kTranscriptSaved);
        break;
    case TranscribePhase::kFailed:
        Toast(widgets::ToastKind::kError, request.failure == TranscribeFailure::kLimit ? kTranscribeLimit : kTranscribeFailed);
        break;
    }
}

// News once: a wait shows whenever the screen is built while it lasts; an outcome shows once, the first time any screen is built or open after it, and a screen
// built again after that shows nothing and sounds nothing (FOLLOUP_UI_PORT §10). The model keeps `told`, so it outlives the screen.
void TellNews(const TranscribeRequest &request)
{
    const bool outcome = request.phase == TranscribePhase::kSucceeded || request.phase == TranscribePhase::kFailed;
    if (outcome && request.told) {
        return;
    }
    Tell(request);
    if (outcome) {
        MarkTranscribeTold();
    }
}

lv_obj_t *FirstTile()
{
    return widgets::NavFooterTile(s.footer, 0);
}

// Shows or hides the controls that stand in the foot, handing focus to a stop that stays when the one it was on goes.
void ShowFoot(bool shown, bool audio_only)
{
    // Show before hiding, so the ring has somewhere to go: a Follow up that turns grey keeps the ring, and Transcribe going hands it to the black one.
    if (!shown) {
        for (lv_obj_t *button : {s.transcribe, s.follow_up_tonal, s.follow_up, s.refresh, s.delete_button}) {
            router::SetHiddenHandingFocus(button, true, FirstTile());
        }
        return;
    }
    router::SetHiddenHandingFocus(s.delete_button, false, nullptr);
    router::SetHiddenHandingFocus(s.refresh, false, nullptr);
    if (audio_only) {
        router::SetHiddenHandingFocus(s.follow_up_tonal, false, nullptr);
        router::SetHiddenHandingFocus(s.transcribe, false, nullptr);
        router::SetHiddenHandingFocus(s.follow_up, true, s.follow_up_tonal);
    } else {
        router::SetHiddenHandingFocus(s.follow_up, false, nullptr);
        router::SetHiddenHandingFocus(s.follow_up_tonal, true, s.follow_up);
        router::SetHiddenHandingFocus(s.transcribe, true, s.follow_up);
    }
    // The right group stands flush with the card's inset: Follow up (or Transcribe) last, Refresh before them, a step further left with Transcribe there.
    const int32_t last = card::kInset + card::kInnerW - dt::kSpacingTarget;
    lv_obj_set_x(s.follow_up, last);
    lv_obj_set_x(s.follow_up_tonal, last - kStep);
    lv_obj_set_x(s.transcribe, last);
    lv_obj_set_x(s.refresh, last - (audio_only ? 2 : 1) * kStep);
}

// Transcribe is disabled, in the kit's disabled face, while a transcription is made and while Wi-Fi or Gemini is missing. Disabled it is never focused: the
// ring moves to Follow up beside it, and while the request is made the focus waits there and goes back to Transcribe when it ends, if the person has not moved it.
// A button disabled for a cause gets no focus back when the cause clears (Summary's Summarize does the same).
void ShowTranscribe(const IdeasData &data, const IdeaItem &idea)
{
    // The focus waits whether or not the ring shows on it: a ring off under a toast is shown again at the next press (SetButtonOff).
    SetButtonOff(s.transcribe, TranscribeOff(data, idea), Busy(data), s.follow_up_tonal, s.parked, /*park_unringed=*/true);
}

// The idea on show, or the empty panel when there is none: the day, the counter from two, the record line, the words and the foot.
void ShowDeck(const IdeasData &data)
{
    const bool any = Showing(data);
    const auto set_hidden = [](lv_obj_t *obj, bool hidden) {
        if (obj == nullptr) {
            return;
        }
        if (hidden) {
            lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
        }
    };
    if (!any) {
        widgets::SetEmptyStateWords(s.empty, data.card ? kNoIdeas : words::kNoCard);
        router::SetHiddenHandingFocus(s.words.frame, true, FirstTile());
        set_hidden(s.header.date, true);
        set_hidden(s.header.counter, true);
        set_hidden(s.header.line.root, true);
        set_hidden(s.reason, true);
        ShowFoot(false, false);
        // Transcribe is hidden with the foot: a request that ends while no idea is on show leaves it neither disabled nor holding the focus it was waiting for.
        s.parked = nullptr;
        lv_obj_remove_state(s.transcribe, LV_STATE_DISABLED);
        set_hidden(s.empty, false);
        return;
    }
    const IdeaItem &idea = IdeaAt(data, data.shown);
    set_hidden(s.empty, true);
    set_hidden(s.header.date, false);
    set_hidden(s.header.line.root, false);
    router::SetHiddenHandingFocus(s.words.frame, false, nullptr);
    lv_label_set_text(s.header.date, idea.date);
    // The counter reads the ideas left of the session's, and only from two (the Sticky's rule, and the approved strings' first section).
    char counter[24];
    std::snprintf(counter, sizeof counter, "%d of %d", data.count, data.initial);
    card::SetCounter(s.header, counter);
    set_hidden(s.header.counter, data.count < 2);
    widgets::SetRecordLine(s.header.line, {.audio_only = AudioOnly(idea), .time = idea.time, .duration = idea.duration, .tag = "Idea", .pinned = false});
    // The words say what is true in a weight of their own: a transcript is `title`, and "No transcript" and "Transcribing…" the lighter `body` (the approved draw
    // sets its "Audio only note" lighter than the transcript).
    const bool body = idea.words_state != IdeaWords::kTranscript;
    if (body != s.words_body) {
        s.words_body = body;
        widgets::SetTextViewRole(s.words, body ? widgets::TextRole::kBody : widgets::TextRole::kTitle);
    }
    widgets::SetTextView(s.words, WordsOf(idea));
    // Under "No transcript", while Transcribe cannot work for want of Wi-Fi or Gemini, the cause stands as a block of its own.
    const char *cause = idea.words_state == IdeaWords::kNone ? CauseOf(data) : nullptr;
    if (cause != nullptr) {
        lv_label_set_text(s.reason, cause);
    }
    set_hidden(s.reason, cause == nullptr);
    ShowFoot(true, AudioOnly(idea));
    ShowTranscribe(data, idea);
}

// A write's answer as news: done, the screen shows the deck as it now is and says so; refused, an error says why, for no reason the logic knows or for the card gone.
void TellWrite(IdeaWrite answer, const char *done, const char *failed, const char *no_card)
{
    if (answer == IdeaWrite::kDone) {
        Apply(Ideas(), Status());
        Toast(widgets::ToastKind::kDone, done);
        return;
    }
    Toast(widgets::ToastKind::kError, answer == IdeaWrite::kFailed ? failed : no_card);
}

// Delete asked and answered: the model took the recording, or it did not and the screen is as it was. The recording is the one the dialog was asked about, which
// OnDelete passed in `recording_id`, never "the idea now on show": the earlier firmware removes by id.
void OnDeleteAnswered(bool accepted, void *recording_id)
{
    if (!accepted || s.root == nullptr || recording_id == nullptr) {
        return;
    }
    TellWrite(DeleteIdea(static_cast<const char *>(recording_id)), kIdeaDeleted, kDeleteFailed, kDeleteNoCard);
}

void OnDelete(lv_event_t *)
{
    const IdeaItem *idea = Shown();
    if (s.root == nullptr || idea == nullptr) {
        return;
    }
    widgets::DialogConfig dialog{};
    dialog.title = kDeleteTitle;
    dialog.message = kDeleteMessage;
    dialog.action = kDeleteAction;
    dialog.destructive = true;  // opens on Cancel
    dialog.done = OnDeleteAnswered;
    dialog.user = const_cast<char *>(idea->recording_id);  // the id's own string, which the model holds for as long as the idea is in its deck; only read back
    widgets::OpenDialog(dialog);
}

// Refresh: another idea, at random from the rest. With one idea nothing changes.
void OnRefresh(lv_event_t *)
{
    if (s.root == nullptr) {
        return;
    }
    if (ShowAnotherIdea()) {
        Apply(Ideas(), Status());
    }
}

// Follow up: the idea is flagged a follow-up and keeps its kind, and it leaves the deck.
void OnFollowUp(lv_event_t *)
{
    const IdeaItem *idea = Shown();
    if (s.root == nullptr || idea == nullptr) {
        return;
    }
    TellWrite(FollowUpIdea(idea->recording_id), kFollowed, kFollowFailed, kFollowNoCard);
}

// Transcribe: the request starts, the box says "Transcribing…" and the wait is the toast. One at a time, as the earlier firmware's guard has it: while one runs
// Transcribe is disabled and a press never reaches here (FOLLOUP_UI_PORT §10).
void OnTranscribe(lv_event_t *)
{
    const IdeaItem *idea = Shown();
    if (s.root == nullptr || idea == nullptr) {
        return;
    }
    if (StartTranscribe(idea->recording_id)) {
        Apply(Ideas(), Status());
    }
}

// An outcome toast that replaced the wait has gone, at a press, and the transcription still runs: the wait shows again, so a busy Transcribe has its reason on
// screen (FOLLOUP_UI_PORT §10).
void OnToastGone()
{
    if (s.root != nullptr && Busy(Ideas())) {
        Toast(widgets::ToastKind::kWait, kTranscribingToast);
    }
}

void OnRootDelete(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.root) {
        widgets::SetToastGone(nullptr);
        s = State{};
    }
}

lv_obj_t *Foot(lv_obj_t *inner, widgets::IconAction action, widgets::ButtonVariant variant, const char *words, lv_event_cb_t cb)
{
    lv_obj_t *button = widgets::MakeIconButton(inner, action, variant, words);
    lv_obj_set_y(button, kFootY);
    lv_obj_add_event_cb(button, cb, LV_EVENT_CLICKED, nullptr);
    return button;
}

void Create(lv_obj_t *root, lv_group_t *, void *)
{
    s = State{};
    s.root = root;
    widgets::SetToastGone(OnToastGone);
    ui::StyleScreen(root);
    lv_obj_add_event_cb(root, OnRootDelete, LV_EVENT_DELETE, nullptr);
    s.bar = widgets::MakeStatusBar(root);

    s.title = MakeTitle(root, kTitle);

    // The card, flat in its page: the Sticky's surface, with no offset and no touch catch. Not a stop, and it takes no touch.
    s.surface = card::MakeSurface(root, kCardX, kCardY, kCardH);
    lv_obj_add_flag(s.surface.card, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_remove_flag(s.surface.card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *inner = s.surface.inner;

    // The empty panel keeps the card whole: the bulb and its one line centred in it.
    s.empty = widgets::MakeEmptyState(inner, card::kInnerW, kCardH - 2 * card::kInset, widgets::Glyph::kIdeaEmpty, kNoIdeas);
    lv_obj_set_pos(s.empty, card::kInset, card::kInset);
    lv_obj_add_flag(s.empty, LV_OBJ_FLAG_HIDDEN);

    s.header = card::MakeHeader(inner, true);
    const int32_t words_h = kFootY - card::kInset - s.header.words_y;  // the view ends `card-inset` over the foot
    const int32_t line = ui::LineBox(ui::Type::kTitle);
    s.words = card::MakeWords(inner, s.header, kWordsLines, words_h - (kWordsLines * line + 2 * dt::kSpacingSm));
    // The cause under "No transcript" stands half a body line below that line's box, in the words' own width and type.
    const int32_t body_line = ui::LineBox(ui::Type::kBody);
    s.reason = ui::NewLabel(inner, ui::Type::kBody, "");
    ui::FitLineBox(s.reason, ui::Type::kBody);
    lv_obj_set_width(s.reason, card::kInnerW - 2 * dt::kSpacingSm);
    lv_obj_set_pos(s.reason, card::kInset + dt::kSpacingSm, s.header.words_y + dt::kSpacingSm + body_line + body_line / 2);
    lv_obj_add_flag(s.reason, LV_OBJ_FLAG_HIDDEN);

    // The foot, in the walk's order and the draw's: Delete alone at the left; Refresh, Follow up and, for an audio-only idea, Transcribe at the right, the black
    // one last. Follow up is the black action beside a transcript and grey before Transcribe, so there are two of it and the idea decides which stands.
    s.delete_button = Foot(inner, widgets::IconAction::kDelete, widgets::ButtonVariant::kTonal, "Delete", OnDelete);
    lv_obj_set_x(s.delete_button, card::kInset);
    s.refresh = Foot(inner, widgets::IconAction::kRefresh, widgets::ButtonVariant::kTonal, "Another idea", OnRefresh);
    s.follow_up = Foot(inner, widgets::IconAction::kFollowUp, widgets::ButtonVariant::kAction, "Follow up", OnFollowUp);
    s.follow_up_tonal = Foot(inner, widgets::IconAction::kFollowUp, widgets::ButtonVariant::kTonal, "Follow up", OnFollowUp);
    s.transcribe = Foot(inner, widgets::IconAction::kTranscribe, widgets::ButtonVariant::kAction, "Transcribe", OnTranscribe);

    s.footer = MakeFooterAtFoot(root);

    Apply(Ideas(), Status());
    // The screen opens with no ring: on Refresh beside a transcript, on Transcribe beside an audio-only idea (the draft's), on Follow up beside it while Transcribe is
    // disabled, and with no idea on the footer's first tile.
    const IdeaItem *idea = Shown();
    lv_obj_t *entry = FirstTile();
    if (idea != nullptr) {
        entry = !AudioOnly(*idea) ? s.refresh : lv_obj_has_state(s.transcribe, LV_STATE_DISABLED) ? s.follow_up_tonal : s.transcribe;
    }
    lv_group_focus_obj(entry);
}

}  // namespace

std::unique_ptr<router::Screen> Make()
{
    return router::MakeScreen(Create);
}

void Apply(const IdeasData &data, const widgets::DeviceStatus &status)
{
    if (s.root == nullptr) {
        return;
    }
    widgets::SetStatusBar(s.bar, status);
    ShowDeck(data);
    // The mic says what is true: with no card recording cannot happen.
    SetFooterMic(s.footer, data.card ? widgets::MicState::kReady : widgets::MicState::kUnavailable);
    if (!s.generation_seen || data.transcribe.generation != s.generation) {
        s.generation_seen = true;
        s.generation = data.transcribe.generation;
        TellNews(data.transcribe);
    }
    LinkReason(data);
}

Parts PartsNow()
{
    Parts parts{};
    parts.root = s.root;
    parts.title = s.title;
    parts.card = s.surface.card;
    parts.header = s.header;
    parts.words = s.words;
    parts.reason = s.reason;
    parts.empty = s.empty;
    parts.delete_button = s.delete_button;
    parts.refresh = s.refresh;
    parts.follow_up = s.follow_up;
    parts.follow_up_tonal = s.follow_up_tonal;
    parts.transcribe = s.transcribe;
    parts.footer = s.footer;
    return parts;
}

}  // namespace folloup::vibe
