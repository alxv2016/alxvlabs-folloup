// Host test of the kit's layout pieces (components/widgets/include/widgets/layout.h, components/ui NewRule) on LVGL's real objects and fonts with no board: the plain
// container and the placed one (their flags, their place, their rings' reach), the stack (its side margin, top and bottom padding, gap, flow, fill and ring reach, and where
// it puts its children), the page title at each of its three spots, the rule in each of its three looks (colour, height, width, never pressed), the card surface (its size,
// radius, edge and the inner box at the card's own corner), the column's x and width and the footer's anchored Y, and the empty block. Each check is one the piece's own code
// would fail if the thing it checks were broken: a value changed, a flag left off, a step dropped (DESIGN → Layout; DESIGN → Components → The kit).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp
// Build and run: bash tests/host/run.sh layout_lvgl

#include <cstdint>
#include <cstdio>
#include <string>

#include "board_config.h"
#include "design_tokens.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/layout.h"
#include "widgets/widgets.h"
#include "src/core/lv_obj_draw_private.h"  // lv_obj_get_ext_draw_size: how far an object lets its children draw

// The kit measures its pages from the glass; the board's own size is the one source (STICKY_HARDWARE_SPECS §2), so a
// change there fails this build until the kit follows it.
static_assert(widgets::kGlassW == board_config::kScreenWidth, "the kit's glass width is the board's");
static_assert(widgets::kGlassH == board_config::kScreenHeight, "the kit's glass height is the board's");

namespace dt = design_tokens;

// What the widgets take from lvgl_display, which is not linked.
namespace {
lv_group_t *s_group = nullptr;
}  // namespace
namespace lvgl_display {
lv_group_t *Group() { return s_group; }
void ClearGroup()
{
    lv_group_set_editing(s_group, false);
    lv_group_remove_all_objs(s_group);
}
void SetGroup(lv_group_t *group)
{
    if (group == nullptr) {
        return;
    }
    s_group = group;
    for (lv_indev_t *indev = lv_indev_get_next(nullptr); indev != nullptr; indev = lv_indev_get_next(indev)) {
        lv_indev_set_group(indev, group);
    }
    lv_group_set_default(group);
}
void SetKeyReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetTouchReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue) {}
}  // namespace lvgl_display

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

std::string N(int v) { return std::to_string(v); }

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *) { lv_display_flush_ready(display); }
uint32_t Ticks() { return 0; }

struct Box {
    int x1, y1, x2, y2;
    int W() const { return x2 - x1 + 1; }
    int H() const { return y2 - y1 + 1; }
};

// An object's box on the glass, as laid out.
Box Coords(lv_obj_t *o)
{
    lv_obj_update_layout(o);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    return {a.x1, a.y1, a.x2, a.y2};
}

bool Same(lv_color_t a, lv_color_t b) { return lv_color_eq(a, b); }
bool Clickable(lv_obj_t *o) { return lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE); }
bool Scrollable(lv_obj_t *o) { return lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE); }
bool Ignored(lv_obj_t *o) { return lv_obj_has_flag(o, LV_OBJ_FLAG_IGNORE_LAYOUT); }
bool RingsOut(lv_obj_t *o) { return lv_obj_get_ext_draw_size(o) == dt::kSpacingFocusOffset + dt::kSpacingStrokeEdit && lv_obj_has_flag(o, LV_OBJ_FLAG_OVERFLOW_VISIBLE); }
int32_t Pad(lv_obj_t *o, lv_style_prop_t prop) { return lv_obj_get_style_prop(o, LV_PART_MAIN, prop).num; }

// A 480 x 800 white page to build on, and its place to put things in: a plain, unlaid box over the whole glass.
lv_obj_t *Page()
{
    lv_obj_t *screen = ui::NewScreen();
    lv_screen_load(screen);
    return screen;
}

