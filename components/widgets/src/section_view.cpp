#include "widgets/section_view.h"

#include <algorithm>
#include <vector>

#include "design_tokens.h"
#include "internal/base.h"
#include "lvgl_display.h"
#include "lvgl_private.h"  // lv_hit_test_info_t, which LV_EVENT_HIT_TEST hands its handler

namespace widgets {
namespace dt = design_tokens;

namespace {
constexpr int32_t kReach = dt::kSpacingSm;  // the ring's reach: spacing.focus-offset + spacing.stroke.focus
// What a swipe keeps of the screenful it leaves: a toggle row, so 532 px a swipe on Settings.
constexpr int32_t kRow = dt::kSpacingTarget;

struct State {
    ScrollIndicator indicator;
    int32_t view;                    // what the view holds, px
    std::vector<int32_t> offsets{0};  // where the view can stand, px down the band: items' tops, from 0 to the last
    int position = 0;                // the one it stands at, an index into `offsets`
    int32_t spare = 0;               // the room under the last section that lets the view stand at the last offset, px
    bool swiping = false;            // a swipe is handing the focus on: the view stays where the swipe put it
    bool held = false;               // HoldSectionView
};

State *Of(lv_obj_t *band)
{
    return static_cast<State *>(lv_obj_get_user_data(band));
}

int Positions(const State *s)
{
    return static_cast<int>(s->offsets.size());
}

int32_t At(const State *s)
{
    return s->offsets[static_cast<size_t>(s->position)];
}

// The last position at or above `y`, and the first at or below it.
int AtMost(const State *s, int32_t y)
{
    int position = 0;
    for (int i = 0; i < Positions(s); ++i) {
        if (s->offsets[static_cast<size_t>(i)] <= y) {
            position = i;
        }
    }
    return position;
}

int AtLeast(const State *s, int32_t y)
{
    for (int i = 0; i < Positions(s); ++i) {
        if (s->offsets[static_cast<size_t>(i)] >= y) {
            return i;
        }
    }
    return Positions(s) - 1;
}

// The item `obj` stands in — a section's own child: a heading, a row, a block, a button — or nullptr when `obj` is not of
// this view.
lv_obj_t *ItemOf(lv_obj_t *band, lv_obj_t *obj)
{
    for (lv_obj_t *o = obj; o != nullptr; o = lv_obj_get_parent(o)) {
        lv_obj_t *section = lv_obj_get_parent(o);
        if (section != nullptr && lv_obj_get_parent(section) == band) {
            return o;
        }
    }
    return nullptr;
}

// An item's edges down the band, whatever the band is scrolled to.
int32_t TopOf(lv_obj_t *item)
{
    return lv_obj_get_y(lv_obj_get_parent(item)) + lv_obj_get_y(item);
}

int32_t BottomOf(lv_obj_t *item)
{
    return TopOf(item) + lv_obj_get_height(item);
}

// Whether the view can start at `item`'s top. A label that stands straight in a section is words that belong to the item
// above it, and a rule is thinner than the ring's reach: neither is a step of its own.
bool IsStep(lv_obj_t *item)
{
    return !lv_obj_is_hidden(item) && lv_obj_get_height(item) >= kReach && !lv_obj_check_type(item, &lv_label_class);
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

// Whether the keys step to `stop`: LVGL passes over a disabled control and a hidden one.
bool Takes(lv_obj_t *band, lv_obj_t *stop)
{
    if (lv_obj_has_state(stop, LV_STATE_DISABLED)) {
        return false;
    }
    for (lv_obj_t *o = stop; o != nullptr && o != band; o = lv_obj_get_parent(o)) {
        if (lv_obj_is_hidden(o)) {
            return false;
        }
    }
    return true;
}

// Whether `item` stands whole in the view, with the ring's room round it.
bool Whole(const State *s, lv_obj_t *item)
{
    return TopOf(item) >= At(s) && BottomOf(item) <= At(s) + s->view;
}

// The view stands at `position` at once: the band scrolled there, the indicator's thumb on its place. What has gone off
// the top is not drawn: the ring's reach over the view would show its last pixels under what stands above.
void Show(lv_obj_t *band, int position)
{
    State *s = Of(band);
    s->position = std::clamp(position, 0, Positions(s) - 1);
    lv_obj_update_layout(band);
    lv_obj_scroll_to_y(band, At(s), LV_ANIM_OFF);
    for (uint32_t i = 0; i < lv_obj_get_child_count(band); ++i) {
        lv_obj_t *section = lv_obj_get_child(band, static_cast<int32_t>(i));
        for (uint32_t k = 0; k < lv_obj_get_child_count(section); ++k) {
            lv_obj_t *item = lv_obj_get_child(section, static_cast<int32_t>(k));
            const lv_opa_t opa = TopOf(item) < At(s) ? LV_OPA_TRANSP : LV_OPA_COVER;
            if (lv_obj_get_style_opa(item, LV_PART_MAIN) != opa) {
                lv_obj_set_style_opa(item, opa, 0);
            }
        }
    }
    UpdateScrollIndicator(s->indicator, s->position, Positions(s), s->view, s->view + s->offsets.back());
}

// The keys' focus moved to a control of the view: it is brought whole into view, and the stop on each side of it too, so
// the next step's control is seen before it is ringed; the first stop goes back to the top, where the headings above it
// stand, and the last to the end. The view moves only as far as that needs (FOCUS §6).
void OnStopFocused(lv_event_t *e)
{
    lv_obj_t *band = static_cast<lv_obj_t *>(lv_event_get_user_data(e));
    State *s = Of(band);
    if (s == nullptr) {
        return;  // the view is being deleted: LVGL frees its state before its controls, whose removal can move the focus
    }
    lv_indev_t *acting = lv_indev_active();
    if (s->held || s->swiping || (acting != nullptr && lv_indev_get_type(acting) == LV_INDEV_TYPE_POINTER)) {
        return;  // the view never moves under a finger: it moves for a key, and for a swipe by the swipe's own measure
    }
    lv_obj_t *target = lv_event_get_target_obj(e);
    lv_obj_t *item = ItemOf(band, target);
    if (item == nullptr) {
        return;
    }
    std::vector<lv_obj_t *> all;
    std::vector<lv_obj_t *> stops;
    Stops(band, all);
    for (lv_obj_t *stop : all) {
        if (stop == target || Takes(band, stop)) {
            stops.push_back(stop);
        }
    }
    const auto found = std::find(stops.begin(), stops.end(), target);
    if (found == stops.end()) {
        return;
    }
    const size_t i = static_cast<size_t>(found - stops.begin());
    int want = s->position;
    const auto at = [&] { return s->offsets[static_cast<size_t>(want)]; };
    const auto keep = [&](lv_obj_t *kept) {
        if (BottomOf(kept) > at() + s->view) {
            want = AtLeast(s, BottomOf(kept) - s->view);
        }
        if (TopOf(kept) < at()) {
            want = AtMost(s, TopOf(kept));
        }
    };
    if (i == 0) {
        want = 0;
    } else if (i + 1 == stops.size()) {
        want = Positions(s) - 1;
    } else {
        keep(ItemOf(band, stops[i + 1]));
        keep(ItemOf(band, stops[i - 1]));
    }
    keep(item);  // the ringed one outranks its neighbours
    if (want != s->position) {
        Show(band, want);
    }
}

// A swipe moves a screenful less one row, to an item's top, so one row of what was read stays in view; it stops at the
// ends. The focus stays where it is if it is still whole in view, and else goes to the first control that is, with no
// ring: the next key rings it (FOCUS §4).
void Turn(lv_obj_t *band, int32_t dir)
{
    State *s = Of(band);
    if (s->held) {
        return;
    }
    const int32_t travel = s->view - kRow;
    const int want = std::clamp(dir > 0 ? std::max(AtMost(s, At(s) + travel), s->position + 1)
                                        : std::min(AtLeast(s, At(s) - travel), s->position - 1),
                                0, Positions(s) - 1);
    if (want == s->position) {
        lvgl_display::PlayCue(lvgl_display::Cue::kAtEnd);  // no position is left, and nothing wraps under a finger
        return;
    }
    Show(band, want);
    std::vector<lv_obj_t *> stops;
    Stops(band, stops);
    lv_group_t *group = stops.empty() ? nullptr : lv_obj_get_group(stops.front());
    lv_obj_t *focused = group != nullptr ? lv_group_get_focused(group) : nullptr;
    lv_obj_t *item = focused != nullptr ? ItemOf(band, focused) : nullptr;
    if (item == nullptr || Whole(s, item)) {
        return;
    }
    for (lv_obj_t *stop : stops) {
        if (Takes(band, stop) && Whole(s, ItemOf(band, stop))) {
            s->swiping = true;
            lv_group_focus_obj(stop);
            s->swiping = false;
            return;
        }
    }
    // With no enabled control whole in view the focus stays where it was, with no ring, since the finger took it: the next
    // key rings the first control in view, as after any touch (router's RingFromNone).
}

// A finger does not find a control that the view cuts at its foot — what shows of it is under the touch target — nor one
// that has gone off the top: the touch falls to the band, which a swipe still turns.
void OnHitTest(lv_event_t *e)
{
    lv_obj_t *band = static_cast<lv_obj_t *>(lv_event_get_user_data(e));
    lv_obj_t *item = ItemOf(band, lv_event_get_current_target_obj(e));
    const State *s = Of(band);
    if (s != nullptr && item != nullptr &&
        (TopOf(item) < At(s) || BottomOf(item) > At(s) + s->view + kReach)) {  // the band draws the ring's reach past the view
        lv_event_get_hit_test_info(e)->res = false;
    }
}

// Every object under `obj` that a finger can press answers the hit test above.
void WatchTouches(lv_obj_t *band, lv_obj_t *obj)
{
    if (lv_obj_is_clickable(obj)) {
        lv_obj_set_adv_hittest(obj, true);
        lv_obj_remove_event_cb_with_user_data(obj, OnHitTest, band);
        lv_obj_add_event_cb(obj, OnHitTest, LV_EVENT_HIT_TEST, band);
    }
    const uint32_t n = lv_obj_get_child_count(obj);
    for (uint32_t i = 0; i < n; ++i) {
        WatchTouches(band, lv_obj_get_child(obj, static_cast<int32_t>(i)));
    }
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
    lv_obj_remove_flag(view.root, LV_OBJ_FLAG_SCROLL_WITH_ARROW);  // no key scrolls the band: the focus moves the view
    lv_obj_set_size(view.root, dt::kSpacingContent + 2 * kReach, height + 2 * kReach);
    lv_obj_set_pos(view.root, -kReach, -kReach);
    lv_obj_set_style_pad_all(view.root, kReach, 0);
    detail::ClaimSwipe(view.root, Turn);
    view.indicator = MakeScrollIndicator(view.frame, height);
    lv_obj_set_user_data(view.root, new State{view.indicator, height});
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
    const int32_t shown = At(s);
    const uint32_t n = lv_obj_get_child_count(band);
    int32_t used = 0;
    for (uint32_t i = 0; i < n; ++i) {
        lv_obj_t *section = lv_obj_get_child(band, static_cast<int32_t>(i));
        lv_obj_set_y(section, used);
        lv_obj_update_layout(section);
        used += lv_obj_get_height(section);
    }
    lv_obj_update_layout(band);
    std::vector<int32_t> tops;
    for (uint32_t i = 0; i < n; ++i) {
        lv_obj_t *section = lv_obj_get_child(band, static_cast<int32_t>(i));
        for (uint32_t k = 0; k < lv_obj_get_child_count(section); ++k) {
            lv_obj_t *item = lv_obj_get_child(section, static_cast<int32_t>(k));
            if (IsStep(item)) {
                tops.push_back(TopOf(item));
            }
            WatchTouches(band, item);
        }
    }
    std::sort(tops.begin(), tops.end());
    // The view stands at 0 and at each item's top after it, as far as the first that shows the end whole.
    s->offsets.assign(1, 0);
    for (const int32_t top : tops) {
        if (s->offsets.back() >= used - s->view) {
            break;
        }
        if (top > s->offsets.back()) {
            s->offsets.push_back(top);
        }
    }
    s->spare = std::max<int32_t>(0, s->view + s->offsets.back() - used);
    if (lv_obj_get_style_pad_bottom(band, LV_PART_MAIN) != kReach + s->spare) {
        lv_obj_set_style_pad_bottom(band, kReach + s->spare, 0);
    }
    std::vector<lv_obj_t *> stops;
    Stops(band, stops);
    for (lv_obj_t *stop : stops) {
        ui::ShowWhenFocused(stop, view.frame);  // the view moves, not a scroll by the control
        lv_obj_remove_event_cb_with_user_data(stop, OnStopFocused, band);
        lv_obj_add_event_cb(stop, OnStopFocused, LV_EVENT_FOCUSED, band);
    }
    Show(band, AtMost(s, shown));
}

void HoldSectionView(const SectionView &view, bool held)
{
    Of(view.root)->held = held;
}

void StandSectionViewClear(const SectionView &view, lv_obj_t *control, int32_t y)
{
    lv_obj_t *band = view.root;
    State *s = Of(band);
    lv_obj_t *item = ItemOf(band, control);
    if (item == nullptr) {
        return;
    }
    lv_obj_update_layout(band);
    lv_area_t at{};
    lv_obj_get_coords(control, &at);
    int position = s->position;
    while (position + 1 < Positions(s) && at.y2 + kReach >= y + s->offsets[static_cast<size_t>(position)] - At(s) &&
           s->offsets[static_cast<size_t>(position) + 1] <= TopOf(item)) {
        ++position;
    }
    if (position != s->position) {
        Show(band, position);
    }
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
