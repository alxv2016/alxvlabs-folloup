// Host test of Wi-Fi (components/folloup/wifi.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router, the kit's keyboard and Toast, on the computer with no board:
// every state the approved draft draws — the list at rest, a row ringed, the second page, a long name at rest and paging, the keyboard a secured network opens, an open network chosen,
// the wait, the joined and the refused toasts, Disconnect, and each empty state with its Connect disabled — drawn as the glass draws it, partial and full, to build/host/wifi/*.pgm for the
// gate-2 sheet beside the approved mock, and what must hold of them: the column and its gaps, the rows' marks, the walk and where it opens, five a page, the keyboard's one step (Cancel
// discards, Connect joins at once), an open network, each toast with its sound, Connect's disabled reason, the long name's pass, news that lands under a covering screen, the shared radio,
// the footer's tile and the live model's Wi-Fi (FOLLOUP_UI_PORT §16).
// Every state is drawn from the live model (live_wifi.cpp) over the services' stand-ins (tests/host/stand_ins/world.h,
// FOLLOUP_UI_PORT §6, step 3b): the scan the service hears, the network it joined, the one it keeps, and its events — a
// scan landing, a join starting and landing or refused, a drop — told as its handlers' task tells them; the person's
// presses go through the screens, and the radio through Settings' toggle.
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh wifi_lvgl

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "app_hooks.h"
#include "design_tokens.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/network_details.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/settings.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/wifi.h"
#include "lvgl.h"
#include "language/language.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

// The toast's info mark, internal to the widgets component: told apart from a done's task mark by its image.
extern "C" const lv_image_dsc_t widgets_mark_glyph_toast_info;

namespace dt = design_tokens;
namespace fw = folloup::wifi;
namespace nd = folloup::network_details;
namespace ws = wifi_service;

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

// The keypad's read: what KeyOk queued, through the router's hook as lvgl_display's read feeds it; with nothing queued, up.
std::deque<bool> s_ok_reads;  // OK down (true) or up, one a read
void ReadKeys(lv_indev_t *indev, lv_indev_data_t *data)
{
    data->key = LV_KEY_ENTER;
    data->state = LV_INDEV_STATE_RELEASED;
    if (s_ok_reads.empty()) {
        return;
    }
    data->state = s_ok_reads.front() ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    s_ok_reads.pop_front();
    if (s_key_hook != nullptr) {
        s_key_hook(indev, data);
    }
}

