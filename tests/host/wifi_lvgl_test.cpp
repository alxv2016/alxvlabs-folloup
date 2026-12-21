// Host test of Wi-Fi (components/folloup/wifi.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router, the kit's keyboard and Toast, on the computer with no board:
// every state the approved draft draws — the list at rest, a row ringed, the second page, a long name at rest and paging, the keyboard a secured network opens, an open network chosen,
// the wait, the joined and the refused toasts, Disconnect, and each empty state with its Connect disabled — drawn as the glass draws it, partial and full, to build/host/wifi/*.pgm for the
// gate-2 sheet beside the approved mock, and what must hold of them: the column and its gaps, the rows' marks, the walk and where it opens, five a page, the keyboard's one step (Cancel
// discards, Connect joins at once), an open network, each toast with its sound, Connect's disabled reason, the long name's pass, news that lands under a covering screen, the shared radio,
// the footer's tile and the model's writes (FOLLOUP_UI_PORT §16).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp components/app_hooks/app_hooks.cpp components/app_shell/screen_home.cpp components/folloup/home.cpp components/folloup/footer.cpp components/folloup/sticky.cpp components/folloup/card.cpp components/folloup/wifi.cpp components/folloup/empty_block.cpp components/folloup/news.cpp components/folloup/request_button.cpp components/folloup/mock_model.cpp
// Build and run: bash tests/host/run.sh wifi_lvgl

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
#include "../../components/folloup/empty_block.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/mock_model.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/wifi.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace fw = folloup::wifi;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
lv_indev_t *s_touch = nullptr;
lv_point_t s_point = {0, 0};
bool s_finger = false;
int s_success = 0, s_error = 0;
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

