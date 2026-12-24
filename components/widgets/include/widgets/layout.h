// The page's own pieces, one source for every screen, the host's test screens and the kit page: the plain container, the stack with its side margin and
// gaps, the page title at its spot, the card surface, the empty block. A screen built them by hand, each its own copy; they stand here with every value
// each screen drew, as named variants, so a screen that changes a margin changes it here (DESIGN → Layout; DESIGN → Exceptions → The port's side margin).

#pragma once

#include <cstdint>

#include "design_tokens.h"
#include "lvgl.h"
#include "ui.h"
#include "widgets/glyph.h"

namespace widgets {

// A container with no style, no scrolling and no touch: the page's building block. The kit's own `detail::Bare`, public.
lv_obj_t *MakePlain(lv_obj_t *parent);
// A plain container placed by hand at (`x`, `y`), `w` by `h`, out of the layout; `rings_out` lets its children's focus rings out (ui::LetRingOut).
lv_obj_t *MakePlaced(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, bool rings_out = true);

// The side margin of a page's column, by name: `kPort`, `spacing.port`, is the earlier firmware's own (Home, Follow-ups, Summary, Vibe check, Details, the Sticky
// card; DESIGN → Exceptions → The port's side margin); `kEdge`, `spacing.edge`, is the rest's (Settings, Wi-Fi, Time, Welcome, the kit page).
enum class SideMargin : int32_t { kNone = 0, kPort = design_tokens::kSpacingPort, kEdge = design_tokens::kSpacingEdge };

// The glass, as the pages are measured from it (STICKY_HARDWARE_SPECS: 480 × 800 portrait), and what stands from it: a column's x and width by its side
// margin (448 at `kPort`, 432 at `kEdge`, which is `spacing.content`), and the footer's tiles, which a button anchored over them stands `xl` above — Wi-Fi's Scan and
// Connect, Network details' Back and Forget, Time's Save. A screen takes each from here, never a copy of its own. The glass's size is board_config's
// kScreenWidth and kScreenHeight, which the kit cannot include; layout_lvgl_test asserts the two agree.
inline constexpr int32_t kGlassW = 480;
inline constexpr int32_t kGlassH = 800;
constexpr int32_t ColumnX(SideMargin side) { return static_cast<int32_t>(side); }
constexpr int32_t ColumnW(SideMargin side) { return kGlassW - 2 * static_cast<int32_t>(side); }
constexpr int32_t FooterTilesTop(int32_t glass_h = kGlassH)
{
    return glass_h - design_tokens::kSpacingFooter + (design_tokens::kSpacingFooter - design_tokens::kSpacingTarget) / 2;
}
constexpr int32_t AnchoredButtonY(int32_t glass_h = kGlassH)
{
    return FooterTilesTop(glass_h) - design_tokens::kSpacingXl - design_tokens::kSpacingTarget;
}

struct StackSpec {
    bool row = false;                     // children side by side, else one under the other
    bool wrap = false;                    // a row that goes on to a next line when it runs out of width, the same gap between its lines
    SideMargin side = SideMargin::kNone;  // padding left and right
    int32_t top = 0, bottom = 0;          // padding above and below
    int32_t gap = 0;                      // between children: `pad_row` of a column, `pad_column` of a row (and `pad_row` of a wrapping row)
    bool fill = false;                    // the parent's whole width, taking the room left in its column
    bool rings_out = false;               // lets the children's rings out
};
// A flex stack as `spec` says, no style but its padding and gap.
lv_obj_t *MakeStack(lv_obj_t *parent, const StackSpec &spec);

// Room a child keeps above or below itself on top of the stack's gap: a name that stands nearer what it names than what is over it, a group set off from the group
// before it (DESIGN → Layout → Spacing). `px` is a spacing token, or the difference of two.
void SpaceAbove(lv_obj_t *obj, int32_t px);
void SpaceBelow(lv_obj_t *obj, int32_t px);

// The kit page's specimen frame: a column across its parent, `sm` round its sample and `xs` between its lines, `rounded.lg` and no fill, so its corners shape the ring it
// takes on focus. Not a screen's piece: the page's own way to name and ring a widget (DESIGN → Components → The kit).
lv_obj_t *MakeSpecimenFrame(lv_obj_t *parent);

// Where a screen's title stands: in `headline`, the first line of its content, out of the layout (DESIGN → Layout → Regions). The three spots the approved
// screens use.
enum class TitleSpot {
    kPort,      // x `port`, `md` under the status bar: Follow-ups, Summary, Vibe check, Details
    kColumn,    // x `edge`, `lg` under the status bar: Wi-Fi, Network details, Time
    kSettings,  // x `edge`, `md` under the status bar: Settings
};
constexpr int32_t TitleX(TitleSpot spot) { return spot == TitleSpot::kPort ? design_tokens::kSpacingPort : design_tokens::kSpacingEdge; }
constexpr int32_t TitleY(TitleSpot spot)
{
    return design_tokens::kSpacingStatusBar + (spot == TitleSpot::kColumn ? design_tokens::kSpacingLg : design_tokens::kSpacingMd);
}
lv_obj_t *MakePageTitle(lv_obj_t *screen, const char *words, TitleSpot spot);

// A white surface, `rounded.2xl`, its edge the light dither at 2 px, `w` by `h` at (`x`, `y`) in `parent`: the Sticky's card and Vibe check's
// (DESIGN → Exceptions → The Sticky's card). `inner` is placed from the card's own corner, which the border puts `hairline` outside the content's.
struct CardSurface {
    lv_obj_t *card;
    lv_obj_t *inner;
};
CardSurface MakeCardSurface(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h);

// The empty block a view of words gives way to when it has nothing to show: a mark over one wrapped, centred line that says why, the stack centred in the
// view's own box. It is no control. The line is its second child, the mark its first.
lv_obj_t *MakeEmptyBlock(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height, Glyph glyph, ui::Type role);
void SetEmptyBlockWords(lv_obj_t *block, const char *words);
lv_obj_t *EmptyBlockWords(lv_obj_t *block);

}  // namespace widgets