// OK pressed and let go through LVGL's keypad, each a read of its own: LVGL acts inside the read, as on the board.
void KeyOk()
{
    for (const bool down : {true, false}) {
        s_ok_reads.push_back(down);
        lv_indev_read(s_keys);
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
// Whether the toast up draws the info mark (an info: a network left or forgotten; DESIGN → Exceptions → The toast's marks), not the task mark of a done.
bool ToastIsInfo() { return widgets::ToastNow().mark != nullptr && lv_image_get_src(widgets::ToastNow().mark) == &widgets_mark_glyph_toast_info; }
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

// --- The world the live Wi-Fi reads (tests/host/stand_ins/world.h) --------------------------------------------------------------------

// The networks the approved draft lists: the first six are W1's, 0 to 7 W2's, and 8 is W7's name too long for its row.
// The draft's long name, "Library Free WiFi Guest Network 5", is 33 bytes, one past the 32 an SSID holds, so the live
// logic keeps 32: the name here is the longest a network can have, with the draft's words to its last page.
constexpr const char *kLongName = "Library Free WiFi Guest Network5";
static_assert(sizeof("Library Free WiFi Guest Network5") - 1 == 32, "the longest SSID");
struct Net {
    const char *ssid;
    bool secured;
    int bars;
};
const Net kNets[] = {
    {"Home Studio", true, 3},  {"Maple Cafe Guest", false, 3}, {"Office-5G", true, 3},   {"NETGEAR42", true, 2},
    {"Pixel_7731", true, 1},   {"Library Free WiFi", false, 3}, {"Apt 3B", true, 2},      {"xfinitywifi", false, 1},
    {kLongName, true, 2},
};
constexpr const char *kHome = "Home Studio";
constexpr const char *kOffice = "Office-5G";
constexpr const char *kAddress = "192.168.1.42";  // a private address and mask, as a home network gives them
constexpr const char *kMask = "255.255.255.0";

std::vector<Net> Nets(std::initializer_list<int> picks)
{
    std::vector<Net> out;
    for (const int i : picks) out.push_back(kNets[i]);
    return out;
}

// The signal the service reads for `bars`, by live_rules' SignalBars: -50 dBm and up three, -60 two, -70 one.
int Rssi(int bars) { return bars >= 3 ? -45 : bars == 2 ? -55 : bars == 1 ? -65 : -75; }

// What the service's next scan hears, strongest first as the driver lists it (the list keeps the order given).
void Hear(const std::vector<Net> &nets)
{
    world::scan = {};
    world::scan.state = ws::ScanState::kComplete;
    for (const Net &n : nets) {
        ws::ScannedNetwork heard;
        heard.ssid = n.ssid;
        heard.rssi = Rssi(n.bars);
        heard.auth_mode = n.secured ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
        world::scan.networks.push_back(heard);
    }
}

// The service joined to `ssid`, with its address; or joined to none.
void JoinedTo(const char *ssid, int bars)
{
    world::wifi.joining = false;
    world::wifi.connected = true;
    world::wifi.ssid = ssid;
    world::wifi.ip_address = kAddress;
    world::wifi.netmask = kMask;
    world::wifi.rssi = Rssi(bars);
}
void Unjoined()
{
    world::wifi.joining = false;
    world::wifi.connected = false;
    world::wifi.ssid.clear();
    world::wifi.ip_address.clear();
    world::wifi.netmask.clear();
    world::wifi.rssi = 0;
}

// The service tells a change, as its handlers' task does, and Gemini's service tells the network it heard with it, so
// the bar's star follows the join; LVGL's next pass draws it.
void Tell(ws::State state, const char *detail = "")
{
    world::WifiEvent(state, detail);
    world::GeminiEvent();
    Settle();
}

// A join the person started is running: the service has left the network it was on and joins.
void TellJoining(const char *ssid)
{
    world::wifi.connected = false;
    world::wifi.ip_address.clear();
    world::wifi.netmask.clear();
    Tell(ws::State::kConnecting, ssid);
}

// The service's join lands: joined, and the network kept, as ConnectToNetwork saves it on success.
void TellJoined(const char *ssid, int bars = 3)
{
    JoinedTo(ssid, bars);
    world::wifi.saved_ssid = ssid;
    Tell(ws::State::kConnected, kAddress);
}

// The service's join fails, with the reason its disconnect gives.
const char *DetailOf(ConnectFailure failure)
{
    return failure == ConnectFailure::kPassword ? "AUTH FAILED" : failure == ConnectFailure::kNotFound ? "AP NOT FOUND" : "CONNECT TIMEOUT";
}
void TellRefused(ConnectFailure failure)
{
    Unjoined();
    Tell(ws::State::kDisconnected, DetailOf(failure));
}

// The service has left the network: after a Disconnect or a Forget, or the network dropped.
void TellLeft()
{
    Unjoined();
    Tell(ws::State::kDisconnected, "ASSOC LEAVE");
}

// Whatever stands over Home goes: sheets, dialogs, overlays, a sticky, the screens.
void Leave()
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    router::DismissOverlays();
    folloup::sticky::Close();
    router::PopToRoot();
    Settle();
}

int RowNamed(const char *ssid)
{
    const fw::Parts p = P();
    for (int i = 0; i < p.row_count; ++i) {
        if (NameOf(p.rows[i]) == ssid) return i;
    }
    return -1;
}

// Settings' Wi-Fi toggle, by a tap, from the screen on top; Back again. Off, the service stops the station and says the
// network is gone.
void Radio(bool on)
{
    if (folloup::Settings().wifi == on) return;
    router::PushRoute("settings");
    Settle();
    Tap(Coords(folloup::settings::PartsNow().wifi.toggle));
    if (!on) TellLeft();
    router::Pop();
    Settle();
}

// The live join's news stands as at a boot: no join running, the last one Home Studio's and told, no Disconnect untold.
// A join lasts in the live model, which a screen built later picks its network by, so a test that joined another leaves
// it for this.
bool Settled()
{
    const folloup::WifiData &d = D();
    const bool join = d.connect.phase == ConnectPhase::kIdle ||
                      (d.connect.phase == ConnectPhase::kSucceeded && d.connect.told && d.connect.ssid != nullptr && std::strcmp(d.connect.ssid, kHome) == 0);
    return join && (d.disconnect.generation == 0 || d.disconnect.told);
}

// Brings it back as a person would: Wi-Fi opened, whatever runs ends and is told, Home Studio chosen, its password typed
// and joined, the toast taken away.
void SettleJoin()
{
    if (Settled()) return;
    Leave();
    Radio(true);
    world::wifi.saved_ssid = kHome;
    Hear(Nets({0, 1, 2, 3, 4, 5}));
    router::PushRoute("settings.wifi");
    Settle();
    TellRefused(ConnectFailure::kGeneric);  // a join still running gives up: the screen on top tells it
    if (widgets::ToastShowing()) KeyDown();
    if (D().scan != ScanPhase::kRunning) Click(P().scan);
    Tell(ws::State::kScanCompleted);
    if (widgets::ToastShowing()) KeyDown();
    Click(P().rows[RowNamed(kHome)]);
    Type("test-pass");
    Click(KeyAction());
    TellJoined(kHome);
    if (widgets::ToastShowing()) KeyDown();
    Leave();
}

// One state of the list: what the scan hears, which of them the service joined (-1 none) and keeps, the radio, and how
// the scan Wi-Fi starts as it opens lands — with the networks, a failure, or not yet.
struct Scene {
    std::vector<Net> heard;
    int joined = 0;
    bool radio = true;
    bool landed = true;
    bool scan_fails = false;
    const char *saved = kHome;
};
const Scene kW1{Nets({0, 1, 2, 3, 4, 5})};
const Scene kW2{Nets({0, 1, 2, 3, 4, 5, 6, 7})};
const Scene kW3{{}, -1, true, false};
const Scene kW4{{}, -1};
const Scene kW5{{}, -1, true, true, true};
const Scene kW6{Nets({0, 1, 2, 3, 4, 5}), -1, false};
const Scene kW7{Nets({0, 1, 2, 8, 3, 4})};

bool s_opening_scanned = false;  // the last opening of Wi-Fi started a scan

// The world before Wi-Fi opens: the join settled, the radio, the network kept and joined, what the next scan hears.
void Ready(const Scene &scene)
{
    SettleJoin();
    Radio(scene.radio);
    world::wifi.saved_ssid = scene.saved != nullptr ? scene.saved : "";
    Hear(scene.heard);
    if (scene.radio && scene.joined >= 0) {
        const Net &n = scene.heard[static_cast<size_t>(scene.joined)];
        JoinedTo(n.ssid, n.bars);
        Tell(ws::State::kConnected, kAddress);
    } else {
        TellLeft();
    }
}

// The scan Wi-Fi started as it opened lands, as the scene says.
void Land(const Scene &scene)
{
    s_opening_scanned = D().scan == ScanPhase::kRunning;
    if (s_opening_scanned && scene.landed) {
        Tell(scene.scan_fails ? ws::State::kScanFailed : ws::State::kScanCompleted);
    }
}

// Wi-Fi in `scene`, built afresh through the router: Home under it, the screen on top, no ring.
void Open(const Scene &scene)
{
    Leave();
    Ready(scene);
    router::PushRoute("settings.wifi");
    Settle();
    Land(scene);
}

// The person chose Office-5G, typed its password and pressed Connect on W1: the join runs.
void StartOfficeJoin()
{
    Open(kW1);
    Click(P().rows[RowNamed(kOffice)]);
    Type("hunter22");
    Click(KeyAction());
    TellJoining(kOffice);
}

// W8: Wi-Fi built again while that join runs (its wait told again).
void OpenJoining()
{
    StartOfficeJoin();
    Leave();
    router::PushRoute("settings.wifi");
    Settle();
}

// W9 and W10: the join landed, or was refused, while Wi-Fi was not up; then Wi-Fi opened (its outcome told once).
void OpenAfterJoin(bool joined)
{
    StartOfficeJoin();
    Leave();
    if (joined) {
        TellJoined(kOffice);
    } else {
        TellRefused(ConnectFailure::kPassword);
    }
    router::PushRoute("settings.wifi");
    Settle();
    Land(kW1);
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// The column at rest: the title under the bar at the column's x, five rows from y 148 each 64 apart by 80, the count under the band, Scan and Connect over the tiles; the walk and where it opens.
void TestLayout()
{
    Open(kW1);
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
    Open(kW1);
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
    Open(kW2);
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
    Open(kW1);
    Check(widgets::ListViewPages(P().list) == 2, "six are two pages");
    SaveFrame("w1_pages");
}

// The walk, one pass: the rows, Scan, Connect, the five tiles, and round; UP wraps the other way.
void TestWalk()
{
    Open(kW1);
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
    Open(kW1);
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
    const uint32_t joins0 = D().connect.generation;
    Click(KeyCancel());
    Check(!router::OverlayOpen() && fw::Input() == nullptr && D().connect.generation == joins0 && D().connect.phase != ConnectPhase::kStarted && !widgets::ToastShowing(),
          "Cancel closes the keyboard and joins nothing");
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
    TellJoining(kOffice);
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
    TellJoined(kOffice);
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
        OpenJoining();
        const int bad0 = s_error;
        TellRefused(c.failure);
        const std::string want = std::string(c.before) + "Office-5G" + c.after;
        Check(ToastWords() == want && s_error == bad0 + 1 && D().connect.told, "the failure reads " + want + ", with the error sound (" + ToastWords() + ")");
        Check(D().in_use == -1 && Label(P().connect) == "Connect", "no network is in use after it, and Connect reads Connect");
        SaveFrame(c.frame);
        CheckCoversFoot(std::string("the failed join, ") + c.frame);
    }
    OpenAfterJoin(false);
    Check(widgets::ToastShowing() && ToastWords() == "Couldn\xE2\x80\x99t connect to Office-5G. Check the password.", "W10 opens on the refused password's toast (" + ToastWords() + ")");
    Check(fw::Chosen() == 2 && Chosen(P().rows[2]), "a screen built after a join keeps the network it was for chosen");
    // The refusal is three lines: its box reaches up into the count's band, and with the count hidden no letter of it shows sliced above the toast.
    const Box toast = Coords(widgets::ToastNow().box), count_band = Coords(P().count);
    Check(widgets::ToastLinesFor(ToastWords().c_str()) == 3 && toast.y1 < count_band.y2 && Hidden(P().count), "the refused toast is three lines, reaches into the count's band, and the count is hidden");
    Check(!HasInk(0, Coords(P().rows[4]).y2 + 1, kW - 1, toast.y1 - 1), "no ink shows between the list and the toast: no letter of the count is sliced");
    SaveFrame("w10_refused");
    CheckCoversFoot("the three-line refusal");
    // A later visit, the refusal told and the station back on the network it keeps: the network in use leads again, not the refused join's.
    Leave();
    TellJoined(kHome);
    router::PushRoute("settings.wifi");
    Settle();
    Land(kW1);
    Check(D().connect.phase == ConnectPhase::kFailed && D().connect.told && D().in_use >= 0, "the refused join stays told and a network is in use again");
    Check(fw::Chosen() == D().in_use && Chosen(P().rows[D().in_use]) && !Chosen(P().rows[RowNamed(kOffice)]),
          "a later visit chooses the network in use, not the refused join's (" + N(fw::Chosen()) + ")");
    router::PopToRoot();
    Settle();
    const int bad1 = s_error;
    router::PushRoute("settings.wifi");
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad1, "a screen built again after the outcome shows nothing and sounds nothing");
    OpenJoining();
    Check(widgets::ToastShowing() && ToastWords() == "Connecting to Office-5G\xE2\x80\xA6" && fw::Chosen() == 2, "W8 opens on the wait, Office-5G chosen");
    SaveFrame("w8_joining");
    CheckCoversFoot("the one-line wait");
    router::PopToRoot();
    Settle();
    router::PushRoute("settings.wifi");
    Settle();
    Check(widgets::ToastShowing() && ToastWords() == "Connecting to Office-5G\xE2\x80\xA6", "a wait that still runs is told again whenever the screen is built");
    OpenAfterJoin(true);
    Check(ToastWords() == "Connected to Office-5G" && D().connect.told && fw::Chosen() == 2 && Label(P().connect) == "Disconnect", "W9 opens on the joined toast, Office-5G chosen and in use");
    SaveFrame("w9_joined");
}

