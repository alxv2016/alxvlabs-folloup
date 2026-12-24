// Host test of Vibe check (components/folloup/vibe.cpp) and the Toast it tells its news with, on LVGL's real objects, the real fonts, the real widgets and the
// real router, on the computer with no board: every state the approved draft (vibe_mock8, and mock 6 for the empty panel and the toast) draws — an idea on the
// Sticky's card with its counter, the ring on each foot button, a long idea open for reading, an audio-only idea with Transcribe, the toast at the foot, the empty
// panel — each drawn as the glass draws it, partial and full, to build/host/vibe/*.pgm for the gate-2 sheet beside the approved draft, and what must hold of them:
// the card's box and its one inset all round, the words' nine whole lines of `title` and the 20 px over the foot, the pages they page into and the last page's
// scroll, the walk and the ring, each action and the outcome toast it tells, the audio-only foot's order, the empty panel and the card's absence, the approved toast
// strings' lines and the Toast's life (FOLLOUP_UI_PORT §10).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/app_shell/screen_home.cpp components/folloup/home.cpp components/folloup/footer.cpp components/folloup/sticky.cpp components/folloup/card.cpp components/folloup/vibe.cpp components/folloup/timeline_page.cpp components/folloup/news.cpp components/folloup/request_button.cpp components/folloup/mock_model.cpp
// Build and run: bash tests/host/run.sh vibe_lvgl

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "app_hooks.h"
#include "design_tokens.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/card.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/mock_model.h"
#include "../../components/folloup/request_button.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/vibe.h"
#include "../../components/widgets/include/widgets/toast.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
int s_success = 0, s_error = 0, s_at_end = 0;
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
void SetKeyReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_key_hook = hook; }
void SetTouchReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_touch_hook = hook; }
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue cue)
{
    s_success += cue == Cue::kSuccess;
    s_error += cue == Cue::kError;
    s_at_end += cue == Cue::kAtEnd;
}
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

// --- The frame as the glass draws it: one bit with its dither (partial), and the four greys (full) ----------------------------------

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

FILE *s_geo = nullptr;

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
std::string TextOf(lv_obj_t *label) { return lv_label_get_text(label); }
bool Hidden(lv_obj_t *o) { return lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN); }

folloup::vibe::Parts P() { return folloup::vibe::PartsNow(); }

// Where the screen's blocks stand, one JSON line a frame, for the gate-2 sheet's spacing overlays.
void SaveBoxes(const std::string &name)
{
    if (s_geo == nullptr) {
        return;
    }
    const folloup::vibe::Parts p = P();
    std::string json = "{\"name\":\"" + name + "\"";
    const auto box = [&](const std::string &key, lv_obj_t *o) {
        if (o == nullptr) {
            return;
        }
        for (lv_obj_t *up = o; up != nullptr; up = lv_obj_get_parent(up)) {
            if (lv_obj_has_flag(up, LV_OBJ_FLAG_HIDDEN)) {
                return;
            }
        }
        const Box b = Coords(o);
        json += ",\"" + key + "\":[" + N(b.x1) + "," + N(b.y1) + "," + N(b.x2) + "," + N(b.y2) + "]";
    };
    if (p.root != nullptr) {
        box("bar", Child(p.root, 0));
        box("title", p.title);
        box("panel", p.card);
        box("date", p.header.date);
        box("counter", p.header.counter);
        box("line", p.header.line.root);
        box("icon", p.header.line.glyph);
        box("time", p.header.line.time);
        box("dot", p.header.line.dot);
        box("dur", p.header.line.duration);
        box("tag", p.header.line.tag);
        box("body", p.words.frame);
        box("words_clip", p.words.root);
        box("reason", p.reason);
        box("lane", p.words.indicator.lane);
        box("empty", p.empty);
        box("empty_icon", p.empty != nullptr ? Child(p.empty, 0) : nullptr);
        box("empty_words", p.empty != nullptr ? Child(p.empty, 1) : nullptr);
        box("delete", p.delete_button);
        box("refresh", p.refresh);
        box("follow", p.follow_up);
        box("follow_tonal", p.follow_up_tonal);
        box("transcribe", p.transcribe);
        box("footer", p.footer);
        const widgets::ToastParts t = widgets::ToastNow();
        box("toast", t.box);
        box("toast_mark", t.mark);
        box("toast_words", t.words);
    }
    json += "}\n";
    std::fputs(json.c_str(), s_geo);
    std::fflush(s_geo);
}

