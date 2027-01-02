// A dropdown: a setting's name left, the chosen option right in `text-secondary`, and a select chevron beside the
// value — BYTE-90's dropdown ported as a value row (DESIGN → Components → The kit) in the text input's frame: a
// `spacing.stroke.default` outline at `rounded.xl`, at rest as well as focused, the ring outside it. Its other form is
// the name above it (`DropdownName::kAbove`): the name in `caption` `spacing.pair-sm` over the field, which then holds
// the value alone, left, in `text-primary`, for a value as long as a time zone's, as Time draws it. Its third draws no
// name (`DropdownName::kNone`): the field alone, its value left, under a section heading that names it, as Settings'
// Language; the name still titles the list. The field is the closed control and owns its options; the list a press opens
// is the select sheet (select_sheet.h), a bottom sheet over the lower part of the page, which the field opens through its
// opener and which reports a choice with ChooseDropdown.

#pragma once

#include <cstdint>
#include <string>

#include "lvgl.h"

namespace widgets {

struct Dropdown;

// Where the dropdown's name stands: kBeside is the value row's own name at the field's left; kAbove is a `caption` over the field, and the
// field's row then holds only the value and the chevron; kNone draws it nowhere on the page, the field as kAbove's.
enum class DropdownName : uint8_t { kBeside, kAbove, kNone };

// What the field does on OK or a tap: the sheet opens here. It runs under the lock, from the input handler.
using DropdownOpener = void (*)(Dropdown *dropdown, void *user);

struct Dropdown {
    lv_obj_t *frame;   // the object the page places: the name above it when kAbove, the field, and the reason under it while it is disabled
    lv_obj_t *field;   // a value row `spacing.target` high, the focus stop; sends LV_EVENT_VALUE_CHANGED once per committed change, LV_EVENT_READY per row chosen
    lv_obj_t *value;   // the chosen option's words
    lv_obj_t *reason;  // a `caption` under the field while it is disabled, hidden otherwise
    std::string name;  // the field's name: the sheet's title
    const char *const *options;
    int count;
    int selected;
    DropdownOpener opener;
    void *user;
};

// The field takes the caller's `options` — `count` strings that outlive it, as long as a sheet row's two lines hold (about 60
// characters; a longer one grows the row) — and starts on `selected` (the first when that is outside the options). OK
// or a tap opens the select sheet; SetDropdownOpener swaps in something else. Hand the struct back to the functions below
// by pointer: it lives as long as the field.
// The chevron is 18 x 34 at one bit, `spacing.md` after the value, in the value's ink (`text-disabled` when disabled).
// The field's 3 px edge (`stroke.default`, `rounded.xl`) is drawn at rest and focused, and not while it is disabled.
// With kAbove the name is `caption`, `pair-sm` 8 over the field, the row's own name hidden and its value in
// `text-primary`. The sheet is the field's opener: MakeDropdown installs OpenSelectSheet, and SetDropdownOpener swaps
// in another.
Dropdown *MakeDropdown(lv_obj_t *parent, const char *name, const char *const *options, int count, int selected = 0,
                       DropdownName where = DropdownName::kBeside);
int DropdownSelected(const Dropdown *dropdown);
// Shows option `index` with no event: the value changed under the field, not by the person.
void SetDropdownSelected(Dropdown *dropdown, int index);
// A choice committed: shows option `index` and sends LV_EVENT_VALUE_CHANGED when it is not the one already chosen, then
// LV_EVENT_READY for any row chosen, the checked one too, so a page can tell the person picked it. The sheet's OK calls this;
// Cancel calls nothing.
void ChooseDropdown(Dropdown *dropdown, int index);
// Disabled is the one disabled look — the light dither, no edge, its words and chevron `text-disabled` — never reached by the
// buttons, with the reason in words under it; enabled again hides the reason.
void SetDropdownEnabled(Dropdown *dropdown, bool enabled, const char *reason = nullptr);
// What OK or a tap does on the enabled field: `open` runs instead of the select sheet; nullptr does nothing.
void SetDropdownOpener(Dropdown *dropdown, DropdownOpener open, void *user);

}  // namespace widgets
