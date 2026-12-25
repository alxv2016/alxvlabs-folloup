#include "widgets/toast.h"

#include "design_tokens.h"
#include "esp_log.h"
#include "internal/base.h"
#include "internal/marks.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"

namespace widgets {
namespace dt = design_tokens;

namespace {

constexpr const char *kTag = "toast";

ToastState s_state;
ToastParts s_parts;
bool s_observing = false;
lv_obj_t *s_raiser = nullptr;  // the control whose press raised the toast showing, or nullptr; held until LVGL deletes it
int s_draws = 0;               // boxes built, for a test

const lv_image_dsc_t *MarkOf(ToastKind kind)
{
    switch (kind) {
    case ToastKind::kWait:
    case ToastKind::kInfo:  return &widgets_mark_glyph_toast_info;
    case ToastKind::kDone:  return &widgets_mark_glyph_toast_done;
    case ToastKind::kError: break;
    }
    return &widgets_mark_glyph_toast_warning;
}

// The box goes, and nothing else: the state is the caller's to have moved already.
void Remove()
{
    lv_obj_t *box = s_parts.box;
    s_parts = ToastParts{};
    router::Hold(&s_raiser, nullptr);
    if (box != nullptr) {
        lv_obj_delete(box);
    }
}

void (*s_gone)() = nullptr;  // the screen's word that an outcome was taken away by a press

// A press, or the focus leaving the raiser, takes the outcome away; the screen is told, since it may show again what the outcome replaced.
void Dismiss()
{
    Remove();
    if (s_gone != nullptr) {
        s_gone();
    }
}

// The screen the toast stood on was deleted: its box went with it.
void OnBoxDelete(lv_event_t *e)
{
    if (s_parts.box != nullptr && lv_event_get_target_obj(e) == s_parts.box) {
        s_parts = ToastParts{};
        router::Hold(&s_raiser, nullptr);
        s_state.Gone();
    }
}

// The focus moved off the control that raised the toast, which a button press that stood through its key-down or a finger's focus has now done:
// the outcome goes, in the same pass as the press's own work.
void OnRaiserDefocus(lv_event_t *e)
{
    if (s_raiser != nullptr && lv_event_get_target_obj(e) == s_raiser && s_state.Retract().draw == ToastDraw::kRemove) {
        Dismiss();
    }
}

// The control that raised the toast: kept while it stands, with a hook on its losing the focus.
void RaisedBy(lv_obj_t *control)
{
    if (control != nullptr) {
        lv_obj_remove_event_cb(control, OnRaiserDefocus);
        lv_obj_add_event_cb(control, OnRaiserDefocus, LV_EVENT_DEFOCUSED, nullptr);
    }
    router::Hold(&s_raiser, control);
}

void Cue(ToastSound sound)
{
    if (sound == ToastSound::kSuccess) {
        lvgl_display::PlayCue(lvgl_display::Cue::kSuccess);
    } else if (sound == ToastSound::kError) {
        lvgl_display::PlayCue(lvgl_display::Cue::kError);
    }
}

// A button went down or a finger landed: an outcome goes, in the same pass as the press's own work; a wait stays.
void OnPress()
{
    lv_group_t *group = s_raiser != nullptr ? lv_obj_get_group(s_raiser) : nullptr;
    const bool on_raiser = group != nullptr && router::LastInputWasKeys() && lv_group_get_focused(group) == s_raiser;
    if (s_state.Press(on_raiser).draw == ToastDraw::kRemove) {
        Dismiss();
    }
}

int32_t LineSpare()
{
    return ui::LineBox(ui::Type::kCaption) - lv_font_get_line_height(ui::Font(ui::Type::kCaption));
}

int32_t GlassWidth(lv_obj_t *on)
{
    return lv_display_get_horizontal_resolution(on != nullptr ? lv_obj_get_display(on) : nullptr);
}

// The box, its mark and its words, built to what the words need: the card at `md` in from the glass's sides and its foot `lg` above `lowest_top`.
void Build(lv_obj_t *screen, ToastKind kind, const char *words, int32_t lowest_top)
{
    const ui::Type role = ui::Type::kCaption;
    const int32_t line = ui::LineBox(role);
    const int32_t w = ToastWidth(GlassWidth(screen));
    const int32_t words_w = ToastWordsWidth(w);
    // Children stand from the box's content, inside the outline, so a distance from the box's outer edge is less the outline.
    const int32_t inner = kToastPad - dt::kSpacingStrokeStrong;

    lv_obj_t *box = detail::Bare(screen);
    lv_obj_add_flag(box, LV_OBJ_FLAG_FLOATING);  // out of the screen's flow; the foot is where the screen says
    lv_obj_add_flag(box, LV_OBJ_FLAG_OVERFLOW_VISIBLE);  // its offset stands outside the box
    lv_obj_set_style_radius(box, dt::kRoundedMd, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(box, ui::Level(dt::kColorBackground), 0);
    detail::Outline(box, dt::kSpacingStrokeStrong);
    ui::AddOffset(box, ui::Elevation::kRaised, ui::OffsetSide::kBottomRight);
    lv_obj_add_event_cb(box, OnBoxDelete, LV_EVENT_DELETE, nullptr);

    // The words wrap in what the mark leaves and the box grows to the lines they take, three at most for any approved string; nothing is cut.
    lv_obj_t *label = ui::NewLabel(box, role, words);
    ui::FitLineBox(label, role);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(label, words_w);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_remove_flag(label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(label, inner + kToastMark + kToastGap, inner);
    lv_obj_set_size(box, w, 100);
    lv_obj_update_layout(box);
    const int lines = static_cast<int>(lv_obj_get_height(label) / line);
    const int32_t h = ToastHeight(lines, line);
    lv_obj_set_size(box, w, h);
    lv_obj_set_pos(box, dt::kSpacingMd, lowest_top - kToastAbove - h);

    // The mark, centred by its ink on the cap height of the words' first line, and across its 32 px slot.
    const lv_image_dsc_t *art = MarkOf(kind);
    lv_obj_t *mark = lv_image_create(box);
    lv_image_set_src(mark, art);
    lv_obj_remove_flag(mark, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_image_recolor(mark, ui::Level(dt::kColorTextPrimary), 0);
    lv_obj_set_style_image_recolor_opa(mark, LV_OPA_COVER, 0);
    const lv_area_t cap = ui::TextInk(ui::Font(role), "H");
    const int32_t spare = LineSpare();
    const int32_t centre2 = 2 * ((spare + 1) / 2) + cap.y1 + cap.y2 + 1;  // twice the cap height's middle, from the line's top
    lv_obj_set_pos(mark, inner + (kToastMark - static_cast<int32_t>(art->header.w)) / 2,
                   inner + (centre2 - static_cast<int32_t>(art->header.h)) / 2);

    s_parts = ToastParts{box, mark, label};
    ++s_draws;
}

}  // namespace

void ShowToast(lv_obj_t *screen, ToastKind kind, const char *words, int32_t lowest_top, lv_obj_t *raised_by)
{
    if (screen == nullptr) {
        return;
    }
    if (!s_observing) {
        router::SetPressObserver(OnPress);
        s_observing = true;
    }
    if (s_parts.box != nullptr && lv_obj_get_parent(s_parts.box) != screen) {
        Remove();  // another screen's toast, still alive until the router deletes that screen: this screen's own is new
        s_state.Gone();
    }
    const ToastStep step = s_state.Show(kind, words);
    Cue(step.sound);
    if (step.draw == ToastDraw::kNothing) {
        if (s_state.Showing()) {
            RaisedBy(raised_by);  // the same news again, from this control
        }
        return;
    }
    if (const int lines = ToastLinesFor(words); lines > kToastMaxLines) {
        ESP_LOGW(kTag, "toast: %d lines at %d px wide, over the %d it is drawn for: the box grows, nothing is cut", lines,
                 static_cast<int>(ToastWordsWidth(ToastWidth(GlassWidth(screen)))), kToastMaxLines);
    }
    Remove();
    Build(screen, kind, words, lowest_top);
    RaisedBy(raised_by);
}

void SetToastGone(void (*gone)())
{
    s_gone = gone;
}

void ClearToastGone(void (*gone)())
{
    if (s_gone == gone) {
        s_gone = nullptr;
    }
}

void ClearToast()
{
    if (s_state.Retract().draw == ToastDraw::kRemove) {
        Remove();
    }
}

bool ToastShowing()
{
    return s_state.Showing() && s_parts.box != nullptr;
}

bool ToastWaiting()
{
    return ToastShowing() && s_state.Kind() == ToastKind::kWait;
}

ToastParts ToastNow()
{
    return s_parts;
}

int ToastDraws()
{
    return s_draws;
}

int ToastLinesFor(const char *words)
{
    if (words == nullptr || words[0] == '\0') {
        return 0;
    }
    const lv_font_t *font = ui::Font(ui::Type::kCaption);
    const int32_t spare = LineSpare();
    lv_point_t size;
    lv_text_get_size(&size, words, font, 0, spare > 0 ? spare : 0, ToastWordsWidth(ToastWidth(GlassWidth(nullptr))), LV_TEXT_FLAG_NONE);
    return static_cast<int>((size.y + spare) / ui::LineBox(ui::Type::kCaption));
}

}  // namespace widgets