void SaveFrame(const std::string &name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    SavePgm("build/host/vibe/" + name + "_partial.pgm", true);
    SavePgm("build/host/vibe/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

// Vibe check in `variant`, built afresh through the router: Home under it, the screen on top, no ring.
void Open(folloup::IdeasVariant variant)
{
    if (widgets::DialogOpen()) {
        widgets::CloseDialog();
    }
    folloup::sticky::Close();
    folloup::SeedIdeas(7);
    folloup::Use(variant);
    router::PopToRoot();
    Settle();
    router::PushRoute("vibe-check");
    Settle();
}

lv_obj_t *Tile(size_t k) { return widgets::NavFooterTile(P().footer, k); }

void Click(lv_obj_t *obj)
{
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    Settle();
}

// The focus and the ring as a press of UP or DOWN shows them.
void Ring(lv_obj_t *obj)
{
    lv_group_focus_obj(obj);
    lv_obj_add_state(obj, LV_STATE_FOCUS_KEY);
    Settle();
}

void Unring(lv_obj_t *obj) { lv_obj_remove_state(obj, LV_STATE_FOCUS_KEY); }

void UnringAll()
{
    const folloup::vibe::Parts p = P();
    for (lv_obj_t *o : {p.words.root, p.delete_button, p.refresh, p.follow_up, p.follow_up_tonal, p.transcribe}) {
        if (o != nullptr) {
            Unring(o);
        }
    }
}

// The view open for reading, on page `page`: the ring 6 px, UP and DOWN turn.
void Read(int page)
{
    Ring(P().words.root);
    lv_obj_add_state(P().words.root, LV_STATE_EDITED);
    for (int p = 0; p < page; ++p) {
        uint32_t key = LV_KEY_DOWN;
        lv_obj_send_event(P().words.root, LV_EVENT_KEY, &key);
    }
    Settle();
}

void CloseReading()
{
    lv_obj_remove_state(P().words.root, LV_STATE_EDITED);
    Unring(P().words.root);
}

// A button goes down, and a finger lands: the two reads the router's hooks see, as the shell feeds them.
void KeyEdge(bool down)
{
    lv_indev_data_t data{};
    data.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    s_key_hook(s_keys, &data);
}

void KeyDown()
{
    KeyEdge(true);
    KeyEdge(false);
}

std::string Counter() { return TextOf(P().header.counter); }
std::string Words() { return TextOf(P().words.label); }
std::string Date() { return TextOf(P().header.date); }
std::string ToastWords() { return widgets::ToastNow().words != nullptr ? TextOf(widgets::ToastNow().words) : std::string("(no toast)"); }

// The visible stops of the group from `from`, DOWN each time, until it comes round.
std::vector<lv_obj_t *> Walk(lv_obj_t *from)
{
    std::vector<lv_obj_t *> stops;
    lv_group_t *g = lvgl_display::Group();
    lv_group_focus_obj(from);
    do {
        stops.push_back(lv_group_get_focused(g));
        lv_group_focus_next(g);
    } while (lv_group_get_focused(g) != from && stops.size() < 40);
    return stops;
}

bool Same(const std::vector<lv_obj_t *> &a, const std::vector<lv_obj_t *> &b)
{
    return a == b;
}

// Black wherever `obj`'s left 6 px at mid height are: an action button's face (a tonal one is the light dither, which is not).
bool FaceBlack(lv_obj_t *obj)
{
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    const Box b = Coords(obj);
    int black = 0;
    for (int y = (b.y1 + b.y2) / 2 - 2; y <= (b.y1 + b.y2) / 2 + 2; ++y) {
        for (int x = b.x1 + 6; x < b.x1 + 10; ++x) {
            black += s_l8[y * kW + x] == 0;
        }
    }
    return black >= 18;
}

// The strip the spare leaves under the page's last whole line, drawn: white on every page, so the next page's line never shows its top there.
bool SpareBlank()
{
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    const Box band = Coords(P().words.root);
    for (int y = band.y1 + 9 * 36; y <= band.y2; ++y) {
        for (int x = band.x1; x <= band.x2; ++x) {
            if (s_l8[y * kW + x] != 255) {
                return false;
            }
        }
    }
    return true;
}

constexpr int kCardX = 16, kCardY = 132, kCardW = 448, kCardH = 572;
constexpr int kInset = 20, kLine = 36, kStep = 8;  // `title`'s line; nine whole lines a page, the last of one the first of the next

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// The shared card's own numbers (card.h), which the Sticky and Vibe check both stand on.
void TestCard()
{
    namespace card = folloup::card;
    Check(card::kW == 448 && card::kInset == 20 && card::kInnerW == 408 && card::kFootH == 64, "the card is 448 wide, 20 in, 408 inside, its foot 64 high");
    Check(card::FootY(kCardH) == 488, "a 572 high card's foot stands at 488, the 20 inset and the 64 of the buttons from its bottom (" + N(card::FootY(kCardH)) + ")");
    Check(folloup::kGlassH == kH, "the glass's height the screens are measured from is the display's, 800");
    Open(folloup::IdeasVariant::kV1);
    lv_obj_t *plain = widgets::MakePlain(P().card);
    Check(!lv_obj_has_flag(plain, LV_OBJ_FLAG_CLICKABLE) && !lv_obj_has_flag(plain, LV_OBJ_FLAG_SCROLLABLE), "Plain takes no touch and does not scroll");
    lv_obj_delete(plain);
    Check(!lv_obj_has_flag(P().card, LV_OBJ_FLAG_CLICKABLE), "Vibe check's card takes no touch: a catcher is the Sticky's, not its");
}

// The page's blocks and the card's one inset all round, from the approved draft's own rules: the title under the bar, the card `lg` under it down to the footer,
// 20 left, right and bottom, 20 between the words' box and the foot, the corner concentric with the foot's buttons, the edge the light dither at 2 px, no offset.
void TestLayout()
{
    Open(folloup::IdeasVariant::kV1);
    const folloup::vibe::Parts p = P();
    Check(p.root != nullptr, "the route `vibe-check` builds the screen");
    const Box title = Coords(p.title);
    Check(title.x1 == 16 && title.y1 == 60 && title.H() == 48, "the title stands at (16, 60), 48 high (" + N(title.x1) + ", " + N(title.y1) + ", " + N(title.H()) + ")");
    Check(TextOf(p.title) == "Vibe check", "the title is Vibe check, Home's row word");
    const Box card = Coords(p.card);
    Check(card.x1 == kCardX && card.y1 == kCardY && card.W() == kCardW && card.H() == kCardH,
          "the card is 448 by 572 at (16, 132) (" + N(card.x1) + ", " + N(card.y1) + ", " + N(card.W()) + " by " + N(card.H()) + ")");
    Check(card.y1 - title.y2 - 1 == 24, "the card stands `lg` 24 under the title (" + N(card.y1 - title.y2 - 1) + ")");
    Check(card.y2 + 1 == Coords(p.footer).y1, "the card ends where the footer begins (" + N(card.y2 + 1) + " and " + N(Coords(p.footer).y1) + ")");
    Check(card.x1 == 16 && kW - 1 - card.x2 == 16, "the card stands `md` 16 in from the glass's sides, as the Sticky does");
    // The corner and the edge.
    Check(lv_obj_get_style_radius(p.card, LV_PART_MAIN) == 32, "the card's corner is `rounded.2xl`, 32");
    Check(lv_obj_get_style_radius(p.delete_button, LV_PART_MAIN) + kInset == 32, "concentric: the foot's buttons' radius 12 and the 20 inset are the card's 32");
    Check(lv_obj_get_style_border_width(p.card, LV_PART_MAIN) == 2, "the card's edge is 2 px");
    // No offset: the glass beside and under the card is white all along its length.
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    bool white_right = true, white_under = true;
    for (int y = card.y1 + 40; y <= card.y2 - 40; ++y) {
        for (int x = card.x2 + 1; x < kW; ++x) {
            white_right = white_right && s_l8[y * kW + x] == 255;
        }
    }
    for (int x = card.x1 + 40; x <= card.x2 - 40; ++x) {
        white_under = white_under && s_l8[(card.y2 + 1) * kW + x] == 255 && s_l8[(card.y2 + 2) * kW + x] == 255;
    }
    Check(white_right && white_under, "the panel is flat: no offset to its right or under it");
    // The header, from the card's inset.
    const Box date = Coords(p.header.date), counter = Coords(p.header.counter), line = Coords(p.header.line.root);
    Check(date.x1 == card.x1 + kInset && date.y1 == card.y1 + kInset, "the day stands at the card's inset, 20 in and 20 down (" + N(date.x1 - card.x1) + ", " + N(date.y1 - card.y1) + ")");
    Check(Date() == "Today" && lv_obj_get_style_text_font(p.header.date, LV_PART_MAIN) == ui::Font(ui::Type::kCaptionStrong), "the day is `caption-strong`");
    Check(Counter() == "6 of 9" && !Hidden(p.header.counter), "the counter reads 6 of 9: six ideas of the nine the session began with (" + Counter() + ")");
    Check(lv_obj_get_style_text_font(p.header.counter, LV_PART_MAIN) == ui::Font(ui::Type::kCaption), "the counter is `caption`");
    Check(counter.x2 >= card.x2 - kInset - 1 && counter.x2 <= card.x2 - kInset + 1, "the counter ends at the card's right inset (" + N(card.x2 - counter.x2) + ")");
    Check(line.y1 == date.y2 + 1 + 12 && line.W() == 408 && line.H() == 32, "the record line stands `step-gap` 12 under the day, 408 by 32 (" + N(line.y1 - date.y2 - 1) + ")");
    Check(TextOf(p.header.line.time) == "4:20 PM" && TextOf(p.header.line.duration) == "4 s", "the line reads 4:20 PM and 4 s");
    Check(Coords(p.header.line.tag).x2 == card.x2 - kInset && Coords(p.header.line.tag).W() == 80, "the Idea tag is flush with the right inset, 80 wide (" + N(Coords(p.header.line.tag).W()) + ")");
    // The words: nine whole lines of `title`, the view `step-gap` under the line, its box ending 20 over the foot.
    const Box body = Coords(p.words.frame), band = Coords(p.words.root);
    Check(body.x1 == card.x1 + kInset && body.W() == 408, "the words' box is the card's inner width, 408 (" + N(body.W()) + ")");
    Check(body.y1 == line.y2 + 1 + 12, "the words' box stands `step-gap` 12 under the record line (" + N(body.y1 - line.y2 - 1) + ")");
    Check(body.H() == 360 && band.H() == 9 * kLine + 20, "the box is 360 high: nine lines of 36 inside `sm`, and 20 blank under the last (" + N(body.H()) + ", " + N(band.H()) + ")");
    Check(lv_obj_get_style_text_font(p.words.label, LV_PART_MAIN) == ui::Font(ui::Type::kTitle), "the words are `title`, 30 px semibold");
    const Box del = Coords(p.delete_button), refresh = Coords(p.refresh), follow = Coords(p.follow_up);
    Check(del.y1 - body.y2 - 1 == kInset, "the gap above the foot's buttons is the card's inset, 20 (" + N(del.y1 - body.y2 - 1) + ")");
    Check(del.x1 - card.x1 == kInset && card.x2 - follow.x2 == kInset && card.y2 - del.y2 == kInset,
          "the buttons stand the same 20 from the card's left, right and bottom (" + N(del.x1 - card.x1) + ", " + N(card.x2 - follow.x2) + ", " + N(card.y2 - del.y2) + ")");
    Check(del.W() == 64 && del.H() == 64 && refresh.W() == 64 && follow.W() == 64, "the foot's buttons are 64 square");
    Check(follow.x1 - refresh.x2 - 1 == 12, "Refresh and Follow up are `step-gap` 12 apart (" + N(follow.x1 - refresh.x2 - 1) + ")");
    Check(del.x1 < refresh.x1 && Hidden(p.follow_up_tonal) && Hidden(p.transcribe) && !Hidden(p.follow_up), "a transcript idea's foot is Delete, then Refresh and Follow up");
    Check(FaceBlack(p.follow_up), "Follow up is the black action beside a transcript");
    Check(Hidden(p.empty), "the empty panel stays away while there is an idea");
    Check(!widgets::ToastShowing(), "no news, no toast");
    Check(lv_obj_get_style_text_font(p.header.line.time, LV_PART_MAIN) == ui::Font(ui::Type::kCaption), "the line's words are `caption`");
}

// The pages: whole pages of nine whole lines, the last line of one the first of the next, the lane inside the ring, the last page's scroll.
void TestPages()
{
    Open(folloup::IdeasVariant::kV1);
    Check(widgets::TextViewPages(P().words) == 1 && Hidden(P().words.indicator.lane), "a short idea is one page and shows no lane");
    Check(SpareBlank(), "the 20 px under the last whole line are blank");
    Open(folloup::IdeasVariant::kV3);
    const int pages = widgets::TextViewPages(P().words);
    std::printf("vibe test: V3's long idea runs to %d pages (nine lines of `title`, 396 px wide with the lane's room)\n", pages);
    Check(pages >= 2, "a long idea pages (" + N(pages) + " pages)");
    Check(!Hidden(P().words.indicator.lane), "a view of more than a page shows its lane");
    const Box lane = Coords(P().words.indicator.lane), frame = Coords(P().words.frame);
    Check(lane.x1 == 432 && lane.x2 == 439 && lane.x2 <= frame.x2 - 4, "the lane stands inside the view's right edge, 8 clear of the ring (" + N(lane.x1) + " to " + N(lane.x2) + ")");
    Check(widgets::TextViewPage(P().words) == 0, "it opens on page 1");
    Check(SpareBlank(), "page 1's spare is blank");
    Read(1);
    Check(widgets::TextViewPage(P().words) == 1, "DOWN while reading turns to page 2");
    Check(lv_obj_has_state(P().words.root, LV_STATE_EDITED), "the view is open for reading");
    Check(SpareBlank(), "page 2's spare is blank: still nine whole lines a page");
    SaveFrame("v3_read2");
    CloseReading();
    // The last page: the band is scrolled (pages - 1) whole steps, its last line above the strip that covers the spare, the spare blank.
    Read(0);
    for (int back = widgets::TextViewPage(P().words); back > 0; --back) {  // UP to page 1
        uint32_t up = LV_KEY_UP;
        lv_obj_send_event(P().words.root, LV_EVENT_KEY, &up);
    }
    Settle();
    CloseReading();
    const int first_top = Coords(P().words.label).y1;
    Check(first_top == Coords(P().words.root).y1, "the first line stands at the band's top on page 1 (" + N(first_top) + " and " + N(Coords(P().words.root).y1) + ")");
    Read(pages - 1);
    Check(widgets::TextViewPage(P().words) == pages - 1, "it turns to its last page (" + N(widgets::TextViewPage(P().words)) + ")");
    const int scroll = static_cast<int>(lv_obj_get_scroll_y(P().words.root));
    Check(scroll == (pages - 1) * kStep * kLine, "the band is scrolled " + N((pages - 1) * kStep * kLine) + " px on its last page (" + N(scroll) + ")");
    const Box label = Coords(P().words.label), band = Coords(P().words.root);
    Check(label.y1 + (pages - 1) * kStep * kLine == first_top, "the last page begins on a whole line (" + N(label.y1) + ")");
    Check(label.y2 < band.y1 + 9 * kLine, "the last line ends above the strip over the spare (" + N(label.y2) + " < " + N(band.y1 + 9 * kLine) + ")");
    Check(SpareBlank(), "the spare is blank on the last page");
    SaveFrame("v3_read_last");
    uint32_t key = LV_KEY_DOWN;
    lv_obj_send_event(P().words.root, LV_EVENT_KEY, &key);
    Check(widgets::TextViewPage(P().words) == pages - 1, "DOWN past the last page stays on it");
    CloseReading();
    // A new idea starts on its first page.
    Unring(P().words.root);
    Click(P().refresh);
    Check(widgets::TextViewPage(P().words) == 0, "another idea starts back on its first page");
}

// The walk: the words, Delete, Refresh, Follow up and the footer's five; an audio-only idea's Follow up is the grey one and Transcribe follows it.
void TestWalk()
{
    Open(folloup::IdeasVariant::kV1);
    folloup::vibe::Parts p = P();
    lv_group_t *g = lvgl_display::Group();
    Check(lv_group_get_obj_count(g) == 11, "eleven stops are made: the words, the five foot controls (two of them away) and five tiles (" + N(static_cast<int>(lv_group_get_obj_count(g))) + ")");
    lv_obj_t *want[11] = {p.words.root, p.delete_button, p.refresh, p.follow_up, p.follow_up_tonal, p.transcribe, Tile(0), Tile(1), Tile(2), Tile(3), Tile(4)};
    for (uint32_t i = 0; i < 11 && i < lv_group_get_obj_count(g); ++i) {
        Check(lv_group_get_obj_by_index(g, i) == want[i], "stop " + N(static_cast<int>(i)) + " is in order");
    }
    Check(lv_group_get_focused(g) == p.refresh && !lv_obj_has_state(p.refresh, LV_STATE_FOCUS_KEY), "it opens on Refresh with no ring, as the draft shows");
    const std::vector<lv_obj_t *> idea_walk = Walk(p.words.root);
    Check(Same(idea_walk, {p.words.root, p.delete_button, p.refresh, p.follow_up, Tile(0), Tile(1), Tile(2), Tile(3), Tile(4)}),
          "a transcript idea's walk: the words, Delete, Refresh, Follow up, then the footer's five (" + N(static_cast<int>(idea_walk.size())) + " stops)");
    // An audio-only idea.
    Open(folloup::IdeasVariant::kV4);
    p = P();
    g = lvgl_display::Group();
    Check(lv_group_get_focused(g) == p.transcribe && !lv_obj_has_state(p.transcribe, LV_STATE_FOCUS_KEY), "an audio-only idea opens on Transcribe with no ring, as the draft shows");
    const std::vector<lv_obj_t *> audio_walk = Walk(p.words.root);
    Check(Same(audio_walk, {p.words.root, p.delete_button, p.refresh, p.follow_up_tonal, p.transcribe, Tile(0), Tile(1), Tile(2), Tile(3), Tile(4)}),
          "an audio-only idea's walk: the words, Delete, Refresh, Follow up, Transcribe, then the footer's five (" + N(static_cast<int>(audio_walk.size())) + " stops)");
    lv_group_focus_obj(Tile(4));
    lv_group_focus_next(g);
    Check(lv_group_get_focused(g) == p.words.root, "past the last tile it wraps to the words");
    // No idea: only the footer.
    Open(folloup::IdeasVariant::kV6);
    p = P();
    const std::vector<lv_obj_t *> empty_walk = Walk(Tile(0));
    Check(Same(empty_walk, {Tile(0), Tile(1), Tile(2), Tile(3), Tile(4)}), "with no idea the walk is the footer's five (" + N(static_cast<int>(empty_walk.size())) + ")");
    Check(lv_group_get_focused(lvgl_display::Group()) != nullptr, "the group holds a focus");
}

// The audio-only foot: Delete at the left, Refresh, a grey Follow up and a black Transcribe last, 12 apart; and the foot turns back when the transcript is in.
void TestAudioFoot()
{
    Open(folloup::IdeasVariant::kV4);
    const folloup::vibe::Parts p = P();
    const Box del = Coords(p.delete_button), refresh = Coords(p.refresh), tonal = Coords(p.follow_up_tonal), trans = Coords(p.transcribe), card = Coords(p.card);
    Check(!Hidden(p.follow_up_tonal) && !Hidden(p.transcribe) && Hidden(p.follow_up), "an audio-only idea shows the grey Follow up and Transcribe, not the black Follow up");
    Check(del.x1 < refresh.x1 && refresh.x1 < tonal.x1 && tonal.x1 < trans.x1, "the order across is Delete, Refresh, Follow up, Transcribe");
    Check(tonal.x1 - refresh.x2 - 1 == 12 && trans.x1 - tonal.x2 - 1 == 12, "the three on the right are `step-gap` 12 apart");
    Check(card.x2 - trans.x2 == kInset, "Transcribe, last, stands at the card's right inset");
    Check(del.y1 == refresh.y1 && refresh.y1 == tonal.y1 && tonal.y1 == trans.y1, "the four stand on one line");
    Check(FaceBlack(p.transcribe) && !FaceBlack(p.follow_up_tonal), "Transcribe is black and Follow up is grey");
    Check(Words() == "No transcript", "the box says No transcript where none will come (" + Words() + ")");
    Check(lv_obj_get_style_text_font(p.words.label, LV_PART_MAIN) == ui::Font(ui::Type::kBody) && ui::Font(ui::Type::kBody) != ui::Font(ui::Type::kTitle),
          "the words that say there is none are `body`, 30 px regular, a weight under the transcript's `title`");
    Check(!lv_obj_has_state(p.transcribe, LV_STATE_DISABLED) && widgets::DisabledReason(p.transcribe) == nullptr, "with Wi-Fi and Gemini there, Transcribe is enabled and needs no reason");
    const Box line = Coords(p.header.line.root);
    Check(static_cast<const lv_image_dsc_t *>(lv_image_get_src(p.header.line.glyph))->header.h == 18, "the line carries the audio glyph, 26 by 18 (the transcript glyph is 27 high)");
    Check(line.W() == 408, "the line is still 408 wide");
    Check(Counter() == "6 of 9", "the counter still counts six of nine");
}

// Refresh: another idea at random from the rest, never the same, the counter unchanged, no toast. With one idea it changes nothing.
void TestRefresh()
{
    Open(folloup::IdeasVariant::kV1);
    std::string last = Words();
    int different = 0, rounds = 12;
    for (int i = 0; i < rounds; ++i) {
        const int before = folloup::Ideas().shown;
        Click(P().refresh);
        different += folloup::Ideas().shown != before && Words() != last;
        last = Words();
    }
    Check(different == rounds, "Refresh shows a different idea every time (" + N(different) + " of " + N(rounds) + ")");
    Check(Counter() == "6 of 9" && !widgets::ToastShowing(), "Refresh leaves the counter and tells nothing");
    Open(folloup::IdeasVariant::kV2);
    Check(Hidden(P().header.counter), "with one idea the counter is hidden, as on the Sticky");
    const std::string only = Words();
    Click(P().refresh);
    Check(Words() == only && folloup::Ideas().count == 1, "Refresh with one idea changes nothing");
    // The ring follows the audio-only foot: Refresh moves a step left with Transcribe in the foot, and keeps its place in the walk.
    Open(folloup::IdeasVariant::kV1);
    Ring(P().refresh);
    bool saw_audio = false;
    for (int i = 0; i < 20 && !saw_audio; ++i) {
        Click(P().refresh);
        saw_audio = !Hidden(P().transcribe);
    }
    Check(saw_audio, "Refresh reaches the audio-only idea among the six");
    Check(lv_group_get_focused(lvgl_display::Group()) == P().refresh && lv_obj_has_state(P().refresh, LV_STATE_FOCUS_KEY), "the ring stays on Refresh while the foot changes under it");
    Check(Coords(P().refresh).x1 == 228 && Coords(P().follow_up_tonal).x1 == 304 && Coords(P().transcribe).x1 == 380, "the right group stands at x 228, 304 and 380 with Transcribe in it");
    Check(lv_obj_get_style_text_font(P().words.label, LV_PART_MAIN) == ui::Font(ui::Type::kBody), "the audio-only idea's words are `body`");
    for (int i = 0; i < 20 && Hidden(P().follow_up); ++i) {
        Click(P().refresh);
    }
    Check(!Hidden(P().follow_up) && lv_obj_get_style_text_font(P().words.label, LV_PART_MAIN) == ui::Font(ui::Type::kTitle),
          "and back on a transcript idea they are `title` again, as the Sticky's");
}

// Follow up: the idea leaves the deck with its kind kept and the toast says so; the last one leaves the empty panel.
void TestFollowUp()
{
    Open(folloup::IdeasVariant::kV1);
    int ok0 = s_success, bad0 = s_error;
    const std::string was = Words();
    Ring(P().follow_up);
    Click(P().follow_up);
    Check(folloup::Ideas().count == 5 && Counter() == "5 of 9", "Follow up takes the idea out of the deck: 5 of 9 (" + Counter() + ")");
    Check(Words() != was, "another idea stands in its place");
    Check(widgets::ToastShowing() && ToastWords() == "Added to follow-ups", "the toast says Added to follow-ups (" + ToastWords() + ")");
    Check(s_success == ok0 + 1 && s_error == bad0, "a done sounds `sound.success` once");
    const Box toast = Coords(widgets::ToastNow().box), card = Coords(P().card);
    Check(toast.y2 + 1 == card.y2 + 1 - kInset && toast.x1 == 16 && toast.W() == 448, "the toast stands in the foot's place: its foot on the card's inner foot (" + N(toast.y2 + 1) + ", the card's " + N(card.y2 + 1 - kInset) + ")");
    Check(lv_obj_get_group(widgets::ToastNow().box) == nullptr && !lv_obj_has_flag(widgets::ToastNow().box, LV_OBJ_FLAG_CLICKABLE), "the toast is no stop and takes no touch");
    // The toast covers the foot, so the ring comes off the focused button under it and the focus stays.
    Check(lv_group_get_focused(lvgl_display::Group()) == P().follow_up && !lv_obj_has_state(P().follow_up, LV_STATE_FOCUS_KEY),
          "the ring is off Follow up while the toast covers it, and the focus is still on it");
    SaveFrame("v1_followed");
    KeyDown();
    Settle();
    Check(!widgets::ToastShowing(), "the next press takes the outcome away");
    Check(lv_group_get_focused(lvgl_display::Group()) == P().follow_up && lv_obj_has_state(P().follow_up, LV_STATE_FOCUS_KEY),
          "and shows the ring again on the same button");
    Check(folloup::Ideas().count == 5, "the press that shows the ring follows up nothing more");
    // The last idea: the empty panel, the toast kept.
    Open(folloup::IdeasVariant::kV2);
    Ring(P().follow_up);
    Click(P().follow_up);
    Check(folloup::Ideas().count == 0 && !Hidden(P().empty) && Hidden(P().header.date) && Hidden(P().words.frame), "the last idea out leaves the empty panel and nothing of the idea");
    Check(Hidden(P().delete_button) && Hidden(P().refresh) && Hidden(P().follow_up) && Hidden(P().follow_up_tonal) && Hidden(P().transcribe), "and no foot");
    Check(TextOf(Child(P().empty, 1)) == "No ideas to check", "it says No ideas to check (" + TextOf(Child(P().empty, 1)) + ")");
    Check(ToastWords() == "Added to follow-ups", "the toast stays over the empty panel");
    Check(lv_group_get_focused(lvgl_display::Group()) == Tile(0), "the focus lands on the footer's first tile");
    SaveFrame("v6_empty_toast");
}

// Delete asks first, opens on Cancel; Cancel changes nothing; accepted, the idea goes with the toast.
void TestDelete()
{
    Open(folloup::IdeasVariant::kV1);
    Ring(P().delete_button);
    Click(P().delete_button);
    lv_group_t *g = lvgl_display::Group();
    Check(widgets::DialogOpen(), "Delete asks first");
    Check(lv_group_get_obj_count(g) == 2 && lv_group_get_focused(g) == lv_group_get_obj_by_index(g, 0), "the dialog's stops are Cancel and Delete, and it opens on Cancel");
    SaveFrame("v1_dialog");
    Click(lv_group_get_obj_by_index(g, 0));
    Check(!widgets::DialogOpen() && folloup::Ideas().count == 6 && Counter() == "6 of 9", "Cancel closes it and the idea stays");
    Check(lv_group_get_focused(lvgl_display::Group()) == P().delete_button, "focus is back on Delete");
    Click(P().delete_button);
    int ok0 = s_success;
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(!widgets::DialogOpen() && folloup::Ideas().count == 5 && Counter() == "5 of 9", "Delete takes the idea out of the deck: 5 of 9 (" + Counter() + ")");
    Check(widgets::ToastShowing() && ToastWords() == "Idea deleted" && s_success == ok0 + 1, "the toast says Idea deleted, with the success sound (" + ToastWords() + ")");
    SaveFrame("v1_deleted");
    Check(lv_group_get_focused(lvgl_display::Group()) == P().delete_button, "focus is on Delete still");
    Check(!lv_obj_has_state(P().delete_button, LV_STATE_FOCUS_KEY), "the ring is off Delete while the toast covers it");
    KeyDown();
    Settle();
    Check(!widgets::ToastShowing() && lv_obj_has_state(P().delete_button, LV_STATE_FOCUS_KEY) && folloup::Ideas().count == 5,
          "the next press takes the toast away and shows the ring on Delete, and deletes nothing more");
    // It deletes the idea it asked about, by id: another idea on show when the answer comes does not change which one goes.
    Open(folloup::IdeasVariant::kV1);
    const std::string asked = folloup::IdeaAt(folloup::Ideas(), folloup::Ideas().shown).recording_id;
    Click(P().delete_button);
    Check(folloup::ShowAnotherIdea(), "the model puts another idea on show while the dialog is up");
    const std::string now = folloup::IdeaAt(folloup::Ideas(), folloup::Ideas().shown).recording_id;
    Check(now != asked, "another idea is on show now (" + now + ", asked about " + asked + ")");
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    bool asked_left = true, now_left = false;
    for (int i = 0; i < folloup::Ideas().count; ++i) {
        asked_left = asked_left && asked != folloup::IdeaAt(folloup::Ideas(), i).recording_id;
        now_left = now_left || now == folloup::IdeaAt(folloup::Ideas(), i).recording_id;
    }
    Check(folloup::Ideas().count == 5 && asked_left && now_left, "Delete takes " + asked + ", the idea the dialog asked about, and leaves " + now + ", the one on show");
    // The last one by Delete.
    Open(folloup::IdeasVariant::kV2);
    Click(P().delete_button);
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(!Hidden(P().empty) && ToastWords() == "Idea deleted", "the last idea deleted leaves the empty panel with the toast");
    Check(lv_group_get_focused(lvgl_display::Group()) != nullptr && !Hidden(lv_group_get_focused(lvgl_display::Group())), "focus is on something that shows");
}

// The live deck's stand-in (FOLLOUP_UI_PORT §19, Vibe check's deck): its ids are in a buffer a listing writes over, as
// live_model's are, so a pointer into it kept across the dialog would name another recording.
char s_live_ids[3][16];
folloup::IdeaItem s_live_items[3];
folloup::IdeasData s_live_deck;
int s_live_begins = 0;
std::string s_live_removed;

const folloup::IdeasData &LiveRead() { return s_live_deck; }
void LiveBegin() { ++s_live_begins; }
bool LiveAnother() { return false; }
folloup::IdeaWrite LiveRemove(const char *id)
{
    s_live_removed = id;
    return folloup::IdeaWrite::kFailed;  // the deck stays as the test set it; the toast is the refusal's
}
folloup::IdeaWrite LiveFollowUp(const char *) { return folloup::IdeaWrite::kFailed; }

// The live deck as a listing builds it: `count` ideas, ids "rec_<prefix>1" on, the first on show, of `initial`.
void ListLive(char prefix, int count, int initial)
{
    for (int i = 0; i < count; ++i) {
        std::snprintf(s_live_ids[i], sizeof s_live_ids[i], "rec_%c%d", prefix, i + 1);
        s_live_items[i] = {s_live_ids[i], "Today", "9:00 AM", "4 s", folloup::IdeaWords::kTranscript, "An idea"};
    }
    s_live_deck = {true, s_live_items, count, count > 0 ? 0 : -1, initial, false, false, false, {}};
}

// The live deck: a session begins as the screen opens; Delete names the idea it asked about even after a listing
// rebuilt the deck under the dialog; a deck that changes is drawn on top, and left stale under an overlay.
void TestLiveDeck()
{
    static const folloup::LiveIdeas kLive = {LiveRead, LiveBegin, LiveAnother, LiveRemove, LiveFollowUp};
    ListLive('a', 3, 3);
    folloup::SetLiveIdeas(&kLive);
    s_live_begins = 0;
    Open(folloup::IdeasVariant::kV1);
    Check(s_live_begins == 1 && Counter() == "3 of 3",
          "opening Vibe check begins a session: 3 of 3 (" + Counter() + ")");

    Click(P().delete_button);
    ListLive('z', 3, 3);  // a listing lands while the dialog is up, and writes over the ids
    Check(!folloup::vibe::DeckChanged(), "the deck changed under the dialog: not drawn");
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(s_live_removed == "rec_a1",
          "Delete names the idea it asked about, not what the buffer now holds (" + s_live_removed + ")");

    KeyDown();  // the refusal's toast away
    Settle();
    Check(!widgets::ToastShowing(), "the refusal's toast is gone");
    ListLive('a', 2, 3);
    Check(folloup::vibe::DeckChanged() && Counter() == "2 of 3", "on top: drawn at once, 2 of 3 (" + Counter() + ")");
    ListLive('a', 1, 3);
    Check(folloup::vibe::DeckChanged() && Hidden(P().header.counter), "one left: the counter hidden");

    Click(P().delete_button);
    ListLive('a', 2, 4);
    Check(!folloup::vibe::DeckChanged(), "under the dialog: left stale");
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 0));
    Check(!widgets::DialogOpen() && Counter() == "2 of 4",
          "Cancel closes the dialog and the stale deck shows: 2 of 4 (" + Counter() + ")");
    Check(!folloup::vibe::ShowIfStale(), "drawn once: nothing stale after");
    folloup::SetLiveIdeas(nullptr);
}