// An open network is chosen with no keyboard, and Connect joins it.
void TestOpenNetwork()
{
    Open(kW1);
    lv_obj_t *maple = P().rows[1];
    Ring(maple);
    Click(maple);
    Check(!router::OverlayOpen() && fw::Input() == nullptr, "OK on an open network opens no keyboard");
    Check(fw::Chosen() == 1 && Chosen(maple) && !Chosen(P().rows[0]), "it is the chosen one, and Home Studio, still in use, is white again");
    Check(lv_obj_get_child_count(P().rows[0]) == 4 && D().in_use == 0, "Home Studio keeps its check while another is chosen");
    Check(Label(P().connect) == "Connect", "Connect reads Connect on a network that is not in use");
    SaveFrame("w1_open_chosen");
    Click(P().connect);
    TellJoining("Maple Cafe Guest");
    Check(D().connect.phase == ConnectPhase::kStarted && std::string(D().connect.ssid) == "Maple Cafe Guest" && ToastWords() == "Connecting to Maple Cafe Guest\xE2\x80\xA6",
          "Connect joins it at once: the wait toast reads Connecting to Maple Cafe Guest\xE2\x80\xA6 (" + ToastWords() + ")");
    TellJoined("Maple Cafe Guest");
    Check(ToastWords() == "Connected to Maple Cafe Guest" && D().in_use == 1, "and the join lands");
    Check(widgets::NetworkLineRoom(P().rows[1]) == 320,
          "an open network in use has the room of 320: open 356 less the check and its gap ("
              + N(widgets::NetworkLineRoom(P().rows[1])) + ")");
    // A tap chooses too.
    Open(kW1);
    Tap(Coords(P().rows[1]));
    Check(fw::Chosen() == 1 && !router::OverlayOpen(), "a tap on an open network chooses it with no keyboard");
    Tap(Coords(P().rows[2]));
    Check(fw::Chosen() == 2 && KeyboardUp(), "a tap on a secured network chooses it and opens the keyboard");
}

// The network in use: choosing it opens no keyboard, Connect reads Disconnect, and a press leaves it with a toast.
void TestDisconnect()
{
    Open(kW1);
    lv_obj_t *home = P().rows[0];
    Ring(home);
    Click(home);
    Check(!router::OverlayOpen() && fw::Chosen() == 0, "OK on the network in use opens no keyboard");
    Check(nd::Root() != nullptr && lv_screen_active() == nd::Root(), "OK on the network in use opens its details page, and the row is chosen");
    router::Pop();  // Back to the list: TestNetworkPage walks the page itself
    Settle();
    Check(lv_screen_active() == fw::Root(), "and Back is the list again");
    const int ok0 = s_success;
    const uint32_t left0 = D().disconnect.generation;
    Check(Label(P().connect) == "Disconnect", "the button reads Disconnect");
    Ring(P().connect);
    Click(P().connect);
    TellLeft();
    Check(D().in_use == -1 && D().disconnect.generation == left0 + 1 && D().disconnect.told && !D().disconnect.forgot, "Disconnect leaves the network, and its news, a leave, is told");
    Check(ToastWords() == "Disconnected from Home Studio" && s_success == ok0 + 1 && ToastIsInfo(),
          "the toast reads Disconnected from Home Studio, with the info mark and the success sound (" + ToastWords() + ")");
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

// Connect on a secured network with no password typed (the person, 2026-12-22): the saved network joins with its own
// password and no keyboard; any other asks for its password again, and joins nothing.
void TestConnectWithoutPassword()
{
    Open(kW1);
    lv_obj_t *office = P().rows[2];  // Office-5G: secured, never joined
    Ring(office);
    Click(office);
    Click(KeyCancel());
    Check(!router::OverlayOpen() && fw::Chosen() == 2 && !folloup::WifiSaved("Office-5G"), "Office-5G chosen, the keyboard cancelled");
    Ring(P().connect);
    const uint32_t joins0 = D().connect.generation;
    Click(P().connect);
    Check(KeyboardUp() && D().connect.generation == joins0 && D().connect.phase != ConnectPhase::kStarted,
          "Connect on a secured network that is not the saved one opens the keyboard and joins nothing");
    Click(KeyCancel());
    // Home Studio is the saved network: left, then joined again with no keyboard.
    lv_obj_t *home = P().rows[0];
    Ring(home);
    Click(home);
    Ring(P().connect);
    Click(P().connect);  // Disconnect
    TellLeft();
    Check(D().in_use == -1 && folloup::WifiSaved("Home Studio"), "Disconnect leaves Home Studio and keeps it saved");
    Click(P().connect);
    Check(!router::OverlayOpen() && D().connect.phase == ConnectPhase::kStarted &&
              std::string(D().connect.ssid) == "Home Studio",
          "Connect on the saved network joins it with no keyboard");
    TellJoined(kHome);
    Check(D().in_use == 0 && Label(P().connect) == "Disconnect", "and the join lands");
    // Its saved password refused (the router's changed): Connect asks for one again (the person, 2026-12-22,
    // "Keyboard after refusal").
    Click(P().connect);  // Disconnect
    TellLeft();
    Click(P().connect);
    TellRefused(ConnectFailure::kPassword);
    Check(!folloup::WifiSaved("Home Studio"), "a refused saved password is not used again");
    Ring(P().connect);
    Click(P().connect);
    Check(KeyboardUp() && D().connect.phase == ConnectPhase::kFailed,
          "Connect after the refusal opens the keyboard and joins nothing");
    Click(KeyCancel());
}

// Each empty state: the glyph over its line where the list stood, the count gone, Connect disabled with the line as its reason, Scan live and the focus on it; the walk without Connect.
void CheckEmpty(const Scene &scene, const char *words, const char *frame)
{
    Open(scene);
    const fw::Parts p = P();
    Check(p.row_count == 0 && Hidden(p.host) && !Hidden(p.empty) && Hidden(p.count), std::string(frame) + ": the list and the count give way to the empty block");
    Check(TextOf(widgets::EmptyBlockWords(p.empty)) == words, std::string(frame) + ": the line reads " + words + " (" + TextOf(widgets::EmptyBlockWords(p.empty)) + ")");
    const Box empty = Coords(p.empty);
    Check(empty.x1 == 24 && empty.W() == 432 && empty.y1 == 148 && empty.H() == 384, std::string(frame) + ": the block stands where the list did (" + N(empty.y1) + ")");
    Check(Disabled(p.connect) && widgets::DisabledReason(p.connect) == widgets::EmptyBlockWords(p.empty), std::string(frame) + ": Connect is disabled and its reason is the empty line");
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
    // W3 after a visit whose scan heard nothing: opened over rows from an earlier scan, the opening's scan deletes them
    // with the focus on one, and the screen hands the focus to Scan.
    Open(kW1);
    Open(kW3);
    Check(P().row_count == 0 && lv_group_get_focused(G()) == P().scan && !Ringed(P().scan),
          "opened over an earlier scan's rows, the opening scan deletes them and the focus goes to Scan with no ring, not to a footer tile");
    Open(kW4);
    CheckEmpty(kW3, "Scanning for networks\xE2\x80\xA6", "w3_scanning");
    CheckEmpty(kW4, "No networks found", "w4_none");
    CheckEmpty(kW5, "Couldn\xE2\x80\x99t scan for networks. Try again.", "w5_scan_failed");
    CheckEmpty(kW6, "Wi-Fi is off. Turn it on in Settings.", "w6_wifi_off");
    Check(folloup::Status().wifi == widgets::WifiState::kOff, "with Wi-Fi off the bar says so");
    // A press on a disabled Connect joins nothing.
    Open(kW4);
    const uint32_t joins0 = D().connect.generation;
    Click(P().connect);
    Check(D().connect.generation == joins0 && D().connect.phase != ConnectPhase::kStarted && !widgets::ToastShowing(), "a press on the disabled Connect does nothing");
}

// Scan: the list empties, "Scanning for networks…" stands, and the scan lands as networks, none or a failure; Connect enables when rows come back.
void TestScan()
{
    Open(kW4);
    Ring(P().scan);
    Click(P().scan);
    Check(D().scan == ScanPhase::kRunning && TextOf(widgets::EmptyBlockWords(P().empty)) == "Scanning for networks\xE2\x80\xA6" && Disabled(P().connect), "a press on Scan starts the scan: the empty line says Scanning for networks\xE2\x80\xA6");
    Check(lv_group_get_focused(G()) == P().scan && Ringed(P().scan), "the ring stays on Scan");
    Click(P().scan);
    Check(D().scan == ScanPhase::kRunning, "a second press while it runs starts no second scan");
    Hear(kW1.heard);
    Tell(ws::State::kScanCompleted);
    const fw::Parts p = P();
    Check(p.row_count == 6 && !Hidden(p.host) && Hidden(p.empty) && TextOf(p.count) == "6 networks found" && !Disabled(p.connect), "the networks found fill the list, the count returns and Connect enables");
    Check(fw::Chosen() == 0 && Chosen(p.rows[0]) && Label(p.connect) == "Connect", "the first is chosen when none is in use");
    Check(Same(Stops(), WalkOf(true)) && lv_group_get_focused(G()) == p.scan, "the walk is rows, Scan, Connect, tiles again, and the focus stays on Scan");
    // Scan from a list: it empties but for the network in use.
    Open(kW1);
    Click(P().scan);
    Check(P().row_count == 1 && NameOf(P().rows[0]) == "Home Studio" && Hidden(P().empty), "a scan with a network in use keeps that one in the list while it runs");
    Check(D().scan == ScanPhase::kRunning && Hidden(P().count), "the count is blank while the scan runs, as the earlier page's status line was");
    Tell(ws::State::kScanFailed);
    Check(D().scan == ScanPhase::kFailed, "a failed scan is recorded");
    Check(!Hidden(P().count) && TextOf(P().count) == "1 network found", "and when it lands the count reads 1 network found");
    Open(kW3);
    Tell(ws::State::kScanCompleted);
    Check(TextOf(widgets::EmptyBlockWords(P().empty)) == "No networks found", "a scan that finds none says No networks found");
    Check(D().scan == ScanPhase::kDone, "no scan runs once it landed");
    Open(kW6);
    Click(P().scan);
    Check(D().scan == ScanPhase::kDone && TextOf(widgets::EmptyBlockWords(P().empty)) == "Wi-Fi is off. Turn it on in Settings.", "with Wi-Fi off a press on Scan starts nothing, as the earlier firmware's returns false");
}

// A name too long for its row: a plain cut at rest, no mark; ringed, it pages by whole words with "…", a step each 5 s, one pass, and stays on its first page.
void TestLongName()
{
    Open(kW7);
    const fw::Parts p = P();
    lv_obj_t *row = p.rows[3];
    const std::string full = kLongName;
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
    OpenAfterJoin(false);
    Check(widgets::ToastShowing() && Hidden(P().count), "an outcome toast stands and the count is hidden");
    widgets::ClearToast();
    Settle();
    Check(!widgets::ToastShowing() && !Hidden(P().count) && TextOf(P().count) == "6 networks found", "ClearToast takes it away and the count shows again, with no press");
    fw::Apply(D(), folloup::Status());
    Check(!Hidden(P().count), "and an Apply leaves it showing");
    // A toast that replaces another keeps the count hidden; the same news again too.
    OpenJoining();
    Check(Hidden(P().count), "the wait toast hides the count");
    TellJoined(kOffice);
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
    Open(kW7);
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
    Open(kW7);
    lv_obj_t *row = P().rows[3];
    Ring(row);
    Click(row);
    Check(KeyboardUp(), "the long name opens the keyboard");
    Type("guest2024");  // a secured network that is not the saved one joins only with a password typed
    Click(KeyAction());
    const std::string ssid = kLongName;
    TellJoining(ssid.c_str());
    Check(ToastWords() == Sentence("Connecting to ", ssid, "\xE2\x80\xA6"), "the wait toast says the name or the network by its three lines (" + ToastWords() + ")");
    TellRefused(ConnectFailure::kPassword);
    const std::string want = Sentence("Couldn\xE2\x80\x99t connect to ", ssid, ". Check the password.");
    Check(ToastWords() == want && widgets::ToastLinesFor(ToastWords().c_str()) <= widgets::kToastMaxLines, "the error toast stays within three lines (" + ToastWords() + ")");
    Check(want.find("the network") != std::string::npos, "the long name does not fit three lines in the password's error, so it says the network");
    SaveFrame("toast_longname");
    CheckCoversFoot("the long name's error");
}

// News that lands while a screen covers Wi-Fi is not told on the hidden screen: it waits, untold, and Wi-Fi tells it once when it is back on top.
void TestUnderCover()
{
    OpenJoining();
    router::PushRoute("cover");
    Settle();
    Check(router::Depth() == 3, "another screen covers Wi-Fi");
    const int ok0 = s_success;
    TellJoined(kOffice);
    Check(ToastWords() != "Connected to Office-5G" && !D().connect.told && s_success == ok0, "a join landing under the cover draws no toast, sounds nothing and stays untold (" + ToastWords() + ")");
    router::Pop();
    Settle();
    Check(ToastWords() == "Connected to Office-5G" && D().connect.told && s_success == ok0 + 1, "back on top, Wi-Fi tells it once, with the sound (" + ToastWords() + ")");
    KeyDown();
    router::PushRoute("cover");
    Settle();
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing() && s_success == ok0 + 1, "a second return tells nothing");
}