void TestPlain(lv_obj_t *screen)
{
    std::printf("the plain container and the placed one\n");
    lv_obj_t *plain = widgets::MakePlain(screen);
    lv_obj_update_layout(plain);
    Check(!Clickable(plain) && !Scrollable(plain), "a plain container takes no touch and no scroll");
    Check(lv_obj_get_style_bg_opa(plain, LV_PART_MAIN) == LV_OPA_TRANSP && lv_obj_get_style_border_width(plain, LV_PART_MAIN) == 0 &&
              lv_obj_get_style_pad_top(plain, LV_PART_MAIN) == 0 && lv_obj_get_style_pad_left(plain, LV_PART_MAIN) == 0 && lv_obj_get_style_radius(plain, LV_PART_MAIN) == 0,
          "and carries no style: no fill, no edge, no padding, no radius");
    Check(!Ignored(plain), "and stands in its parent's layout");
    lv_obj_delete(plain);

    lv_obj_t *column = widgets::MakePlain(screen);
    lv_obj_set_size(column, 200, 300);
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *first = widgets::MakePlain(column);
    lv_obj_set_size(first, 100, 50);
    lv_obj_t *placed = widgets::MakePlaced(column, 30, 40, 70, 60, true);
    lv_obj_t *second = widgets::MakePlain(column);
    lv_obj_set_size(second, 100, 50);
    const Box col = Coords(column), at = Coords(placed), next = Coords(second);
    Check(Ignored(placed) && !Clickable(placed) && !Scrollable(placed), "a placed container is out of the layout and takes no touch");
    Check(at.x1 - col.x1 == 30 && at.y1 - col.y1 == 40 && at.W() == 70 && at.H() == 60, "and stands at the place and the size given (" + N(at.x1 - col.x1) + ", " + N(at.y1 - col.y1) + ", " + N(at.W()) + " x " + N(at.H()) + ")");
    Check(next.y1 - col.y1 == 50, "the layout's next child takes the slot after the first: the placed one holds none (" + N(next.y1 - col.y1) + ")");
    Check(RingsOut(placed), "a placed container lets its children's rings out, by default");
    lv_obj_t *closed = widgets::MakePlaced(column, 0, 0, 10, 10, false);
    Check(!lv_obj_has_flag(closed, LV_OBJ_FLAG_OVERFLOW_VISIBLE) && lv_obj_get_ext_draw_size(closed) == 0, "asked not to, it lets none out");
    lv_obj_delete(column);
}

