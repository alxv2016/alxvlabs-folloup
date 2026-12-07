// The empty block a view of words gives way to when it has nothing to show: a mark over one wrapped, centred line that says why, the stack centred in the view's own box. Summary's
// star over its cause and Details' star over "No transcript yet" or its cause are the two of it, so the two cannot drift (FOLLOUP_UI_PORT §9, §13). It is no control: no stop, no
// press. `widgets::MakeEmptyState` is the one-line empty state the lists use; this one wraps, for a line that runs to two or three.

#pragma once

#include <cstdint>

#include "lvgl.h"
#include "ui.h"
#include "widgets/glyph.h"

namespace folloup {

// A box `width` by `height` at (`x`, `y`) in `parent`, placed by hand, holding the mark `glyph` and its line in `role`, which wraps to the box's width less `md` either side and is
// centred. The mark is its first child and the line its second. Nothing is said yet: SetEmptyBlockWords.
lv_obj_t *MakeEmptyBlock(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height, widgets::Glyph glyph, ui::Type role);
// The line, and the stack — the mark, `step-gap`, the line — stood centred in the box again.
void SetEmptyBlockWords(lv_obj_t *block, const char *words);
// The block's line, for a control's linked reason to point at.
lv_obj_t *EmptyBlockWords(lv_obj_t *block);

}  // namespace folloup