// What a refused write says: the idea stays and the toast says why, with the error sound.
void TestRefused()
{
    struct Row {
        folloup::IdeasVariant variant;
        bool delete_it;
        const char *words;
        const char *frame;
    };
    const Row rows[] = {
        {folloup::IdeasVariant::kV9, true, "Couldn\xE2\x80\x99t delete the idea. Try again.", "v9_delete_refused"},
        {folloup::IdeasVariant::kV10, false, "Couldn\xE2\x80\x99t add it to follow-ups. Try again.", "v10_follow_refused"},
        {folloup::IdeasVariant::kV11, true, "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.", "v11_delete_no_card"},
        {folloup::IdeasVariant::kV11, false, "Couldn\xE2\x80\x99t add it: no SD card. Insert one and try again.", "v11_follow_no_card"},
    };
    for (const Row &row : rows) {
        Open(row.variant);
        const int bad0 = s_error;
        const std::string was = Words();
        if (row.delete_it) {
            Click(P().delete_button);
            Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
        } else {
            Click(P().follow_up);
        }
        Check(folloup::Ideas().count == 6 && Counter() == "6 of 9" && Words() == was, std::string(row.frame) + ": the idea stays, 6 of 9");
        Check(ToastWords() == row.words, std::string(row.frame) + ": the toast says \"" + row.words + "\" (" + ToastWords() + ")");
        Check(s_error == bad0 + 1, std::string(row.frame) + ": the error sounds once");
        SaveFrame(row.frame);
    }
}

