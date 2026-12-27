#include "widgets/section_view.h"

#include <algorithm>
#include <vector>

#include "design_tokens.h"
#include "internal/base.h"
#include "lvgl_display.h"

namespace widgets {
namespace dt = design_tokens;

namespace {
constexpr int32_t kReach = dt::kSpacingSm;  // the ring's reach: spacing.focus-offset + spacing.stroke.focus

struct State {
    ScrollIndicator indicator;
    int32_t view;                    // what a position holds, px
    std::vector<int> first_section;  // each position's first section, by index
    int position = 0;
    int32_t spare = 0;  // the room under the last section that makes the last position as tall as the view, px
};

State *Of(lv_obj_t *band)
{
    return static_cast<State *>(lv_obj_get_user_data(band));
}

int Positions(const State *s)
{
    return static_cast<int>(std::max<size_t>(1, s->first_section.size()));
}

// From one position's top to the next one's: the view and the ring's reach over and under it, so nothing of a neighbour
// shows inside the band.
int32_t Pitch(const State *s)
{
    return s->view + 2 * kReach;
}

int PositionOfSection(const State *s, int index)
{
    int position = 0;
    for (size_t p = 0; p < s->first_section.size(); ++p) {
        if (s->first_section[p] <= index) {
            position = static_cast<int>(p);
        }
    }
    return position;
}

// The index of the section `obj` stands in, or -1 when it is not of this view.
int SectionOf(lv_obj_t *band, lv_obj_t *obj)
{
    for (lv_obj_t *o = obj; o != nullptr; o = lv_obj_get_parent(o)) {
        if (lv_obj_get_parent(o) == band) {
            return static_cast<int>(lv_obj_get_index(o));
        }
    }
    return -1;
}

// The controls under `obj` that are in a focus group, in the order they were made.
void Stops(lv_obj_t *obj, std::vector<lv_obj_t *> &out)
{
    if (lv_obj_get_group(obj) != nullptr) {
        out.push_back(obj);
    }
    const uint32_t n = lv_obj_get_child_count(obj);
    for (uint32_t i = 0; i < n; ++i) {
        Stops(lv_obj_get_child(obj, static_cast<int32_t>(i)), out);
    }
}

// The position lands at once: the band scrolled to it, the indicator's thumb on its place.
void Show(lv_obj_t *band, int position)
{
    State *s = Of(band);
    const int positions = Positions(s);
    s->position = std::clamp(position, 0, positions - 1);
    lv_obj_update_layout(band);
    lv_obj_scroll_to_y(band, s->position * Pitch(s), LV_ANIM_OFF);
    UpdateScrollIndicator(s->indicator, s->position, positions, s->view, positions * s->view);
}

// A control that takes the focus off the view turns it to the control's section (FOCUS §6).
void OnStopFocused(lv_event_t *e)
{
    lv_obj_t *band = static_cast<lv_obj_t *>(lv_event_get_user_data(e));
    if (Of(band) == nullptr) {
        return;  // the view is being deleted: LVGL frees its state before its controls, whose removal can move the focus
    }
    const int index = SectionOf(band, lv_event_get_target_obj(e));
    if (index >= 0 && PositionOfSection(Of(band), index) != Of(band)->position) {
        Show(band, PositionOfSection(Of(band), index));
    }
}

// A swipe turns one position. The focus, if it was in the view, goes to the new position's first control that takes it,
// with no ring: the next key rings what is in view (FOCUS §4).
void Turn(lv_obj_t *band, int32_t dir)
{
    State *s = Of(band);
    const int position = std::clamp(s->position + static_cast<int>(dir), 0, Positions(s) - 1);
    if (position == s->position) {
        lvgl_display::PlayCue(lvgl_display::Cue::kAtEnd);  // no position is left, and nothing wraps under a finger
        return;
    }
    std::vector<lv_obj_t *> stops;
    Stops(band, stops);
    lv_group_t *group = stops.empty() ? nullptr : lv_obj_get_group(stops.front());
    lv_obj_t *focused = group != nullptr ? lv_group_get_focused(group) : nullptr;
    const bool keep = focused != nullptr && SectionOf(band, focused) >= 0;
    Show(band, position);
    if (!keep) {
        return;
    }
    for (lv_obj_t *stop : stops) {
        if (PositionOfSection(s, SectionOf(band, stop)) == position && !lv_obj_has_state(stop, LV_STATE_DISABLED)) {
            lv_group_focus_obj(stop);
            return;
        }
    }
    // A position with no enabled control keeps the focus where it was, out of view and with no ring, since the finger took
    // it: the next key rings the first control in view, as after any touch (router's RingFromNone).
}

void OnDelete(lv_event_t *e)
{
    lv_obj_t *band = lv_event_get_target_obj(e);
    delete Of(band);
    lv_obj_set_user_data(band, nullptr);
}
}  // namespace

SectionView MakeSectionView(lv_obj_t *parent, int32_t height)
{
    SectionView view{};
    view.frame = detail::Bare(parent);
    lv_obj_set_size(view.frame, lv_pct(100), height);
    detail::LetRingOut(view.frame);
    view.root = lv_obj_create(view.frame);
    lv_obj_remove_style_all(view.root);
    lv_obj_remove_flag(view.root, LV_OBJ_FLAG_SCROLL_WITH_ARROW);  // no key scrolls the band: the focus turns the view
    lv_obj_set_size(view.root, dt::kSpacingContent + 2 * kReach, height + 2 * kReach);
    lv_obj_set_pos(view.root, -kReach, -kReach);
    lv_obj_set_style_pad_all(view.root, kReach, 0);
    detail::ClaimSwipe(view.root, Turn);
    view.indicator = MakeScrollIndicator(view.frame, height);
    lv_obj_set_user_data(view.root, new State{view.indicator, height, {}});
    lv_obj_add_event_cb(view.root, OnDelete, LV_EVENT_DELETE, nullptr);
    return view;
}

lv_obj_t *MakeSection(const SectionView &view)
{
    lv_obj_t *section = detail::Bare(view.root);
    lv_obj_set_width(section, lv_pct(100));
    detail::LetRingOut(section);
    return section;
}

void UpdateSectionView(const SectionView &view)
{
    lv_obj_t *band = view.root;
    State *s = Of(band);
    lv_obj_update_layout(band);
    const int shown = s->first_section.empty() ? 0 : s->first_section[static_cast<size_t>(s->position)];
    s->first_section.clear();
    const int32_t n = static_cast<int32_t>(lv_obj_get_child_count(band));
    int32_t used = 0;
    for (int32_t i = 0; i < n; ++i) {
        lv_obj_t *section = lv_obj_get_child(band, i);
        const int32_t height = lv_obj_get_height(section);
        if (s->first_section.empty() || used + height > s->view) {
            s->first_section.push_back(static_cast<int>(i));
            used = 0;
        }
        lv_obj_set_y(section, static_cast<int32_t>(s->first_section.size() - 1) * Pitch(s) + used);
        used += height;
    }
    s->spare = std::max<int32_t>(0, s->view - used);
    if (lv_obj_get_style_pad_bottom(band, LV_PART_MAIN) != kReach + s->spare) {
        lv_obj_set_style_pad_bottom(band, kReach + s->spare, 0);
    }
    std::vector<lv_obj_t *> stops;
    Stops(band, stops);
    for (lv_obj_t *stop : stops) {
        ui::ShowWhenFocused(stop, view.frame);  // the view turns, not a scroll by the control
        lv_obj_remove_event_cb_with_user_data(stop, OnStopFocused, band);
        lv_obj_add_event_cb(stop, OnStopFocused, LV_EVENT_FOCUSED, band);
    }
    Show(band, PositionOfSection(s, shown));
}

int SectionViewPosition(const SectionView &view)
{
    return Of(view.root)->position;
}

int SectionViewPositions(const SectionView &view)
{
    return Positions(Of(view.root));
}

int32_t SectionViewSpare(lv_obj_t *band)
{
    for (uint32_t i = 0; i < lv_obj_get_event_count(band); ++i) {
        if (lv_event_dsc_get_cb(lv_obj_get_event_dsc(band, i)) == OnDelete) {
            return Of(band)->spare;
        }
    }
    return 0;
}

}  // namespace widgets
