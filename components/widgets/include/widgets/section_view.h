// A section view: a column of sections taller than its view, that moves by items and never scrolls by pixel — the list
// view's scroll indicator and swipe over content that mixes headings, rows, a block and buttons, which a list view's equal
// rows cannot hold. An item is a section's own child; the view stands at 0 or at an item's top, as far as the first that
// shows the end whole. UP and DOWN walk the sections' own controls and the view moves as far as it needs to keep the
// ringed control whole, with the stop on each side of it; a swipe moves a screenful less one row. What has gone off the
// top is not drawn, and a control cut at the foot takes no touch (DESIGN → Components → The kit; DESIGN → Layout → Paging).

#pragma once

#include <cstdint>

#include "lvgl.h"
#include "widgets/scroll_indicator.h"

namespace widgets {

struct SectionView {
    lv_obj_t *frame;  // the object the screen places: the content column wide, the view tall
    lv_obj_t *root;   // the band the sections stand in; add them with MakeSection
    ScrollIndicator indicator;
};

// A view `height` tall across `parent`, which is the content column: `frame` takes its width and its x is the screen's
// to set. The band is `spacing.sm` wider and taller all round, the focus ring's reach. The scroll indicator stands in
// the lane, centred on the view, and shows while there is more than one position.
SectionView MakeSectionView(lv_obj_t *parent, int32_t height);
// The next section, after those already there: a bare full-width holder, its height the caller's to set, its controls
// its children, placed by hand. A control's ring is let out of it. Its children are the view's items: each one's top is a
// step, but a label's, which is words under the item above, and a rule's.
lv_obj_t *MakeSection(const SectionView &view);
// After the sections' contents and heights are set, and after every change of either: stands the sections one under the
// other, finds the positions, gives every control in them its turn (a key's focus on a control moves the view to it), and
// shows the last position at or above where the view stood. Controls join the focus group before the first call.
void UpdateSectionView(const SectionView &view);
// While `held` the view stays where it is: a swipe turns nothing and sounds nothing, and a control's focus moves it
// nowhere. For a wait that lets one control of the view be pressed, as Scan files' does its Stop.
void HoldSectionView(const SectionView &view, bool held);
// Moves the view on, never back, to the first place that stands `control` and its ring's reach clear above the glass's
// row `y`, as the top of a card that covers the page's foot, with the control's item still whole; nothing when it
// already does. Where no place does, the last that keeps the item whole.
void StandSectionViewClear(const SectionView &view, lv_obj_t *control, int32_t y);
int SectionViewPosition(const SectionView &view);  // 0-based: which of the places the view can stand at it stands at
int SectionViewPositions(const SectionView &view);
// The room UpdateSectionView adds under a band's last section so the view can stand at its last position, or 0 when
// `band` is not a section view's `root`. For the screen audit.
int32_t SectionViewSpare(lv_obj_t *band);

}  // namespace widgets