// Transcribe, the request's start: the box says Transcribing… and the wait is the toast, Transcribe is disabled with the wait as its reason, the focus parks on
// Follow up, and a second press does nothing.
void TestTranscribePark()
{
    Open(folloup::IdeasVariant::kV4);
    int ok0 = s_success, bad0 = s_error;
    Ring(P().transcribe);
    Click(P().transcribe);
    Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kStarted, "Transcribe starts the request");
    Check(Words() == "Transcribing\xE2\x80\xA6", "the box says Transcribing\xE2\x80\xA6 (" + Words() + ")");
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", "the wait shows as a toast");
    Check(s_success == ok0 && s_error == bad0, "a wait is silent");
    Check(lv_obj_get_style_text_font(P().words.label, LV_PART_MAIN) == ui::Font(ui::Type::kBody), "\"Transcribing\xE2\x80\xA6\" is in the lighter `body` too");
    // Busy: Transcribe stays in the foot, disabled in the kit's disabled face, and is never focused. The wait toast is its linked reason, the ring parks on Follow up
    // beside it, and the toast covers the foot, so no ring shows.
    Check(!Hidden(P().transcribe) && lv_obj_has_state(P().transcribe, LV_STATE_DISABLED), "Transcribe stays in the foot, disabled, while it runs");
    Check(widgets::DisabledReason(P().transcribe) == widgets::ToastNow().words && widgets::ToastNow().words != nullptr, "the wait toast is its linked reason");
    Check(lv_group_get_focused(lvgl_display::Group()) == P().follow_up_tonal, "the focus waits on Follow up beside it, as Summary's waits on its segment");
    Check(!lv_obj_has_state(P().follow_up_tonal, LV_STATE_FOCUS_KEY) && !lv_obj_has_state(P().transcribe, LV_STATE_FOCUS_KEY), "no ring shows: the wait covers the foot");
    const uint32_t generation = folloup::Ideas().transcribe.generation;
    Click(P().transcribe);
    Check(folloup::Ideas().transcribe.generation == generation && Words() == "Transcribing\xE2\x80\xA6", "a second press while it runs does nothing visible");
    Check(!folloup::StartTranscribe("idea-3"), "the model refuses a second request while one runs, the earlier firmware's guard");
    Check(!FaceBlack(P().transcribe), "the disabled Transcribe is in the disabled face, not the action's black");
    SaveFrame("v4_transcribing");
    // A press shows the ring on the parked button, and the wait stays; the outcome gives the focus back to Transcribe, ringed, and its toast covers the foot again.
    KeyDown();
    Settle();
    Check(widgets::ToastShowing() && lv_obj_has_state(P().follow_up_tonal, LV_STATE_FOCUS_KEY), "a press shows the ring on Follow up and leaves the wait up");
}