// The radio is Settings' toggle: Wi-Fi off empties the page with its line and lists nothing, and on again the service
// joins the saved network and the list and the check come back.
void TestSharedRadio()
{
    Open(kW1);
    Radio(false);  // Settings over Wi-Fi, its toggle tapped, Back
    Check(P().row_count == 0 && TextOf(widgets::EmptyBlockWords(P().empty)) == "Wi-Fi is off. Turn it on in Settings." && Disabled(P().connect) && Hidden(P().host),
          "Settings' toggle off empties the page and says Wi-Fi is off");
    Check(folloup::Status().wifi == widgets::WifiState::kOff, "and the bar says off");
    Check(!world::wifi.wifi_enabled && !D().wifi && D().count == 0 && D().in_use == -1, "the service heard the radio go off, and the model lists nothing");
    Click(P().scan);
    Check(D().scan != ScanPhase::kRunning, "with the radio off a press on Scan starts no scan");
    router::PushRoute("settings");
    Settle();
    Tap(Coords(folloup::settings::PartsNow().wifi.toggle));
    Check(world::wifi.wifi_enabled && folloup::Settings().wifi, "on again, the service heard it");
    JoinedTo(kHome, 3);  // the service joins the saved network again
    Tell(ws::State::kConnected, kAddress);
    router::Pop();
    Settle();
    Land(kW1);
    Check(P().row_count == 6 && !Hidden(P().host) && !Disabled(P().connect) && D().in_use == 0 && lv_obj_get_child_count(P().rows[0]) == 4, "on again the list returns with Home Studio joined");
    Check(folloup::Status().wifi == widgets::WifiState::kConnected, "and the bar says connected");
}

// The footer: from Home the Wi-Fi tile opens this screen and replaces what is above Home; on Wi-Fi it only ticks; Settings replaces it.
void TestFooterTile()
{
    Leave();
    Ready(kW1);
    lv_obj_send_event(widgets::NavFooterTile(folloup::home::Footer(), 1), LV_EVENT_CLICKED, nullptr);
    Settle();
    Land(kW1);
    Check(router::Depth() == 2 && P().root != nullptr, "the Wi-Fi tile on Home opens Wi-Fi over it");
    lv_obj_t *root = P().root;
    Click(Tile(1));
    Check(router::Depth() == 2 && P().root == root, "the Wi-Fi tile on Wi-Fi only ticks: nothing is rebuilt");
    Click(Tile(0));
    Check(router::Depth() == 2 && P().root == nullptr && folloup::settings::Root() != nullptr, "the Settings tile replaces Wi-Fi with Settings");
    router::PopToRoot();
    Settle();
}

// The live model's Wi-Fi as the screens read it: the scan's networks with their marks, the one joined with its address,
// the one kept; with the radio off, nothing listed and no address. Its joins, Disconnect and Forget are walked by the
// screens above; live_wifi_test checks the logic's own edges.
void TestModel()
{
    Open(kW1);
    const folloup::WifiData &d = folloup::Wifi();
    Check(d.wifi && d.count == 6 && d.in_use == 0 && std::string(d.networks[0].ssid) == "Home Studio" && d.networks[0].secured && d.networks[0].signal == 3,
          "the scan's six networks, Home Studio in use, secured, three bars");
    Check(!d.networks[1].secured && d.networks[3].signal == 2 && d.networks[4].signal == 1, "open, fair and weak as the scan heard them");
    Check(std::string(d.ip_address) == "192.168.1.42" && std::string(d.netmask) == "255.255.255.0", "the network in use has an address and a mask");
    Check(folloup::WifiSaved("Home Studio") && !folloup::WifiSaved("Office-5G"), "Home Studio is the network kept");
    Open(kW2);
    Check(folloup::Wifi().count == 8, "eight heard, eight listed");
    Open(kW7);
    Check(std::string(folloup::Wifi().networks[3].ssid) == kLongName, "the long name stands fourth, as heard");
    Open(kW6);
    Check(!folloup::Wifi().wifi && folloup::Wifi().count == 0 && std::string(folloup::Wifi().ip_address).empty(), "with the radio off nothing is listed and there is no address");
    Open(kW1);
}

// --- The network details page (network_details_mock2) --------------------------------------------------------------------------------------

nd::Parts NP() { return nd::PartsNow(); }
std::string FactName(int i) { return TextOf(Child(NP().rows[i], 0)); }
std::string FactValue(int i) { return TextOf(Child(NP().rows[i], 1)); }
bool FactShown(int i) { return !Hidden(NP().rows[i]); }
bool PageUp() { return nd::Root() != nullptr && lv_screen_active() == nd::Root(); }
bool ListUp() { return fw::Root() != nullptr && lv_screen_active() == fw::Root(); }
lv_obj_t *DialogCancel() { return lv_group_get_obj_by_index(G(), 0); }
lv_obj_t *DialogAction() { return lv_group_get_obj_by_index(G(), 1); }

