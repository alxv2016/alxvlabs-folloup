// Host test of the pressed look (DESIGN → Components → States → Pressed; Motion → Press; APP_ARCHITECTURE §7) on LVGL's real pointer
// and keypad, with the real widgets, the router's hooks and the refresh timer, on the computer with no board: a tap draws the pressed
// frame before the press acts, OK and a hold of OK never draw it, a slide-off draws it and the unpress and acts on nothing, each
// control the person left out draws none, and every pressed frame is a partial the counter is told of. It also renders each
// in-scope control at rest and pressed, and Home with a menu row and a tile pressed, into build/host/press/*.pgm for the gate-2 sheet,
// and writes the event order of a tap — touch, pressed frame, act — to build/host/press/order.txt.
// run.sh builds LVGL's sources from managed_components once, into build/host/lvgl, and the sources named below, against stand-ins
// for the ESP-IDF headers (tests/host/stubs).
// Home is drawn from the live model over the services' stand-ins (tests/host/stand_ins/world.h; FOLLOUP_UI_PORT §6, step 3b).
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh press

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "app_hooks.h"
#include "design_tokens.h"
#include "internal/pressed.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/mock_model.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace archive = recording_archive_service;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_indev_t *s_touch = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
int s_notes = 0;  // frames the router told the display to count (NoteTyping)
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
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void SetKeyReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_key_hook = hook; }
void SetTouchReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_touch_hook = hook; }
void SetPartialCounting(PartialCounting) {}
void NoteTyping() { ++s_notes; }
void RequestFull() {}
void PlayCue(Cue) {}
}  // namespace lvgl_display

namespace {

constexpr int kW = 480, kH = 800;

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

// --- The glass: every frame LVGL sends, with the time it was sent --------------------------------------------------------------

uint8_t s_buffer[kW * kH];
uint8_t s_frame[kW * kH];  // the last frame flushed
int s_flushes = 0;
uint32_t s_flush_ms = 0;   // how long the glass is busy with a frame: LVGL cannot start another, nor read the next touch, until it ends
std::vector<std::string> s_log;

void Log(const std::string &what) { s_log.push_back("+" + std::to_string(s_ms) + " ms  " + what); }

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *px)
{
    std::memcpy(s_frame, px, sizeof s_frame);
    ++s_flushes;
    Log("frame " + N(s_flushes) + " sent to the glass");
    s_ms += s_flush_ms;
    lv_display_flush_ready(display);
}

uint32_t Ticks() { return s_ms; }

void Run(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 10) {
        s_ms += 10;
        lv_timer_handler();
    }
}

// A frame of the whole screen as it stands, flushed once the layout and the styles have settled.
void Redraw()
{
    lv_obj_update_layout(lv_screen_active());
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    Run(60);
}

uint8_t s_rest[kW * kH];
void Rest()
{
    Redraw();
    std::memcpy(s_rest, s_frame, sizeof s_rest);
}

struct Box {
    int x1, y1, x2, y2;
};

Box Coords(lv_obj_t *obj)
{
    lv_obj_update_layout(lv_obj_get_screen(obj));
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    return {a.x1, a.y1, a.x2, a.y2};
}

// How many pixels of `frame` differ from the rest frame inside `box` grown by `grow`, and outside it.
struct Diff {
    int inside = 0, outside = 0;
};
Diff Against(const uint8_t *rest, const uint8_t *frame, Box box, int grow = 0)
{
    Diff d;
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            if (rest[y * kW + x] == frame[y * kW + x]) {
                continue;
            }
            const bool in = x >= box.x1 - grow && x <= box.x2 + grow && y >= box.y1 - grow && y <= box.y2 + grow;
            (in ? d.inside : d.outside)++;
        }
    }
    return d;
}
int Anywhere(const uint8_t *rest, const uint8_t *frame)
{
    const Diff d = Against(rest, frame, {0, 0, kW - 1, kH - 1});
    return d.inside + d.outside;
}

// --- The inputs, through the router's hooks ----------------------------------------------------------------------------------

struct KeyRead {
    uint32_t key;
    bool pressed;
};
std::deque<KeyRead> s_key_reads;
uint32_t s_last_key = LV_KEY_ENTER;

void ReadKeys(lv_indev_t *indev, lv_indev_data_t *data)
{
    bool pressed = false;
    if (!s_key_reads.empty()) {
        s_last_key = s_key_reads.front().key;
        pressed = s_key_reads.front().pressed;
        s_key_reads.pop_front();
    }
    data->key = s_last_key;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (lvgl_display::s_key_hook != nullptr) {
        lvgl_display::s_key_hook(indev, data);
    }
}

void KeyRead1(uint32_t key, bool pressed)
{
    s_key_reads.push_back({key, pressed});
    lv_indev_read(s_keys);
}

lv_point_t s_point = {0, 0};
bool s_finger = false;

void ReadTouch(lv_indev_t *indev, lv_indev_data_t *data)
{
    data->point = s_point;
    data->state = s_finger ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    lvgl_display::s_touch_hook(indev, data);
}

// One read of the finger at (x, y); LVGL's timers run after it, so a frame the read caused is drawn in the same call or the next ones.
void Finger(int32_t x, int32_t y, bool down)
{
    s_point = {x, y};
    s_finger = down;
    s_ms += 10;
    lv_indev_read(s_touch);
    lv_timer_handler();
}

void TouchDown(Box b)
{
    Finger((b.x1 + b.x2) / 2, (b.y1 + b.y2) / 2, true);
    Run(60);
}
void Lift(Box b)
{
    Finger((b.x1 + b.x2) / 2, (b.y1 + b.y2) / 2, false);
    Run(60);
}

// --- The specimens -----------------------------------------------------------------------------------------------------------

int s_clicks[32] = {};
void OnClick(lv_event_t *e)
{
    const int idx = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    ++s_clicks[idx];
    Log("the press acts (control " + N(idx) + ")");
}
void *Idx(int i) { return reinterpret_cast<void *>(static_cast<intptr_t>(i)); }

