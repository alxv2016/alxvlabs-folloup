// Host test of the Sticky overlay (components/folloup/sticky.cpp) on LVGL's real objects, the real fonts, the real widgets and the real router,
// on the computer with no board, over the real Home: every state the approved mock 10 draws — the words focused, the ring on Close, Previous and
// Next, 5 of 5 and Next's wrap to 1 of 5, a long transcript read three pages (the 6 px ring), one follow-up, none, no card, audio only,
// "Transcribing…", the widest top row and header line, and a finger holding Close, Previous and Next — each drawn as the glass draws it, partial
// and full, to build/host/sticky/*.pgm for the gate-2 sheet beside the approved mock, and what must hold of them: the card's box and its foot, the
// walk (the words, Close, Previous, Next — Close alone with none, the words and Close with one), Next and Previous wrapping, the counter from two,
// the words as 13 whole lines of `title` and three pages for a long note, the lane's place, focus back on the footer's Sticky tile, and the page
// behind out of the walk (FOLLOUP_UI_PORT §8). The foot's glyphs are checked too: Close is the one 30 x 30 cross
// that the text field's clear draws as well, and Previous and Next are the 19 x 32 chevrons (TestFootGlyphs).
// A live Sticky() is read once, as the card opens, and never while it is up (TestLiveReadOnce).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/app_shell/screen_home.cpp components/folloup/home.cpp components/folloup/footer.cpp components/folloup/sticky.cpp components/folloup/card.cpp components/folloup/mock_model.cpp
// Build and run: bash tests/host/run.sh sticky_lvgl

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "app_hooks.h"
#include "design_tokens.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/mock_model.h"
#include "../../components/folloup/sticky.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"
#include "../../components/widgets/src/internal/marks.h"

namespace dt = design_tokens;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
}  // namespace

namespace lvgl_display {
lv_group_t *Group() { return s_bound; }
void SetGroup(lv_group_t *group)
{
    s_bound = group;
    lv_indev_set_group(s_keys, group);
    lv_group_set_default(group);
}
void ClearGroup()
{
    lv_group_set_editing(s_bound, false);
    lv_group_remove_all_objs(s_bound);
}
void SetKeyReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetTouchReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue) {}
}  // namespace lvgl_display

