#include "widgets/roller.h"

#include <algorithm>
#include <cstdio>

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/roller_rules.h"
#include "lvgl_display.h"

namespace widgets {
namespace dt = design_tokens;
namespace rr = detail::roller;

namespace {
constexpr int32_t kRow = dt::kSpacing2xl;  // the middle row: the value in `label`'s 36 px line
constexpr int32_t kNear = dt::kSpacingXl;  // a neighbour row: `caption`'s 32 px line, which fills it
constexpr int32_t kTall = kNear + kRow + kNear;  // the roller: 112
// A tap lands this far beyond the roller's edge, so a neighbour row of 32 px takes a tap across 36. It reaches into the gap above, under
// the name's `step-gap`, and below, and sideways into the `spacing.sm` between two rollers, where each takes half and none overlaps.
constexpr int32_t kTapReach = dt::kSpacingXs;
// The open band, 48 high behind the middle row, stands `spacing.xs`, 4 px, inside the 2 px hairline outline: 6 px from
// the face's edge. The 4 px inset is no DESIGN.md token of its own, by the person's choice (2026-12-28), and lives
// here.
constexpr int32_t kBandInset = dt::kSpacingStrokeHairline + dt::kSpacingXs;  // the open band, in from the outline and a gap

int32_t RowTop(int r)
{
    return r == 0 ? 0 : r == 1 ? kNear : kNear + kRow;
}

int32_t RowHeight(int r)
{
    return r == rr::kMiddle ? kRow : kNear;
}

struct State {
    int count;
    int index;
    bool circular;
    int first, step, digits;
    const char *(*label)(int index, char *buf, size_t size, void *user);
    void *user;
    rr::Edit edit;
    lv_obj_t *rows[rr::kRows];
    lv_obj_t *band;
    lv_obj_t *edge;
};

State *Of(lv_obj_t *root)
{
    return static_cast<State *>(lv_obj_get_user_data(root));
}

// The text of value `index`, in `buf`.
const char *TextOf(const State *s, int index, char *buf, size_t size)
{
    if (s->label != nullptr) {
        const char *text = s->label(index, buf, size, s->user);
        return text != nullptr ? text : "";
    }
    std::snprintf(buf, size, "%0*d", s->digits, s->first + index * s->step);
    return buf;
}

// Draws the three rows for the shown value: the value above, the value, the value below; a blank row past the end of a list that
// does not wrap. The open band stays where it is and only the words change, so a step repaints the digits and nothing else.
void Draw(lv_obj_t *root)
{
    State *s = Of(root);
    const bool open = s->edit.open;
    char buf[32];
    for (int r = 0; r < rr::kRows; ++r) {
        const int at = rr::Neighbour(s->index, s->count, r - rr::kMiddle, s->circular);
        lv_label_set_text(s->rows[r], at < 0 ? "" : TextOf(s, at, buf, sizeof buf));
    }
    lv_obj_set_style_text_color(s->rows[rr::kMiddle], ui::Level(open ? dt::kColorTextOnFill : dt::kColorTextPrimary), 0);
    if (open) {
        lv_obj_remove_flag(s->band, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s->band, LV_OBJ_FLAG_HIDDEN);
    }
}

// One step, `dir` -1 for UP and +1 for DOWN. A step into the end of a list that does not wrap changes nothing and says so.
void StepBy(lv_obj_t *root, int dir)
{
    State *s = Of(root);
    const rr::Move move = rr::Step(s->index, s->count, dir, s->circular);
    if (!move.moved) {
        lvgl_display::PlayCue(lvgl_display::Cue::kAtEnd);
        return;
    }
    s->index = move.index;
    Draw(root);
}

// While open, UP and DOWN are the roller's own; each repeat of a held key steps again.
void OnKey(lv_event_t *e)
{
    lv_obj_t *root = lv_event_get_target_obj(e);
    if (!Of(root)->edit.open) {
        return;
    }
    const uint32_t key = lv_event_get_key(e);
    if (key == LV_KEY_UP || key == LV_KEY_LEFT) {
        StepBy(root, -1);
    } else if (key == LV_KEY_DOWN || key == LV_KEY_RIGHT) {
        StepBy(root, +1);
    }
}

// OK opened it, or a tap did, or it closed — OK keeping, a tap on the middle row, or a press that took the focus elsewhere. The
// group's editing state is the one truth: LVGL puts LV_STATE_EDITED on the focused control while the group edits.
void OnStateChanged(lv_event_t *e)
{
    lv_obj_t *root = lv_event_get_target_obj(e);
    State *s = Of(root);
    const bool was = (lv_event_get_prev_state(e) & LV_STATE_EDITED) != 0;
    const bool now = lv_obj_has_state(root, LV_STATE_EDITED);
    if (was == now) {
        return;
    }
    if (now) {
        rr::Open(s->edit, s->index);
        Draw(root);
    } else {
        const bool changed = rr::Keep(s->edit, s->index);
        Draw(root);
        if (changed) {
            lv_obj_send_event(root, LV_EVENT_VALUE_CHANGED, nullptr);
        }
    }
}

// A tap, which only a finger makes here: OK's click is the shared edit toggle's. The row it lands in says what it does.
void OnClicked(lv_event_t *e)
{
    lv_indev_t *indev = lv_indev_active();
    if (detail::FromKeys() || indev == nullptr || lv_indev_get_scroll_obj(indev) != nullptr) {
        return;
    }
    lv_obj_t *root = lv_event_get_target_obj(e);
    State *s = Of(root);
    lv_group_t *group = lv_obj_get_group(root);
    if (group == nullptr) {
        return;
    }
    lv_point_t point;
    lv_indev_get_point(indev, &point);
    lv_area_t area;
    lv_obj_get_coords(root, &area);
    switch (rr::TapOn(s->edit.open, rr::RowAt(point.y - area.y1, kNear, kRow))) {
    case rr::Tap::kOpen:
        lv_group_focus_obj(root);  // the press did not take the focus (see MakeRoller), so the tap does, and then opens
        lv_group_set_editing(group, true);
        break;
    case rr::Tap::kStepUp:
        StepBy(root, -1);
        break;
    case rr::Tap::kStepDown:
        StepBy(root, +1);
        break;
    case rr::Tap::kKeep:
        lv_group_set_editing(group, false);
        break;
    }
}

// One swipe, one step, on the lift: up moves the list up, so the value below comes to the middle. Only an open roller takes it.
void OnSwipe(lv_obj_t *root, int32_t dir)
{
    if (Of(root)->edit.open) {
        StepBy(root, dir > 0 ? +1 : -1);
    }
}

void OnDelete(lv_event_t *e)
{
    delete Of(lv_event_get_target_obj(e));
}

lv_obj_t *MakeCenteredLabel(lv_obj_t *parent, ui::Type role, int r, bool secondary)
{
    lv_obj_t *label = ui::NewLabel(parent, role, "", secondary);
    ui::FitLineBox(label, role);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(label, 0, RowTop(r) + (RowHeight(r) - ui::LineBox(role)) / 2);
    return label;
}

// The roller's width is its row's share, so every part that spans it follows when layout gives it one.
void OnSized(lv_event_t *e)
{
    lv_obj_t *root = lv_event_get_target_obj(e);
    State *s = Of(root);
    const int32_t width = lv_obj_get_width(root);
    lv_obj_set_width(s->band, width - 2 * kBandInset);
    for (lv_obj_t *row : s->rows) {
        lv_obj_set_width(row, width);
    }
    lv_obj_set_width(s->edge, width);
}
}  // namespace

// The roller has no deck figure: it is FolloUp's own, a stepped picker in the person's words. Built from the pure rules
// in internal/roller_rules.h: a white face, `rounded.lg`, 112 tall in rows of 32 (`xl`), 48 (`2xl`) and 32, the
// neighbours' `caption` and the value's `label` each centred in their row; its name `caption`, centred `step-gap` 12
// above. Its width is its row's share, so three in the content's 432, `spacing.sm` apart, are 139, 139 and 138 as LVGL
// rounds. A tap reaches 4 px beyond the face on all sides, half of the 8 px between two rollers each. There is no
// cancel and no footer bar of its own: the footer is the screen's while a roller is open.
// tests/host/roller_rules_test.cpp and roller_lvgl_test.cpp hold the rules and the widget on LVGL's real input — the
// rows' sizes, the name's place, the reach, the touch on each row and beyond.
Roller MakeRoller(lv_obj_t *parent, const RollerSpec &spec)
{
    Roller roller{};
    State *s = new State{};
    s->count = std::max(spec.count, 2);
    s->index = std::clamp(spec.selected, 0, s->count - 1);
    s->circular = spec.circular;
    s->first = spec.first;
    s->step = spec.step > 0 ? spec.step : 1;
    s->digits = spec.digits;
    s->label = spec.label;
    s->user = spec.user;

    // The frame: the name centred over the roller, `spacing.step-gap` apart. It takes its row's share (flex-grow), so a screen's
    // row of rollers fills its width, `spacing.sm` apart, and the roller is the frame's width.
    roller.frame = detail::Bare(parent);
    lv_obj_set_size(roller.frame, 1, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(roller.frame, 1);
    lv_obj_set_flex_flow(roller.frame, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(roller.frame, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(roller.frame, dt::kSpacingStepGap, 0);
    detail::LetRingOut(roller.frame);
    lv_obj_t *name = ui::NewLabel(roller.frame, ui::Type::kCaption, spec.name != nullptr ? spec.name : "", true);
    ui::FitLineBox(name, ui::Type::kCaption);
    lv_obj_set_width(name, LV_SIZE_CONTENT);

    // The roller: a white face, three rows (32, 48, 32), the outline drawn inside its size.
    roller.root = detail::Bare(roller.frame);
    lv_obj_set_size(roller.root, lv_pct(100), kTall);
    lv_obj_add_flag(roller.root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(roller.root, kTapReach);
    // LVGL's click focus ends an edit whenever its control is pressed, even the one already focused — a tap on a row of an open
    // roller would close it before the tap is read. So a press does not focus it: the tap does, once it is read (OnClicked).
    lv_obj_remove_flag(roller.root, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_remove_flag(roller.root, LV_OBJ_FLAG_SCROLL_WITH_ARROW);  // OnKey steps the value; LVGL's arrow scroll would also move the rows
    lv_obj_set_style_radius(roller.root, dt::kRoundedLg, 0);
    lv_obj_set_style_bg_opa(roller.root, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(roller.root, ui::Level(dt::kColorBackground), 0);
    detail::LetRingOut(roller.root);

    // The open band behind the middle row: `surface-chosen`, the chosen inversion — the value OK will keep.
    s->band = detail::Bare(roller.root);
    lv_obj_set_height(s->band, kRow);
    lv_obj_set_pos(s->band, kBandInset, kNear);
    lv_obj_set_style_radius(s->band, dt::kRoundedMd, 0);
    lv_obj_set_style_bg_opa(s->band, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(s->band, ui::Level(dt::kColorSurfaceChosen), 0);
    lv_obj_add_flag(s->band, LV_OBJ_FLAG_HIDDEN);

    for (int r = 0; r < rr::kRows; ++r) {
        const bool middle = r == rr::kMiddle;
        s->rows[r] = MakeCenteredLabel(roller.root, middle ? ui::Type::kLabel : ui::Type::kCaption, r, !middle);
    }

    // The edge: the outline over the face, in `spacing.stroke.hairline`, taking no touch.
    s->edge = detail::Bare(roller.root);
    lv_obj_set_floating(s->edge, true);
    lv_obj_set_height(s->edge, kTall);
    lv_obj_set_pos(s->edge, 0, 0);
    lv_obj_set_style_radius(s->edge, dt::kRoundedLg, 0);
    detail::Outline(s->edge, dt::kSpacingStrokeHairline);

    // Room to scroll: the swipe claims a drag only on an object that has somewhere to scroll to, and puts it back at once
    // (ClaimSwipe), so nothing moves; this transparent part is what the drag has to go to. It paints and takes nothing.
    lv_obj_t *room = detail::Bare(roller.root);
    lv_obj_set_size(room, 1, 2 * kTall);
    lv_obj_set_pos(room, 0, 0);

    lv_obj_set_user_data(roller.root, s);
    lv_obj_add_event_cb(roller.root, OnDelete, LV_EVENT_DELETE, nullptr);
    lv_obj_add_event_cb(roller.root, OnKey, LV_EVENT_KEY, nullptr);
    lv_obj_add_event_cb(roller.root, OnSized, LV_EVENT_SIZE_CHANGED, nullptr);
    lv_obj_add_event_cb(roller.root, OnClicked, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(roller.root, OnStateChanged, LV_EVENT_STATE_CHANGED, nullptr);
    detail::ToggleEditingOnKeyClick(roller.root);
    detail::ClaimSwipe(roller.root, OnSwipe);
    ui::RingOutside(roller.root);
    ui::RingEditing(roller.root);
    detail::JoinGroup(roller.root);
    Draw(roller.root);
    return roller;
}

Roller MakeNumberRoller(lv_obj_t *parent, const char *name, int first, int last, int step, int digits, bool circular, int value)
{
    const int by = step > 0 ? step : 1;
    const int count = std::max((last - first) / by + 1, 2);
    RollerSpec spec{};
    spec.name = name;
    spec.count = count;
    spec.selected = std::clamp((value - first + by / 2) / by, 0, count - 1);
    spec.circular = circular;
    spec.first = first;
    spec.step = by;
    spec.digits = digits;
    return MakeRoller(parent, spec);
}

int RollerSelected(const Roller &roller)
{
    return Of(roller.root)->index;
}

int RollerValue(const Roller &roller)
{
    const State *s = Of(roller.root);
    return s->first + s->index * s->step;
}

void SetRoller(const Roller &roller, int index)
{
    State *s = Of(roller.root);
    s->index = std::clamp(index, 0, s->count - 1);
    Draw(roller.root);
}

void SetRollerValue(const Roller &roller, int value)
{
    const State *s = Of(roller.root);
    SetRoller(roller, (value - s->first + s->step / 2) / s->step);
}

void SetRollerCount(const Roller &roller, int count)
{
    State *s = Of(roller.root);
    s->count = std::max(count, 2);
    s->index = std::min(s->index, s->count - 1);
    Draw(roller.root);
}

int RollerCount(const Roller &roller)
{
    return Of(roller.root)->count;
}

bool RollerOpen(const Roller &roller)
{
    return Of(roller.root)->edit.open;
}

}  // namespace widgets
