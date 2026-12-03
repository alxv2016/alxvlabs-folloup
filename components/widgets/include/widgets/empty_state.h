// The empty state: one mark and one line of words, centred in the room a list or a card leaves — what is empty, said as what is true, and
// never how to fill it (DESIGN → Accessibility: no instruction on any screen but Welcome). It is no control: no stop, no press (DESIGN →
// Components → The kit).

#pragma once

#include <cstdint>

#include "lvgl.h"
#include "widgets/glyph.h"

namespace widgets {

// A box `width` by `height` the caller places, the glyph at the top of a stack and `words` in `caption` under it, `spacing.step-gap` apart;
// the stack stands centred in the box, the glyph and the words each centred across it. The glyph is solid in `text-primary`; the follow-up
// pages' pin is `Glyph::kPinEmpty`, cut at a 64 px art box (DESIGN → Exceptions → The empty-state pin).
lv_obj_t *MakeEmptyState(lv_obj_t *parent, int32_t width, int32_t height, Glyph glyph, const char *words);
// New words under the same glyph, centred again.
void SetEmptyStateWords(lv_obj_t *state, const char *words);

}  // namespace widgets