void TestStack(lv_obj_t *screen)
{
    std::printf("the stack\n");
    lv_obj_t *host = widgets::MakePlain(screen);
    lv_obj_set_size(host, 480, 400);

    widgets::StackSpec spec;
    spec.side = widgets::SideMargin::kPort;
    spec.top = 8;
    spec.bottom = 24;
    spec.gap = 12;
    lv_obj_t *stack = widgets::MakeStack(host, spec);
    lv_obj_set_size(stack, 300, 200);
    lv_obj_t *kids[3];
    for (lv_obj_t *&k : kids) {
        k = widgets::MakePlain(stack);
        lv_obj_set_size(k, 100, 20);
    }
    const Box s = Coords(stack);
    Check(lv_obj_get_style_flex_flow(stack, LV_PART_MAIN) == LV_FLEX_FLOW_COLUMN, "a stack is a column unless it is a row");
    Check(Pad(stack, LV_STYLE_PAD_LEFT) == dt::kSpacingPort && Pad(stack, LV_STYLE_PAD_RIGHT) == dt::kSpacingPort && dt::kSpacingPort == 16, "the port side margin is 16 each side");
    Check(Pad(stack, LV_STYLE_PAD_TOP) == 8 && Pad(stack, LV_STYLE_PAD_BOTTOM) == 24 && Pad(stack, LV_STYLE_PAD_ROW) == 12, "the top, the bottom and the column's gap are as asked");
    Check(Coords(kids[0]).x1 - s.x1 == 16 && Coords(kids[0]).y1 - s.y1 == 8, "the first child stands at the side margin and the top padding");
    Check(Coords(kids[1]).y1 - Coords(kids[0]).y2 - 1 == 12 && Coords(kids[2]).y1 - Coords(kids[1]).y2 - 1 == 12, "its children stand the gap apart, one under the other");
    Check(lv_obj_get_style_width(stack, LV_PART_MAIN) != lv_pct(100) && !lv_obj_has_flag(stack, LV_OBJ_FLAG_OVERFLOW_VISIBLE), "with no fill and no ring reach unless asked");
    Check(!Clickable(stack) && !Scrollable(stack), "and takes no touch and no scroll");
    lv_obj_delete(stack);

    widgets::StackSpec row;
    row.row = true;
    row.side = widgets::SideMargin::kEdge;
    row.gap = 20;
    row.fill = true;
    row.rings_out = true;
    stack = widgets::MakeStack(host, row);
    lv_obj_set_height(stack, 40);
    lv_obj_t *a = widgets::MakePlain(stack), *b = widgets::MakePlain(stack);
    lv_obj_set_size(a, 60, 20);
    lv_obj_set_size(b, 60, 20);
    const Box r = Coords(stack);
    Check(lv_obj_get_style_flex_flow(stack, LV_PART_MAIN) == LV_FLEX_FLOW_ROW, "a row is a row");
    Check(Pad(stack, LV_STYLE_PAD_LEFT) == dt::kSpacingEdge && Pad(stack, LV_STYLE_PAD_RIGHT) == dt::kSpacingEdge && dt::kSpacingEdge == 24, "the edge side margin is 24 each side");
    Check(Pad(stack, LV_STYLE_PAD_COLUMN) == 20 && Coords(b).x1 - Coords(a).x2 - 1 == 20, "a row's gap is the column gap, between its children side by side");
    Check(Coords(a).x1 - r.x1 == 24, "its first child stands at the side margin");
    Check(lv_obj_get_style_width(stack, LV_PART_MAIN) == lv_pct(100) && lv_obj_get_style_flex_grow(stack, LV_PART_MAIN) == 1 && r.W() == 480, "a filling stack is the parent's whole width (" + N(r.W()) + ")");
    Check(RingsOut(stack), "and lets its children's rings out when asked");
    lv_obj_delete(stack);

    stack = widgets::MakeStack(host, widgets::StackSpec{});
    Check(Pad(stack, LV_STYLE_PAD_LEFT) == 0 && Pad(stack, LV_STYLE_PAD_RIGHT) == 0 && Pad(stack, LV_STYLE_PAD_TOP) == 0 && Pad(stack, LV_STYLE_PAD_BOTTOM) == 0 &&
              Pad(stack, LV_STYLE_PAD_ROW) == 0,
          "a stack with no spec has no padding and no gap");
    // A wrapping row goes on to a next line, the same gap between its lines as between its children.
    widgets::StackSpec wrap;
    wrap.row = true;
    wrap.wrap = true;
    wrap.gap = 16;
    stack = widgets::MakeStack(host, wrap);
    lv_obj_set_size(stack, 200, LV_SIZE_CONTENT);
    lv_obj_t *w[3];
    for (lv_obj_t *&k : w) {
        k = widgets::MakePlain(stack);
        lv_obj_set_size(k, 90, 30);
    }
    Check(lv_obj_get_style_flex_flow(stack, LV_PART_MAIN) == LV_FLEX_FLOW_ROW_WRAP && Pad(stack, LV_STYLE_PAD_COLUMN) == 16 && Pad(stack, LV_STYLE_PAD_ROW) == 16, "a wrapping row has its gap across and between its lines");
    Check(Coords(w[1]).x1 - Coords(w[0]).x2 - 1 == 16 && Coords(w[2]).y1 - Coords(w[0]).y2 - 1 == 16 && Coords(w[2]).x1 == Coords(w[0]).x1, "two fit a line of 200, the third goes under the first, 16 down");
    lv_obj_delete(stack);
    stack = widgets::MakeStack(host, widgets::StackSpec{.row = true});
    Check(lv_obj_get_style_flex_flow(stack, LV_PART_MAIN) == LV_FLEX_FLOW_ROW, "a row without wrap does not wrap");
    lv_obj_delete(stack);
    lv_obj_delete(host);
}