// Transcribe, the request's end: the outcome gives the focus back to Transcribe from where it waited, a second try disables it again, a success turns the foot to
// a transcript idea's, and a screen built again after the outcome tells it quietly.
void TestTranscribeReturn()
{
    Open(folloup::IdeasVariant::kV4);
    int ok0 = s_success;
    Ring(P().transcribe);
    Click(P().transcribe);
    const uint32_t generation = folloup::Ideas().transcribe.generation;
    KeyDown();  // the ring shows on the parked Follow up
    Settle();
    Check(folloup::FinishTranscribe(false), "the first transcription ends in failure");
    folloup::vibe::Apply(folloup::Ideas(), folloup::Status());
    Settle();
    Check(!lv_obj_has_state(P().transcribe, LV_STATE_DISABLED) && lv_group_get_focused(lvgl_display::Group()) == P().transcribe,
          "when the request ends Transcribe is enabled again and the focus goes back to it from where it waited");
    Check(!lv_obj_has_state(P().transcribe, LV_STATE_FOCUS_KEY) && widgets::DisabledReason(P().transcribe) == nullptr, "no ring under the outcome's toast, and no reason now");
    Click(P().transcribe);  // asks again: the retry the box's No transcript points to
    Check(lv_obj_has_state(P().transcribe, LV_STATE_DISABLED) && folloup::Ideas().transcribe.generation > generation, "a second try starts a request and disables Transcribe again");
    ok0 = s_success;
    // Success: the transcript is in, Transcribe goes and the focus goes to the black Follow up.
    Check(folloup::FinishTranscribe(true), "the transcription finishes");
    folloup::vibe::Apply(folloup::Ideas(), folloup::Status());
    Settle();
    Check(Words().rfind("Pick up the print", 0) == 0, "the transcript is in the box (" + Words() + ")");
    Check(lv_obj_get_style_text_font(P().words.label, LV_PART_MAIN) == ui::Font(ui::Type::kTitle), "a transcript is `title` again");
    Check(ToastWords() == "Transcript saved" && s_success == ok0 + 1, "the toast says Transcript saved, with the success sound");
    Check(Hidden(P().transcribe) && Hidden(P().follow_up_tonal) && !Hidden(P().follow_up), "the foot turns back to a transcript idea's: the black Follow up, no Transcribe");
    Check(lv_group_get_focused(lvgl_display::Group()) == P().follow_up && !lv_obj_has_state(P().follow_up, LV_STATE_FOCUS_KEY),
          "the focus went to Follow up with it, with no ring under the toast");
    Check(Coords(P().refresh).x1 == 304 && Coords(P().follow_up).x1 == 380, "Refresh and Follow up stand at x 304 and 380 again");
    Check(static_cast<const lv_image_dsc_t *>(lv_image_get_src(P().header.line.glyph))->header.h == 27, "the line carries the transcript glyph now");
    SaveFrame("v4_done");
    // A screen built again after the outcome tells it quietly.
    const int ok1 = s_success;
    router::PopToRoot();
    Settle();
    router::PushRoute("vibe-check");
    Settle();
    Check(!widgets::ToastShowing() && s_success == ok1, "a screen built again after the outcome shows no toast and sounds nothing");
}