void SavePageFrame(const std::string &name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    SavePgm("build/host/wifi/" + name + "_partial.pgm", true);
    SavePgm("build/host/wifi/" + name + "_full.pgm", false);
    const nd::Parts p = NP();
    if (s_geo == nullptr || p.root == nullptr) {
        return;
    }
    Boxes boxes{"{\"name\":\"" + name + "\""};
    boxes.Add("bar", p.bar);
    boxes.Add("title", p.title);
    static const char *const kKeys[nd::kFactCount] = {"row_network", "row_status", "row_signal", "row_ip", "row_mask"};
    for (int i = 0; i < nd::kFactCount; ++i) {
        boxes.Add(kKeys[i], p.rows[i]);
    }
    boxes.Add("back", p.back);
    boxes.Add("forget", p.forget);
    boxes.Add("footer", p.footer);
    const widgets::ToastParts toast = widgets::ToastNow();
    boxes.Add("toast", toast.box);
    boxes.json += "}\n";
    std::fputs(boxes.json.c_str(), s_geo);
    std::fflush(s_geo);
}

// The page over Wi-Fi in W1, opened by OK on the network in use (the row ringed, as a key leaves it), no ring on the page.
void OpenNetworkPage()
{
    Open(kW1);
    Ring(P().rows[0]);
    Click(P().rows[0]);
}

// What the draft's other networks give: the longest name a network has (32 bytes), and one heard with no bars.
std::vector<Net> s_far = {{"Johnson-Family-Network-5GHz-Fast", true, 2}, {"Maple Cafe Guest", false, 0}};

// Wi-Fi's list with the service joined to `row` of those, and keeping it; the page over it by OK on that row.
void OpenFarPage(int row)
{
    Scene scene{s_far, row};
    scene.saved = s_far[static_cast<size_t>(row)].ssid;
    Open(scene);
    Ring(P().rows[row]);
    Click(P().rows[row]);
}

// The rows OK or a tap opens it from: the network in use, and no other.
void TestNetworkEntry()
{
    Open(kW1);
    Check(nd::Root() == nullptr, "no page stands until the network in use is chosen");
    Ring(P().rows[1]);
    Click(P().rows[1]);
    Check(ListUp() && nd::Root() == nullptr && fw::Chosen() == 1, "OK on a network that is not in use chooses it and opens no page");
    Tap(Coords(P().rows[1]));
    Check(ListUp() && nd::Root() == nullptr, "a tap on one that is not in use opens none");
    Click(P().rows[3]);
    Check(nd::Root() == nullptr && KeyboardUp() && fw::Chosen() == 3, "a secured network that is not in use opens its keyboard, and no page");
    Click(KeyCancel());
    Check(ListUp() && !router::OverlayOpen(), "the keyboard cancelled");

    Ring(P().rows[0]);
    Click(P().rows[0]);
    Check(PageUp() && router::Depth() == 3 && fw::Chosen() == 0, "OK on the network in use opens the page over the list, and the row is chosen (depth " + N(static_cast<int>(router::Depth())) + ")");
    Check(lv_group_get_focused(G()) == NP().back && !Ringed(NP().back) && !Ringed(NP().forget), "the page opens on Back with no ring");
    KeyDown();
    Check(PageUp() && Ringed(NP().back), "the first press rings Back and does nothing else: the page is still up");
    router::Pop();
    Settle();

    Open(kW1);
    Tap(Coords(P().rows[0]));
    Check(PageUp() && router::Depth() == 3 && fw::Chosen() == 0, "a tap on the network in use opens the page, and the row is chosen");
    Check(lv_group_get_focused(G()) == NP().back && !Ringed(NP().back), "the touch leaves no ring either");
    Tap(Coords(NP().title));
    Tap(Coords(NP().rows[2]));
    Check(PageUp(), "a tap on the title or on a fact does nothing");

    // Nothing in use, no page: the route refuses.
    router::Pop();
    Open(kW4);
    Check(router::PushRoute("settings.wifi.network") != ESP_OK && ListUp() && nd::Root() == nullptr, "no network in use, the route is refused and the glass is as it was");
}

// What the page shows for the mock's network in use, where each part stands, and the walk.
void TestNetworkFacts()
{
    OpenNetworkPage();
    const nd::Parts p = NP();
    Check(TextOf(p.title) == "Network details", "the title is Network details (" + TextOf(p.title) + ")");
    const char *const names[nd::kFactCount] = {"Network", "Status", "Signal", "IP address", "Subnet mask"};
    const char *const values[nd::kFactCount] = {"Home Studio", "Connected", "Strong", "192.168.1.42", "255.255.255.0"};
    for (int i = 0; i < nd::kFactCount; ++i) {
        Check(FactName(i) == names[i] && FactValue(i) == values[i] && FactShown(i), std::string("row ") + N(i) + " reads " + names[i] + " over " + values[i] + " (" + FactName(i) + ", " + FactValue(i) + ")");
    }
    const Box title = Coords(p.title), back = Coords(p.back), forget = Coords(p.forget);
    Check(title.x1 == 24 && title.y1 == 68, "the title stands at x 24, y 68 (" + N(title.x1) + "," + N(title.y1) + ")");
    int y = 140;
    for (int i = 0; i < nd::kFactCount; ++i) {
        const Box r = Coords(p.rows[i]);
        Check(r.x1 == 24 && r.y1 == y && r.W() == 432 && r.H() == 84, std::string("row ") + N(i) + " stands at y " + N(y) + ", 432 by 84 (" + N(r.x1) + "," + N(r.y1) + " " + N(r.W()) + "x" + N(r.H()) + ")");
        y += 84;
    }
    Check(back.x1 == 24 && back.y1 == 624 && back.W() == 210 && back.H() == 64 && forget.x1 == 246 && forget.y1 == 624 && forget.W() == 210 && forget.H() == 64,
          "Back and Forget stand where Scan and Connect do: y 624, 210 by 64, x 24 and 246");
    const Box scan_here = Box{24, 624, 233, 687};
    Check(back.x1 == scan_here.x1 && back.y2 == scan_here.y2, "and Back is exactly Wi-Fi's Scan");
    Check(Label(p.back) == "Back" && Label(p.forget) == "Forget", "the buttons read Back and Forget");
    const auto page_tile = [&p](size_t k) { return widgets::NavFooterTile(p.footer, k); };
    Check(Stops() == std::vector<lv_obj_t *>({p.back, p.forget, page_tile(0), page_tile(1), page_tile(2), page_tile(3), page_tile(4)}), "the walk is Back, Forget, then the footer's five tiles; the facts are no stops");
    for (int i = 0; i < nd::kFactCount; ++i) {
        Check(!lv_obj_has_flag(p.rows[i], LV_OBJ_FLAG_CLICKABLE), std::string("row ") + N(i) + " takes no press");
    }
    SavePageFrame("net_open_noring");
    KeyDown();
    SavePageFrame("net_connected");
    Check(folloup::Status().wifi == widgets::WifiState::kConnected, "the bar says connected");
}

// Back, the footer, and the list under it: no rescan on the way back, a scan on a fresh opening.
void TestNetworkBack()
{
    OpenNetworkPage();
    Check(PageUp() && s_opening_scanned && D().scan == ScanPhase::kDone, "the list scanned as it opened, the scan landed, and the page opened with no scan");
    Ring(NP().back);
    Click(NP().back);
    Check(ListUp() && fw::Chosen() == 0 && D().scan == ScanPhase::kDone, "Back pops to the list with no rescan");
    Check(lv_group_get_focused(G()) == P().rows[0] && Ringed(P().rows[0]), "and the list has the row that opened the page in focus, ringed as the key left it");
    Ring(P().rows[0]);
    Click(P().rows[0]);
    Check(PageUp(), "OK on the row opens the page again");
    Tap(Coords(NP().back));
    Check(ListUp() && D().scan == ScanPhase::kDone, "a tap on Back pops too, with no rescan");
    router::PopToRoot();
    Settle();
    router::PushRoute("settings.wifi");
    Settle();
    Check(D().scan == ScanPhase::kRunning, "a fresh opening of the list scans");
    Land(kW1);
}