// Time passes with nothing pressed: the paging of a long name steps on its own clock.
void Wait(uint32_t ms)
{
    for (uint32_t done = 0; done < ms; done += 50) {
        s_ms += 50;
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
lv_group_t *G() { return lvgl_display::Group(); }
fw::Parts P() { return fw::PartsNow(); }

// The boxes of one frame as one JSON line, for the gate-2 sheet's spacing overlays: a part that is hidden, or stands in a hidden one, is left out.
struct Boxes {
    std::string json;
    void Add(const std::string &key, lv_obj_t *o)
    {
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
    }
};

void SaveBoxes(const std::string &name)
{
    const fw::Parts p = P();
    if (s_geo == nullptr || p.root == nullptr) {
        return;
    }
    Boxes boxes{"{\"name\":\"" + name + "\""};
    boxes.Add("bar", p.bar);
    boxes.Add("title", p.title);
    boxes.Add("host", p.host);
    for (int i = 0; i < p.row_count; ++i) {
        boxes.Add("row" + N(i), p.rows[i]);
    }
    boxes.Add("empty", p.empty);
    boxes.Add("count", p.count);
    boxes.Add("scan", p.scan);
    boxes.Add("connect", p.connect);
    boxes.Add("footer", p.footer);
    const widgets::ToastParts toast = widgets::ToastNow();
    boxes.Add("toast", toast.box);
    boxes.Add("toast_mark", toast.mark);
    boxes.Add("toast_words", toast.words);
    boxes.json += "}\n";
    std::fputs(boxes.json.c_str(), s_geo);
    std::fflush(s_geo);
}

void SaveFrame(const std::string &name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    SavePgm("build/host/wifi/" + name + "_partial.pgm", true);
    SavePgm("build/host/wifi/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

using folloup::ConnectFailure;
using folloup::ConnectPhase;
using folloup::ScanPhase;
using folloup::ScanResult;
using folloup::WifiVariant;

// Wi-Fi in `variant`, built afresh through the router: Home under it, the screen on top, no ring.
void Open(WifiVariant variant)
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    router::DismissOverlays();
    folloup::sticky::Close();
    folloup::Use(variant);
    router::PopToRoot();
    Settle();
    router::PushRoute("settings.wifi");
    Settle();
}

// The control focused and ringed as a press of UP or DOWN shows it.
void Ring(lv_obj_t *obj)
{
    lv_group_focus_obj(obj);
    lv_obj_add_state(obj, LV_STATE_FOCUS_KEY);
    Settle();
}

void Click(lv_obj_t *obj)
{
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    Settle();
}

// The touch panel's read, through the router's hook as the shell feeds it.
void ReadTouch(lv_indev_t *indev, lv_indev_data_t *data)
{
    data->point = s_point;
    data->state = s_finger ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (s_touch_hook != nullptr) {
        s_touch_hook(indev, data);
    }
}

void Finger(int32_t x, int32_t y, bool down)
{
    s_point = {x, y};
    s_finger = down;
    s_ms += 10;
    lv_indev_read(s_touch);
    lv_timer_handler();
}

void Tap(const Box &box)
{
    Finger((box.x1 + box.x2) / 2, (box.y1 + box.y2) / 2, true);
    Settle();
    Finger((box.x1 + box.x2) / 2, (box.y1 + box.y2) / 2, false);
    Settle();
}

void KeyDown()
{
    for (const bool down : {true, false}) {
        lv_indev_data_t data{};
        data.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        s_key_hook(s_keys, &data);
    }
    Settle();
}

void Down()
{
    lv_group_focus_next(G());
    Settle();
}
void Up()
{
    lv_group_focus_prev(G());
    Settle();
}

lv_obj_t *Tile(size_t k) { return widgets::NavFooterTile(P().footer, k); }
std::string ToastWords() { return widgets::ToastNow().words != nullptr ? TextOf(widgets::ToastNow().words) : std::string("(no toast)"); }
bool Ringed(lv_obj_t *o) { return lv_obj_has_state(o, LV_STATE_FOCUS_KEY); }
bool Disabled(lv_obj_t *o) { return lv_obj_has_state(o, LV_STATE_DISABLED); }
bool Chosen(lv_obj_t *row) { return lv_obj_has_state(row, LV_STATE_CHECKED); }
std::string Label(lv_obj_t *button) { return TextOf(Child(button, 0)); }
std::string NameOf(lv_obj_t *row) { return TextOf(widgets::NetworkLineName(row)); }
const folloup::WifiData &D() { return folloup::Wifi(); }

// The stops, as the group holds them.
std::vector<lv_obj_t *> Stops()
{
    std::vector<lv_obj_t *> out;
    for (uint32_t i = 0; i < lv_group_get_obj_count(G()); ++i) {
        out.push_back(lv_group_get_obj_by_index(G(), i));
    }
    return out;
}

bool Same(const std::vector<lv_obj_t *> &a, const std::vector<lv_obj_t *> &b)
{
    return a == b;
}

// The walk the screen must have: the rows of the list, Scan, Connect, then the five tiles.
std::vector<lv_obj_t *> WalkOf(bool connect)
{
    const fw::Parts p = P();
    std::vector<lv_obj_t *> walk;
    for (int i = 0; i < p.row_count; ++i) walk.push_back(p.rows[i]);
    walk.push_back(p.scan);
    if (connect) walk.push_back(p.connect);
    for (size_t k = 0; k < 5; ++k) walk.push_back(Tile(k));
    return walk;
}

// The ink of a region: the box of its black pixels in the frame as the glass draws it.
Box Ink(int x1, int y1, int x2, int y2)
{
    Box ink{x2, y2, x1, y1};
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    for (int y = y1; y <= y2; ++y) {
        for (int x = x1; x <= x2; ++x) {
            if (!lvgl_display::OneBitWhite(s_l8[y * kW + x], kH - 1 - y, x)) {
                ink.x1 = x < ink.x1 ? x : ink.x1;
                ink.y1 = y < ink.y1 ? y : ink.y1;
                ink.x2 = x > ink.x2 ? x : ink.x2;
                ink.y2 = y > ink.y2 ? y : ink.y2;
            }
        }
    }
    return ink;
}

// Whether the glass draws any ink in the region.
bool HasInk(int x1, int y1, int x2, int y2)
{
    const Box ink = Ink(x1, y1, x2, y2);
    return ink.x1 <= ink.x2;
}

// The toast on show stands with its foot on Scan and Connect's foot, `xl` over the tiles, and covers both whole: no row of either button lies above it, and none shows outside it.
void CheckCoversFoot(const std::string &who)
{
    const Box toast = Coords(widgets::ToastNow().box), scan = Coords(P().scan), connect = Coords(P().connect);
    Check(toast.y2 == scan.y2 && toast.y2 == connect.y2 && toast.y2 + 1 + dt::kSpacingXl == 720, who + ": the toast's foot is the buttons' foot, y 688 (" + N(toast.y1) + ".." + N(toast.y2) + ")");
    Check(toast.x1 <= scan.x1 && toast.x2 >= connect.x2 && toast.y1 <= scan.y1 && toast.y1 <= connect.y1, who + ": the toast covers Scan and Connect whole");
    Check(toast.y1 <= scan.y1 || !HasInk(scan.x1, scan.y1, connect.x2, toast.y1 - 1), who + ": no button shows outside it");
}

// How many timers LVGL holds: a long name's pass is one while it runs.
int Timers()
{
    int n = 0;
    for (lv_timer_t *t = lv_timer_get_next(nullptr); t != nullptr; t = lv_timer_get_next(t)) {
        ++n;
    }
    return n;
}

// An empty screen standing in for the routes the footer's other tiles open.
std::unique_ptr<router::Screen> StandIn()
{
    return router::MakeScreen([](lv_obj_t *root, lv_group_t *, void *) { ui::StyleScreen(root); });
}

// The keyboard a secured network opened: its stops end in Cancel and the action.
lv_obj_t *KeyCancel() { return lv_group_get_obj_by_index(G(), lv_group_get_obj_count(G()) - 2); }
lv_obj_t *KeyAction() { return lv_group_get_obj_by_index(G(), lv_group_get_obj_count(G()) - 1); }
bool KeyboardUp() { return router::OverlayOpen() && fw::Input() != nullptr; }

void Type(const char *text)
{
    for (const char *c = text; *c != '\0'; ++c) {
        widgets::InputAppend(*fw::Input(), *c);
    }
    widgets::KeyboardTextChanged(lv_screen_active());
    Settle();
}

// The toast's words when the sentence fits three lines, else the one with "the network".
std::string Sentence(const std::string &before, const std::string &ssid, const std::string &after)
{
    const std::string full = before + ssid + after;
    return widgets::ToastLinesFor(full.c_str()) > widgets::kToastMaxLines ? before + "the network" + after : full;
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// The column at rest: the title under the bar at the column's x, five rows from y 148 each 64 apart by 80, the count under the band, Scan and Connect over the tiles; the walk and where it opens.
void TestLayout()
{
    Open(WifiVariant::kW1);
    const fw::Parts p = P();
    Check(router::Depth() == 2 && p.root != nullptr, "Wi-Fi is on top of Home");
    const Box title = Coords(p.title);
    Check(TextOf(p.title) == "Wi-Fi" && title.x1 == 24 && title.y1 == 68 && title.H() == 48, "the title stands at the column's x, 24, `lg` under the status bar at y 68 (" + N(title.x1) + ", " + N(title.y1) + ")");
    Check(p.row_count == 6, "W1 lists six networks (" + N(p.row_count) + ")");
    for (int i = 0; i < 5; ++i) {
        const Box row = Coords(p.rows[i]);
        Check(row.x1 == 24 && row.W() == 432 && row.H() == 64 && row.y1 == 148 + 80 * i, "row " + N(i) + " is 432 by 64 at x 24, y " + N(148 + 80 * i) + ", 16 under the one before (" + N(row.x1) + ", " + N(row.y1) + ")");
    }
    Check(widgets::ListViewPages(p.list) == 2 && widgets::ListViewPage(p.list) == 0, "six networks are two pages of five, the first showing");
    Check(Coords(p.rows[4]).y2 == 531, "five rows end at y 531");
    const Box count = Coords(p.count), scan = Coords(p.scan), connect = Coords(p.connect), footer = Coords(p.footer);
    Check(!Hidden(p.count) && TextOf(p.count) == "6 networks found" && count.x1 == 24 && count.y1 == 552 && count.H() == 32, "the count reads 6 networks found at x 24, `step-gap` 12 under the band's foot, y 552 (" + TextOf(p.count) + ", " + N(count.y1) + ")");
    Check(scan.x1 == 24 && scan.W() == 210 && scan.H() == 64 && scan.y1 == 624, "Scan is 210 by 64 at x 24, y 624 (" + N(scan.x1) + ", " + N(scan.y1) + ")");
    Check(connect.x1 == 246 && connect.W() == 210 && connect.H() == 64 && connect.y1 == 624, "Connect stands `step-gap` 12 beside it, 210 by 64 (" + N(connect.x1) + ", " + N(connect.y1) + ")");
    Check(connect.y2 + 1 + dt::kSpacingXl == 720 && scan.y2 + dt::kFocusRingReach < footer.y1, "the buttons stand `xl` 32 over the tiles and their rings end inside the page");
    Check(Label(p.scan) == "Scan" && !Disabled(p.scan) && !Disabled(p.connect), "the buttons are enabled and Scan reads Scan");
    Check(Label(p.connect) == "Disconnect", "Connect reads Disconnect on the network in use");
    Check(Hidden(p.empty), "the empty block is hidden while networks are listed");
    Check(Same(Stops(), WalkOf(true)), "the walk is the six rows, Scan, Connect, then the five tiles (" + N(static_cast<int>(lv_group_get_obj_count(G()))) + " stops)");
    Check(lv_group_get_focused(G()) == p.rows[0] && !Ringed(p.rows[0]), "Wi-Fi opens on the chosen network with no ring");
    Check(fw::Chosen() == 0 && Chosen(p.rows[0]) && !Chosen(p.rows[1]), "Home Studio, the network in use, is the chosen one");
    Check(lv_obj_get_group(p.title) == nullptr && lv_obj_get_group(p.count) == nullptr && lv_obj_get_group(p.empty) == nullptr, "the title, the count and the empty block are no stops");
    SaveFrame("w1_rest");
    Ring(p.rows[0]);
    const Box ring = Ink(0, Coords(p.rows[0]).y1, 465, Coords(p.rows[0]).y2);
    Check(ring.x1 == 24 - dt::kFocusRingReach && ring.x2 == 455 + dt::kFocusRingReach, "a ringed row's ring stands out its whole 8 px, ink from x " + N(ring.x1) + " to " + N(ring.x2));
    SaveFrame("w1_ring_row");
    Ring(p.scan);
    SaveFrame("w1_ring_scan");
    Ring(p.connect);
    const Box ring_c = Ink(connect.x2 + 1, connect.y1, kW - 1, connect.y2);
    Check(ring_c.x2 == connect.x2 + dt::kFocusRingReach, "Connect's ring stands out its whole 8 px, ink to x " + N(ring_c.x2));
    SaveFrame("w1_ring_connect");
    Ring(p.rows[2]);
    Check(fw::Chosen() == 0 && lv_group_get_focused(G()) == p.rows[2], "the ring on a network that is not chosen leaves the choice where it was");
    SaveFrame("w1_ring_other");
}

// A row's right end: the check, the padlock and the signal, each in its box, `sm` apart, `md` in from the edge, centred on the row's height; no word beside them.
void TestRowMarks()
{
    Open(WifiVariant::kW1);
    const fw::Parts p = P();
    lv_obj_t *home = p.rows[0];  // in use, locked, three bars
    Check(lv_obj_get_child_count(home) == 4, "Home Studio holds its name and three marks: signal, padlock, check (" + N(static_cast<int>(lv_obj_get_child_count(home))) + " children)");
    const Box row = Coords(home), signal = Coords(Child(home, 1)), lock = Coords(Child(home, 2)), check = Coords(Child(home, 3));
    Check(signal.x2 == row.x2 - 16 && signal.W() == 28 && signal.H() == 21,
          "the signal ends `md` 16 in from the row's edge, 28 by 21 ("
              + N(signal.x2 - row.x2) + ", " + N(signal.W()) + " by " + N(signal.H()) + ")");
    Check(lock.x2 == signal.x1 - 1 - 8 && lock.W() == 20 && lock.H() == 26,
          "the padlock stands `sm` 8 before it, 20 by 26");
    Check(check.x2 == lock.x1 - 1 - 8 && check.W() == 28 && check.H() == 20,
          "the check stands `sm` 8 before the padlock, 28 by 20");
    const auto centred = [&](const Box &mark) { return (mark.y1 - row.y1) == (64 - mark.H()) / 2; };
    Check(centred(signal) && centred(lock) && centred(check), "each mark is centred on the row's height");
    // Marks only where they are true: Maple Cafe Guest is open, strong and not in use: the signal alone.
    lv_obj_t *maple = p.rows[1];
    Check(lv_obj_get_child_count(maple) == 2, "an open network not in use holds its name and its signal alone (" + N(static_cast<int>(lv_obj_get_child_count(maple))) + " children)");
    // A fair signal shows its unlit bars under the lit ones, so it holds one more mark: NETGEAR42 is fair.
    lv_obj_t *netgear = p.rows[3];
    Check(lv_obj_get_child_count(netgear) == 4, "a fair signal draws its unlit bars under the lit ones, so NETGEAR42 holds name, bars, signal and padlock (" + N(static_cast<int>(lv_obj_get_child_count(netgear))) + ")");
    // The name's room, four ways: open 356, secured 328, in use and secured 292 here;
    // in use and open 320 under TestOpenNetwork.
    const int32_t locked_room = widgets::NetworkLineRoom(netgear), open_room = widgets::NetworkLineRoom(maple), use_room = widgets::NetworkLineRoom(home);
    Check(open_room == 432 - 32 - 28 - 16 && locked_room == open_room - 8 - 20 && use_room == locked_room - 8 - 28,
          "the name's room is the row less `md` either side, the marks and `md` after the name ("
              + N(open_room) + ", " + N(locked_room) + ", " + N(use_room) + ")");
    Check(open_room == 356 && locked_room == 328 && use_room == 292,
          "open 356, secured 328, in use and secured 292 ("
              + N(open_room) + ", " + N(locked_room) + ", " + N(use_room) + ")");
    Check(NameOf(home) == "Home Studio" && NameOf(maple) == "Maple Cafe Guest" && NameOf(p.rows[5]) == "Library Free WiFi", "the names stand whole");
    Check(TextOf(Child(home, 0)).find("Connected") == std::string::npos, "no word stands beside the marks");
    Check(Chosen(home), "the chosen row is the inversion");
}

// Eight networks are two pages: DOWN from the fifth row turns to the second, whose first row stands where the first page's did; the count says eight.
void TestPaging()
{
    Open(WifiVariant::kW2);
    const fw::Parts p = P();
    Check(p.row_count == 8 && TextOf(p.count) == "8 networks found" && widgets::ListViewPages(p.list) == 2, "W2 lists eight: two pages and the count says so");
    Ring(p.rows[4]);
    Down();
    Check(lv_group_get_focused(G()) == p.rows[5] && widgets::ListViewPage(p.list) == 1, "DOWN from the fifth row focuses the sixth and turns to page 2");
    const Box first = Coords(p.rows[5]), last = Coords(p.rows[7]);
    Check(first.y1 == 148 && last.y1 == 148 + 160, "page 2's rows stand where page 1's did (" + N(first.y1) + ", " + N(last.y1) + ")");
    SaveFrame("w2_page2");
    Up();
    Check(lv_group_get_focused(G()) == p.rows[4] && widgets::ListViewPage(p.list) == 0, "UP from the sixth row returns to page 1");
    Ring(p.rows[6]);
    SaveFrame("w2_page2_ring");
    Open(WifiVariant::kW1);
    Check(widgets::ListViewPages(P().list) == 2, "six are two pages");
    SaveFrame("w1_pages");
}

// The walk, one pass: the rows, Scan, Connect, the five tiles, and round; UP wraps the other way.
void TestWalk()
{
    Open(WifiVariant::kW1);
    const std::vector<lv_obj_t *> walk = WalkOf(true);
    for (size_t i = 1; i < walk.size(); ++i) {
        Down();
        Check(lv_group_get_focused(G()) == walk[i], "DOWN step " + N(static_cast<int>(i)) + " reaches the next stop");
    }
    Down();
    Check(lv_group_get_focused(G()) == walk[0], "DOWN from the last tile wraps to the first row");
    Up();
    Check(lv_group_get_focused(G()) == walk.back(), "UP from the first row wraps to Home's tile");
}

// A secured network chosen opens the kit's keyboard with the password input: the field is off the page, the title is the name, and it is one step: Cancel discards, Connect joins at once.
void TestKeyboardFlow()
{
    Open(WifiVariant::kW1);
    const int bad0 = s_error;
    lv_obj_t *office = P().rows[2];  // Office-5G: locked, not in use
    Ring(office);
    Click(office);
    Check(KeyboardUp() && fw::Chosen() == 2 && Chosen(office), "OK on a secured network chooses it and opens the keyboard");
    Check(lv_group_get_obj_count(G()) > 30 && lv_group_get_focused(G()) != nullptr, "the keyboard has its own walk");
    SaveFrame("kb_open");
    Type("maple2024");
    SaveFrame("kb_typed");
    Check(std::string(widgets::InputText(*fw::Input())) == "maple2024", "what is typed is in the password input");
    // Cancel discards.
    Click(KeyCancel());
    Check(!router::OverlayOpen() && fw::Input() == nullptr && D().connect.phase == ConnectPhase::kIdle && !widgets::ToastShowing(), "Cancel closes the keyboard and joins nothing");
    Check(fw::Chosen() == 2 && lv_group_get_focused(G()) == office, "Office-5G stays chosen and the focus is back on its row");
    SaveFrame("kb_back");
    Ring(P().connect);
    SaveFrame("w1_chosen_ring_connect");
    Ring(office);
    // A second time the field is empty: nothing was kept.
    Click(office);
    Check(KeyboardUp() && std::string(widgets::InputText(*fw::Input())).empty(), "a second time the password input is empty: Cancel kept nothing");
    Type("hunter22");
    // Connect joins at once.
    const int ok0 = s_success;
    Click(KeyAction());
    Check(!router::OverlayOpen() && fw::Input() == nullptr, "Connect closes the keyboard");
    Check(D().connect.phase == ConnectPhase::kStarted && std::string(D().connect.ssid) == "Office-5G" && D().in_use == -1, "and joins Office-5G at once: the join is started and the network in use is let go");
    Check(widgets::ToastShowing() && ToastWords() == "Connecting to Office-5G\xE2\x80\xA6" && s_success == ok0 && s_error == bad0, "the wait toast reads Connecting to Office-5G\xE2\x80\xA6, with no sound (" + ToastWords() + ")");
    Check(Label(P().connect) == "Connect" && !Disabled(P().connect), "Connect still reads Connect on the chosen network");
    Check(Hidden(P().count), "the count hides while the toast shows");
    SaveFrame("toast_connecting");
    CheckCoversFoot("the connecting wait");
    // A second press while the join runs does nothing.
    const uint32_t generation = D().connect.generation;
    Click(P().connect);
    Check(D().connect.generation == generation, "a press on Connect while a join runs starts no second one");
    // The join lands.
    folloup::FinishConnect(true);
    fw::Apply(D(), folloup::Status());
    Check(ToastWords() == "Connected to Office-5G" && s_success == ok0 + 1 && D().connect.told, "the toast reads Connected to Office-5G, with the success sound, told once (" + ToastWords() + ")");
    Check(D().in_use == 2 && Label(P().connect) == "Disconnect" && lv_obj_get_child_count(P().rows[2]) == 4, "Office-5G is the network in use: its check shows and the button reads Disconnect");
    Check(folloup::Status().wifi == widgets::WifiState::kConnected, "the bar says connected");
    Check(Hidden(P().count), "the count stays hidden when the outcome replaces the wait");
    SaveFrame("toast_connected");
    CheckCoversFoot("the connected outcome");
    KeyDown();
    Check(!widgets::ToastShowing() && !Hidden(P().count) && TextOf(P().count) == "6 networks found", "the next press takes the outcome away and the count shows again");
    Ring(P().connect);
    SaveFrame("w9_ring_disconnect");
}

// Each way a join fails tells so on an error toast: the password refused, the network gone, anything else; and a screen built again after it tells nothing.
void TestFailures()
{
    struct Case {
        ConnectFailure failure;
        const char *before, *after;
        const char *frame;
    };
    const Case cases[] = {{ConnectFailure::kPassword, "Couldn\xE2\x80\x99t connect to ", ". Check the password.", "toast_failed"},
                          {ConnectFailure::kNotFound, "Couldn\xE2\x80\x99t find ", ". Scan again.", "toast_notfound"},
                          {ConnectFailure::kGeneric, "Couldn\xE2\x80\x99t connect to ", ". Try again.", "toast_failed_generic"}};
    for (const Case &c : cases) {
        Open(WifiVariant::kW8);
        const int bad0 = s_error;
        folloup::FinishConnect(false, c.failure);
        fw::Apply(D(), folloup::Status());
        const std::string want = std::string(c.before) + "Office-5G" + c.after;
        Check(ToastWords() == want && s_error == bad0 + 1 && D().connect.told, "the failure reads " + want + ", with the error sound (" + ToastWords() + ")");
        Check(D().in_use == -1 && Label(P().connect) == "Connect", "no network is in use after it, and Connect reads Connect");
        SaveFrame(c.frame);
        CheckCoversFoot(std::string("the failed join, ") + c.frame);
    }
    Open(WifiVariant::kW10);
    Check(widgets::ToastShowing() && ToastWords() == "Couldn\xE2\x80\x99t connect to Office-5G. Check the password.", "W10 opens on the refused password's toast (" + ToastWords() + ")");
    Check(fw::Chosen() == 2 && Chosen(P().rows[2]), "a screen built after a join keeps the network it was for chosen");
    // The refusal is three lines: its box reaches up into the count's band, and with the count hidden no letter of it shows sliced above the toast.
    const Box toast = Coords(widgets::ToastNow().box), count_band = Coords(P().count);
    Check(widgets::ToastLinesFor(ToastWords().c_str()) == 3 && toast.y1 < count_band.y2 && Hidden(P().count), "the refused toast is three lines, reaches into the count's band, and the count is hidden");
    Check(!HasInk(0, Coords(P().rows[4]).y2 + 1, kW - 1, toast.y1 - 1), "no ink shows between the list and the toast: no letter of the count is sliced");
    SaveFrame("w10_refused");
    CheckCoversFoot("the three-line refusal");
    router::PopToRoot();
    Settle();
    const int bad1 = s_error;
    router::PushRoute("settings.wifi");
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad1, "a screen built again after the outcome shows nothing and sounds nothing");
    Open(WifiVariant::kW8);
    Check(widgets::ToastShowing() && ToastWords() == "Connecting to Office-5G\xE2\x80\xA6" && fw::Chosen() == 2, "W8 opens on the wait, Office-5G chosen");
    SaveFrame("w8_joining");
    CheckCoversFoot("the one-line wait");
    router::PopToRoot();
    Settle();
    router::PushRoute("settings.wifi");
    Settle();
    Check(widgets::ToastShowing() && ToastWords() == "Connecting to Office-5G\xE2\x80\xA6", "a wait that still runs is told again whenever the screen is built");
    Open(WifiVariant::kW9);
    Check(ToastWords() == "Connected to Office-5G" && D().connect.told && fw::Chosen() == 2 && Label(P().connect) == "Disconnect", "W9 opens on the joined toast, Office-5G chosen and in use");
    SaveFrame("w9_joined");
}

// An open network is chosen with no keyboard, and Connect joins it.
void TestOpenNetwork()
{
    Open(WifiVariant::kW1);
    lv_obj_t *maple = P().rows[1];
    Ring(maple);
    Click(maple);
    Check(!router::OverlayOpen() && fw::Input() == nullptr, "OK on an open network opens no keyboard");
    Check(fw::Chosen() == 1 && Chosen(maple) && !Chosen(P().rows[0]), "it is the chosen one, and Home Studio, still in use, is white again");
    Check(lv_obj_get_child_count(P().rows[0]) == 4 && D().in_use == 0, "Home Studio keeps its check while another is chosen");
    Check(Label(P().connect) == "Connect", "Connect reads Connect on a network that is not in use");
    SaveFrame("w1_open_chosen");
    Click(P().connect);
    Check(D().connect.phase == ConnectPhase::kStarted && std::string(D().connect.ssid) == "Maple Cafe Guest" && ToastWords() == "Connecting to Maple Cafe Guest\xE2\x80\xA6",
          "Connect joins it at once: the wait toast reads Connecting to Maple Cafe Guest\xE2\x80\xA6 (" + ToastWords() + ")");
    folloup::FinishConnect(true);
    fw::Apply(D(), folloup::Status());
    Check(ToastWords() == "Connected to Maple Cafe Guest" && D().in_use == 1, "and the join lands");
    Check(widgets::NetworkLineRoom(P().rows[1]) == 320,
          "an open network in use has the room of 320: open 356 less the check and its gap ("
              + N(widgets::NetworkLineRoom(P().rows[1])) + ")");
    // A tap chooses too.
    Open(WifiVariant::kW1);
    Tap(Coords(P().rows[1]));
    Check(fw::Chosen() == 1 && !router::OverlayOpen(), "a tap on an open network chooses it with no keyboard");
    Tap(Coords(P().rows[2]));
    Check(fw::Chosen() == 2 && KeyboardUp(), "a tap on a secured network chooses it and opens the keyboard");
}

// The network in use: choosing it opens no keyboard, Connect reads Disconnect, and a press leaves it with a toast.
void TestDisconnect()
{
    Open(WifiVariant::kW1);
    lv_obj_t *home = P().rows[0];
    Ring(home);
    Click(home);
    Check(!router::OverlayOpen() && fw::Chosen() == 0, "OK on the network in use opens no keyboard");
    const int ok0 = s_success;
    Check(Label(P().connect) == "Disconnect", "the button reads Disconnect");
    Ring(P().connect);
    Click(P().connect);
    Check(D().in_use == -1 && D().disconnect.generation == 1 && D().disconnect.told, "Disconnect leaves the network, and its news is told");
    Check(ToastWords() == "Disconnected from Home Studio" && s_success == ok0 + 1, "the toast reads Disconnected from Home Studio, with the success sound (" + ToastWords() + ")");
    Check(Label(P().connect) == "Connect" && lv_obj_get_child_count(P().rows[0]) == 3 && fw::Chosen() == 0 && Chosen(P().rows[0]),
          "the check is gone, the network stays chosen and the button reads Connect again");
    Check(folloup::Status().wifi == widgets::WifiState::kNotConnected, "the bar says not connected");
    Check(Hidden(P().count), "the count hides while the toast shows");
    SaveFrame("toast_disconnected");
    CheckCoversFoot("the Disconnect outcome");
    KeyDown();
    Check(!widgets::ToastShowing() && !Hidden(P().count), "the next press takes the toast away and the count shows again");
    // Told once: a screen built again after it says nothing.
    router::PopToRoot();
    Settle();
    router::PushRoute("settings.wifi");
    Settle();
    Check(!widgets::ToastShowing(), "a screen built again tells nothing");
}

// Each empty state: the glyph over its line where the list stood, the count gone, Connect disabled with the line as its reason, Scan live and the focus on it; the walk without Connect.
void CheckEmpty(WifiVariant variant, const char *words, const char *frame)
{
    Open(variant);
    const fw::Parts p = P();
    Check(p.row_count == 0 && Hidden(p.host) && !Hidden(p.empty) && Hidden(p.count), std::string(frame) + ": the list and the count give way to the empty block");
    Check(TextOf(folloup::EmptyBlockWords(p.empty)) == words, std::string(frame) + ": the line reads " + words + " (" + TextOf(folloup::EmptyBlockWords(p.empty)) + ")");
    const Box empty = Coords(p.empty);
    Check(empty.x1 == 24 && empty.W() == 432 && empty.y1 == 148 && empty.H() == 384, std::string(frame) + ": the block stands where the list did (" + N(empty.y1) + ")");
    Check(Disabled(p.connect) && widgets::DisabledReason(p.connect) == folloup::EmptyBlockWords(p.empty), std::string(frame) + ": Connect is disabled and its reason is the empty line");
    Check(!Disabled(p.scan) && lv_group_get_focused(G()) == p.scan && !Ringed(p.scan), std::string(frame) + ": Scan is live and takes the focus with no ring");
    lv_group_focus_obj(p.scan);
    Down();
    Check(lv_group_get_focused(G()) == Tile(0), std::string(frame) + ": DOWN from Scan skips the disabled Connect");
    Check(Label(p.connect) == "Connect", std::string(frame) + ": the button still reads Connect");
    Ring(p.scan);
    SaveFrame(frame);
}

void TestEmptyStates()
{
    CheckEmpty(WifiVariant::kW3, "Scanning for networks\xE2\x80\xA6", "w3_scanning");
    CheckEmpty(WifiVariant::kW4, "No networks found", "w4_none");
    CheckEmpty(WifiVariant::kW5, "Couldn\xE2\x80\x99t scan for networks. Try again.", "w5_scan_failed");
    CheckEmpty(WifiVariant::kW6, "Wi-Fi is off. Turn it on in Settings.", "w6_wifi_off");
    Check(folloup::Status().wifi == widgets::WifiState::kOff, "with Wi-Fi off the bar says so");
    // A press on a disabled Connect joins nothing.
    Open(WifiVariant::kW4);
    Click(P().connect);
    Check(D().connect.phase == ConnectPhase::kIdle && !widgets::ToastShowing(), "a press on the disabled Connect does nothing");
}

// Scan: the list empties, "Scanning for networks…" stands, and the scan lands as networks, none or a failure; Connect enables when rows come back.
void TestScan()
{
    Open(WifiVariant::kW4);
    Ring(P().scan);
    Click(P().scan);
    Check(D().scan == ScanPhase::kRunning && TextOf(folloup::EmptyBlockWords(P().empty)) == "Scanning for networks\xE2\x80\xA6" && Disabled(P().connect), "a press on Scan starts the scan: the empty line says Scanning for networks\xE2\x80\xA6");
    Check(lv_group_get_focused(G()) == P().scan && Ringed(P().scan), "the ring stays on Scan");
    Click(P().scan);
    Check(D().scan == ScanPhase::kRunning, "a second press while it runs starts no second scan");
    folloup::FinishScan(ScanResult::kFound);
    fw::Apply(D(), folloup::Status());
    const fw::Parts p = P();
    Check(p.row_count == 6 && !Hidden(p.host) && Hidden(p.empty) && TextOf(p.count) == "6 networks found" && !Disabled(p.connect), "the networks found fill the list, the count returns and Connect enables");
    Check(fw::Chosen() == 0 && Chosen(p.rows[0]) && Label(p.connect) == "Connect", "the first is chosen when none is in use");
    Check(Same(Stops(), WalkOf(true)) && lv_group_get_focused(G()) == p.scan, "the walk is rows, Scan, Connect, tiles again, and the focus stays on Scan");
    // Scan from a list: it empties but for the network in use.
    Open(WifiVariant::kW1);
    Click(P().scan);
    Check(P().row_count == 1 && NameOf(P().rows[0]) == "Home Studio" && Hidden(P().empty), "a scan with a network in use keeps that one in the list while it runs");
    Check(D().scan == ScanPhase::kRunning && Hidden(P().count), "the count is blank while the scan runs, as the earlier page's status line was");
    folloup::FinishScan(ScanResult::kFailed);
    fw::Apply(D(), folloup::Status());
    Check(D().scan == ScanPhase::kFailed, "a failed scan is recorded");
    Check(!Hidden(P().count) && TextOf(P().count) == "1 network found", "and when it lands the count reads 1 network found");
    Open(WifiVariant::kW3);
    folloup::FinishScan(ScanResult::kNone);
    fw::Apply(D(), folloup::Status());
    Check(TextOf(folloup::EmptyBlockWords(P().empty)) == "No networks found", "a scan that finds none says No networks found");
    Check(!folloup::FinishScan(ScanResult::kFound), "no scan runs once it landed");
    Open(WifiVariant::kW6);
    Click(P().scan);
    Check(D().scan == ScanPhase::kDone && TextOf(folloup::EmptyBlockWords(P().empty)) == "Wi-Fi is off. Turn it on in Settings.", "with Wi-Fi off a press on Scan starts nothing, as the earlier firmware's returns false");
}

// A name too long for its row: a plain cut at rest, no mark; ringed, it pages by whole words with "…", a step each 5 s, one pass, and stays on its first page.
void TestLongName()
{
    Open(WifiVariant::kW7);
    const fw::Parts p = P();
    lv_obj_t *row = p.rows[3];
    const std::string full = "Library Free WiFi Guest Network 5";
    const std::string rest = NameOf(row);
    Check(widgets::NetworkLinePages(row) > 1 && widgets::NetworkLinePage(row) == -1, "the long name takes more than one page and shows none at rest");
    Check(rest.size() < full.size() && full.compare(0, rest.size(), rest) == 0 && rest.find("\xE2\x80\xA6") == std::string::npos, "at rest it is a plain cut, whole characters, no mark (" + rest + ")");
    Check(ui::TextWidth(ui::Type::kLabel, rest.c_str()) <= widgets::NetworkLineRoom(row), "the cut fits the name's room");
    SaveFrame("w7_long_rest");
    Ring(row);
    Check(widgets::NetworkLinePage(row) == 0, "ringed, the name starts its pass on the first page");
    const std::string first = NameOf(row);
    Check(first.size() > 3 && first.compare(first.size() - 3, 3, "\xE2\x80\xA6") == 0 && first.compare(0, 3, "\xE2\x80\xA6") != 0, "the first page trails \xE2\x80\xA6 and does not lead with one (" + first + ")");
    Check(first.find("Library Free") == 0, "the first page begins at the first word");
    SaveFrame("w7_long_p0");
    Wait(dt::kMotionSelfUpdateDelayMs - 200);
    Check(widgets::NetworkLinePage(row) == 0, "it holds a page for `motion.self-update`, 5 s");
    Wait(400);
    Check(widgets::NetworkLinePage(row) == 1, "then steps to the second page");
    const std::string second = NameOf(row);
    Check(second.compare(0, 3, "\xE2\x80\xA6") == 0, "the second page leads with \xE2\x80\xA6 (" + second + ")");
    SaveFrame("w7_long_p1");
    for (int i = 0; i < 6 && widgets::NetworkLinePage(row) != 0; ++i) {
        Wait(dt::kMotionSelfUpdateDelayMs);
    }
    Check(widgets::NetworkLinePage(row) == 0 && NameOf(row) == first, "after the last page it returns to the first");
    const std::string stays = NameOf(row);
    Wait(3 * dt::kMotionSelfUpdateDelayMs);
    Check(NameOf(row) == stays && widgets::NetworkLinePage(row) == 0, "and stays there: one pass");
    // A move takes the ring away and the name goes back to its plain cut; the ring coming back starts a pass again.
    Down();
    Check(widgets::NetworkLinePage(row) == -1 && NameOf(row) == rest, "the focus moving off puts the plain cut back");
    Ring(row);
    Wait(dt::kMotionSelfUpdateDelayMs + 400);
    Check(widgets::NetworkLinePage(row) == 1, "the ring coming back starts the pass again");
    // A press on it chooses it and starts its pass again from the first page.
    Ring(row);
    Wait(dt::kMotionSelfUpdateDelayMs + 400);
    Click(row);
    Check(KeyboardUp(), "OK on the long name opens its keyboard");
    Check(widgets::NetworkLinePage(row) == -1 && NameOf(row) == rest, "covered by the keyboard the name is back on its plain cut");
    Click(KeyCancel());
    Check(!router::OverlayOpen() && lv_group_get_focused(G()) == row, "the keyboard closes and the focus is back on the long name's row");
    Check(Ringed(row) && widgets::NetworkLinePage(row) == 0, "uncovered the ring is back and the pass starts again from the first page");
    // With no ring showing when it was covered, it comes back on its plain cut.
    lv_obj_remove_state(row, LV_STATE_FOCUS_KEY);
    Settle();
    Click(row);
    Click(KeyCancel());
    Check(!Ringed(row) && widgets::NetworkLinePage(row) == -1 && NameOf(row) == rest, "with no ring when it was covered, it is back on its plain cut");
}

// The count follows the toast's box, not a press: a toast cleared by the kit's `ClearToast` (the hold of OK does it) leaves no callback, and the count must still come back.
void TestCountFollowsToast()
{
    Open(WifiVariant::kW10);
    Check(widgets::ToastShowing() && Hidden(P().count), "an outcome toast stands and the count is hidden");
    widgets::ClearToast();
    Settle();
    Check(!widgets::ToastShowing() && !Hidden(P().count) && TextOf(P().count) == "6 networks found", "ClearToast takes it away and the count shows again, with no press");
    fw::Apply(D(), folloup::Status());
    Check(!Hidden(P().count), "and an Apply leaves it showing");
    // A toast that replaces another keeps the count hidden; the same news again too.
    Open(WifiVariant::kW8);
    Check(Hidden(P().count), "the wait toast hides the count");
    folloup::FinishConnect(true);
    fw::Apply(D(), folloup::Status());
    Check(widgets::ToastShowing() && Hidden(P().count), "the outcome replacing the wait keeps the count hidden");
    fw::Apply(D(), folloup::Status());
    Check(widgets::ToastShowing() && Hidden(P().count), "an Apply under the standing toast keeps it hidden");
    widgets::ClearToast();
    Settle();
    Check(!Hidden(P().count), "cleared at last, the count shows");
}

// A long name's pass is one timer, and it goes with its row: a list built again while the ringed long name pages leaves no timer, and nothing steps a deleted row.
void TestPassTimerDies()
{
    Open(WifiVariant::kW7);
    const int idle = Timers();
    Ring(P().rows[3]);
    Check(widgets::NetworkLinePage(P().rows[3]) == 0 && Timers() == idle + 1, "the ringed long name's pass is one timer (" + N(Timers() - idle) + ")");
    Wait(2000);
    Click(P().scan);
    Check(D().scan == ScanPhase::kRunning && P().row_count < 7, "a scan builds the list again, the long name's row gone");
    Check(Timers() == idle, "the row's pass timer went with it (" + N(Timers() - idle) + " over)");
    Wait(2 * dt::kMotionSelfUpdateDelayMs);
    Check(Timers() == idle, "and nothing steps the deleted row after the 5 s");
}

// The keyboard's title is the name, or "Wi-Fi password" for a name too long for it; the toasts say the name or "the network" by what three lines hold.
void TestLongNameNews()
{
    Open(WifiVariant::kW7);
    lv_obj_t *row = P().rows[3];
    Ring(row);
    Click(row);
    Check(KeyboardUp(), "the long name opens the keyboard");
    Click(KeyAction());
    const std::string ssid = "Library Free WiFi Guest Network 5";
    Check(ToastWords() == Sentence("Connecting to ", ssid, "\xE2\x80\xA6"), "the wait toast says the name or the network by its three lines (" + ToastWords() + ")");
    folloup::FinishConnect(false, ConnectFailure::kPassword);
    fw::Apply(D(), folloup::Status());
    const std::string want = Sentence("Couldn\xE2\x80\x99t connect to ", ssid, ". Check the password.");
    Check(ToastWords() == want && widgets::ToastLinesFor(ToastWords().c_str()) <= widgets::kToastMaxLines, "the error toast stays within three lines (" + ToastWords() + ")");
    Check(want.find("the network") != std::string::npos, "the long name does not fit three lines in the password's error, so it says the network");
    SaveFrame("toast_longname");
    CheckCoversFoot("the long name's error");
}

// News that lands while a screen covers Wi-Fi is not told on the hidden screen: it waits, untold, and Wi-Fi tells it once when it is back on top.
void TestUnderCover()
{
    Open(WifiVariant::kW8);
    router::PushRoute("hw");
    Settle();
    Check(router::Depth() == 3, "another screen covers Wi-Fi");
    const int ok0 = s_success;
    folloup::FinishConnect(true);
    fw::Apply(D(), folloup::Status());
    Settle();
    Check(ToastWords() != "Connected to Office-5G" && !D().connect.told && s_success == ok0, "a join landing under the cover draws no toast, sounds nothing and stays untold (" + ToastWords() + ")");
    router::Pop();
    Settle();
    Check(ToastWords() == "Connected to Office-5G" && D().connect.told && s_success == ok0 + 1, "back on top, Wi-Fi tells it once, with the sound (" + ToastWords() + ")");
    KeyDown();
    router::PushRoute("hw");
    Settle();
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing() && s_success == ok0 + 1, "a second return tells nothing");
}

// The radio is Settings' toggle: Wi-Fi off empties the page with its line, the connection is remembered, and on again brings the list and the check back; Settings' variants stand W1.
void TestSharedRadio()
{
    Open(WifiVariant::kW1);
    folloup::SetWifi(false);
    fw::Apply(D(), folloup::Status());
    Check(P().row_count == 0 && TextOf(folloup::EmptyBlockWords(P().empty)) == "Wi-Fi is off. Turn it on in Settings." && Disabled(P().connect) && Hidden(P().host),
          "Settings' toggle off empties the page and says Wi-Fi is off");
    Check(folloup::Status().wifi == widgets::WifiState::kOff, "and the bar says off");
    folloup::SetWifi(true);
    fw::Apply(D(), folloup::Status());
    Check(P().row_count == 6 && !Hidden(P().host) && !Disabled(P().connect) && D().in_use == 0 && lv_obj_get_child_count(P().rows[0]) == 4, "on again the list returns with Home Studio still joined");
    Check(folloup::Status().wifi == widgets::WifiState::kConnected, "and the bar says connected");
    folloup::Use(folloup::SettingsVariant::kG1);
    Check(D().wifi && D().count == 6 && D().in_use == 0, "Settings' variants stand the connection as W1 has it");
    folloup::SetWifi(false);
    Check(!D().wifi && D().count == 0 && D().in_use == -1 && !folloup::StartScan(), "with the radio off the model lists nothing and starts no scan");
    folloup::SetWifi(true);
    Check(folloup::Status().wifi == widgets::WifiState::kConnected, "the connection is remembered");
}

// The footer: from Home the Wi-Fi tile opens this screen and replaces what is above Home; on Wi-Fi it only ticks; Settings replaces it.
void TestFooterTile()
{
    router::PopToRoot();
    Settle();
    folloup::Use(WifiVariant::kW1);
    lv_obj_send_event(widgets::NavFooterTile(folloup::home::Footer(), 1), LV_EVENT_CLICKED, nullptr);
    Settle();
    Check(router::Depth() == 2 && P().root != nullptr, "the Wi-Fi tile on Home opens Wi-Fi over it");
    lv_obj_t *root = P().root;
    Click(Tile(1));
    Check(router::Depth() == 2 && P().root == root, "the Wi-Fi tile on Wi-Fi only ticks: nothing is rebuilt");
    Click(Tile(0));
    Check(router::Depth() == 2 && P().root == nullptr, "the Settings tile replaces Wi-Fi with Settings' stand-in");
    router::PopToRoot();
    Settle();
}

// The model: W1 first, a join and a Disconnect write, every variant is the same state each time.
void TestModel()
{
    folloup::Use(WifiVariant::kW1);
    const folloup::WifiData &d = folloup::Wifi();
    Check(d.wifi && d.count == 6 && d.in_use == 0 && std::string(d.networks[0].ssid) == "Home Studio" && d.networks[0].secured && d.networks[0].signal == 3, "W1 is six networks, Home Studio in use");
    Check(!folloup::StartConnect("Nowhere", "") && !folloup::FinishConnect(true), "no join starts for a network not listed, and none lands with none running");
    Check(folloup::Disconnect() && folloup::Wifi().in_use == -1 && !folloup::Disconnect(), "Disconnect leaves the network in use, once");
    folloup::Use(WifiVariant::kW1);
    Check(folloup::StartConnect("Office-5G", "pw") && folloup::Wifi().connect.generation == 1 && !folloup::StartConnect("Apt 3B", ""), "a join starts once");
    Check(folloup::FinishConnect(false, ConnectFailure::kNotFound) && folloup::Wifi().connect.failure == ConnectFailure::kNotFound && folloup::Wifi().connect.generation == 2 && !folloup::Wifi().connect.told,
          "its outcome lands: the generation up, untold");
    folloup::MarkConnectTold();
    Check(folloup::Wifi().connect.told, "told");
    folloup::Use(WifiVariant::kW2);
    Check(folloup::Wifi().count == 8, "W2 is eight");
    folloup::Use(WifiVariant::kW7);
    Check(std::string(folloup::Wifi().networks[3].ssid) == "Library Free WiFi Guest Network 5", "W7's fourth network has the long name");
    folloup::Use(WifiVariant::kW6);
    Check(!folloup::Wifi().wifi && folloup::Wifi().count == 0, "W6 is Wi-Fi off");
}

void RunChecks()
{
    TestLayout();
    TestRowMarks();
    TestPaging();
    TestWalk();
    TestKeyboardFlow();
    TestFailures();
    TestOpenNetwork();
    TestDisconnect();
    TestEmptyStates();
    TestScan();
    TestLongName();
    TestPassTimerDies();
    TestCountFollowsToast();
    TestLongNameNews();
    TestUnderCover();
    TestSharedRadio();
    TestFooterTile();
    TestModel();
}

}  // namespace

int main()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("wifi test: LVGL took no more memory\n");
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
    s_touch = lv_indev_create();
    lv_indev_set_type(s_touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_touch, ReadTouch);
    lv_indev_set_mode(s_touch, LV_INDEV_MODE_EVENT);
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("wifi test: ui or the router did not start\n");
        return 1;
    }
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("wifi test: home did not build\n");
        return 1;
    }
    // Wi-Fi's route, and an empty screen standing in for the hardware test and for Settings.
    static const router::Route kRoutes[] = {{"settings.wifi", router::NoParam<fw::Make>}, {"hw", router::NoParam<StandIn>}, {"settings", router::NoParam<StandIn>}};
    router::AddRoutes({kRoutes, 3});
    Settle();
    mkdir("build/host/wifi", 0755);
    s_geo = std::fopen("build/host/wifi/geometry.jsonl", "w");

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("wifi test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
