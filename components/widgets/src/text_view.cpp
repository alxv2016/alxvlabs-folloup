#include "widgets/text_view.h"

#include <algorithm>
#include <string>

#include "design_tokens.h"
#include "internal/base.h"
#include "lvgl_display.h"
#include "widgets/wrap.h"

namespace widgets {
namespace dt = design_tokens;

namespace {
struct State {
    ScrollIndicator indicator;
    lv_obj_t *label;
    int32_t lines;  // whole lines in the band
    int32_t line;   // a line box, px
    int32_t full_w;  // the words' width with no lane beside them
    int32_t lane_room;  // what a lane inside the view takes from it while there is more than one page
    bool lane_by_lines;  // the thumb's length is the view's share of `text_lines`, not of the pages' whole lines
    int32_t text_lines;  // the text's own lines
    int32_t spare;  // blank room under the band's last whole line, inside the view
    int page;
    int pages;
    std::string words;  // as they were given: the label holds where its lines end too (widgets/wrap.h)
};

State *Of(lv_obj_t *band)
{
    return static_cast<State *>(lv_obj_get_user_data(band));
}

// A page is the band's lines less one: its last line is the next page's first.
int32_t Step(const State *s)
{
    return std::max<int32_t>(1, s->lines - 1);
}

void ShowPage(lv_obj_t *band, int page, bool tell)
{
    State *s = Of(band);
    page = std::clamp(page, 0, s->pages - 1);
    lv_obj_scroll_to_y(band, page * Step(s) * s->line, LV_ANIM_OFF);
    const int32_t whole = s->lane_by_lines ? s->text_lines * s->line : ((s->pages - 1) * Step(s) + s->lines) * s->line;
    UpdateScrollIndicator(s->indicator, page, s->pages, s->lines * s->line, whole);
    const bool changed = page != s->page;
    s->page = page;
    if (changed && tell) {
        lv_obj_send_event(band, LV_EVENT_VALUE_CHANGED, nullptr);
    }
}

// Whole pages of whole lines: the text's lines counted, the page count worked out, and the room that completes the last page
// added under the label so the band never scrolls back by itself.
void Repage(lv_obj_t *band)
{
    State *s = Of(band);
    const auto count = [&]() {
        lv_obj_update_layout(band);
        const int32_t space = lv_obj_get_style_text_line_space(s->label, LV_PART_MAIN);
        return std::max<int32_t>(1, (lv_obj_get_height(s->label) + space + s->line / 2) / s->line);
    };
    const auto wrap = [&](int32_t width) {
        lv_obj_set_width(s->label, width);
        SetWrappedWords(s->label, s->words.c_str());
        return count();
    };
    int32_t text = wrap(s->full_w);
    if (s->lane_room > 0 && text > s->lines) {  // a lane inside the view takes its room from the words, and they wrap again
        text = wrap(s->full_w - s->lane_room);
    }
    s->text_lines = text;
    s->pages = text <= s->lines ? 1 : static_cast<int>((text - 1 + Step(s) - 1) / Step(s));
    const int32_t whole = ((s->pages - 1) * Step(s) + s->lines) * s->line;
    lv_obj_set_style_pad_bottom(band, whole + s->spare - lv_obj_get_height(s->label), 0);  // the last page scrolls to the same place with the spare under it
    s->page = 0;
    ShowPage(band, 0, false);
}

// One page on or back; at an end nothing changes, and the at-end sound says so after the press's tick.
void Turn(lv_obj_t *band, int dir)
{
    State *s = Of(band);
    const int page = s->page + dir;
    if (page < 0 || page > s->pages - 1) {
        lvgl_display::PlayCue(lvgl_display::Cue::kAtEnd);
        return;
    }
    ShowPage(band, page, true);
}

// While open for reading, UP and DOWN arrive as LV_KEY_UP and LV_KEY_DOWN: each turns a page.
void OnKey(lv_event_t *e)
{
    lv_obj_t *band = lv_event_get_target_obj(e);
    const uint32_t key = lv_event_get_key(e);
    if (key == LV_KEY_DOWN) {
        Turn(band, 1);
    } else if (key == LV_KEY_UP) {
        Turn(band, -1);
    }
}

void TurnPage(lv_obj_t *band, int32_t dir)
{
    Turn(band, static_cast<int>(dir));
}

void OnDelete(lv_event_t *e)
{
    delete Of(lv_event_get_target_obj(e));
}

ui::Type TypeOf(TextRole role)
{
    switch (role) {
    case TextRole::kTitle: return ui::Type::kTitle;
    case TextRole::kBody:  return ui::Type::kBody;
    case TextRole::kCaptionLoose: break;
    }
    return ui::Type::kCaptionLoose;
}
}  // namespace

TextView MakeTextView(lv_obj_t *parent, int32_t lines, const char *text)
{
    return MakeTextView(parent, lines, text, TextViewSpec{});
}

// The words stand kInset inside the view, so the first glyph is 12 px from the ring's inner edge and 16 from its outer
// edge when focused (18 open for reading). In a full 432 px view the band is 416 px, 26 characters of 16 px
// `caption-loose`; the content's 660 px hold 16 lines of 40 px with the two insets, 15 new lines a page.
TextView MakeTextView(lv_obj_t *parent, int32_t lines, const char *text, const TextViewSpec &spec)
{
    constexpr int32_t kInset = dt::kSpacingSm;  // the words stand this far inside the view, on every side the ring is
    TextView view{};
    const ui::Type role = TypeOf(spec.role);
    const int32_t width = spec.width > 0 ? spec.width : dt::kSpacingContent;
    const int32_t line = ui::LineBox(role);
    // The view is the box the ring belongs to: whole lines and an inset above and below them. It has no box drawn, so the
    // ring alone shows it.
    const int32_t spare = std::max<int32_t>(0, spec.spare_below);
    const int32_t height = lines * line + 2 * kInset + spare;
    view.frame = detail::Bare(parent);
    lv_obj_set_size(view.frame, spec.width > 0 ? spec.width : lv_pct(100), height);
    detail::LetRingOut(view.frame);
    // The band is the words' room: the lines' whole height and the view's width less the inset, so a page turn never shows
    // a part of the line before or after it. It is the focus stop and draws the ring, kInset further out than its own edge,
    // which puts the ring where it would stand round the view; its corners are the view's less the inset, so the ring keeps
    // `rounded.lg` (no box: its corners shape its ring).
    view.root = lv_obj_create(view.frame);
    lv_obj_remove_style_all(view.root);
    lv_obj_set_size(view.root, width - 2 * kInset, lines * line + spare);
    lv_obj_set_pos(view.root, kInset, kInset);
    lv_obj_set_style_radius(view.root, dt::kRoundedLg - kInset, 0);
    lv_obj_remove_flag(view.root, LV_OBJ_FLAG_SCROLL_WITH_ARROW);  // OnKey turns the pages; LVGL's arrow scroll would add a second
    view.label = ui::NewLabel(view.root, role, text);
    if (spec.centre_lines) {
        ui::FitLineBox(view.label, role);
    }
    detail::ClaimSwipe(view.root, TurnPage);
    if (spare > 0) {  // the band shows `spare` more than its whole lines: a strip of the page's background keeps the next line out of it
        lv_obj_t *strip = detail::Bare(view.frame);
        lv_obj_set_size(strip, width - 2 * kInset, spare);
        lv_obj_set_pos(strip, kInset, kInset + lines * line);
        lv_obj_set_style_bg_opa(strip, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(strip, ui::Level(dt::kColorBackground), 0);
        lv_obj_remove_flag(strip, LV_OBJ_FLAG_CLICKABLE);
    }
    view.indicator = MakeScrollIndicator(view.frame, height, IndicatorCentre::kView, spec.lane_beyond);
    State *state = new State{};  // each field by name: a positional list let `spare` and `page` swap once
    state->words = text;
    state->indicator = view.indicator;
    state->label = view.label;
    state->lines = lines;
    state->line = line;
    state->full_w = width - 2 * kInset;
    state->lane_room = spec.lane_room;
    state->lane_by_lines = spec.lane_by_lines;
    state->text_lines = 1;
    state->spare = spare;
    state->pages = 1;
    lv_obj_set_user_data(view.root, state);
    lv_obj_add_event_cb(view.root, OnDelete, LV_EVENT_DELETE, nullptr);
    lv_obj_add_event_cb(view.root, OnKey, LV_EVENT_KEY, nullptr);
    detail::ToggleEditingOnKeyClick(view.root);
    ui::RingOutside(view.root, kInset);
    ui::RingEditing(view.root, kInset);  // 6 px while it is open for reading
    detail::JoinGroup(view.root, view.frame);  // the page brings the view's box, and the ring round it, into view
    Repage(view.root);
    return view;
}

void SetTextView(const TextView &view, const char *text)
{
    Of(view.root)->words = text;
    Repage(view.root);
}

const char *TextViewWords(const TextView &view)
{
    return Of(view.root)->words.c_str();
}

void SetTextViewRole(const TextView &view, TextRole role)
{
    ui::SetLabelRole(view.label, TypeOf(role));
    Repage(view.root);
}

int TextViewPage(const TextView &view)
{
    return Of(view.root)->page;
}

int TextViewPages(const TextView &view)
{
    return Of(view.root)->pages;
}

}  // namespace widgets
