// A section view: a column of whole sections of different heights, taller than its view, that turns by section and
// never scrolls by pixel — the list view's turn, scroll indicator and swipe over content that mixes headings, rows, a
// block and buttons, which a list view's equal rows cannot hold. A position holds the sections that fit the view,
// whole, from its first section's top. UP and DOWN walk the sections' own controls and the view turns when the focus
// leaves it, at once; a swipe up or down turns one position (DESIGN → Components → The kit; DESIGN → Layout → Paging).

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
// its children, placed by hand. A control's ring is let out of it.
lv_obj_t *MakeSection(const SectionView &view);
// After the sections' contents and heights are set, and after every change of either: stands each position's sections,
// gives every control in them its turn (a control that takes the focus off the view turns it), and shows the position
// that holds the section the view showed first. Controls join the focus group before the first call.
void UpdateSectionView(const SectionView &view);
int SectionViewPosition(const SectionView &view);  // 0-based
int SectionViewPositions(const SectionView &view);
// The room UpdateSectionView adds under a band's last section so the last position is as tall as the view, or 0 when
// `band` is not a section view's `root`. For the screen audit.
int32_t SectionViewSpare(lv_obj_t *band);

}  // namespace widgets
