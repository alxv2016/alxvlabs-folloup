#include "widgets/menu_list.h"

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/pressed.h"
#include "widgets/count_badge.h"
#include "widgets/list_row.h"

namespace widgets {
namespace dt = design_tokens;

namespace {

// The dotted rules, drawn after the column's own (empty) face and before its rows: `row-divider`, `stroke.hairline`
// high in the middle of each `step-gap`, 5 px from each row, so it lies in the 4 to 8 px band a focused row's ring
// covers. The ring is drawn with its row, after this, so its strokes stand solid over the rule and the 4 px inside it
// stay white (tests/host/home_lvgl_test.cpp, TestRingsOverDividers, on the host render).
void DrawDividers(lv_event_t *e)
{
    lv_obj_t *list = lv_event_get_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t box;
    lv_obj_get_coords(list, &box);
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_opa = LV_OPA_COVER;
    dsc.bg_color = ui::RuleColor(ui::RuleLook::kDither);
    const uint32_t n = lv_obj_get_child_count(list);
    lv_obj_t *above = nullptr;
    for (uint32_t i = 0; i < n; ++i) {
        lv_obj_t *row = lv_obj_get_child(list, static_cast<int32_t>(i));
        if (lv_obj_has_flag(row, LV_OBJ_FLAG_HIDDEN)) {
            continue;
        }
        if (above != nullptr) {
            lv_area_t a, b;
            lv_obj_get_coords(above, &a);
            lv_obj_get_coords(row, &b);
            const int32_t gap_top = a.y2 + 1;
            const int32_t gap = b.y1 - gap_top;
            const int32_t y = gap_top + (gap - dt::kSpacingStrokeHairline) / 2;
            lv_area_t rule = {box.x1 + dt::kSpacingXs, y, box.x2 - dt::kSpacingXs, y + dt::kSpacingStrokeHairline - 1};
            lv_draw_rect(layer, &dsc, &rule);
        }
        above = row;
    }
}

}  // namespace

lv_obj_t *MakeMenuList(lv_obj_t *parent)
{
    lv_obj_t *list = detail::Bare(parent);
    lv_obj_set_width(list, lv_pct(100));
    lv_obj_set_height(list, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, dt::kSpacingStepGap, 0);
    // The rows stand `spacing.xs` in from the column's sides, so each is 440 wide in the 448 and the glass changes less under a ring move
    // (DESIGN → Components → Menu list). The dividers keep the column's own box, `xs` in as before.
    lv_obj_set_style_pad_hor(list, dt::kSpacingXs, 0);
    ui::LetRingOut(list);
    lv_obj_add_event_cb(list, DrawDividers, LV_EVENT_DRAW_MAIN, nullptr);
    return list;
}

namespace {
void NoPress(lv_event_t *) {}

// A focused menu row is black with white words, the earlier firmware's selected row, and its badge turns to a white face with black digits
// (DESIGN → Exceptions → The menu row's focus fill). It follows the ring: the keys' state, so a touch drops both. LVGL
// carries no state to a child, so the row mirrors its own onto the badge and the badge's label (SetCountBadgeFocused).
// TestFocusedRowFill in tests/host/home_lvgl_test.cpp counts, for rows 0, 2 and 4 of P1 and N, that the row clear of
// its words and badge is black focused and white at rest, its words white, the ring 4 px out with white between it and
// the fill, and that a touch's LV_STATE_FOCUSED draws no fill (on the host render).
void MirrorFocus(lv_event_t *e)
{
    lv_obj_t *row = lv_event_get_target_obj(e);
    // The badge inverts with the row's black, focused or pressed (DESIGN → Components → States → Pressed).
    SetCountBadgeFocused(lv_obj_get_child(row, 1), lv_obj_has_state(row, LV_STATE_FOCUS_KEY) || lv_obj_has_state(row, LV_STATE_PRESSED));
}
}  // namespace

lv_obj_t *AddMenuRow(lv_obj_t *list, const char *title, lv_event_cb_t on_click, void *user)
{
    // A stop with no destination yet still takes the focus and answers a press with its tick: a handler that does nothing.
    lv_obj_t *row = MakeListRow(list, title, nullptr, on_click != nullptr ? on_click : NoPress, user);
    lv_obj_set_size(row, lv_pct(100), dt::kSpacingListRowCompact);
    // The column's `xs` takes 4 px a side off the row, so its padding gives 4 back, `step-gap` for `md`: the words
    // stay `md` in from the column (`xs` + `step-gap`) and the badge ends where it did. On Home, the column at x 16,
    // the words start at x 32 and the badge ends at x 447.
    lv_obj_set_style_pad_hor(row, dt::kSpacingStepGap, 0);
    // The row is 60 px high, under the 64 px hit-area floor: a tap reaches the rest, 2 px a side, and the visual stays 60 (the rows'
    // gap is `spacing.step-gap`, 12, so no two rows' reach meets; DESIGN → Components → Hit areas).
    lv_obj_set_ext_click_area(row, (dt::kSpacingTarget - dt::kSpacingListRowCompact) / 2);
    lv_obj_t *label = lv_obj_get_child(row, 0);
    lv_obj_set_style_text_font(label, ui::Font(ui::Type::kHeadline), 0);
    lv_obj_set_width(label, LV_SIZE_CONTENT);
    ui::FitLineBox(label, ui::Type::kHeadline);
    ui::SeatWord(label, ui::LineBox(ui::Type::kHeadline));  // the word's ink centre is the badge's again, as before "p" and "q" went deeper
    lv_obj_t *badge = MakeCountBadge(row, -1);
    lv_obj_set_floating(badge, true);
    lv_obj_align(badge, LV_ALIGN_RIGHT_MID, 0, 0);
    // The focused row: `surface-chosen` black under `text-on-fill` white, `rounded.lg` as the row is, the ring kept. Only a menu row: a menu
    // row has no chosen state, so the inversion cannot be read as one, which it would be on any other row.
    lv_obj_set_style_bg_color(row, ui::Level(dt::kColorSurfaceChosen), LV_STATE_FOCUS_KEY);
    lv_obj_set_style_text_color(row, ui::Level(dt::kColorTextOnFill), LV_STATE_FOCUS_KEY);
    lv_obj_add_event_cb(row, MirrorFocus, LV_EVENT_STATE_CHANGED, nullptr);
    // The pressed row is the focused row's black without the ring, for every finger on a row, a row with no screen yet included: the person asked
    // for menu items to show a tap, and the row's press ticks and then lifts to rest (DESIGN → Components → States → Pressed).
    detail::StylePressed(row, detail::PressLook::kFill, false);
    return row;
}

void SetMenuRowCount(lv_obj_t *row, int count)
{
    SetCountBadge(lv_obj_get_child(row, 1), count);
}

}  // namespace widgets
