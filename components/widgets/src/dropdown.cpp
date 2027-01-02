#include "widgets/dropdown.h"

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/marks.h"
#include "widgets/select_sheet.h"
#include "widgets/value_row.h"

namespace widgets {
namespace dt = design_tokens;

namespace {
void OpenSheet(Dropdown *dropdown, void *)
{
    OpenSelectSheet(dropdown);
}

void OnClicked(lv_event_t *e)
{
    Dropdown *dropdown = static_cast<Dropdown *>(lv_event_get_user_data(e));
    if (dropdown->opener != nullptr && !lv_obj_has_state(dropdown->field, LV_STATE_DISABLED)) {
        dropdown->opener(dropdown, dropdown->user);
    }
}

void OnDelete(lv_event_t *e)
{
    delete static_cast<Dropdown *>(lv_event_get_user_data(e));
}
}  // namespace

Dropdown *MakeDropdown(lv_obj_t *parent, const char *name, const char *const *options, int count, int selected, DropdownName where)
{
    // A `selected` outside the options (-1, or past the end) starts on the first, as SetDropdownSelected refuses it; no options, none.
    selected = (selected >= 0 && selected < count) ? selected : (count > 0 ? 0 : -1);
    Dropdown *dropdown = new Dropdown{};
    dropdown->name = name;
    dropdown->opener = OpenSheet;  // the select sheet, until a caller swaps in its own
    dropdown->options = options;
    dropdown->count = count;
    dropdown->selected = selected;
    dropdown->frame = detail::Bare(parent);
    lv_obj_set_size(dropdown->frame, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(dropdown->frame, LV_FLEX_FLOW_COLUMN);
    const bool above = where == DropdownName::kAbove;
    // The name stands `spacing.pair-sm` over the field when it is above; the reason stands a page gap under the field, as any block.
    lv_obj_set_style_pad_row(dropdown->frame, above ? dt::kSpacingPairSm : dt::kSpacingMd, 0);
    detail::LetRingOut(dropdown->frame);
    if (above) {
        lv_obj_t *label = ui::NewLabel(dropdown->frame, ui::Type::kCaption, name, false);  // `text-primary`
        ui::FitLineBox(label, ui::Type::kCaption);
        lv_obj_set_width(label, LV_SIZE_CONTENT);
    }
    const ValueRow row = MakeValueRow(dropdown->frame, name, selected >= 0 ? options[selected] : "");
    dropdown->field = row.root;
    dropdown->value = row.value;
    // The text input's frame at rest and focused: a `stroke.default` outline (the edge the row already reserves, drawn) at
    // `rounded.xl`; disabled, the row's light dither has no edge (DitherWhenDisabled).
    detail::Outline(row.root, dt::kSpacingStrokeDefault);
    lv_obj_set_style_radius(row.root, dt::kRoundedXl, 0);
    if (where != DropdownName::kBeside) {
        // The name above, or the page's heading, says what the field is, so the row's own name goes and the value has the row, left, in the
        // name's ink.
        lv_obj_set_hidden(row.label, true);
        lv_obj_set_style_text_align(row.value, LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_set_style_text_color(row.value, ui::Level(dt::kColorTextPrimary), 0);
    }
    // The chevron stands after the value, `spacing.md` on (the row's column gap); it takes the row's disabled state with the
    // words, which the row passes down.
    detail::NewMark(row.root, &widgets_mark_glyph_chevron, dt::kColorTextPrimary, dt::kColorTextPrimary);
    dropdown->reason = detail::Words(dropdown->frame, ui::Type::kCaption, "", true);
    lv_obj_add_flag(dropdown->reason, LV_OBJ_FLAG_HIDDEN);
    if (above) {
        lv_obj_set_style_margin_top(dropdown->reason, dt::kSpacingMd - dt::kSpacingPairSm, 0);  // still a page gap under the field
    }
    lv_obj_add_event_cb(row.root, OnClicked, LV_EVENT_CLICKED, dropdown);
    lv_obj_add_event_cb(row.root, OnDelete, LV_EVENT_DELETE, dropdown);
    return dropdown;
}

int DropdownSelected(const Dropdown *dropdown)
{
    return dropdown->selected;
}

void SetDropdownSelected(Dropdown *dropdown, int index)
{
    if (index < 0 || index >= dropdown->count) {
        return;
    }
    dropdown->selected = index;
    lv_label_set_text(dropdown->value, dropdown->options[index]);
}

void ChooseDropdown(Dropdown *dropdown, int index)
{
    if (index < 0 || index >= dropdown->count) {
        return;
    }
    // The field, kept: a handler that deletes it frees `dropdown` too (OnDelete), and the send then says so.
    lv_obj_t *field = dropdown->field;
    if (index != dropdown->selected) {
        SetDropdownSelected(dropdown, index);
        if (lv_obj_send_event(field, LV_EVENT_VALUE_CHANGED, nullptr) == LV_RESULT_INVALID) {
            return;
        }
    }
    lv_obj_send_event(field, LV_EVENT_READY, nullptr);  // every row the person chose, the checked one too
}

void SetDropdownEnabled(Dropdown *dropdown, bool enabled, const char *reason)
{
    lv_obj_set_state(dropdown->field, LV_STATE_DISABLED, !enabled);
    if (!enabled && reason != nullptr) {
        lv_label_set_text(dropdown->reason, reason);
        lv_obj_remove_flag(dropdown->reason, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dropdown->reason, LV_OBJ_FLAG_HIDDEN);
    }
}

void SetDropdownOpener(Dropdown *dropdown, DropdownOpener open, void *user)
{
    dropdown->opener = open;
    dropdown->user = user;
}

}  // namespace widgets