struct Spec {
    std::string name;
    lv_obj_t *obj = nullptr;  // the control that takes the finger
    int idx = -1;             // its click counter
    int grow = 0;             // drawn outside its box by this much when pressed (the link's black)
};
std::vector<Spec> s_specs;

lv_obj_t *s_root = nullptr;

lv_obj_t *Canvas(lv_obj_t *scr)
{
    lv_obj_t *c = lv_obj_create(scr);
    lv_obj_remove_style_all(c);
    lv_obj_set_size(c, kW, kH);
    lv_obj_set_pos(c, 0, 0);
    lv_obj_set_layout(c, 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_CLICKABLE);
    ui::LetRingOut(c);
    return c;
}
lv_obj_t *At(lv_obj_t *o, int x, int y)
{
    lv_obj_set_pos(o, x, y);
    return o;
}
lv_obj_t *Child(lv_obj_t *o, uint32_t i) { return lv_obj_get_child(o, static_cast<int32_t>(i)); }

int s_next = 0;
Spec &Add(const std::string &name, lv_obj_t *obj, int grow = 0)
{
    s_specs.push_back({name, obj, s_next, grow});
    lv_obj_add_event_cb(obj, OnClick, LV_EVENT_CLICKED, Idx(s_next));
    ++s_next;
    return s_specs.back();
}

using widgets::ButtonVariant;
using widgets::Glyph;
using widgets::IconAction;

// Page A, as the press mock drew it: a menu with two rows, the footer, the buttons and the link.
class PageA final : public router::Screen {
public:
    void OnCreate(lv_obj_t *root, lv_group_t *) override
    {
        ui::StyleScreen(root);
        s_root = root;
        lv_obj_t *scr = Canvas(root);
        lv_obj_t *list = widgets::MakeMenuList(scr);
        At(list, 16, 24);
        lv_obj_set_width(list, 448);
        lv_obj_t *r0 = widgets::AddMenuRow(list, "Follow-ups", OnClick, Idx(s_next));
        widgets::SetMenuRowCount(r0, 12);
        s_specs.push_back({"menu row", r0, s_next++});
        lv_obj_t *r1 = widgets::AddMenuRow(list, "To-dos", nullptr, nullptr);  // no screen yet: a stop that only ticks
        widgets::SetMenuRowCount(r1, 5);
        s_none_row = r1;
        static const widgets::NavItem items[widgets::kNavItems] = {
            {IconAction::kSettings, "Settings", OnClick, nullptr},
            {IconAction::kWifi, "Wi-Fi", OnClick, nullptr},
            {IconAction::kTime, "Time", OnClick, nullptr},
            {IconAction::kSticky, "Sticky", nullptr, nullptr},  // no screen: a stop that only ticks
            {IconAction::kHome, "Home", OnClick, nullptr},
        };
        // The footer's click handlers share one counter each: pass their own index through the items' user pointers.
        static widgets::NavItem live[widgets::kNavItems];
        for (size_t i = 0; i < widgets::kNavItems; ++i) {
            live[i] = items[i];
            live[i].user = Idx(s_next + static_cast<int>(i));
        }
        lv_obj_t *footer = widgets::MakeNavFooter(scr, live, 0 /* Settings is the screen the person is on */);
        At(footer, 0, 176);
        s_footer = footer;
        for (size_t i = 0; i < widgets::kNavItems; ++i) {
            s_tiles[i] = Child(footer, 1 + static_cast<uint32_t>(i));
        }
        s_next += static_cast<int>(widgets::kNavItems);
        lv_obj_t *b_t = widgets::MakeButton(scr, "Record", ButtonVariant::kTonal, dt::kSpacingButtonWidth, Glyph::kMic);
        At(b_t, 24, 296);
        Add("tonal button", b_t);
        lv_obj_t *b_o = widgets::MakeButton(scr, "Cancel", ButtonVariant::kOutline, dt::kSpacingButtonWidth);
        At(b_o, 24, 384);
        Add("outline button", b_o);
        lv_obj_t *b_a = widgets::MakeButton(scr, "Save", ButtonVariant::kAction, dt::kSpacingButtonWidth, Glyph::kCheck);
        At(b_a, 24, 472);
        Add("action button", b_a);
        lv_obj_t *b_g = widgets::MakeButton(scr, "Later", ButtonVariant::kGhost, dt::kSpacingButtonWidth);
        At(b_g, 24, 560);
        Add("ghost button", b_g);
        lv_obj_t *lk = widgets::MakeLink(scr, "Skip");
        At(lk, 300, 576);
        Add("link", lk, dt::kSpacingXs);
        lv_obj_t *pc = widgets::MakeButton(scr, "Cancel", ButtonVariant::kOutline, 212);
        At(pc, 16, 648);
        lv_obj_t *ps = widgets::MakeButton(scr, "Save", ButtonVariant::kAction, 212);
        At(ps, 16 + 212 + 16, 648);
        s_pair_cancel = pc;
        s_pair_save = ps;
        lv_obj_t *dis = widgets::MakeButton(scr, "Later", ButtonVariant::kTonal, 120);
        At(dis, 340, 296);
        lv_obj_add_state(dis, LV_STATE_DISABLED);
        lv_obj_add_event_cb(dis, OnClick, LV_EVENT_CLICKED, Idx(s_next));
        s_disabled = dis;
        s_disabled_idx = s_next++;
        lv_obj_t *dis_a = widgets::MakeButton(scr, "Save", ButtonVariant::kAction, 120);
        At(dis_a, 340, 384);
        lv_obj_add_state(dis_a, LV_STATE_DISABLED);
        s_disabled_action = dis_a;
    }
    lv_obj_t *s_none_row = nullptr, *s_footer = nullptr, *s_tiles[widgets::kNavItems] = {}, *s_pair_cancel = nullptr, *s_pair_save = nullptr,
             *s_disabled = nullptr, *s_disabled_action = nullptr;
    int s_disabled_idx = 0;
};
PageA *s_a = nullptr;

