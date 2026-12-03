// The tag: a label in a black box — a recording's kind (To-do, Idea, Note) at the right of a follow-up's header line, and a day's name above
// its rows on the timeline. It says one thing and is no control: no stop, no press, no touch (DESIGN → Components → The kit, Tag).

#pragma once

#include <cstdint>

#include "lvgl.h"

namespace widgets {

// When the words' ink leaves an odd pixel over, it stands on the box's left (the follow-up row's and the day header's) or its right (the
// Sticky card's): the two approved drafts round the half pixel opposite ways.
enum class TagRound : uint8_t { kLeft, kRight };

// A box `spacing.xl` high and as wide as its words and `spacing.sm` either side (TagWidth), `rounded.sm`, `surface-chosen`, the words in
// `caption` and `text-on-fill`, centred in it by their ink. The caller places it.
lv_obj_t *MakeTag(lv_obj_t *parent, const char *text, TagRound round = TagRound::kLeft);
// New words in the same box: it is sized and the words centred again.
void SetTag(lv_obj_t *tag, const char *text, TagRound round = TagRound::kLeft);
// The width a tag with `text` has.
int32_t TagWidth(const char *text);

}  // namespace widgets