// Transcribe's other outcomes: each failure's toast and the foot after it, and a screen built while a request runs, the wait there from the start.
void TestTranscribeOutcome()
{
    struct Row {
        bool limit;
        const char *words;
        const char *frame;
    };
    const Row rows[] = {{false, "Couldn\xE2\x80\x99t transcribe. Try again.", "v4_failed"},
                        {true, "Couldn\xE2\x80\x99t transcribe: Gemini\xE2\x80\x99s at its limit. Try later.", "v4_limit"}};
    for (const Row &row : rows) {
        Open(folloup::IdeasVariant::kV4);
        Click(P().transcribe);
        const int bad1 = s_error;
        Check(folloup::FinishTranscribe(false, row.limit ? folloup::TranscribeFailure::kLimit : folloup::TranscribeFailure::kGeneric), "the transcription ends in failure");
        folloup::vibe::Apply(folloup::Ideas(), folloup::Status());
        Settle();
        Check(ToastWords() == row.words && s_error == bad1 + 1, std::string(row.frame) + ": the toast says \"" + row.words + "\" (" + ToastWords() + ")");
        Check(Words() == "No transcript" && !Hidden(P().transcribe) && !lv_obj_has_state(P().transcribe, LV_STATE_DISABLED),
              std::string(row.frame) + ": the box says No transcript and Transcribe stays, enabled, to try again");
        Check(lv_group_get_focused(lvgl_display::Group()) == P().transcribe, std::string(row.frame) + ": the focus is back on Transcribe, where it was before the press");
        SaveFrame(row.frame);
    }
    // Built while one runs: the wait is there from the start.
    Open(folloup::IdeasVariant::kV5);
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6" && Words() == "Transcribing\xE2\x80\xA6", "V5 opens on the wait, the box saying Transcribing\xE2\x80\xA6");
    Check(lv_obj_has_state(P().transcribe, LV_STATE_DISABLED) && widgets::DisabledReason(P().transcribe) == widgets::ToastNow().words,
          "V5's Transcribe is disabled, the wait toast its linked reason");
    Check(lv_group_get_focused(lvgl_display::Group()) == P().follow_up_tonal, "the screen opens on Follow up, since Transcribe is disabled and never focused");
    SaveFrame("v5_waiting");
    // The wait takes the next press's own job, and stays through it.
    KeyDown();
    Settle();
    Check(widgets::ToastShowing(), "a press does not take a wait away");
}

// A done toast that replaces the wait keeps Transcribe's reason: with a request running and the next idea audio only too, Follow up and Delete each tell their
// news over the wait, and Transcribe, still disabled, links the toast now showing, never the words the wait took away.
void TestReasonAfterToast()
{
    for (const bool by_delete : {false, true}) {
        const std::string what = by_delete ? "Delete" : "Follow up";
        Open(folloup::IdeasVariant::kV5);
        for (const char *id : {"idea-1", "idea-2", "idea-4", "idea-5", "idea-6"}) {
            Check(folloup::SetIdeaAudioOnly(id, true), what + ": " + id + " has no transcript");
        }
        Check(widgets::DisabledReason(P().transcribe) == widgets::ToastNow().words && ToastWords() == "Transcribing\xE2\x80\xA6", what + ": the wait is the reason first");
        if (by_delete) {
            Click(P().delete_button);
            Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
        } else {
            Click(P().follow_up_tonal);
        }
        const std::string want = by_delete ? "Idea deleted" : "Added to follow-ups";
        Check(folloup::Ideas().count == 5 && folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kStarted, what + ": idea-3 is gone and the request still runs");
        Check(ToastWords() == want, what + ": the toast says " + want + " (" + ToastWords() + ")");
        Check(!Hidden(P().transcribe) && lv_obj_has_state(P().transcribe, LV_STATE_DISABLED), what + ": Transcribe stays, disabled, for the next audio-only idea");
        Check(widgets::DisabledReason(P().transcribe) != nullptr && widgets::DisabledReason(P().transcribe) == widgets::ToastNow().words,
              what + ": its reason is the toast now showing, not the wait's deleted words");
    }
}

// An outcome toast that replaced the wait goes at the next press, and the transcription still runs: "Transcribing…" shows again, and a busy Transcribe has its
// reason on screen, the wait's own words. Without the screen's word that the outcome went, the toast is gone and the reason with it.
void TestWaitAgain()
{
    for (const bool by_delete : {false, true}) {
        const std::string what = by_delete ? "Delete" : "Follow up";
        Open(folloup::IdeasVariant::kV5);
        for (const char *id : {"idea-1", "idea-2", "idea-4", "idea-5", "idea-6"}) {
            Check(folloup::SetIdeaAudioOnly(id, true), what + ": " + id + " has no transcript");
        }
        if (by_delete) {
            Click(P().delete_button);
            Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
        } else {
            Click(P().follow_up_tonal);
        }
        const std::string want = by_delete ? "Idea deleted" : "Added to follow-ups";
        Check(ToastWords() == want && folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kStarted, what + ": the outcome toast replaces the wait, the request runs on");
        KeyDown();
        Settle();
        Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", what + ": at the next press the wait shows again (" + ToastWords() + ")");
        Check(lv_obj_has_state(P().transcribe, LV_STATE_DISABLED) && widgets::DisabledReason(P().transcribe) != nullptr &&
                  widgets::DisabledReason(P().transcribe) == widgets::ToastNow().words,
              what + ": the busy Transcribe's reason is the wait's words");
        if (!by_delete) {
            SaveFrame("v5_wait_again");
        }
        // A press leaves the wait up, and a request that ended meanwhile is not told again.
        KeyDown();
        Settle();
        Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6", what + ": a press does not take the wait away again");
        Check(folloup::FinishTranscribe(true), what + ": the transcription finishes");
        folloup::vibe::Apply(folloup::Ideas(), folloup::Status());
        Settle();
        Check(ToastWords() == "Transcript saved", what + ": the outcome of the request replaces the wait (" + ToastWords() + ")");
        KeyDown();
        Settle();
        Check(!widgets::ToastShowing(), what + ": a request that has ended leaves no wait to show again");
    }
}