// A change of language from the setup page builds the screens again (router::Rebuild): under the network's page or on top,
// Wi-Fi keeps the visit it is in, so nothing scans and the network chosen stays chosen.
void TestRebuiltInPlace()
{
    OpenNetworkPage();
    router::Rebuild();
    Settle();
    Check(PageUp() && D().scan == ScanPhase::kDone, "the page and the list under it built again, with no scan");
    Click(NP().back);
    Check(ListUp() && D().scan == ScanPhase::kDone, "Back pops to the list with no rescan");
    Ring(P().rows[2]);
    Click(P().rows[2]);  // Office-5G: chosen, its keyboard open
    Click(KeyCancel());
    router::Rebuild();
    Settle();
    Check(ListUp() && fw::Chosen() == 2 && Chosen(P().rows[2]), "on top, the network chosen stays chosen");
    Check(D().scan == ScanPhase::kDone, "and nothing scans");
    router::PopToRoot();
    Settle();
    router::PushRoute("settings.wifi");
    Settle();
    Check(D().scan == ScanPhase::kRunning && fw::Chosen() == 0, "a fresh opening scans and chooses the network in use");
    Land(kW1);
}

// A drop and Wi-Fi off, in place: the name and the status stay, the other three go, and nothing is told.
void TestNetworkDrop()
{
    OpenNetworkPage();
    Ring(NP().back);
    const int ok = s_success, bad = s_error, draws = widgets::ToastDraws();
    lv_obj_t *root = nd::Root();
    TellLeft();  // the network drops: the service says so
    Check(nd::Root() == root && PageUp(), "a drop changes the page in place: the same screen, still on top");
    Check(FactValue(nd::kNetwork) == "Home Studio" && FactValue(nd::kStatus) == "Not connected" && FactShown(nd::kNetwork) && FactShown(nd::kStatus),
          "after the drop Network keeps Home Studio and Status reads Not connected (" + FactValue(nd::kStatus) + ")");
    Check(!FactShown(nd::kSignal) && !FactShown(nd::kIpAddress) && !FactShown(nd::kSubnetMask), "Signal, IP address and Subnet mask go");
    Check(folloup::Status().wifi == widgets::WifiState::kNotConnected, "the bar says not connected");
    Check(!widgets::ToastShowing() && widgets::ToastDraws() == draws && s_success == ok && s_error == bad, "a drop is silent: no toast and no sound");
    {
        int at = -1;
        for (size_t i = 0; i < Stops().size(); ++i) {
            if (Stops()[i] == lv_group_get_focused(G())) at = static_cast<int>(i);
        }
        Check(lv_group_get_focused(G()) == NP().back && Ringed(NP().back), "the focus and the ring stay on Back; focus at " + N(at) + " of " + N(static_cast<int>(Stops().size())) + ", back ringed " + N(Ringed(NP().back)));
    }
    SavePageFrame("net_dropped");
    // The list under it, rebuilt while covered, has the row that opened the page back in focus, ringed as it was.
    Click(NP().back);
    Check(ListUp() && !widgets::ToastShowing() && lv_group_get_focused(G()) == P().rows[fw::Chosen()] && fw::Chosen() == 0,
          "Back after a drop: the list shows the network as an ordinary row, no toast, the focus on the chosen row");
    // Rejoin: the rows return.
    Open(kW1);
    Click(P().rows[0]);
    TellLeft();
    Check(PageUp() && FactValue(nd::kStatus) == "Not connected", "dropped under the page");
    JoinedTo(kHome, 3);  // the service joins the saved network again on its own
    Tell(ws::State::kConnected, kAddress);
    Check(FactShown(nd::kSignal) && FactShown(nd::kIpAddress) && FactShown(nd::kSubnetMask) && FactValue(nd::kStatus) == "Connected" && FactValue(nd::kIpAddress) == "192.168.1.42",
          "a rejoin brings the three rows back");

    // Wi-Fi off: Settings' toggle, reached over the page (no route on the glass leads there from it, but the page must
    // follow a radio turned off under it), and Back to the page.
    Ring(NP().back);
    router::PushRoute("settings");
    Settle();
    Tap(Coords(folloup::settings::PartsNow().wifi.toggle));
    TellLeft();
    router::Pop();
    Settle();
    Ring(NP().back);
    Check(PageUp() && FactValue(nd::kNetwork) == "Home Studio" && FactValue(nd::kStatus) == "Wi-Fi is off" && !FactShown(nd::kSignal) && !FactShown(nd::kIpAddress) && !FactShown(nd::kSubnetMask),
          "Wi-Fi off reads Wi-Fi is off, the name stays and the other three go (" + FactValue(nd::kStatus) + ")");
    Check(folloup::Status().wifi == widgets::WifiState::kOff, "the bar says off");
    SavePageFrame("net_wifi_off");
    Leave();
}

// Forget: the dialog opens on Cancel; Cancel keeps all; Forget leaves the network, pops to the list and the list tells it once.
void TestNetworkForget()
{
    Open(kW1);
    Tap(Coords(P().rows[0]));  // by touch, so the list leaves no ring on its row and comes back with none
    Check(PageUp(), "the page is open for the Forget walk");
    Ring(NP().back);
    Down();
    Ring(NP().forget);
    SavePageFrame("net_forget_ringed");
    KeyDown();  // the last input was a key: the dialog it opens wears the ring on Cancel
    Click(NP().forget);
    Check(widgets::DialogOpen() && PageUp(), "OK on Forget opens the dialog over the page");
    Check(lv_group_get_focused(G()) == DialogCancel() && Ringed(DialogCancel()) && Label(DialogCancel()) == "Cancel" && Label(DialogAction()) == "Forget",
          "it opens on Cancel, ringed, with Forget last (" + Label(DialogCancel()) + ", " + Label(DialogAction()) + ")");
    SavePageFrame("net_dialog");
    const uint32_t left0 = D().disconnect.generation;
    Check(D().in_use == 0 && folloup::WifiSaved("Home Studio"), "nothing is forgotten yet");
    Click(DialogCancel());
    Check(!widgets::DialogOpen() && PageUp() && D().in_use == 0 && folloup::WifiSaved("Home Studio") && D().disconnect.generation == left0,
          "Cancel closes the dialog and keeps the network, its password and the page");
    Check(lv_group_get_focused(G()) == NP().forget, "focus is back on Forget");
    // A touch outside the dialog is eaten with the tick.
    Click(NP().forget);
    Tap(Coords(NP().title));
    Check(widgets::DialogOpen() && PageUp(), "a tap outside the dialog closes nothing");
    Tap(Coords(DialogCancel()));
    Check(!widgets::DialogOpen() && PageUp() && D().in_use == 0, "a tap on Cancel closes it");
    Tap(Coords(NP().forget));
    Check(widgets::DialogOpen() && lv_group_get_focused(G()) == DialogCancel() && !Ringed(DialogCancel()), "a touch on Forget opens the dialog on Cancel with no ring");
    const int ok = s_success, bad = s_error, draws = widgets::ToastDraws();
    Click(DialogAction());
    TellLeft();
    Check(!widgets::DialogOpen() && ListUp() && nd::Root() == nullptr && router::Depth() == 2, "Forget in the dialog pops the page to the list");
    Check(D().in_use == -1 && !folloup::WifiSaved("Home Studio") && world::wifi.saved_ssid.empty() && D().disconnect.forgot && D().disconnect.generation == left0 + 1 && D().disconnect.told,
          "the network is forgotten: not in use, its password gone, one news, a forget, told");
    Check(ToastWords() == "Forgot Home Studio" && s_success == ok + 1 && s_error == bad && widgets::ToastDraws() == draws + 1 && ToastIsInfo(),
          "the list tells it once: Forgot Home Studio, with the info mark and the success sound (" + ToastWords() + ")");
    Check(Label(P().connect) == "Connect" && lv_obj_get_child_count(P().rows[0]) == 3 && fw::Chosen() == 0 && Chosen(P().rows[0]),
          "the list shows Home Studio as an ordinary row, still chosen, and Connect reads Connect");
    Check(lv_group_get_focused(G()) == P().rows[0], "the focus is on the row that opened the page");
    SaveFrame("net_list_forgot");
    CheckCoversFoot("the Forget outcome");
    // Told once: a screen built again says nothing.
    router::PopToRoot();
    Settle();
    router::PushRoute("settings.wifi");
    Settle();
    Check(!widgets::ToastShowing(), "a list built again tells nothing");
}

// The page is about the network it opened on: another network joined under it shows none of its facts, and Forget on
// a network that dropped still forgets it (the brief: forgetting a network that dropped is still forgetting it).
void TestNetworkForgetDropped()
{
    OpenNetworkPage();
    JoinedTo(kOffice, 3);  // the service is on another network now
    Tell(ws::State::kConnected, kAddress);
    Check(PageUp() && D().in_use == RowNamed(kOffice), "another network joins under the page");
    Check(FactValue(nd::kNetwork) == "Home Studio" && FactValue(nd::kStatus) == "Not connected" && !FactShown(nd::kSignal) &&
              !FactShown(nd::kIpAddress) && !FactShown(nd::kSubnetMask),
          "Office-5G in use: the Home Studio page shows no signal or address of Office-5G (" + FactValue(nd::kStatus) + ")");
    OpenNetworkPage();
    TellLeft();  // the network drops
    Check(FactValue(nd::kStatus) == "Not connected" && folloup::WifiSaved("Home Studio"), "dropped, and still saved");
    const int ok = s_success, bad = s_error;
    Ring(NP().forget);
    Click(NP().forget);
    Click(DialogAction());
    Check(ListUp() && !folloup::WifiSaved("Home Studio") && D().disconnect.forgot, "Forget on the dropped network pops to the list and clears its password");
    Check(ToastWords() == "Forgot Home Studio" && s_success == ok + 1 && s_error == bad, "the list tells Forgot Home Studio, with the success sound (" + ToastWords() + ")");
}