// Page B, as the press mock drew it: icon buttons, the toggle icon button, chips, a segment, radio rows and a choice card.
class PageB final : public router::Screen {
public:
    void OnCreate(lv_obj_t *root, lv_group_t *) override
    {
        ui::StyleScreen(root);
        s_root = root;
        lv_obj_t *scr = Canvas(root);
        const ButtonVariant vs[4] = {ButtonVariant::kAction, ButtonVariant::kOutline, ButtonVariant::kTonal, ButtonVariant::kGhost};
        const char *names[4] = {"action icon button", "outline icon button", "tonal icon button", "ghost icon button"};
        for (int i = 0; i < 4; ++i) {
            lv_obj_t *ib = widgets::MakeIconButton(scr, IconAction::kPlay, vs[i], "Play");
            At(ib, 48 + i * 104, 24);
            Add(names[i], ib);
        }
        lv_obj_t *to_off = widgets::MakeToggleIconButton(scr);
        At(to_off, 48, 112);
        Add("toggle icon button, off", to_off);
        lv_obj_t *to_on = widgets::MakeToggleIconButton(scr);
        At(to_on, 152, 112);
        lv_obj_add_state(to_on, LV_STATE_CHECKED);
        Add("toggle icon button, on", to_on);
        lv_obj_t *c0 = widgets::MakeChip(scr, "Today");
        At(c0, 24, 200);
        Add("chip", c0);
        lv_obj_t *c1 = widgets::MakeChip(scr, "Mon 17 Nov");
        At(c1, 180, 200);
        lv_obj_add_state(c1, LV_STATE_CHECKED);
        Add("chip, chosen", c1);
        static const char *const segs[] = {"Day", "Week", "Month"};
        lv_obj_t *sg0 = widgets::MakeSegment(scr, segs, 3, 0);
        At(sg0, 24, 288);
        lv_obj_set_width(sg0, 432);
        Add("segment item", Child(sg0, 1));
        lv_obj_t *sg1 = widgets::MakeSegment(scr, segs, 3, 0);
        At(sg1, 24, 376);
        lv_obj_set_width(sg1, 432);
        Add("segment item, chosen", Child(sg1, 0));
        lv_obj_t *rr0 = widgets::MakeRadioRow(scr, "Every morning");
        At(rr0, 24, 472);
        lv_obj_set_width(rr0, 432);
        widgets::SetRadioChosen(rr0, true);
        lv_obj_t *rr1 = widgets::MakeRadioRow(scr, "Only on weekdays");
        At(rr1, 24, 568);
        lv_obj_set_width(rr1, 432);
        Add("radio row", rr1);
        Add("radio row, chosen", rr0);
        lv_obj_t *cc = widgets::MakeChoiceCard(scr, "Keep it", false, "Stays in view as a sticky");
        At(cc, 24, 664);
        lv_obj_set_width(cc, 432);
        Add("choice card", cc);
    }
};

// The controls the person left out, and a list view's and a sheet's rows: a page of its own.
class PageC final : public router::Screen {
public:
    void OnCreate(lv_obj_t *root, lv_group_t *) override
    {
        ui::StyleScreen(root);
        s_root = root;
        lv_obj_t *column = lv_obj_create(root);
        lv_obj_remove_style_all(column);
        lv_obj_set_width(column, lv_pct(100));
        lv_obj_set_flex_grow(column, 1);
        lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_hor(column, dt::kSpacingEdge, 0);
        lv_obj_set_style_pad_row(column, dt::kSpacingMd, 0);
        lv_obj_set_scrollable(column, false);
        list = widgets::MakeListView(column, 2, dt::kSpacingTarget);
        for (int i = 0; i < 4; ++i) {
            value_rows[i] = widgets::MakeValueRow(list.root, "Follow-up", "Open").root;
            lv_obj_add_event_cb(value_rows[i], OnClick, LV_EVENT_CLICKED, Idx(s_next));
        }
        value_idx = s_next++;
        widgets::UpdateListView(list);
        network = widgets::MakeNetworkRow(column, "HomeNet", true, 3, widgets::NetworkState::kRest);
        lv_obj_add_event_cb(network, OnClick, LV_EVENT_CLICKED, Idx(s_next));
        network_idx = s_next++;
    }
    widgets::ListView list{};
    lv_obj_t *value_rows[4] = {};
    lv_obj_t *network = nullptr;
    int value_idx = 0, network_idx = 0;
};
PageC *s_c = nullptr;

// A screen with nothing on it: what a built route opens, so a Home row has somewhere to go.
class Blank final : public router::Screen {
public:
    void OnCreate(lv_obj_t *root, lv_group_t *) override { ui::StyleScreen(root); }
};
std::unique_ptr<router::Screen> MakeBlank() { return std::make_unique<Blank>(); }
const router::Route kBuilt[] = {{"notes", router::NoParam<MakeBlank>}};  // Home's fourth row, Notes, is the one built

template <class T>
T *Push()
{
    auto page = std::make_unique<T>();
    T *raw = page.get();
    router::Push(std::move(page));
    lv_obj_update_layout(s_root);
    return raw;
}

// --- Rendering for the gate-2 sheet ----------------------------------------------------------------------------------------------

void Write(const std::string &name)
{
    std::vector<uint8_t> partial(kW * kH), full(kW * kH);
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            const uint8_t v = s_frame[y * kW + x];
            partial[y * kW + x] = lvgl_display::OneBitWhite(v, kH - 1 - y, x) ? 255 : 0;
            const uint8_t level = v >> 6;
            full[y * kW + x] = level == 0 ? 0 : level == 1 ? 0x55 : level == 2 ? 0xAA : 0xFF;
        }
    }
    const auto write = [&](const std::string &path, const std::vector<uint8_t> &px) {
        if (FILE *f = std::fopen(path.c_str(), "wb")) {
            std::fprintf(f, "P5\n%d %d\n255\n", kW, kH);
            std::fwrite(px.data(), 1, px.size(), f);
            std::fclose(f);
        }
    };
    write("build/host/press/" + name + "_partial.pgm", partial);
    write("build/host/press/" + name + "_full.pgm", full);
}