// The last idea leaving during a busy transcription: the empty panel is clean — Transcribe hidden and not disabled, no reason, the focus on a stop that shows — and
// the request's end after it changes nothing there.
void TestEmptyWhileBusy()
{
    Open(folloup::IdeasVariant::kV5);
    while (folloup::Ideas().count > 0) {
        const folloup::IdeasData &data = folloup::Ideas();
        Check(folloup::FollowUpIdea(folloup::IdeaAt(data, data.shown).recording_id) == folloup::IdeaWrite::kDone, "an idea follows up and leaves the deck");
    }
    folloup::vibe::Apply(folloup::Ideas(), folloup::Status());
    Settle();
    const auto clean = [](const std::string &when) {
        const folloup::vibe::Parts p = P();
        Check(!Hidden(p.empty) && Hidden(p.transcribe) && !lv_obj_has_state(p.transcribe, LV_STATE_DISABLED), when + ": the empty panel shows, Transcribe hidden and not disabled");
        Check(widgets::DisabledReason(p.transcribe) == nullptr, when + ": no reason is linked");
        lv_obj_t *focused = lv_group_get_focused(lvgl_display::Group());
        Check(focused != nullptr && !Hidden(focused), when + ": the focus is on a stop that shows");
    };
    Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kStarted, "the request runs on with no idea left");
    clean("while it runs");
    Check(folloup::FinishTranscribe(false), "the request ends with its idea gone");
    folloup::vibe::Apply(folloup::Ideas(), folloup::Status());
    Settle();
    clean("after it ends");
}

// A request that ends into a state where Transcribe still cannot work: the focus stays on Follow up, Transcribe stays disabled, and its reason is now the words
// box's cause line, no longer the wait.
void TestBlockedEnding()
{
    const struct {
        bool wifi, gemini;
        const char *cause;
    } rows[] = {{false, true, "To transcribe it, connect to Wi-Fi."}, {true, false, "To transcribe it, add Gemini\xE2\x80\x99s key on the FolloUp setup page."}};
    for (const auto &row : rows) {
        Open(folloup::IdeasVariant::kV5);
        folloup::SetIdeasLink(row.wifi, row.gemini);
        Check(folloup::FinishTranscribe(false), "the request ends in failure");
        folloup::vibe::Apply(folloup::Ideas(), folloup::Status());
        Settle();
        const folloup::vibe::Parts p = P();
        const std::string who = row.wifi ? "no Gemini" : "no Wi-Fi";
        Check(Words() == "No transcript" && TextOf(p.reason) == row.cause && !Hidden(p.reason), who + ": the box says No transcript and the cause under it (" + Words() + " / " + TextOf(p.reason) + ")");
        Check(lv_obj_has_state(p.transcribe, LV_STATE_DISABLED) && widgets::DisabledReason(p.transcribe) == p.reason, who + ": Transcribe stays disabled, the cause its reason");
        Check(lv_group_get_focused(lvgl_display::Group()) == p.follow_up_tonal, who + ": the focus stays on Follow up, not given back to a disabled Transcribe");
        Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again.", who + ": the failure's toast shows (" + ToastWords() + ")");
    }
}

// Transcribe with no Gemini or no Wi-Fi: it stays in place, disabled, and the box says why under "No transcript", the words linked as its reason.
void TestNoTranscribe()
{
    const struct {
        folloup::IdeasVariant variant;
        const char *cause;
        const char *frame;
    } rows[] = {{folloup::IdeasVariant::kV12, "To transcribe it, add Gemini\xE2\x80\x99s key on the FolloUp setup page.", "v12_no_gemini"},
                {folloup::IdeasVariant::kV13, "To transcribe it, connect to Wi-Fi.", "v13_no_wifi"}};
    for (const auto &row : rows) {
        Open(row.variant);
        const folloup::vibe::Parts p = P();
        Check(Words() == "No transcript" && !Hidden(p.reason) && TextOf(p.reason) == row.cause,
              std::string(row.frame) + ": the box says No transcript, and under it \"" + row.cause + "\" (" + Words() + " / " + TextOf(p.reason) + ")");
        Check(!Hidden(p.transcribe) && lv_obj_has_state(p.transcribe, LV_STATE_DISABLED), std::string(row.frame) + ": Transcribe stays in place, disabled");
        Check(widgets::DisabledReason(p.transcribe) == p.reason, std::string(row.frame) + ": the cause is its linked reason");
        // Half of `body`'s 40 px line stands between the two boxes, and the cause is the same type, in the words' own width.
        const int body_line = ui::LineBox(ui::Type::kBody);
        Check(Coords(p.reason).y1 - Coords(p.words.label).y2 - 1 == body_line / 2 && body_line / 2 == 20,
              std::string(row.frame) + ": a half-line gap, 20 px, stands between No transcript and its cause (" + N(Coords(p.reason).y1 - Coords(p.words.label).y2 - 1) + ")");
        Check(Coords(p.reason).x1 == Coords(p.words.label).x1 && Coords(p.reason).W() == Coords(p.words.label).W(),
              std::string(row.frame) + ": the cause stands in the same column as No transcript");
        Check(!FaceBlack(p.transcribe), std::string(row.frame) + ": it is in the disabled face, not the action's black");
        Check(lv_group_get_focused(lvgl_display::Group()) == p.follow_up_tonal, std::string(row.frame) + ": the screen opens on Follow up, Transcribe never focused");
        Check(lv_obj_get_style_text_font(p.words.label, LV_PART_MAIN) == ui::Font(ui::Type::kBody) && lv_obj_get_style_text_font(p.reason, LV_PART_MAIN) == ui::Font(ui::Type::kBody),
              std::string(row.frame) + ": the words and the cause are both `body`");
        Check(widgets::TextViewPages(p.words) == 1, std::string(row.frame) + ": the words fit the one page (" + N(widgets::TextViewPages(p.words)) + ")");
        Check(Coords(p.reason).y2 < Coords(p.words.root).y1 + 9 * kLine, std::string(row.frame) + ": and the cause ends above the strip over the spare (" + N(Coords(p.reason).y2) + ")");
        Check(!folloup::StartTranscribe("idea-3"), std::string(row.frame) + ": the model refuses to start a transcription");
        SaveFrame(row.frame);
        const std::vector<lv_obj_t *> walk = Walk(p.words.root);
        Check(Same(walk, {p.words.root, p.delete_button, p.refresh, p.follow_up_tonal, Tile(0), Tile(1), Tile(2), Tile(3), Tile(4)}),
              std::string(row.frame) + ": the walk skips the disabled Transcribe (" + N(static_cast<int>(walk.size())) + " stops)");
    }
    // A transcript idea has no cause line: Transcribe is not in its foot.
    Open(folloup::IdeasVariant::kV12);
    for (int i = 0; i < 20 && Hidden(P().follow_up); ++i) {
        Click(P().refresh);
    }
    Check(Hidden(P().transcribe) && Hidden(P().reason) && Words().find("To transcribe it") == std::string::npos, "an idea with its transcript shows no cause line and no Transcribe");
    Check(widgets::DisabledReason(P().transcribe) == nullptr, "and no reason is linked");
}