// A Forget the logic refuses: the page stays, the error toast says what happened and what to do.
void TestNetworkRefused()
{
    OpenNetworkPage();
    world::wifi_erase_ok = false;  // the saved password's erase fails
    Ring(NP().forget);
    Click(NP().forget);
    const int ok = s_success, bad = s_error;
    const uint32_t left0 = D().disconnect.generation;
    Click(DialogAction());
    Check(!widgets::DialogOpen() && PageUp(), "a refused Forget closes the dialog and the page stays");
    Check(ToastWords() == "Couldn\xE2\x80\x99t forget Home Studio. Try again." && s_error == bad + 1 && s_success == ok,
          "the error toast reads Couldn\xE2\x80\x99t forget Home Studio. Try again., with the error sound (" + ToastWords() + ")");
    Check(D().in_use == 0 && folloup::WifiSaved("Home Studio") && world::wifi.saved_ssid == kHome && D().disconnect.generation == left0, "the network is still in use and saved");
    Check(lv_group_get_focused(G()) == NP().forget && !Ringed(NP().forget), "focus stays on Forget, its ring off while the toast covers it");
    const Box toast = Coords(widgets::ToastNow().box), back = Coords(NP().back), forget = Coords(NP().forget);
    Check(toast.y2 == back.y2 && toast.x1 <= back.x1 && toast.x2 >= forget.x2 && toast.y1 <= back.y1, "the toast stands on the buttons' foot and covers Back and Forget whole");
    SavePageFrame("net_error");
    KeyDown();
    Check(!widgets::ToastShowing() && PageUp() && Ringed(NP().forget) && !widgets::DialogOpen(), "the next press takes the toast away, shows the ring and presses nothing");
    world::wifi_erase_ok = true;
    Click(NP().forget);
    Click(DialogAction());
    TellLeft();
    Check(ListUp() && D().in_use == -1 && !folloup::WifiSaved("Home Studio"), "the next Forget goes through once the erase lands");
    Leave();
}

// What only the live data gives: the longest name over two lines, no bars, a Forget the service refuses, and one it takes.
void TestNetworkLive()
{
    OpenFarPage(0);
    Check(PageUp() && FactValue(nd::kNetwork) == "Johnson-Family-Network-5GHz-Fast" && FactValue(nd::kSignal) == "Fair" && FactValue(nd::kIpAddress) == "192.168.1.42" && FactValue(nd::kSubnetMask) == "255.255.255.0",
          "the page shows the live network: name, Fair, address and mask");
    const Box last = Coords(NP().rows[4]), first = Coords(NP().rows[0]), back = Coords(NP().back);
    Check(first.H() == 120 && last.y2 < back.y1 - dt::kSpacingSm, "the 32-character name takes two lines (row 120 high) and the facts end above Back's ring (" + N(last.y2) + " < " + N(back.y1 - 8) + ")");
    Ring(NP().back);
    SavePageFrame("net_longname");
    // The service refuses: the sentence falls back to "the network".
    world::wifi_erase_ok = false;
    Ring(NP().forget);
    Click(NP().forget);
    const int bad = s_error;
    Click(DialogAction());
    Check(PageUp() && folloup::WifiSaved(s_far[0].ssid) && ToastWords() == "Couldn\xE2\x80\x99t forget the network. Try again." && s_error == bad + 1,
          "a refusal with the longest name says the network, two lines, as the draft draws it (" + ToastWords() + ")");
    Check(widgets::ToastLinesFor("Couldn\xE2\x80\x99t forget Johnson-Family-Network-5GHz-Fast. Try again.") == 3, "the sentence with that name would take three");
    SavePageFrame("net_error_long");
    KeyDown();
    // The service takes it: one forget, a pop, the one toast. The long name is told as the network too if it passes three lines.
    world::wifi_erase_ok = true;
    Click(NP().forget);
    const int ok = s_success;
    Click(DialogAction());
    TellLeft();
    Check(ListUp() && !folloup::WifiSaved(s_far[0].ssid) && D().disconnect.forgot && s_success == ok + 1 && ToastWords().rfind("Forgot ", 0) == 0,
          "an accepted Forget pops to the list and the list tells it once (" + ToastWords() + ")");
    // A name with spaces, and one bar.
    s_far[0] = {"The Johnson Family Network 5G", true, 1};
    OpenFarPage(0);
    Check(FactValue(nd::kSignal) == "Weak", "one bar reads Weak");
    SavePageFrame("net_spaces");
    router::Pop();
    Settle();
    s_far[0] = {"Johnson-Family-Network-5GHz-Fast", true, 2};
    OpenFarPage(1);
    Check(PageUp() && FactValue(nd::kNetwork) == "Maple Cafe Guest" && FactValue(nd::kSignal) == "Very weak", "no bars reads Very weak (" + FactValue(nd::kSignal) + ")");
    SavePageFrame("net_vweak");
    // The page keeps the name it opened with when the list under it changes: the service's next scan hears another
    // network where Maple Cafe Guest was.
    Hear({s_far[0], {"Another", false, 3}});
    Tell(ws::State::kScanCompleted);
    Check(FactValue(nd::kNetwork) == "Maple Cafe Guest", "the page keeps the name it opened with");
    Leave();
}

void TestNetworkPage()
{
    TestNetworkEntry();
    TestNetworkFacts();
    TestNetworkBack();
    TestRebuiltInPlace();
    TestNetworkDrop();
    TestNetworkForget();
    TestNetworkForgetDropped();
    TestNetworkRefused();
    TestNetworkLive();
}

// --- The focus through a rebuild, and the network chosen through a join ---------------------------------------------------------------
// RebuildRows makes every row anew: the focus that was on one lands on the chosen network's, or on Scan with none chosen, with the ring
// it had — on top by the router's Ring, covered by waiting on the control until the screen is back — and with none if it had none.

lv_group_t *WifiGroup() { return lv_obj_get_group(P().scan); }

// Wi-Fi in `scene`, built afresh, with the scan its opening started still running: only the network in use is listed.
void OpenScanning(const Scene &scene)
{
    Leave();
    Ready(scene);
    router::PushRoute("settings.wifi");
    Settle();
}

// No ring, on top: Wi-Fi opened from Home's footer by OK over the rows an earlier visit's scan left. The router takes the key's ring off
// the new screen; the opening's scan then deletes the row it focused inside the key's read, where a focus LVGL moves takes the ring.
void TestRebuildUnringedOnTop()
{
    Open(kW1);
    Leave();
    Ready(kW1);
    Ring(widgets::NavFooterTile(folloup::home::Footer(), 1));
    KeyOk();
    Check(ListUp() && D().scan == ScanPhase::kRunning && P().row_count == 1 && lv_group_get_focused(G()) == P().rows[0] && !Ringed(P().rows[0]),
          "opened by OK, the opening's scan deletes the focused row and the focus lands on the network in use with no ring");
    Land(kW1);
    Check(lv_group_get_focused(G()) == P().rows[D().in_use] && !Ringed(P().rows[D().in_use]), "and the scan landing leaves it so");
}

// The ring, on top: the network in use drops while a row is ringed. With the earlier scan's rows still listed, the ring goes to the chosen
// network's new row; with the opening's scan still running, none is left and the ring goes to Scan.
void TestRebuildRingedOnTop()
{
    Open(kW1);
    Ring(P().rows[2]);
    TellLeft();
    Check(P().row_count == 6 && fw::Chosen() == 0 && lv_group_get_focused(G()) == P().rows[0] && Ringed(P().rows[0]),
          "a drop with a row ringed: the rows made anew, the ring on the chosen network's");
    OpenScanning(kW1);
    Ring(P().rows[0]);
    TellLeft();
    Check(P().row_count == 0 && lv_group_get_focused(G()) == P().scan && Ringed(P().scan),
          "a drop that leaves no row, the network in use ringed: the ring goes to Scan");
    Land(kW1);
}