void TestSpace(lv_obj_t *screen)
{
    std::printf("the room a child keeps\n");
    lv_obj_t *column = widgets::MakeStack(screen, {.gap = 10});
    lv_obj_set_size(column, 200, 300);
    lv_obj_t *a = widgets::MakePlain(column), *b = widgets::MakePlain(column), *c = widgets::MakePlain(column);
    for (lv_obj_t *o : {a, b, c}) lv_obj_set_size(o, 100, 20);
    widgets::SpaceAbove(b, 6);
    widgets::SpaceBelow(b, 14);
    Check(lv_obj_get_style_margin_top(b, LV_PART_MAIN) == 6 && lv_obj_get_style_margin_bottom(b, LV_PART_MAIN) == 14, "the room is the child's margin above and below");
    Check(Coords(b).y1 - Coords(a).y2 - 1 == 10 + 6 && Coords(c).y1 - Coords(b).y2 - 1 == 10 + 14, "it stands on top of the stack's gap, on its own side");
    Check(lv_obj_get_style_margin_top(a, LV_PART_MAIN) == 0 && lv_obj_get_style_margin_bottom(c, LV_PART_MAIN) == 0, "and the others keep none");
    lv_obj_delete(column);

    lv_obj_t *frame = widgets::MakeSpecimenFrame(screen);
    lv_obj_t *one = widgets::MakePlain(frame), *two = widgets::MakePlain(frame);
    lv_obj_set_size(one, 100, 20);
    lv_obj_set_size(two, 100, 20);
    const Box f = Coords(frame);
    Check(lv_obj_get_style_flex_flow(frame, LV_PART_MAIN) == LV_FLEX_FLOW_COLUMN && Pad(frame, LV_STYLE_PAD_TOP) == dt::kSpacingSm && Pad(frame, LV_STYLE_PAD_LEFT) == dt::kSpacingSm &&
              Pad(frame, LV_STYLE_PAD_BOTTOM) == dt::kSpacingSm && Pad(frame, LV_STYLE_PAD_RIGHT) == dt::kSpacingSm && Pad(frame, LV_STYLE_PAD_ROW) == dt::kSpacingXs,
          "a specimen frame is a column, `sm` round and `xs` between its lines");
    Check(f.W() == 480 && f.H() == 2 * dt::kSpacingSm + 20 + dt::kSpacingXs + 20, "it is its parent's width and its content's height (" + N(f.W()) + " x " + N(f.H()) + ")");
    Check(lv_obj_get_style_radius(frame, LV_PART_MAIN) == dt::kRoundedLg && lv_obj_get_style_bg_opa(frame, LV_PART_MAIN) == LV_OPA_TRANSP, "its corners are rounded.lg and it has no fill");
    lv_obj_delete(frame);
}

void TestTitle(lv_obj_t *screen)
{
    std::printf("the page title\n");
    struct Spot { widgets::TitleSpot spot; const char *name; int x, y; };
    const Spot spots[] = {{widgets::TitleSpot::kPort, "port", 16, 60}, {widgets::TitleSpot::kColumn, "column", 24, 68}, {widgets::TitleSpot::kSettings, "settings", 24, 60}};
    for (const Spot &s : spots) {
        lv_obj_t *title = widgets::MakePageTitle(screen, "Title", s.spot);
        const Box b = Coords(title);
        const std::string at = std::string("the ") + s.name + " title";
        Check(widgets::TitleX(s.spot) == s.x && widgets::TitleY(s.spot) == s.y, at + "'s spot is (" + N(s.x) + ", " + N(s.y) + "): " + N(widgets::TitleX(s.spot)) + ", " + N(widgets::TitleY(s.spot)));
        Check(b.x1 == s.x && b.y1 == s.y, at + " stands at (" + N(s.x) + ", " + N(s.y) + ") on the glass (" + N(b.x1) + ", " + N(b.y1) + ")");
        Check(Ignored(title) && std::string(lv_label_get_text(title)) == "Title", at + " is out of the layout and says its words");
        Check(lv_obj_get_style_text_font(title, LV_PART_MAIN) == ui::Bitcount(dt::kTypographyHeadline.size_px, dt::kTypographyHeadline.weight), at + " is set in headline");
        Check(b.H() == dt::kTypographyHeadline.line_px, at + " is one headline line high (" + N(b.H()) + ")");
        lv_obj_delete(title);
    }
    Check(widgets::TitleY(widgets::TitleSpot::kPort) - dt::kSpacingStatusBar == dt::kSpacingMd && widgets::TitleY(widgets::TitleSpot::kColumn) - dt::kSpacingStatusBar == dt::kSpacingLg &&
              widgets::TitleY(widgets::TitleSpot::kSettings) - dt::kSpacingStatusBar == dt::kSpacingMd,
          "the spots stand md, lg and md under the status bar");
}