FILE *s_geo = nullptr;
void Geo(const std::string &page, const std::string &name, lv_obj_t *o)
{
    const Box b = Coords(o);
    std::fprintf(s_geo, "{\"page\":\"%s\",\"name\":\"%s\",\"box\":[%d,%d,%d,%d]}\n", page.c_str(), name.c_str(), b.x1, b.y1, b.x2, b.y2);
}

// Every specimen of the page at rest, then each pressed by a real finger — held down, then slid off and lifted, which acts on nothing — and
// written. The pressed frame of a control is the page with that control alone pressed.
void RenderPage(const std::string &page)
{
    Rest();
    Write(page + "_rest");
    for (const Spec &s : s_specs) {
        Geo(page, s.name, s.obj);
    }
    for (size_t i = 0; i < s_specs.size(); ++i) {
        const Box b = Coords(s_specs[i].obj);
        TouchDown(b);
        const std::string tag = std::to_string(i);
        Write(page + "_pressed" + tag);
        // slide off, and lift: the press is lost, nothing acts
        Finger(b.x2 + 3 * dt::kSpacingMd + 40, b.y2 + 3 * dt::kSpacingMd + 40, true);
        Finger(b.x2 + 3 * dt::kSpacingMd + 40, b.y2 + 3 * dt::kSpacingMd + 40, false);
        Run(60);
        // and the same control ringed by the buttons, for the diff against a build with no pressed look
        router::Ring(s_specs[i].obj);
        Redraw();
        Write(page + "_focus" + tag);
        router::ClearRing();
        Redraw();
    }
}

// --- The tests --------------------------------------------------------------------------------------------------------------------

// What a click may change: the chosen state of each specimen and of its siblings (a segment's items, the radio rows). A test puts the page back.
std::vector<std::pair<lv_obj_t *, bool>> s_checked;
uint8_t s_ringed[kW * kH];
void SnapshotChecked()
{
    s_checked.clear();
    for (const Spec &s : s_specs) {
        lv_obj_t *parent = lv_obj_get_parent(s.obj);
        s_checked.push_back({s.obj, lv_obj_has_state(s.obj, LV_STATE_CHECKED)});
        for (uint32_t i = 0; parent != nullptr && i < lv_obj_get_child_count(parent); ++i) {
            lv_obj_t *c = lv_obj_get_child(parent, static_cast<int32_t>(i));
            s_checked.push_back({c, lv_obj_has_state(c, LV_STATE_CHECKED)});
        }
    }
}
bool CheckedChanged()
{
    for (const auto &[obj, was] : s_checked) {
        if (lv_obj_has_state(obj, LV_STATE_CHECKED) != was) {
            return true;
        }
    }
    return false;
}
void RestoreChecked()
{
    for (const auto &[obj, was] : s_checked) {
        lv_obj_set_state(obj, LV_STATE_CHECKED, was);
    }
    Redraw();
}

// A tap: the pressed frame is drawn first, on the control alone, and the press acts at the lift — and the frame after it is the control
// unpressed. The event order is logged for the timing sheet.
void TestTap(const Spec &s)
{
    Rest();
    SnapshotChecked();
    const Box b = Coords(s.obj);
    const int clicks0 = s_clicks[s.idx], flushes0 = s_flushes, notes0 = s_notes;
    TouchDown(b);
    const std::string what = s.name + ": ";
    Check(s_flushes == flushes0 + 1, what + "a tap's touch-down draws one frame (" + N(s_flushes - flushes0) + ")");
    const Diff pressed = Against(s_rest, s_frame, b, s.grow);
    Check(pressed.inside > 0, what + "the frame drawn before the press acts differs from rest inside the control (" + N(pressed.inside) + " px)");
    Check(pressed.outside == 0, what + "and nowhere else (" + N(pressed.outside) + " px outside)");
    Check(s_clicks[s.idx] == clicks0, what + "the press has not acted when the pressed frame is on the glass");
    Check(lv_obj_has_state(s.obj, LV_STATE_PRESSED), what + "the control holds LVGL's pressed state while the finger is down");
    Check(s_notes == notes0 + 1, what + "the pressed frame is told to the counter, one partial (" + N(s_notes - notes0) + ")");
    Lift(b);
    Check(s_clicks[s.idx] == clicks0 + 1, what + "the lift acts, once");
    Check(!lv_obj_has_state(s.obj, LV_STATE_PRESSED), what + "and the pressed state is gone");
    if (!CheckedChanged()) {
        Check(Anywhere(s_rest, s_frame) == 0, what + "the frame after the lift is the rest frame, the look undone (" + N(Anywhere(s_rest, s_frame)) + " px)");
    }
    RestoreChecked();
}

// Slide-off: the contact's pressed look is drawn, the lift off the control past its hit area and `spacing.md` acts on nothing and the next
// frame undraws it.
void TestSlideOff(const Spec &s)
{
    Rest();
    const Box b = Coords(s.obj);
    const int clicks0 = s_clicks[s.idx], flushes0 = s_flushes;
    TouchDown(b);
    Check(s_flushes == flushes0 + 1 && Against(s_rest, s_frame, b, s.grow).inside > 0, s.name + ": slide-off — the pressed frame is drawn at the touch");
    const int32_t x = b.x2 + 3 * dt::kSpacingMd, y = b.y2 + 3 * dt::kSpacingMd;
    Finger(x, y, true);
    Run(60);
    Check(s_flushes == flushes0 + 1, s.name + ": slide-off — sliding draws no frame (the look stays until the lift) (" + N(s_flushes - flushes0) + ")");
    Finger(x, y, false);
    Run(60);
    Check(s_clicks[s.idx] == clicks0, s.name + ": slide-off — the lift acts on nothing");
    Check(!lv_obj_has_state(s.obj, LV_STATE_PRESSED), s.name + ": slide-off — the pressed state is cleared");
    Check(s_flushes == flushes0 + 2, s.name + ": slide-off — a second frame undraws it (" + N(s_flushes - flushes0) + " frames)");
    Check(Anywhere(s_rest, s_frame) == 0, s.name + ": slide-off — the glass is back to the rest frame (" + N(Anywhere(s_rest, s_frame)) + " px)");
}