// Under the network's page, opened from the network in use while the opening's scan runs, the network drops: its row goes, none is left
// chosen, and the focus waits on Scan in Wi-Fi's own group — with no ring after a tap, with the ring after OK, shown when Back returns.
void TestRebuildCovered()
{
    OpenScanning(kW1);
    Tap(Coords(P().rows[0]));
    Check(PageUp() && lv_group_get_focused(WifiGroup()) == P().rows[0] && !Ringed(P().rows[0]), "a tap on the network in use opens its page, the row focused with no ring");
    TellLeft();
    Check(P().row_count == 0 && lv_group_get_focused(WifiGroup()) == P().scan && !Ringed(P().scan),
          "under the page the drop deletes the row and the focus waits on Scan with no ring");
    Click(NP().back);
    Check(ListUp() && lv_group_get_focused(G()) == P().scan && !Ringed(P().scan), "back on the list, Scan has the focus with no ring");
    Land(kW1);
    OpenScanning(kW1);
    Ring(P().rows[0]);
    Click(P().rows[0]);
    Check(PageUp() && Ringed(P().rows[0]), "OK on the network in use opens its page, the row ringed under it");
    TellLeft();
    Check(P().row_count == 0 && lv_group_get_focused(WifiGroup()) == P().scan && Ringed(P().scan), "under the page the drop deletes the row and the ring waits on Scan");
    Click(NP().back);
    Check(ListUp() && lv_group_get_focused(G()) == P().scan && Ringed(P().scan), "back on the list, the ring shows on Scan");
    Land(kW1);
}

// A join refused while Wi-Fi was not up, and the station back on the network it keeps: the visit that tells the refusal keeps Office-5G
// chosen by name while the opening's scan lists only the network in use, and chooses it when the scan lists it. A later visit, the
// refusal told, chooses as at rest: the network in use, with the earlier scan's rows standing as it is built.
void TestJoinChoice()
{
    StartOfficeJoin();
    Leave();
    TellRefused(ConnectFailure::kPassword);
    JoinedTo(kHome, 3);  // the station joins the network it keeps again
    Tell(ws::State::kConnected, kAddress);
    router::PushRoute("settings.wifi");
    Settle();
    Check(D().connect.phase == ConnectPhase::kFailed && D().connect.told && ToastWords() == "Couldn\xE2\x80\x99t connect to Office-5G. Check the password.",
          "the visit tells the refused join");
    Check(P().row_count == 1 && fw::Chosen() == -1 && !Chosen(P().rows[0]),
          "the refused join's network, not listed while the scan runs, stays chosen by name: the network in use is not chosen");
    Land(kW1);
    Check(fw::Chosen() == RowNamed(kOffice) && Chosen(P().rows[RowNamed(kOffice)]) && !Chosen(P().rows[D().in_use]),
          "the scan lists it and it is the one chosen (" + N(fw::Chosen()) + ")");
    Leave();
    world::wifi_accept = false;  // the service refuses the opening's scan: the earlier scan's rows stand, Office-5G among them
    router::PushRoute("settings.wifi");
    Settle();
    world::wifi_accept = true;
    Check(D().scan == ScanPhase::kDone && P().row_count == 6 && fw::Chosen() == D().in_use && !Chosen(P().rows[RowNamed(kOffice)]),
          "a later visit, the refusal told, chooses the network in use, not the refused join's (" + N(fw::Chosen()) + ")");
    // No network in use: the first listed, as at rest, once the opening's scan lands.
    Leave();
    TellLeft();
    router::PushRoute("settings.wifi");
    Settle();
    Land(kW1);
    Check(D().in_use == -1 && fw::Chosen() == 0 && !Chosen(P().rows[RowNamed(kOffice)]),
          "with none in use, a later visit chooses the first listed, not the refused join's (" + N(fw::Chosen()) + ")");
    Leave();
}

// Wi-Fi opened in the boot's window, after Home is up and before kReady installs Wi-Fi's table: the model has no radio,
// so the list says Wi-Fi is off, and the scan its opening asked for goes nowhere. The table installed, Wi-Fi is drawn
// again from it, with the scan its opening asked for running. Runs first: kReady runs once in a test's life.
void TestBootWindow()
{
    Leave();
    router::PushRoute("settings.wifi");
    Settle();
    Check(!D().wifi && TextOf(widgets::EmptyBlockWords(P().empty)) == "Wi-Fi is off. Turn it on in Settings.", "before kReady: no radio, and the list says Wi-Fi is off");
    world::board_up_only = false;
    world::Boot();  // kReady: Wi-Fi's table installed
    Settle();
    Check(lv_screen_active() == P().root, "Wi-Fi is still on top");
    Check(D().wifi && D().scan == ScanPhase::kRunning, "once the table is installed, the scan the opening asked for runs");
    Check(TextOf(widgets::EmptyBlockWords(P().empty)) == "Scanning for networks\xE2\x80\xA6" && Disabled(P().connect),
          "and Wi-Fi on top is drawn again from it: the list says it is scanning (" + TextOf(widgets::EmptyBlockWords(P().empty)) + ")");
    Tell(ws::State::kScanCompleted);
    Leave();
}

// Wi-Fi and Network details in Chinese: every state with no word missing a glyph, cut, or opening a line with closing
// punctuation (APP_ARCHITECTURE §13).
void TestChinese()
{
    Leave();
    language::Show(language::Language::kChinese);
    Check(router::Rebuild() == ESP_OK, "Home built again in Chinese");
    Settle();
    int n = 0;
    const auto whole = [&n](const char *what) {
        Settle();
        const std::string faults = glass_words::Faults();
        Check(faults.empty(), std::string(what) + " is whole in Chinese" + faults);
        SaveFrame("zh_" + std::to_string(n++));
    };
    Open(kW1);
    whole("the list");
    for (const Scene *scene : {&kW3, &kW4, &kW5, &kW6}) {
        Open(*scene);
        whole("an empty state");
    }
    OpenJoining();
    whole("a join's wait");
    TellJoined(kOffice);
    whole("the joined news");
    OpenAfterJoin(false);
    whole("a refused password's news");
    Open(kW1);
    Click(P().rows[RowNamed(kOffice)]);
    whole("the password keyboard");
    OpenNetworkPage();
    whole("Network details");
    router::Pop();
    Settle();
    Ring(P().connect);
    Click(P().connect);  // Disconnect
    TellLeft();
    whole("the disconnect news");
    OpenFarPage(0);
    whole("a long name's Network details");
    Leave();
    language::Show(language::Language::kEnglish);
    Check(router::Rebuild() == ESP_OK, "and back in English");
    Settle();
}

void RunChecks()
{
    TestBootWindow();
    TestNetworkPage();
    TestLayout();
    TestRowMarks();
    TestPaging();
    TestWalk();
    TestKeyboardFlow();
    TestFailures();
    TestOpenNetwork();
    TestDisconnect();
    TestConnectWithoutPassword();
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
    TestRebuildUnringedOnTop();
    TestRebuildRingedOnTop();
    TestRebuildCovered();
    TestJoinChoice();
    TestChinese();
}

// LVGL, its display, the keypad, the touch and the group, ui and the router; false, having said why, when one does not start.
bool StartLvgl()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("wifi test: LVGL took no more memory\n");
            return false;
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
    lv_indev_set_read_cb(s_keys, ReadKeys);
    s_touch = lv_indev_create();
    lv_indev_set_type(s_touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_touch, ReadTouch);
    lv_indev_set_mode(s_touch, LV_INDEV_MODE_EVENT);
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("wifi test: ui or the router did not start\n");
        return false;
    }
    return true;
}

// Home over the booted world, and Wi-Fi's routes; false, having said why, when Home does not build.
bool BuildHome()
{
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    // The world at the boot: the clock at 10:42 AM, the gauge at 82 %, Gemini's key good, and the service keeping Home
    // Studio, which it joins once the first scene tells it.
    world::Reset();
    world::clock_valid = true;
    world::now = world::At(2026, 11, 29, 10, 42);
    world::percent = 82;
    world::gemini_ready = true;
    world::wifi.saved_ssid = kHome;
    world::board_up_only = true;  // Home up, kReady not yet run (TestBootWindow)
    world::Boot();
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("wifi test: home did not build\n");
        return false;
    }
    // Wi-Fi's routes, Settings for its Wi-Fi toggle, and an empty screen standing in for another screen over Wi-Fi.
    static const router::Route kRoutes[] = {{"settings.wifi", router::NoParam<fw::Make>}, {"settings.wifi.network", router::NoParam<nd::Make>}, {"cover", router::NoParam<StandIn>},
                                            {"settings", router::NoParam<folloup::settings::Make>}};
    router::AddRoutes({kRoutes, 4});
    Settle();
    return true;
}

}  // namespace

int main()
{
    if (!StartLvgl() || !BuildHome()) {
        return 1;
    }
    mkdir("build/host/wifi", 0755);
    s_geo = std::fopen("build/host/wifi/geometry.jsonl", "w");

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("wifi test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