void TestRule(lv_obj_t *screen)
{
    std::printf("the rule\n");
    lv_obj_t *parent = widgets::MakePlain(screen);
    lv_obj_set_size(parent, 300, 100);
    struct Look { ui::RuleLook look; const char *name; lv_color_t colour; };
    const Look looks[] = {{ui::RuleLook::kDivider, "divider", ui::Level(dt::kColorDivider)},
                          {ui::RuleLook::kDither, "dither", ui::Fill(dt::kColorBand)},
                          {ui::RuleLook::kInk, "ink", ui::Level(dt::kColorTextPrimary)}};
    for (const Look &l : looks) {
        lv_obj_t *rule = ui::NewRule(parent, l.look);
        const Box b = Coords(rule);
        const std::string at = std::string("the ") + l.name + " rule";
        Check(Same(lv_obj_get_style_bg_color(rule, LV_PART_MAIN), l.colour) && Same(ui::RuleColor(l.look), l.colour), at + " is its token's colour");
        Check(b.H() == dt::kSpacingStrokeHairline, at + " is a hairline high (" + N(b.H()) + ")");
        Check(b.W() == 300, at + " is the parent's whole width (" + N(b.W()) + ")");
        Check(lv_obj_get_style_bg_opa(rule, LV_PART_MAIN) == LV_OPA_COVER, at + " is drawn");
        Check(!Clickable(rule) && !Scrollable(rule), at + " takes no touch, so a tap on its pixel goes to the control under it");
        lv_obj_delete(rule);
    }
    Check(!Same(ui::RuleColor(ui::RuleLook::kDivider), ui::RuleColor(ui::RuleLook::kDither)) && !Same(ui::RuleColor(ui::RuleLook::kDither), ui::RuleColor(ui::RuleLook::kInk)) &&
              !Same(ui::RuleColor(ui::RuleLook::kDivider), ui::RuleColor(ui::RuleLook::kInk)),
          "the three looks are three colours");
    lv_obj_t *divider = ui::NewDivider(parent);
    Check(Same(lv_obj_get_style_bg_color(divider, LV_PART_MAIN), ui::Level(dt::kColorDivider)) && !Clickable(divider) && Coords(divider).H() == dt::kSpacingStrokeHairline,
          "NewDivider is the divider look: its colour, a hairline, no touch");
    lv_obj_delete(parent);
}

void TestCard(lv_obj_t *screen)
{
    std::printf("the card surface\n");
    // In a parent with no layout of its own, as the screens put it: the card is placed by hand.
    lv_obj_t *host = widgets::MakePlain(screen);
    lv_obj_set_size(host, 480, 800);
    const widgets::CardSurface card = widgets::MakeCardSurface(host, 16, 100, 448, 300);
    const Box b = Coords(card.card), in = Coords(card.inner);
    Check(b.x1 == 16 && b.y1 == 100 && b.W() == 448 && b.H() == 300, "the card is where and as large as asked (" + N(b.x1) + ", " + N(b.y1) + ", " + N(b.W()) + " x " + N(b.H()) + ")");
    Check(lv_obj_get_style_radius(card.card, LV_PART_MAIN) == dt::kRounded2xl, "its corners are rounded.2xl");
    Check(Same(lv_obj_get_style_bg_color(card.card, LV_PART_MAIN), ui::Level(dt::kColorBackground)) && lv_obj_get_style_bg_opa(card.card, LV_PART_MAIN) == LV_OPA_COVER, "its surface is the page's white");
    Check(lv_obj_get_style_border_width(card.card, LV_PART_MAIN) == dt::kSpacingStrokeHairline && Same(lv_obj_get_style_border_color(card.card, LV_PART_MAIN), ui::Fill(dt::kColorBand)) &&
              lv_obj_get_style_border_opa(card.card, LV_PART_MAIN) == LV_OPA_COVER,
          "its edge is the light dither, a hairline wide");
    Check(!Scrollable(card.card) && lv_obj_has_flag(card.card, LV_OBJ_FLAG_OVERFLOW_VISIBLE), "it does not scroll and lets its inner box's rings out");
    Check(in.x1 == b.x1 && in.y1 == b.y1 && in.W() == 448 && in.H() == 300, "the inner box starts at the card's own corner, the edge's width outside the content's, at the card's size (" + N(in.x1) + ", " + N(in.y1) + ")");
    Check(lv_obj_get_parent(card.inner) == card.card && !Clickable(card.inner), "the inner box is the card's child and takes no touch");
    lv_obj_delete(host);
}