// OK: the keypad's OK sends LV_EVENT_PRESSED to the ringed control, and LVGL's class handler sets LV_STATE_PRESSED for it. No frame may
// draw it — not at the key's down, not through a hold of a second and a half — and the press still acts at the release.
void TestOk(const Spec &s)
{
    Rest();
    SnapshotChecked();
    // The ring first: the first OK only rings what has the focus (DESIGN → Focus and input); then the ringed frame is the baseline.
    router::Ring(s.obj);
    Redraw();
    std::memcpy(s_ringed, s_frame, sizeof s_ringed);
    const int clicks0 = s_clicks[s.idx], notes0 = s_notes;
    bool ever_pressed = false;
    KeyRead1(LV_KEY_ENTER, true);
    for (int i = 0; i < 6; ++i) {
        Run(10);
        ever_pressed = ever_pressed || lv_obj_has_state(s.obj, LV_STATE_PRESSED);
    }
    Check(!ever_pressed, s.name + ": OK — the control never holds the pressed state");
    Check(Anywhere(s_ringed, s_frame) == 0, s.name + ": OK — the frame while the key is down is the ringed frame, no pressed look (" + N(Anywhere(s_ringed, s_frame)) + " px)");
    Check(s_notes == notes0, s.name + ": OK — no pressed frame is told to the counter");
    KeyRead1(LV_KEY_ENTER, false);
    Run(60);
    Check(s_clicks[s.idx] == clicks0 + 1, s.name + ": OK — the release acts");
    if (!CheckedChanged()) {
        Check(Anywhere(s_ringed, s_frame) == 0, s.name + ": OK — and the frame after is the ringed frame (" + N(Anywhere(s_ringed, s_frame)) + " px)");
    }
    RestoreChecked();
    router::ClearRing();
    Redraw();
}

// A hold of OK — a second and a half, the AI button's recording — never draws it either, for the whole hold.
void TestHold(const Spec &s)
{
    Rest();
    SnapshotChecked();
    router::Ring(s.obj);
    Redraw();
    std::memcpy(s_ringed, s_frame, sizeof s_ringed);
    const int notes0 = s_notes, flushes0 = s_flushes;
    bool ever_pressed = false;
    KeyRead1(LV_KEY_ENTER, true);
    for (int i = 0; i < 150; ++i) {
        Run(10);
        KeyRead1(LV_KEY_ENTER, true);  // a held key reads as pressed on every poll
        ever_pressed = ever_pressed || lv_obj_has_state(s.obj, LV_STATE_PRESSED);
    }
    const int drawn = s_flushes - flushes0;
    Check(!ever_pressed && Anywhere(s_ringed, s_frame) == 0,
          s.name + ": a hold of OK — the control never holds the pressed state and the last frame of the 1.5 s is the ringed frame (" + N(drawn) +
              " frames sent, " + N(Anywhere(s_ringed, s_frame)) + " px differ)");
    Check(s_notes == notes0, s.name + ": a hold of OK — no pressed frame is told to the counter");
    KeyRead1(LV_KEY_ENTER, false);
    Run(60);
    RestoreChecked();
    router::ClearRing();
    Redraw();
}

// A touch on a control that is left out draws nothing at all: no frame differs from rest, anywhere.
void TestNoLook(const std::string &name, lv_obj_t *obj, bool state_cleared, int expect_clicks_idx = -1)
{
    Rest();
    const Box b = Coords(obj);
    const int notes0 = s_notes;
    TouchDown(b);
    const int drawn = Anywhere(s_rest, s_frame);
    Check(drawn == 0, name + ": no pressed look — a finger on it changes no pixel (" + N(drawn) + " px)");
    if (state_cleared) {
        Check(!lv_obj_has_state(obj, LV_STATE_PRESSED), name + ": no pressed look — the router took LVGL's pressed state off at once");
    }
    Check(s_notes == notes0, name + ": no pressed look — no frame is told to the counter");
    Lift(b);
    Check(Anywhere(s_rest, s_frame) == 0 || expect_clicks_idx >= 0, name + ": and the lift draws nothing either");
    Redraw();
}

// A control that does nothing when pressed but is not left out — a Home menu row whose screen is not built — draws the pressed frame like any
// tap whose press acts: the frame on the row alone, then the lift, which opens nothing, brings the rest frame back.
void TestPressedNoAction(const std::string &name, lv_obj_t *obj)
{
    Rest();
    const Box b = Coords(obj);
    const int flushes0 = s_flushes, notes0 = s_notes;
    TouchDown(b);
    const Diff d = Against(s_rest, s_frame, b);
    Check(s_flushes == flushes0 + 1 && d.inside > 0 && d.outside == 0, name + ": a tap draws the pressed frame on the row alone (" + N(d.inside) + " px in, " + N(d.outside) + " out)");
    Check(lv_obj_has_state(obj, LV_STATE_PRESSED) && s_notes == notes0 + 1, name + ": it holds the pressed state and the frame is told to the counter");
    Lift(b);
    Check(!lv_obj_has_state(obj, LV_STATE_PRESSED) && Anywhere(s_rest, s_frame) == 0, name + ": the lift opens nothing and the next frame is the rest frame (" + N(Anywhere(s_rest, s_frame)) + " px)");
    Redraw();
}