namespace {

constexpr int kW = 480, kH = 800;
uint8_t s_l8[kW * kH];
int s_failures = 0, s_checks = 0;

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
uint32_t Ticks() { return s_ms; }

void Settle()
{
    for (int i = 0; i < 8; ++i) {
        s_ms += 20;
        lv_timer_handler();
    }
    lv_obj_update_layout(lv_screen_active());
}

void SavePgm(const std::string &path, bool partial)
{
    if (FILE *f = std::fopen(path.c_str(), "wb")) {
        std::fprintf(f, "P5\n%d %d\n255\n", kW, kH);
        for (int y = 0; y < kH; ++y) {
            for (int x = 0; x < kW; ++x) {
                const uint8_t v = s_l8[y * kW + x];
                uint8_t out;
                if (partial) {
                    out = lvgl_display::OneBitWhite(v, kH - 1 - y, x) ? 255 : 0;
                } else {
                    const uint8_t level = v >> 6;
                    out = level == 0 ? 0 : level == 1 ? 0x55 : level == 2 ? 0xAA : 0xFF;
                }
                std::fputc(out, f);
            }
        }
        std::fclose(f);
    }
}

struct Box {
    int x1, y1, x2, y2;
    int W() const { return x2 - x1 + 1; }
    int H() const { return y2 - y1 + 1; }
};

Box Coords(lv_obj_t *o)
{
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    return {a.x1, a.y1, a.x2, a.y2};
}

lv_obj_t *Child(lv_obj_t *o, uint32_t i) { return lv_obj_get_child(o, static_cast<int32_t>(i)); }

FILE *s_geo = nullptr;

// Where the card's parts stand, one JSON line a frame, for the gate-2 sheet's spacing overlays.
void SaveBoxes(const std::string &name)
{
    if (s_geo == nullptr) {
        return;
    }
    const folloup::sticky::Parts p = folloup::sticky::PartsOpen();
    std::string json = "{\"name\":\"" + name + "\"";
    const auto box = [&](const char *key, lv_obj_t *o) {
        if (o == nullptr) {
            return;
        }
        const Box b = Coords(o);
        json += ",\"" + std::string(key) + "\":[" + N(b.x1) + "," + N(b.y1) + "," + N(b.x2) + "," + N(b.y2) + "]";
    };
    box("panel", p.card);
    box("date", p.date);
    box("counter", p.counter);
    box("line", p.line.root);
    box("icon", p.line.glyph);
    box("time", p.line.time);
    box("dot", p.line.dot);
    box("dur", p.line.duration);
    box("pin", p.line.pin);
    box("tag", p.line.tag);
    box("body", p.words.frame);
    box("words_clip", p.words.root);
    box("lane", p.words.indicator.lane);
    box("empty_icon", p.empty != nullptr ? Child(p.empty, 0) : nullptr);
    box("empty_words", p.empty != nullptr ? Child(p.empty, 1) : nullptr);
    box("close", p.close);
    box("prev", p.previous);
    box("next", p.next);
    json += "}\n";
    std::fputs(json.c_str(), s_geo);
    std::fflush(s_geo);
}

void SaveFrame(const std::string &name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    SavePgm("build/host/sticky/" + name + "_partial.pgm", true);
    SavePgm("build/host/sticky/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- The data the frames use ----------------------------------------------------------------------------------------------------------

using folloup::StickyData;
using folloup::StickyItem;
using folloup::StickyTag;
using folloup::StickyWords;

constexpr StickyItem kPending = {"Today", "9:15 AM", "3 s", StickyTag::kTodo, false, StickyWords::kPending, ""};
StickyItem g_with_pending[5];

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

folloup::sticky::Parts P() { return folloup::sticky::PartsOpen(); }

lv_obj_t *HomeTile(size_t k) { return widgets::NavFooterTile(folloup::home::Footer(), k); }

void Clear(lv_obj_t *o)
{
    if (o != nullptr) {
        lv_obj_remove_state(o, LV_STATE_FOCUS_KEY);
    }
}

// The card in `variant`, opened as the footer's Sticky tile opens it; the page behind is Home. `step` presses Next that many times (-1: Previous once,
// wrapping to the last).
void Open(folloup::StickyVariant variant, int step = 0)
{
    folloup::sticky::Close();
    folloup::Use(variant);
    Settle();
    folloup::sticky::Open();
    Settle();
    for (int i = 0; i < step; ++i) {
        folloup::sticky::Step(1);
    }
    if (step < 0) {
        folloup::sticky::Step(-1);
    }
    Settle();
}

// Focus on `stop` and its ring, as a press of UP or DOWN shows it; none leaves the card with no ring, as after a touch.
void RingOn(lv_obj_t *stop)
{
    const folloup::sticky::Parts p = P();
    for (lv_obj_t *o : {p.words.root, p.close, p.previous, p.next}) {
        Clear(o);
    }
    if (stop != nullptr) {
        lv_group_focus_obj(stop);
        lv_obj_add_state(stop, LV_STATE_FOCUS_KEY);
    }
    Settle();
}

void Key(lv_obj_t *obj, uint32_t key)
{
    lv_obj_send_event(obj, LV_EVENT_KEY, &key);
    Settle();
}

void Click(lv_obj_t *obj)
{
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    Settle();
}

std::string TextOf(lv_obj_t *label) { return lv_label_get_text(label); }

// --- A finger the test moves ---------------------------------------------------------------------------------------------------------

int s_px = 0, s_py = 0;
bool s_pdown = false;

void ReadPointer(lv_indev_t *, lv_indev_data_t *data)
{
    data->point.x = s_px;
    data->point.y = s_py;
    data->state = s_pdown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void ReadTick()
{
    s_ms += 33;  // the input's read period on this test's clock
    lv_timer_handler();
}

// A tap: the finger presses at (x, y) and lifts.
void Tap(int x, int y)
{
    s_px = x;
    s_py = y;
    s_pdown = true;
    ReadTick();
    ReadTick();
    s_pdown = false;
    for (int i = 0; i < 4; ++i) {
        ReadTick();
    }
    Settle();
}

int s_clicks_behind = 0;
void CountClick(lv_event_t *) { ++s_clicks_behind; }

std::unique_ptr<router::Screen> MakeOther(const char *)
{
    return router::MakeScreen([](lv_obj_t *root, lv_group_t *, void *) { ui::StyleScreen(root); });
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// A touch outside the card is eaten by the catcher: it lands on nothing behind, and a tap there clicks nothing of Home's.
void TestCatcher()
{
    Open(folloup::StickyVariant::kS1, 1);
    for (size_t i = 0; i < 5; ++i) {
        lv_obj_add_event_cb(folloup::home::Row(i), CountClick, LV_EVENT_CLICKED, nullptr);
        lv_obj_add_event_cb(HomeTile(i), CountClick, LV_EVENT_CLICKED, nullptr);
    }
    const lv_point_t outside[] = {{8, 400}, {240, 52}, {240, 790}, {472, 400}, {8, 740}};
    for (lv_point_t at : outside) {
        lv_obj_t *hit = lv_indev_search_obj(lv_screen_active(), &at);
        Check(hit != nullptr && hit != P().card && lv_obj_get_parent(hit) == lv_screen_active() && !lv_obj_has_flag(hit, LV_OBJ_FLAG_HIDDEN),
              "a touch at (" + N(at.x) + ", " + N(at.y) + ") outside the card lands on the catcher, a bare object over the glass");
        Check(hit != HomeTile(3) && hit != folloup::home::Row(0), "and not on a control of Home's");
    }
    lv_point_t inside = {240, 400};
    Check(lv_indev_search_obj(lv_screen_active(), &inside) != nullptr, "a touch inside the card lands on the card's own parts");
    s_clicks_behind = 0;
    for (lv_point_t at : outside) {
        Tap(at.x, at.y);
    }
    Check(s_clicks_behind == 0, "five taps outside the card click nothing behind it (" + N(s_clicks_behind) + ")");
    Check(folloup::sticky::IsOpen(), "and the card stays open");
}

// A screen change closes the card first: it belongs to the screen it stands on, and the buttons are the screen's again.
void TestScreenChange()
{
    static const router::Route kRoute[] = {{"other", MakeOther}};
    router::AddRoutes({kRoute, 1});
    folloup::sticky::Close();
    Settle();
    lv_group_t *home_group = lvgl_display::Group();
    Open(folloup::StickyVariant::kS1, 1);
    Check(lvgl_display::Group() != home_group, "while the card is open the buttons are its own group's");
    router::PushRoute("other");
    Settle();
    Check(!folloup::sticky::IsOpen() && !router::OverlayOpen(), "a screen pushed over the card closes it");
    Check(lvgl_display::Group() != home_group && lvgl_display::Group() != nullptr, "the new screen has its own group, bound to the buttons");
    router::PopToRoot();
    Settle();
    Check(lvgl_display::Group() == home_group, "back at Home the buttons are Home's group again");
    Open(folloup::StickyVariant::kS1, 1);
    router::PopToRoot();  // at the root: nothing to pop, but the card goes with the call all the same
    Settle();
    Check(!folloup::sticky::IsOpen() && !router::OverlayOpen(), "PopToRoot at the root closes the card");
    Check(lvgl_display::Group() == home_group, "and gives the buttons back to Home's group");
    folloup::sticky::Close();
    Settle();
    Check(lvgl_display::Group() == home_group, "and once it is closed Home's group is bound");
}

// Next shows the next follow-up's words from their first page: what was read stays behind.
void TestStepResetsWords()
{
    Open(folloup::StickyVariant::kS5, 1);
    const folloup::sticky::Parts p = P();
    const std::string before = TextOf(p.words.label);
    lv_group_focus_obj(p.words.root);
    lv_group_set_editing(lvgl_display::Group(), true);
    Key(p.words.root, LV_KEY_DOWN);
    Check(widgets::TextViewPage(p.words) == 1, "the long note is read to page 2");
    lv_group_set_editing(lvgl_display::Group(), false);
    folloup::sticky::Step(1);
    Check(TextOf(P().words.label) != before && TextOf(P().words.label) == "No transcript", "Next shows the next follow-up's words (" + TextOf(P().words.label) + ")");
    Check(widgets::TextViewPage(P().words) == 0 && widgets::TextViewPages(P().words) == 1, "from their first page, and one page");
    folloup::sticky::Step(-1);
    Check(TextOf(P().words.label) == before && widgets::TextViewPage(P().words) == 0, "Previous brings the long note back on its first page, not where it was left");
    Check(TextOf(P().date) == "Today" && TextOf(P().counter) == "2 of 5", "the day and the counter follow");
}

// The live model's Sticky() builds anew at each read, as live_model's ReadSticky does: a stand-in that counts its
// reads and writes new words into the same buffers each time (FOLLOUP_UI_PORT §19, the Sticky's follow-ups).
int g_live_reads = 0;
std::string g_live_words[2];
StickyItem g_live_items[2];
StickyData g_live_data;

const StickyData &CountingRead()
{
    ++g_live_reads;
    for (int i = 0; i < 2; ++i) {
        g_live_words[i] = "Read " + std::to_string(g_live_reads) + ", follow-up " + std::to_string(i + 1);
        g_live_items[i] = {"Today", "9:15 AM", "8 s", StickyTag::kNote, true, StickyWords::kTranscript,
                           g_live_words[i].c_str()};
    }
    g_live_data = {g_live_items, 2, false, false};
    return g_live_data;
}

// A second Open() while the card is up reads nothing: the card's data is the first read's, unchanged.
void TestLiveReadOnce()
{
    static constexpr folloup::LiveSticky kCounting = {CountingRead};
    folloup::sticky::Close();
    folloup::SetLiveSticky(&kCounting);
    g_live_reads = 0;
    folloup::sticky::Open();
    Check(g_live_reads == 1 && TextOf(P().words.label) == "Read 1, follow-up 1", "the card opens on the live read");
    folloup::sticky::Open();
    folloup::sticky::Step(1);
    folloup::sticky::Step(-1);
    Check(g_live_reads == 1, "a second Open() with the card up reads the live Sticky no more");
    Check(TextOf(P().words.label) == "Read 1, follow-up 1",
          "the card keeps its data (" + TextOf(P().words.label) + ")");
    folloup::sticky::Close();
    folloup::sticky::Open();
    Check(g_live_reads == 2 && TextOf(P().words.label) == "Read 2, follow-up 1", "closed and opened again: read anew");
    folloup::sticky::Close();
    folloup::SetLiveSticky(nullptr);
}

// The card and its parts where the approved mock puts them: 2 of 5, the second follow-up.
void TestGeometry()
{
    Open(folloup::StickyVariant::kS1, 1);
    const folloup::sticky::Parts p = P();
    const Box card = Coords(p.card);
    Check(card.x1 == 16 && card.y1 == 60 && card.x2 == 463 && card.y2 == 783, "the card stands (16, 60) to (463, 783): 16 from the glass's sides and foot, 16 under the bar");
    Check(Coords(p.date).x1 == 36 && Coords(p.date).y1 == 80 && Coords(p.date).H() == 32, "the date stands at (36, 80) on a 32 px line");
    Check(TextOf(p.date) == "Today", "the date reads Today");
    Check(TextOf(p.counter) == "2 of 5" && Coords(p.counter).x2 == 443, "the counter reads 2 of 5 and ends at the card's inset (x 443)");
    const Box line = Coords(p.line.root);
    Check(line.x1 == 36 && line.y1 == 124 && line.W() == 408 && line.H() == 32, "the record line stands (36, 124), 408 by 32: step-gap 12 under the top row");
    Check(TextOf(p.line.time) == "8:40 AM", "the time reads 8:40 AM");
    Check(Coords(p.line.tag).x2 == 443 && Coords(p.line.tag).W() == 80, "the Idea tag is flush with the right edge, 80 wide");
    const Box body = Coords(p.words.frame);
    Check(body.x1 == 36 && body.y1 == 168 && body.x2 == 443 && body.y2 == 651, "the words' box is (36, 168) to (443, 651): 13 lines of 36 and 8 inside each side (" + N(body.y2) + ")");
    Check(Coords(p.words.root).H() == 13 * 36 && Coords(p.words.root).W() == 392, "the words are 13 whole lines of `title` in 392 px");
    Check(Coords(p.close).x1 == 36 && Coords(p.close).y1 == 700 && Coords(p.close).W() == 64, "Close stands (36, 700), 64");
    Check(Coords(p.previous).x1 == 304 && Coords(p.next).x1 == 380 && Coords(p.next).y1 == 700, "Previous (304, 700) and Next (380, 700): step-gap 12 apart");
    Check(Coords(p.next).x1 - Coords(p.previous).x2 - 1 == dt::kSpacingStepGap, "Previous and Next are 12 apart");
    Check(651 + 1 + 48 == 700, "the words' box ends 48 over the foot: the inset 20 and 28 spare");
    Check(lv_obj_get_group(p.words.root) == lvgl_display::Group() && lvgl_display::Group() != nullptr, "the words are a stop of the card's own group");
    // The status bar stays: the card starts under it.
    Check(Coords(p.card).y1 >= 44, "the card leaves the status bar showing");
}

// The image an icon button draws: its one image child.
const lv_image_dsc_t *GlyphOf(lv_obj_t *button)
{
    for (uint32_t i = 0; i < lv_obj_get_child_count(button); ++i) {
        lv_obj_t *c = Child(button, i);
        if (lv_obj_check_type(c, &lv_image_class)) {
            return static_cast<const lv_image_dsc_t *>(lv_image_get_src(c));
        }
    }
    return nullptr;
}

// The foot's three glyphs share one weight: Close draws the one 30 x 30 cross and the chevrons are 19 x 32;
// the text field's clear draws the same cross (FOLLOUP_UI_PORT §8).
void TestFootGlyphs()
{
    Open(folloup::StickyVariant::kS1, 1);
    const folloup::sticky::Parts p = P();
    const lv_image_dsc_t *close = GlyphOf(p.close), *previous = GlyphOf(p.previous), *next = GlyphOf(p.next);
    Check(close == &widgets_mark_glyph_close, "Close draws the one cross, glyph_close");
    Check(close != nullptr && close->header.w == 30 && close->header.h == 30, "the cross is 30 x 30");
    Check(previous == &widgets_mark_glyph_chevron_left && next == &widgets_mark_glyph_chevron_right,
          "Previous and Next draw the chevrons");
    Check(previous != nullptr && next != nullptr && previous->header.w == 19 && previous->header.h == 32
              && next->header.w == 19 && next->header.h == 32,
          "each chevron is 19 x 32");
    lv_obj_t *clear = widgets::MakeIconButton(lv_screen_active(), widgets::IconAction::kClear,
                                              widgets::ButtonVariant::kGhost, "Clear");
    Check(GlyphOf(clear) == close, "the text field's clear draws the same cross as the foot's Close, 30 x 30");
    lv_obj_delete(clear);
    folloup::sticky::Close();
    Settle();
}

// The walk: the words, Close, Previous, Next; one follow-up has the words and Close; none and no card, Close alone.
void TestWalk()
{
    Open(folloup::StickyVariant::kS1, 1);
    lv_group_t *g = lvgl_display::Group();
    folloup::sticky::Parts p = P();
    Check(lv_group_get_obj_count(g) == 4, "five follow-ups: four stops");
    Check(lv_group_get_obj_by_index(g, 0) == p.words.root && lv_group_get_obj_by_index(g, 1) == p.close && lv_group_get_obj_by_index(g, 2) == p.previous &&
              lv_group_get_obj_by_index(g, 3) == p.next,
          "the stops are the words, Close, Previous, Next, in order");
    Check(lv_group_get_focused(g) == p.words.root, "it opens on the words");
    Check(!lv_obj_has_state(p.words.root, LV_STATE_FOCUS_KEY), "and with no ring: opened by touch, the first press rings the words");
    Check(!lv_obj_has_state(HomeTile(3), LV_STATE_FOCUS_KEY), "the page behind shows no ring");
    // Next wraps from 5 of 5 to 1 of 5 and Previous the other way.
    folloup::sticky::Step(1);
    folloup::sticky::Step(1);
    folloup::sticky::Step(1);
    Check(folloup::sticky::Index() == 4 && TextOf(P().counter) == "5 of 5", "Next three times: 5 of 5");
    folloup::sticky::Step(1);
    Check(folloup::sticky::Index() == 0 && TextOf(P().counter) == "1 of 5", "Next from 5 of 5 wraps to 1 of 5");
    folloup::sticky::Step(-1);
    Check(folloup::sticky::Index() == 4, "Previous from 1 of 5 wraps to 5 of 5");
    // The buttons do it.
    Click(P().next);
    Check(folloup::sticky::Index() == 0, "a press on Next steps on");
    Click(P().previous);
    Check(folloup::sticky::Index() == 4, "a press on Previous steps back");

    Open(folloup::StickyVariant::kS2);
    g = lvgl_display::Group();
    p = P();
    Check(lv_group_get_obj_count(g) == 2 && p.previous == nullptr && p.next == nullptr && p.counter == nullptr,
          "one follow-up: the words and Close, no Previous or Next, no counter");
    Check(Coords(p.line.tag).x2 == 443 && Coords(p.line.tag).x1 == 348, "its tag still stands at the right edge");

    Open(folloup::StickyVariant::kS3);
    g = lvgl_display::Group();
    p = P();
    Check(lv_group_get_obj_count(g) == 1 && lv_group_get_obj_by_index(g, 0) == p.close && p.words.root == nullptr, "none: Close alone");
    Check(Coords(p.card).H() == 724, "the empty page is the same card");
    Check(TextOf(Child(p.empty, 1)) == "No follow-ups yet", "the empty words are 'No follow-ups yet'");
    const Box pin = Coords(Child(p.empty, 0));
    Check(pin.W() == 42 && pin.H() == 56 && pin.x1 == 219 && pin.y1 == 330, "the pin is 42 by 56 at (219, 330): 64 px art box, centred between the card's inset and the foot");
    Open(folloup::StickyVariant::kS4);
    Check(TextOf(Child(P().empty, 1)) == "No SD card", "no card: 'No SD card'");

    // Close gives the buttons back to the footer's Sticky tile.
    lv_group_focus_obj(HomeTile(3));
    folloup::sticky::Close();
    Open(folloup::StickyVariant::kS1);
    Click(P().close);
    Check(!folloup::sticky::IsOpen() && !router::OverlayOpen(), "Close closes the card");
    Check(lv_group_get_focused(lvgl_display::Group()) == HomeTile(3), "focus goes back to the footer's Sticky tile");
}

// A long note: 28 lines at 380 px, three pages of 13 whole lines, the last line of one page the first of the next, the lane inside the ring.
void TestReading()
{
    Open(folloup::StickyVariant::kS5, 1);
    const folloup::sticky::Parts p = P();
    Check(widgets::TextViewPages(p.words) == 3, "a long note is three pages (" + N(widgets::TextViewPages(p.words)) + ")");
    Check(!lv_obj_has_flag(p.words.indicator.lane, LV_OBJ_FLAG_HIDDEN), "the lane shows with more than one page");
    const Box lane = Coords(p.words.indicator.lane);
    Check(lane.x1 == 432 && lane.x2 == 439, "the lane stands at x 432, 8 clear of the ring (" + N(lane.x1) + ")");
    // Reading: OK opens it, DOWN turns a page, the ring is 6 px.
    lv_group_focus_obj(p.words.root);
    lv_group_set_editing(lvgl_display::Group(), true);
    Settle();
    Key(p.words.root, LV_KEY_DOWN);
    Check(widgets::TextViewPage(p.words) == 1, "DOWN while reading turns to page 2");
    Key(p.words.root, LV_KEY_DOWN);
    Check(widgets::TextViewPage(p.words) == 2, "and to page 3");
    Key(p.words.root, LV_KEY_UP);
    Check(widgets::TextViewPage(p.words) == 1, "UP turns back");
    lv_group_set_editing(lvgl_display::Group(), false);
    // A page that fits has no lane.
    Open(folloup::StickyVariant::kS1, 1);
    Check(widgets::TextViewPages(P().words) == 1 && lv_obj_has_flag(P().words.indicator.lane, LV_OBJ_FLAG_HIDDEN), "a short note is one page and shows no lane");
}

// The widest: the date, the counter 99 of 99 and the header line at their widest all fit.
void TestWidest()
{
    Open(folloup::StickyVariant::kS6, -1);
    const folloup::sticky::Parts p = P();
    Check(TextOf(p.counter) == "99 of 99", "the counter says 99 of 99 (" + TextOf(p.counter) + ")");
    Check(Coords(p.date).x2 < Coords(p.counter).x1, "the widest date and the widest counter clear each other (" + N(Coords(p.counter).x1 - Coords(p.date).x2 - 1) + " px)");
    Check(Coords(p.line.pin).x1 > Coords(p.line.duration).x2, "the widest line leaves the duration clear of the pin");
    Check(Coords(p.line.tag).W() == 96 && Coords(p.line.tag).x1 == 348, "the To-do tag is 96 wide");
    Check(TextOf(p.line.time) == "10:42 AM" && TextOf(p.line.duration) == "10 s", "10:42 AM and 10 s");
}

// A card is built over the page, not instead of it: Home under it is whole.
void TestPageBehind()
{
    folloup::sticky::Close();
    Settle();
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    std::vector<uint8_t> before(s_l8, s_l8 + kW * kH);
    Open(folloup::StickyVariant::kS1, 1);
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    // The status bar and the margin outside the card, left of x 16 and above y 60, are Home's own.
    int changed = 0;
    for (int y = 0; y < 60; ++y) {
        for (int x = 0; x < kW; ++x) {
            changed += before[y * kW + x] != s_l8[y * kW + x];
        }
    }
    for (int y = 60; y < kH; ++y) {
        for (int x = 0; x < 12; ++x) {
            changed += before[y * kW + x] != s_l8[y * kW + x];
        }
    }
    Check(changed == 0, "the status bar and the glass's left margin are Home's, untouched by the card (" + N(changed) + " px differ)");
}

// Every state the draft draws, to build/host/sticky for the gate-2 sheet, in the groups the draft lays them out in.

// 2 of 5, the second: the ring on each stop, none, and a finger holding each button.
void SaveRingStates()
{
    Open(folloup::StickyVariant::kS1, 1);
    RingOn(P().words.root);
    SaveFrame("s10_body");
    RingOn(P().close);
    SaveFrame("s10_close");
    RingOn(P().previous);
    SaveFrame("s10_prev");
    RingOn(P().next);
    SaveFrame("s10_next");
    RingOn(nullptr);
    SaveFrame("s10_rest");
    for (int i = 0; i < 3; ++i) {
        lv_obj_t *held = i == 0 ? P().close : i == 1 ? P().previous : P().next;
        RingOn(nullptr);
        lv_obj_add_state(held, LV_STATE_PRESSED);
        Settle();
        SaveFrame(i == 0 ? "s10_press_close" : i == 1 ? "s10_press_prev" : "s10_press_next");
        lv_obj_remove_state(held, LV_STATE_PRESSED);
    }
}

// The ends of the five, and the second kind of words.
void SaveStepStates()
{
    Open(folloup::StickyVariant::kS1, 4);  // 5 of 5, the ring on Next
    RingOn(P().next);
    SaveFrame("s10_last");
    Open(folloup::StickyVariant::kS1, 0);  // 1 of 5
    RingOn(P().next);
    SaveFrame("s10_wrap");
    Open(folloup::StickyVariant::kS1, 2);  // audio only, "No transcript"
    RingOn(P().words.root);
    SaveFrame("s10_audio");
}

// A long note, read: the ring 6 px, three pages.
void SaveLongNote()
{
    Open(folloup::StickyVariant::kS5, 1);
    RingOn(P().words.root);
    SaveFrame("s10_longfocus");
    lv_group_set_editing(lvgl_display::Group(), true);
    Settle();
    SaveFrame("s10_long1");
    Key(P().words.root, LV_KEY_DOWN);
    SaveFrame("s10_long2");
    Key(P().words.root, LV_KEY_DOWN);
    SaveFrame("s10_long3");
    lv_group_set_editing(lvgl_display::Group(), false);
}

// One, none, no card.
void SaveFewStates()
{
    Open(folloup::StickyVariant::kS2);
    RingOn(P().words.root);
    SaveFrame("s10_single_body");
    RingOn(P().close);
    SaveFrame("s10_single_close");
    Open(folloup::StickyVariant::kS3);
    RingOn(P().close);
    SaveFrame("s10_empty");
    Open(folloup::StickyVariant::kS4);
    RingOn(P().close);
    SaveFrame("s10_nocard");
}

// "Transcribing…" at 3 of 5, and the widest.
void SaveWidestStates()
{
    folloup::sticky::Close();
    folloup::Use(folloup::StickyVariant::kS1);
    for (int i = 0; i < 5; ++i) {
        g_with_pending[i] = i == 2 ? kPending : folloup::Sticky().items[i];
    }
    Settle();
    const StickyData pending = {g_with_pending, 5, false, false};
    folloup::sticky::Open(pending);
    folloup::sticky::Step(1);
    folloup::sticky::Step(1);
    Settle();
    RingOn(P().words.root);
    SaveFrame("s10_pending");
    Open(folloup::StickyVariant::kS6, -1);
    RingOn(P().words.root);
    SaveFrame("s10_longest");
    folloup::sticky::Close();
    Open(folloup::StickyVariant::kS1);
}

void SaveStates()
{
    SaveRingStates();
    SaveStepStates();
    SaveLongNote();
    SaveFewStates();
    SaveWidestStates();
}

}  // namespace

int main()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("sticky test: LVGL took no more memory\n");
            return 1;
        }
    }
    lv_tick_set_cb(Ticks);
    lv_display_t *display = lv_display_create(kW, kH);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, s_l8, nullptr, sizeof s_l8, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, Flush);
    lv_display_set_theme(display, nullptr);
    s_keys = lv_indev_create();
    lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(s_keys, [](lv_indev_t *, lv_indev_data_t *data) { data->state = LV_INDEV_STATE_RELEASED; });
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("sticky test: ui or the router did not start\n");
        return 1;
    }
    lv_indev_t *finger = lv_indev_create();
    lv_indev_set_type(finger, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(finger, ReadPointer);
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("sticky test: home did not build\n");
        return 1;
    }
    Settle();
    mkdir("build/host/sticky", 0755);
    s_geo = std::fopen("build/host/sticky/geometry.jsonl", "w");

    TestGeometry();
    TestFootGlyphs();
    TestWalk();
    TestCatcher();
    TestScreenChange();
    TestStepResetsWords();
    TestReading();
    TestWidest();
    TestPageBehind();
    TestLiveReadOnce();
    SaveStates();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("sticky test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