void TestMeasures()
{
    std::printf("the column and the anchored button\n");
    using widgets::SideMargin;
    Check(widgets::kGlassW == 480 && widgets::kGlassH == 800, "the glass is 480 x 800");
    Check(widgets::ColumnX(SideMargin::kPort) == 16 && widgets::ColumnW(SideMargin::kPort) == 448, "the port column is 16 in, 448 wide");
    Check(widgets::ColumnX(SideMargin::kEdge) == 24 && widgets::ColumnW(SideMargin::kEdge) == 432 && widgets::ColumnW(SideMargin::kEdge) == dt::kSpacingContent, "the edge column is 24 in, 432 wide: spacing.content");
    Check(widgets::ColumnX(SideMargin::kNone) == 0 && widgets::ColumnW(SideMargin::kNone) == 480, "no margin is the whole glass");
    Check(widgets::FooterTilesTop() == 720 && widgets::FooterTilesTop(900) == 820, "the footer's tiles begin 720 down an 800 px glass, the footer's height less its room above the tiles");
    Check(widgets::AnchoredButtonY() == 624 && widgets::AnchoredButtonY() + dt::kSpacingTarget + dt::kSpacingXl == widgets::FooterTilesTop(), "a button anchored over the tiles stands at 624: xl clear of them, 64 high");
}

void TestEmptyBlock(lv_obj_t *screen)
{
    std::printf("the empty block\n");
    lv_obj_t *block = widgets::MakeEmptyBlock(screen, 0, 100, 300, 200, widgets::Glyph::kStarEmpty, ui::Type::kCaption);
    widgets::SetEmptyBlockWords(block, "Short");
    lv_obj_update_layout(block);
    Check(Ignored(block) && !Clickable(block) && lv_obj_get_child_count(block) == 2 && widgets::EmptyBlockWords(block) == lv_obj_get_child(block, 1),
          "the block is no control, out of the layout, a mark and one line");
    Box top = Coords(lv_obj_get_child(block, 0)), line = Coords(lv_obj_get_child(block, 1)), box = Coords(block);
    const int stack = top.H() + dt::kSpacingStepGap + line.H();
    Check(box.W() == 300 && box.H() == 200 && top.y1 - box.y1 == (200 - stack) / 2 && line.y1 - (top.y2 + 1) == dt::kSpacingStepGap,
          "the empty block centres the glyph and the line as a pair, `step-gap` apart");
    Check(top.x1 - box.x1 == (300 - top.W()) / 2 && line.W() == 300 - 2 * dt::kSpacingMd, "the glyph is centred and the line is the box less `md` either side");
    Check(lv_obj_get_style_text_align(widgets::EmptyBlockWords(block), LV_PART_MAIN) == LV_TEXT_ALIGN_CENTER, "the line is centred");
    widgets::SetEmptyBlockWords(block, "A line long enough to need a second line in the box");
    lv_obj_update_layout(block);
    top = Coords(lv_obj_get_child(block, 0));
    const Box longer = Coords(lv_obj_get_child(block, 1));
    Check(longer.H() > line.H() && top.y1 - box.y1 == (200 - (top.H() + dt::kSpacingStepGap + longer.H())) / 2, "a longer line wraps and the pair is centred again");
    lv_obj_delete(block);
}

}  // namespace

int main()
{
    lv_init();
    lv_tick_set_cb(Ticks);
    lv_display_t *display = lv_display_create(480, 800);
    static uint8_t buffer[480 * 800];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, buffer, nullptr, sizeof buffer, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, Flush);
    lv_display_set_theme(display, nullptr);
    s_group = lv_group_create();
    lv_group_set_default(s_group);
    if (ui::Start() != ESP_OK) {
        std::printf("ui::Start failed\n");
        return 1;
    }
    lv_obj_t *screen = Page();
    TestPlain(screen);
    TestStack(screen);
    TestSpace(screen);
    TestTitle(screen);
    TestRule(screen);
    TestCard(screen);
    TestMeasures();
    TestEmptyBlock(screen);
    std::printf("layout pieces on LVGL: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