void TestControls()
{
    s_specs.clear();
    s_next = 0;
    s_a = Push<PageA>();
    // The footer's tiles that do something: Wi-Fi, Time, Home (Settings is the screen the person is on, a tile with no screen is left out).
    // Tile indices as the footer's click counters were handed out: the menu row took 0, so the tiles are 1..5.
    s_specs.push_back({"footer tile, Wi-Fi", s_a->s_tiles[1], 2});
    s_specs.push_back({"footer tile, Time", s_a->s_tiles[2], 3});
    s_specs.push_back({"footer tile, Home", s_a->s_tiles[4], 5});
    Rest();
    for (const Spec &s : s_specs) {
        TestTap(s);
        TestSlideOff(s);
        TestOk(s);
        TestHold(s);
    }
    // The left-out ones on page A.
    TestNoLook("the footer's tile of the screen the person is on (Settings)", s_a->s_tiles[0], true);
    TestNoLook("a footer tile with no screen yet", s_a->s_tiles[3], true);
    TestPressedNoAction("a menu row with no screen yet", s_a->s_none_row);
    TestNoLook("the footer's mic", Child(s_a->s_footer, 0), false);
    TestNoLook("a disabled tonal button", s_a->s_disabled, true, s_a->s_disabled_idx);
    TestNoLook("a disabled action button", s_a->s_disabled_action, true);
    // A disabled control acts on nothing at all, by touch and by OK.
    {
        router::Ring(s_a->s_disabled);
        Check(s_clicks[s_a->s_disabled_idx] == 0, "a disabled button was never clicked");
        router::ClearRing();
    }
    // OK on the control that does nothing draws nothing either (a menu row with no screen: its ring is all it shows).
    // The mic, the current tile and the dead row are stops or not; none draws a pressed look under OK:
    for (lv_obj_t *none : {s_a->s_none_row, s_a->s_tiles[0], s_a->s_tiles[3]}) {
        Rest();
        router::Ring(none);
        Redraw();
        std::memcpy(s_ringed, s_frame, sizeof s_ringed);
        KeyRead1(LV_KEY_ENTER, true);
        Run(60);
        Check(Anywhere(s_ringed, s_frame) == 0 && !lv_obj_has_state(none, LV_STATE_PRESSED), "OK on a control that does nothing draws no pressed look");
        KeyRead1(LV_KEY_ENTER, false);
        Run(60);
        router::ClearRing();
        Redraw();
    }
    router::Pop();
    Run(60);
}

void TestPageB()
{
    s_specs.clear();
    s_next = 0;
    Push<PageB>();
    Rest();
    for (const Spec &s : std::vector<Spec>(s_specs)) {
        TestTap(s);
        TestSlideOff(s);
        TestOk(s);
        TestHold(s);
    }
    router::Pop();
    Run(60);
}

void TestLeftOut()
{
    s_specs.clear();
    s_next = 0;
    s_c = Push<PageC>();
    Rest();
    TestNoLook("a value row in a list view", s_c->value_rows[0], false, s_c->value_idx);
    TestNoLook("a Wi-Fi network row", s_c->network, false, s_c->network_idx);
    router::Pop();
    Run(60);
}

// The keyboard's keys — typing is the most frequent press on the device — and a select sheet's rows, which are overlays with a group of their own.
void TestOverlays()
{
    s_specs.clear();
    s_next = 0;
    Push<PageB>();
    widgets::KeyboardConfig config{};
    config.title = "Join HomeNet";
    config.min_length = 8;
    config.max_length = 63;
    config.action = "Join";
    config.done = [](bool, void *) {};
    const widgets::Keyboard keyboard = widgets::OpenKeyboard(config);
    lv_obj_update_layout(keyboard.screen);
    lv_obj_t *key = lv_group_get_obj_by_index(s_bound, 0);
    Check(key != nullptr, "the keyboard's first key is a stop");
    if (key != nullptr) {
        Rest();
        const Box b = Coords(key);
        TouchDown(b);
        Check(Anywhere(s_rest, s_frame) == 0, "a keyboard key: a finger on it draws no pressed look (" + N(Anywhere(s_rest, s_frame)) + " px)");
        Lift(b);
        Redraw();
    }
    // Cancel and the action are buttons: they do press.
    lv_obj_t *cancel = lv_group_get_obj_by_index(s_bound, static_cast<uint32_t>(lv_group_get_obj_count(s_bound)) - 2);
    if (cancel != nullptr) {
        Rest();
        const Box b = Coords(cancel);
        TouchDown(b);
        const Diff d = Against(s_rest, s_frame, b);
        Check(d.inside > 0 && d.outside == 0, "the keyboard's Cancel button, which is a button, draws its pressed look (" + N(d.inside) + " px, " + N(d.outside) + " outside)");
        Lift(b);  // the tap closes the keyboard: Cancel
    }
    Run(60);
    router::Pop();
    Run(60);
}

// The event order of a tap, with the glass busy for the length of a partial: the touch, the pressed frame, the lift's press. The glass keeps
// the lift in its queue until the frame has landed (Press: "an OK pressed before the frame lands waits and acts"), so the press acts
// when the frame ends, however short the tap. Written for the timing sheet.
void TestOrder(const char *board, uint32_t partial_ms, FILE *out)
{
    s_specs.clear();
    s_next = 0;
    PageA *a = Push<PageA>();
    (void)a;
    Spec &row = s_specs[0];
    Rest();
    s_flush_ms = partial_ms;
    s_log.clear();
    const Box b = Coords(row.obj);
    const uint32_t t0 = s_ms + 10;  // the contact begins at this read
    Log("(the board: " + std::string(board) + "; a partial takes " + N(static_cast<int>(partial_ms)) + " ms; the tap lasts 100 ms)");
    Log("touch begins (t = 0)");
    Finger((b.x1 + b.x2) / 2, (b.y1 + b.y2) / 2, true);  // LVGL sets the pressed state and draws it in the same pass; the glass is busy for the frame
    // The finger lifts 100 ms after the touch; if the glass is still busy, LVGL reads the lift when the frame has landed.
    const uint32_t lift_at = t0 + 100;
    Log(s_ms <= lift_at ? "the finger lifts (t = 100)" : "the finger has lifted (t = 100); LVGL, busy with the frame, reads it now (t = " + N(static_cast<int>(s_ms - t0)) + ")");
    if (s_ms < lift_at) {
        s_ms = lift_at;
    }
    Finger((b.x1 + b.x2) / 2, (b.y1 + b.y2) / 2, false);
    Run(60);
    std::fprintf(out, "-- %s --\n", board);
    for (const std::string &line : s_log) {
        std::fprintf(out, "%s\n", line.c_str());
    }
    // The order: the touch, then the first frame, which is the pressed one, then the press acts, then the frame of its result.
    int touch_i = -1, frame_i = -1, act_i = -1, result_i = -1;
    for (int i = 0; i < static_cast<int>(s_log.size()); ++i) {
        const bool is_frame = s_log[i].find("frame ") != std::string::npos;
        if (touch_i < 0 && s_log[i].find("touch begins") != std::string::npos) touch_i = i;
        if (touch_i >= 0 && frame_i < 0 && is_frame) frame_i = i;
        if (act_i < 0 && s_log[i].find("the press acts") != std::string::npos) act_i = i;
        if (act_i >= 0 && result_i < 0 && is_frame) result_i = i;
    }
    Check(touch_i >= 0 && frame_i > touch_i && act_i > frame_i && result_i > act_i,
          std::string(board) + ": the event order is touch, the pressed frame, the press acts, the frame of its result");
    s_flush_ms = 0;
    router::Pop();
    Run(60);
}