// The empty panel and the card's absence: the full panel, the bulb over its line, centred; no foot.
void TestEmpty()
{
    const struct {
        folloup::IdeasVariant variant;
        const char *words;
        const char *frame;
        bool slashed;
    } rows[] = {{folloup::IdeasVariant::kV6, "No ideas to check", "v6_empty", false}, {folloup::IdeasVariant::kV7, "No SD card", "v7_no_card", true}};
    for (const auto &row : rows) {
        Open(row.variant);
        const folloup::vibe::Parts p = P();
        Check(!Hidden(p.empty) && Hidden(p.header.date) && Hidden(p.header.counter) && Hidden(p.header.line.root) && Hidden(p.words.frame), std::string(row.frame) + ": the empty panel shows and the idea does not");
        Check(TextOf(Child(p.empty, 1)) == row.words, std::string(row.frame) + ": the line reads \"" + row.words + "\" (" + TextOf(Child(p.empty, 1)) + ")");
        const Box bulb = Coords(Child(p.empty, 0)), words = Coords(Child(p.empty, 1)), card = Coords(p.card);
        Check(bulb.W() == 38 && bulb.H() == 56, std::string(row.frame) + ": the bulb is 38 by 56 of ink at a 64 px art box (" + N(bulb.W()) + " by " + N(bulb.H()) + ")");
        Check(words.y1 - bulb.y2 - 1 == 12, std::string(row.frame) + ": the line stands `step-gap` 12 under the bulb (" + N(words.y1 - bulb.y2 - 1) + ")");
        const int over = bulb.y1 - card.y1, under = card.y2 - words.y2;
        Check(std::abs(over - under) <= 2, std::string(row.frame) + ": the stack is centred in the full panel (" + N(over) + " over, " + N(under) + " under)");
        Check(std::abs((bulb.x1 + bulb.x2) - (card.x1 + card.x2)) <= 1, std::string(row.frame) + ": the bulb is centred across the panel");
        Check(lv_obj_get_style_text_font(Child(p.empty, 1), LV_PART_MAIN) == ui::Font(ui::Type::kCaption), std::string(row.frame) + ": the line is `caption`");
        Check(Hidden(p.delete_button) && Hidden(p.refresh) && Hidden(p.follow_up) && Hidden(p.transcribe), std::string(row.frame) + ": no foot");
        const bool mic_slashed = static_cast<const lv_image_dsc_t *>(lv_image_get_src(Child(Child(p.footer, 0), 0)))->header.w == 37;
        Check(mic_slashed == row.slashed, std::string(row.frame) + ": the mic is " + (row.slashed ? "slashed with no card" : "plain with one"));
        Check(!widgets::ToastShowing(), std::string(row.frame) + ": no toast");
        SaveFrame(row.frame);
    }
}

// The extremes: 99 of 99, the widest date, time and length.
void TestExtremes()
{
    Open(folloup::IdeasVariant::kV8);
    const Box card = Coords(P().card), counter = Coords(P().header.counter), date = Coords(P().header.date), line = Coords(P().header.line.root);
    Check(Counter() == "99 of 99" && counter.x2 <= card.x2 - kInset + 1, "the counter reads 99 of 99 and stays in the card (" + Counter() + ")");
    Check(counter.x1 > date.x2 + 16, "the widest day, Wed 26 Nov 2025, leaves the counter 16 px clear (" + N(counter.x1 - date.x2 - 1) + ")");
    Check(TextOf(P().header.line.time) == "10:42 AM" && TextOf(P().header.line.duration) == "10 s", "the widest line reads 10:42 AM and 10 s");
    Check(Coords(P().header.line.duration).x2 < Coords(P().header.line.tag).x1, "the length leaves the tag clear (" + N(Coords(P().header.line.tag).x1 - Coords(P().header.line.duration).x2 - 1) + ")");
    Check(line.W() == 408, "the line is the card's inner width");
    // 99 ideas, each deleted in turn: the count steps down, the repeat never runs out of the one it holds.
    Click(P().refresh);
    Check(folloup::Ideas().count == 99, "Refresh with 99 changes nothing in the count");
    SaveFrame("v8_extremes");
}

// Home's third row opens the route, and the footer's Home pops back.
void TestRoute()
{
    folloup::sticky::Close();
    router::PopToRoot();
    Settle();
    folloup::Use(folloup::IdeasVariant::kV1);
    Check(P().root == nullptr, "Vibe check is not up before it is opened");
    lv_obj_t *row = folloup::home::Row(2);
    lv_obj_send_event(row, LV_EVENT_CLICKED, nullptr);
    Settle();
    Check(P().root != nullptr, "Home's third row, Vibe check, opens the route");
    const std::vector<lv_obj_t *> stops = Walk(P().words.root);
    Check(!stops.empty() && stops.back() == Tile(4), "the footer's five come last");
    Click(Tile(4));
    Check(P().root == nullptr, "the footer's Home returns to Home");
}

// The sentences the approved table gives as toasts, as the toast sets them at 26 px: how many lines each takes of the three. None is cut, none needs a fourth.
void TestWordsFit()
{
    Open(folloup::IdeasVariant::kV1);
    const char *toasts[] = {"Idea deleted",
                            "Couldn\xE2\x80\x99t delete the idea. Try again.",
                            "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.",
                            "Added to follow-ups",
                            "Couldn\xE2\x80\x99t add it to follow-ups. Try again.",
                            "Couldn\xE2\x80\x99t add it: no SD card. Insert one and try again.",
                            "Transcribing\xE2\x80\xA6",
                            "Transcript saved",
                            "Couldn\xE2\x80\x99t transcribe. Try again.",
                            "Couldn\xE2\x80\x99t transcribe: Gemini\xE2\x80\x99s at its limit. Try later."};
    for (const char *words : toasts) {
        const int lines = widgets::ToastLinesFor(words);
        std::printf("vibe test: toast \"%s\" takes %d line(s) of the three\n", words, lines);
        Check(lines >= 1 && lines <= widgets::kToastMaxLines, std::string("\"") + words + "\" fits the three lines (" + N(lines) + ")");
    }
    // The other approved words, measured where they are drawn.
    const char *dates[] = {"Today", "Yesterday", "Sat 28 Nov", "Wed 26 Nov 2025"};
    for (const char *d : dates) {
        Check(ui::TextWidth(ui::Type::kCaptionStrong, d) + 16 + ui::TextWidth(ui::Type::kCaption, "99 of 99") <= 408, std::string("the day \"") + d + "\" and the widest counter share the 408 px line");
    }
    Check(ui::TextWidth(ui::Type::kCaption, "No ideas to check") <= 408, "the empty line fits the panel on one line (" + N(ui::TextWidth(ui::Type::kCaption, "No ideas to check")) + " px)");
    Check(ui::TextWidth(ui::Type::kLabel, "Delete this idea?") <= 384, "the dialog's title fits its 384 px on one line (" + N(ui::TextWidth(ui::Type::kLabel, "Delete this idea?")) + " px)");
    Check(ui::TextWidth(ui::Type::kBody, "Transcribing\xE2\x80\xA6") <= 392, "\"Transcribing\xE2\x80\xA6\" fits the words' box on one line in `body`");
    Check(ui::TextWidth(ui::Type::kBody, "No transcript") <= 392, "\"No transcript\" fits the words' box on one line in `body`");
}

// The remaining frames the draft draws: the ring on each foot button, the idea at rest.
void SaveRest()
{
    Open(folloup::IdeasVariant::kV1);
    SaveFrame("v1_rest");
    Ring(P().refresh);
    SaveFrame("v1_ring_refresh");
    Unring(P().refresh);
    Ring(P().delete_button);
    SaveFrame("v1_ring_delete");
    Unring(P().delete_button);
    Ring(P().follow_up);
    SaveFrame("v1_ring_follow");
    UnringAll();
    Ring(P().words.root);
    SaveFrame("v1_ring_words");
    UnringAll();
    Open(folloup::IdeasVariant::kV2);
    SaveFrame("v2_one");
    Open(folloup::IdeasVariant::kV3);
    Read(0);
    SaveFrame("v3_read1");
    CloseReading();
    Open(folloup::IdeasVariant::kV4);
    Ring(P().transcribe);
    SaveFrame("v4_ring_transcribe");
    Unring(P().transcribe);
    Ring(P().follow_up_tonal);
    SaveFrame("v4_ring_follow");
    UnringAll();
    Ring(P().refresh);
    SaveFrame("v4_ring_refresh");
    UnringAll();
    Ring(P().delete_button);
    SaveFrame("v4_ring_delete");
    UnringAll();
    Open(folloup::IdeasVariant::kV4);
    SaveFrame("v4_rest");
}

void RunChecks()
{
    TestCard();
    TestLayout();
    TestPages();
    TestWalk();
    TestAudioFoot();
    TestRefresh();
    TestFollowUp();
    TestDelete();
    TestRefused();
    TestTranscribePark();
    TestTranscribeReturn();
    TestTranscribeOutcome();
    TestReasonAfterToast();
    TestWaitAgain();
    TestEmptyWhileBusy();
    TestBlockedEnding();
    TestNoTranscribe();
    TestEmpty();
    TestExtremes();
    TestRoute();
    TestWordsFit();
    TestLiveDeck();
    SaveRest();
}

}  // namespace

int main()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("vibe test: LVGL took no more memory\n");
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
        std::printf("vibe test: ui or the router did not start\n");
        return 1;
    }
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("vibe test: home did not build\n");
        return 1;
    }
    static const router::Route kRoutes[] = {{"vibe-check", router::NoParam<folloup::vibe::Make>}};
    router::AddRoutes({kRoutes, 1});
    Settle();
    mkdir("build/host/vibe", 0755);
    s_geo = std::fopen("build/host/vibe/geometry.jsonl", "w");

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("vibe test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