bool Same(lv_color_t a, lv_color_t b) { return a.red == b.red && a.green == b.green && a.blue == b.blue; }

// StylePressed itself, on bare controls off the glass: each look sets, on LV_STATE_PRESSED alone, the face its rule names, and recolours
// the marks unless told not to. The widgets above reach it through their own builders; this names the rule each look keeps.
void TestStylePressed()
{
    using widgets::detail::PressLook;
    lv_obj_t *scratch = lv_obj_create(nullptr);  // a screen never loaded: nothing here is drawn
    const auto make = [&](PressLook look, bool marks) {
        lv_obj_t *control = lv_obj_create(scratch);
        lv_obj_t *mark = lv_image_create(control);
        widgets::detail::StylePressed(control, look, marks);
        lv_obj_add_state(control, LV_STATE_PRESSED);
        lv_obj_add_state(mark, LV_STATE_PRESSED);
        return std::make_pair(control, mark);
    };
    const lv_color_t white = ui::Level(dt::kColorTextOnFill), black = ui::Level(dt::kColorTextPrimary);
    const auto [fill, fill_mark] = make(PressLook::kFill, true);
    Check(Same(lv_obj_get_style_bg_color(fill, LV_PART_MAIN), ui::Level(dt::kColorSurfacePressed)) &&
              Same(lv_obj_get_style_image_recolor(fill_mark, LV_PART_MAIN), white),
          "StylePressed kFill: the face `surface-pressed`, its mark `text-on-fill`");
    const auto [edge, edge_mark] = make(PressLook::kEdge, true);
    Check(Same(lv_obj_get_style_bg_color(edge, LV_PART_MAIN), ui::Level(dt::kColorBackground)) &&
              lv_obj_get_style_outline_width(edge, LV_PART_MAIN) == dt::kSpacingStrokeDefault &&
              lv_obj_get_style_outline_pad(edge, LV_PART_MAIN) == -dt::kSpacingStrokeDefault &&
              Same(lv_obj_get_style_image_recolor(edge_mark, LV_PART_MAIN), black),
          "StylePressed kEdge: the face `background` inside a `spacing.stroke.default` edge drawn inside the box, its mark `text-primary`");
    const auto [ghost, ghost_mark] = make(PressLook::kGhost, true);
    Check(lv_obj_get_style_transform_width(ghost, LV_PART_MAIN) == dt::kSpacingXs &&
              Same(lv_obj_get_style_bg_color(ghost, LV_PART_MAIN), ui::Level(dt::kColorSurfacePressed)),
          "StylePressed kGhost: kFill's face, drawn `spacing.xs` wider a side");
    const auto [own, own_mark] = make(PressLook::kFill, false);
    Check(!Same(lv_obj_get_style_image_recolor(own_mark, LV_PART_MAIN), white),
          "StylePressed with marks false: the mark keeps its own look, not `text-on-fill`");
    lv_obj_remove_state(own, LV_STATE_PRESSED);
    Check(lv_obj_get_style_bg_opa(own, LV_PART_MAIN) != LV_OPA_COVER ||
              !Same(lv_obj_get_style_bg_color(own, LV_PART_MAIN), ui::Level(dt::kColorSurfacePressed)),
          "StylePressed: the look is the pressed state's alone");
    lv_obj_delete(scratch);
}

// A Home footer's tile, by the screen it stands for.
lv_obj_t *Tile(lv_obj_t *footer, folloup::Here here) { return widgets::NavFooterTile(footer, static_cast<size_t>(here)); }

// Home at rest, then a menu row and a footer tile each pressed by a real finger, undone by a slide-off, and ringed — the frames the
// gate-2 sheet shows, as the glass has them.
void RenderHome(lv_obj_t *list, lv_obj_t *footer)
{
    Rest();
    Write("home_rest");
    for (uint32_t i = 0; i < lv_obj_get_child_count(list); ++i) Geo("home", "row" + std::to_string(i), Child(list, i));
    for (size_t k = 0; k < widgets::kNavItems; ++k) Geo("home", "tile" + std::to_string(k), widgets::NavFooterTile(footer, k));
    for (const auto &[name, obj] : std::vector<std::pair<std::string, lv_obj_t *>>{
             {"home_row_pressed", Child(list, 3)}, {"home_row0_pressed", Child(list, 0)}, {"home_tile_pressed", Tile(footer, folloup::Here::kTime)}}) {
        const Box b = Coords(obj);
        TouchDown(b);
        Write(name);
        const Diff d = Against(s_rest, s_frame, b);
        Check(d.inside > 0 && d.outside == 0, "Home, " + name + ": only the pressed control's box changes (" + N(d.inside) + " px in, " + N(d.outside) + " out)");
        Finger(b.x2 + 100, b.y2 + 100, true);
        Finger(b.x2 + 100, b.y2 + 100, false);
        Run(60);
        router::Ring(obj);
        Redraw();
        Write(name + "_ringed");
        router::ClearRing();
        Redraw();
    }
}

// Home's own presses: the tile of the screen the person is on (Home) draws nothing, though it clears the glass. Every row draws its pressed
// frame — only Notes, the fourth, opens anything here; the lift on the other four opens nothing.
void TestHomePresses(lv_obj_t *list, lv_obj_t *footer)
{
    TestNoLook("Home's own tile on Home", Tile(footer, folloup::Here::kHome), true);
    for (uint32_t i : {0u, 1u, 2u, 4u}) {
        TestPressedNoAction("Home's row " + std::to_string(i) + ", whose screen is not built", Child(list, i));
    }
    Spec notes{"Home's Notes row (built)", Child(list, 3), s_next++};
    lv_obj_add_event_cb(notes.obj, OnClick, LV_EVENT_CLICKED, Idx(notes.idx));
    s_specs.clear();
    s_specs.push_back(notes);
    lv_obj_t *time = Tile(footer, folloup::Here::kTime);
    s_specs.push_back({"Home's Time tile", time, s_next});
    lv_obj_add_event_cb(time, OnClick, LV_EVENT_CLICKED, Idx(s_next++));
    for (const Spec &sp : s_specs) {
        TestSlideOff(sp);  // a tap or OK on Notes opens its screen: the kit's own rows walk the full set above
    }
}

// P1's card, as home_lvgl_test draws it: 5 To-dos, the first 2 done, then 12 Notes, the first 3 of all marked for follow-up, each a
// minute apart on Nov 28, 2026; and B1's bar from the boot — 10:42 AM on Sunday Nov 29, 2026, the gauge at 82 %, no USB. The live model
// is booted over it before the seal, as the shell boots it.
void BootP1()
{
    world::Reset();
    constexpr int kTodos = 5, kDone = 2, kNotes = 12, kFollowups = 3;
    for (int i = 0; i < kTodos + kNotes; ++i) {
        char id[32];
        std::snprintf(id, sizeof id, "20261128-00%02d00-%04x", i, i);
        const bool todo = i < kTodos;
        world::listing.push_back(world::Recording(id, todo ? archive::RecordingTag::kTask : archive::RecordingTag::kNote,
                                                  world::At(2026, 11, 28, 0, i), 3000, "", i < kFollowups, todo && i < kDone));
    }
    world::clock_valid = true;
    world::now = world::At(2026, 11, 29, 10, 42);
    world::percent = 82;
    world::Boot();
}

// The rest of B1's bar, as the services tell it after the boot: Wi-Fi joined to "Home", and Gemini's key checked, so the star shows.
void JoinB1()
{
    world::wifi.connected = true;
    world::wifi.ssid = "Home";
    world::wifi.ip_address = "192.168.1.20";
    world::WifiEvent(wifi_service::State::kConnected);
    world::gemini_ready = true;
    world::GeminiEvent();
}

// Home, as the glass has it, drawn from the live model over P1's card under B1's bar: rendered, then pressed.
void TestHome()
{
    const widgets::DeviceStatus &bar = folloup::Status();
    Check(folloup::Home().todos_total == 5 && folloup::Home().todos_done == 2 && folloup::Home().notes == 12 &&
              folloup::Home().followups == 3 && bar.clock != nullptr && std::strcmp(bar.clock, "10:42 AM") == 0 &&
              bar.wifi == widgets::WifiState::kConnected && bar.gemini_ready && bar.battery_percent == 82 && !bar.charging,
          "Home is drawn over P1's card under B1's bar, from the live model");
    router::PopToRoot();
    folloup::home::Apply(folloup::Home(), folloup::Status());
    folloup::home::SetGreeting(1);
    Run(60);
    lv_obj_t *root = lv_screen_active();
    s_root = root;
    lv_obj_t *content = Child(root, 1), *footer = Child(root, 2);
    lv_obj_t *list = Child(content, 3);
    RenderHome(list, footer);
    TestHomePresses(list, footer);
}

// The kit's two specimen pages, each at rest and with every control pressed, for the gate-2 sheet.
void RenderPages()
{
    s_specs.clear();
    s_next = 0;
    s_a = Push<PageA>();
    s_specs.push_back({"footer tile", s_a->s_tiles[2], 3});
    s_specs.push_back({"pair, Cancel (outline)", s_a->s_pair_cancel, -1});
    s_specs.push_back({"pair, Save (action)", s_a->s_pair_save, -1});
    RenderPage("A");
    router::Pop();
    Run(60);
    s_specs.clear();
    s_next = 0;
    Push<PageB>();
    RenderPage("B");
    router::Pop();
    Run(60);
}

// LVGL on an 800 x 480 L8 display with a keypad and a pointer read by event, the ui, the router and Home built from FolloUp's own
// screen; false if any of it did not start.
bool Start()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;  // LVGL's own heap is 64 KB: a page of widgets and Home need more
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        lv_mem_add_pool(heap + i * kPool, kPool);
    }
    lv_tick_set_cb(Ticks);
    lv_display_t *display = lv_display_create(kW, kH);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, s_buffer, nullptr, sizeof s_buffer, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, Flush);
    lv_display_set_theme(display, nullptr);
    s_keys = lv_indev_create();
    lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(s_keys, ReadKeys);
    lv_indev_set_mode(s_keys, LV_INDEV_MODE_EVENT);
    s_touch = lv_indev_create();
    lv_indev_set_type(s_touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_touch, ReadTouch);
    lv_indev_set_mode(s_touch, LV_INDEV_MODE_EVENT);
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("press test: ui or the router did not start\n");
        return false;
    }
    router::AddRoutes({kBuilt, 1});
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    BootP1();
    app_hooks::Seal();
    JoinB1();  // the services' news lands on LVGL's next pass, below
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("press test: home did not build\n");
        return false;
    }
    Run(100);
    return true;
}

}  // namespace

int main()
{
    if (!Start()) {
        return 1;
    }
    mkdir("build/host/press", 0755);
    s_geo = std::fopen("build/host/press/geometry.jsonl", "w");
    TestHome();
    RenderPages();
    std::fclose(s_geo);

    TestControls();
    TestPageB();
    TestLeftOut();
    TestOverlays();
    if (FILE *out = std::fopen("build/host/press/order.txt", "w")) {
        TestOrder("V1.0 (SSD1677)", 515, out);
        TestOrder("V2.0 (SSD2677)", 381, out);
        std::fclose(out);
    }
    TestStylePressed();
    std::printf("pressed look on LVGL: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
