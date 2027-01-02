// Host test of Home (components/folloup/) on LVGL's real objects, the real fonts, the real widgets and the real router, on the computer with no
// board, drawn from the live model over the services' stand-ins (tests/host/stand_ins/world.h; FOLLOUP_UI_PORT §6, step 3b): every card Home
// draws (P1 populated, P2 partial, P3 the extremes, E empty, N no card), the status bar's five states (B1 to B5) from the clock, the gauge,
// USB, Wi-Fi and Gemini, the focus ring on a row and a tile — each drawn as the glass draws it, partial and full, to build/host/home/*.pgm for
// the gate-2 sheet beside the approved mock — and what must hold of them: the blocks stand where the approved mock 6 puts them, the focus
// walk is the five rows then the five tiles and nothing else, the footer's moves (a row opens its screen only once it is built; Settings,
// Wi-Fi and Time replace the screens above Home; Home pops, or on Home asks for a full refresh; Sticky opens its overlay; the tile of
// the screen you are on only ticks), no ink on a grey has grey within 2 px of it, the status bar's gaps are 12 by ink, the badge digits
// are centred by their ink, and the banner shows nothing off its dither (DESIGN → Elevation & Depth → Dither). The widgets' own rules are
// widget_parts_lvgl_test.cpp's and the keyline's keyline_lvgl_test.cpp's.
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh home

#include <algorithm>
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
#include "../../components/folloup/footer.h"
#include "../../components/folloup/greeting_rules.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/settings.h"
#include "../../components/folloup/sticky.h"
#include "language/language.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace archive = recording_archive_service;

// --- The stand-ins for lvgl_display's side ----------------------------------------------------------------------------------------

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
int s_full_requests = 0;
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
void RequestFull() { ++s_full_requests; }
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

struct Frame {
    std::vector<uint8_t> partial, full;  // kW * kH each; partial 0 or 255, full 0, 85, 170 or 255
    std::vector<uint8_t> l8;             // the frame's own codes, the dithers' among them: the greyscale reading takes a sparse code for white
};

Frame Draw()
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    Frame f;
    f.partial.resize(kW * kH);
    f.full.resize(kW * kH);
    f.l8.assign(s_l8, s_l8 + kW * kH);
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            const uint8_t v = s_l8[y * kW + x];
            f.partial[y * kW + x] = lvgl_display::OneBitWhite(v, kH - 1 - y, x) ? 255 : 0;
            const uint8_t level = v >> 6;
            f.full[y * kW + x] = level == 0 ? 0 : level == 1 ? 0x55 : level == 2 ? 0xAA : 0xFF;
        }
    }
    return f;
}

void SavePgm(const std::string &path, const std::vector<uint8_t> &px)
{
    if (FILE *f = std::fopen(path.c_str(), "wb")) {
        std::fprintf(f, "P5\n%d %d\n255\n", kW, kH);
        std::fwrite(px.data(), 1, px.size(), f);
        std::fclose(f);
    }
}

void SaveBoxes(const std::string &name);

void Save(const std::string &name, const Frame &f)
{
    SavePgm("build/host/home/" + name + "_partial.pgm", f.partial);
    SavePgm("build/host/home/" + name + "_full.pgm", f.full);
    SaveBoxes(name);
}

// --- Geometry -------------------------------------------------------------------------------------------------------------------------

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

// Home's root: the screen the router made.
lv_obj_t *Root() { return lv_screen_active(); }

// Where Home's blocks stand, one JSON line a frame in build/host/home/geometry.jsonl, for the gate-2 sheet's spacing overlays.
void SaveBoxes(const std::string &name)
{
    static FILE *out = std::fopen("build/host/home/geometry.jsonl", "w");
    if (out == nullptr) {
        return;
    }
    lv_obj_t *root = Root();
    lv_obj_t *content = Child(root, 1);
    lv_obj_t *date_row = Child(content, 0), *greeting_box = Child(content, 1), *middle = Child(content, 2), *list = Child(content, 3);
    lv_obj_t *tracker = Child(middle, 0), *banner = Child(middle, 1), *footer = Child(root, 2);
    std::string json = "{\"name\":\"" + name + "\"";
    const auto box = [&](const char *key, lv_obj_t *o) {
        for (lv_obj_t *up = o; up != nullptr; up = lv_obj_get_parent(up)) {
            if (lv_obj_has_flag(up, LV_OBJ_FLAG_HIDDEN)) {
                return;  // hidden itself, or inside what is
            }
        }
        if (o == nullptr) {
            return;
        }
        lv_area_t a;
        lv_obj_get_coords(o, &a);
        json += ",\"" + std::string(key) + "\":[" + std::to_string(a.x1) + "," + std::to_string(a.y1) + "," + std::to_string(a.x2) + "," +
                std::to_string(a.y2) + "]";
    };
    box("bar", Child(root, 0));
    box("weekday", Child(date_row, 0));
    box("rule", Child(date_row, 1));
    box("date", Child(date_row, 2));
    box("date_unset", Child(date_row, 3));
    box("greeting", Child(greeting_box, 0));
    box("star", Child(greeting_box, 1));
    box("tracker", tracker);
    box("mid_bar", Child(tracker, 0));
    box("mid_l", Child(tracker, 1));
    box("mid_r", Child(tracker, 2));
    box("banner", banner);
    for (uint32_t i = 0; i < lv_obj_get_child_count(list); ++i) {
        const std::string k = std::to_string(i);
        box(("row" + k).c_str(), Child(list, i));
        box(("title" + k).c_str(), Child(Child(list, i), 0));
        box(("badge" + k).c_str(), Child(Child(list, i), 1));
    }
    box("mic", Child(footer, 0));
    for (uint32_t k = 1; k <= 5; ++k) {
        box(("tile" + std::to_string(k - 1)).c_str(), Child(footer, k));
    }
    box("footer", footer);
    json += "}\n";
    std::fputs(json.c_str(), out);
    std::fflush(out);
}

// --- The world Home is drawn from -----------------------------------------------------------------------------------------------------
//
// Each state is set up in the services' stand-ins and the live model booted over them: the card's recordings give the rows' counts, the
// tracker and the banner (live_rules::FromArchive), the clock the date line and the bar's time, the gauge and USB the battery and the bolt,
// Wi-Fi's events and Settings' toggles the Wi-Fi glyph, and Gemini's check with Wi-Fi joined the star.

// The cards Home is drawn over: P1 populated (5 to-dos, 2 done, 12 notes, 3 follow-ups), P2 partial (3 notes, no to-dos), P3 the extremes
// (128 to-dos, 12 done, 128 notes, 99 follow-ups), E empty (the first-capture banner), N no card, and the walk's card (8 to-dos, 2 done,
// 17 notes, 7 follow-ups).
enum class Card : uint8_t { kP1, kP2, kP3, kE, kN, kWalk };

// The bar's states: B1 normal (10:42 AM, joined, the star, 82 %), B2 low and offline (9:05 AM, Wi-Fi off, 15 %), B3 charging on phone setup
// (12:00 PM, the access point on, 100 % on USB), B4 unset (no clock, not joined, no gauge), B5 widest (12:00 PM, joined, the star, 100 %),
// and the walk's (no clock, Wi-Fi off, 37 %).
enum class BarState : uint8_t { kB1, kB2, kB3, kB4, kB5, kWalk };
enum class Net : uint8_t { kJoined, kNotJoined, kOff, kPhoneSetup };
struct BarSpec {
    int hour, minute;  // -1: the clock not set
    Net net;
    bool star;         // Gemini's key checked; the star shows with Wi-Fi joined
    int percent;       // -1: no gauge found
    bool usb;
};
constexpr BarSpec kBarSpecs[] = {
    /* B1 */ {10, 42, Net::kJoined, true, 82, false},     /* B2 */ {9, 5, Net::kOff, false, 15, false},
    /* B3 */ {12, 0, Net::kPhoneSetup, false, 100, true}, /* B4 */ {-1, -1, Net::kNotJoined, false, -1, false},
    /* B5 */ {12, 0, Net::kJoined, true, 100, false},     /* walk */ {-1, -1, Net::kOff, false, 37, false},
};

// The bar each card is drawn under unless a test asks for another, as the approved sheet pairs them.
BarState BarOf(Card card)
{
    switch (card) {
    case Card::kP2:
        return BarState::kB2;
    case Card::kP3:
        return BarState::kB4;
    case Card::kE:
        return BarState::kB3;
    case Card::kWalk:
        return BarState::kWalk;
    default:
        return BarState::kB1;
    }
}

// The card's recordings: `todos` To-dos, the first `done` of them completed, then `notes` Notes, the first `followups` of all marked for
// follow-up — each a minute apart on Nov 28, 2026, so every id is its own.
std::vector<archive::RecordingEntry> Recordings(int todos, int done, int notes, int followups)
{
    std::vector<archive::RecordingEntry> out;
    for (int i = 0; i < todos + notes; ++i) {
        const int hour = i / 60, minute = i % 60;
        char id[32];
        std::snprintf(id, sizeof id, "20261128-%02d%02d00-%04x", hour, minute, i);
        const bool todo = i < todos;
        out.push_back(world::Recording(id, todo ? archive::RecordingTag::kTask : archive::RecordingTag::kNote,
                                       world::At(2026, 11, 28, hour, minute), 3000, "", i < followups, todo && i < done));
    }
    return out;
}

// Settings' two toggles as a person sets them on its screen, opened over Home and left: Wi-Fi on or off, the access point on or off. The
// radio and the access point outlive a boot of the world (live_wifi's and Settings' own state), so the test keeps what it last set.
bool s_wifi_on = true, s_ap_on = false;

void Flip(lv_obj_t *toggle)
{
    lv_obj_send_event(toggle, LV_EVENT_RELEASED, nullptr);  // LVGL's checkable switch flips when the press is released
    Settle();
}

void SetToggles(bool wifi_on, bool ap_on)
{
    if (wifi_on == s_wifi_on && ap_on == s_ap_on) {
        return;
    }
    router::Push(folloup::settings::Make());
    Settle();
    const auto on = [](const widgets::ToggleRow &row) { return lv_obj_has_state(row.toggle, LV_STATE_CHECKED); };
    if (!ap_on && on(folloup::settings::PartsNow().access_point)) {
        Flip(folloup::settings::PartsNow().access_point.toggle);
    }
    if (on(folloup::settings::PartsNow().wifi) != wifi_on) {
        Flip(folloup::settings::PartsNow().wifi.toggle);
    }
    if (ap_on && !on(folloup::settings::PartsNow().access_point)) {
        Flip(folloup::settings::PartsNow().access_point.toggle);  // turning the access point on turns Wi-Fi on with it
    }
    const folloup::settings::Parts p = folloup::settings::PartsNow();
    Check(on(p.wifi) == wifi_on && on(p.access_point) == ap_on, "Settings' toggles take the state asked for");
    s_wifi_on = on(p.wifi);
    s_ap_on = on(p.access_point);
    router::PopToRoot();
    Settle();
}

// The world for `card` under `bar`, and the live model booted over it: the card, the clock, the gauge and USB read at the boot; then Wi-Fi's
// event, and Gemini's, as their services tell them.
void SetWorld(Card card, BarState bar)
{
    const BarSpec &b = kBarSpecs[static_cast<size_t>(bar)];
    world::Reset();
    world::mounted = card != Card::kN;
    switch (card) {
    case Card::kP1:
        world::listing = Recordings(5, 2, 12, 3);
        break;
    case Card::kP2:
        world::listing = Recordings(0, 0, 3, 0);
        break;
    case Card::kP3:
        world::listing = Recordings(128, 12, 128, 99);
        break;
    case Card::kWalk:
        world::listing = Recordings(8, 2, 17, 7);
        break;
    default:
        break;  // E: an empty card; N: no card
    }
    world::clock_valid = b.hour >= 0;
    if (world::clock_valid) {
        world::now = world::At(2026, 11, 29, b.hour, b.minute);  // a Sunday
    }
    world::gauge = b.percent >= 0;
    world::percent = b.percent >= 0 ? b.percent : 0;
    world::usb = b.usb;
    world::Boot();
    SetToggles(b.net != Net::kOff, b.net == Net::kPhoneSetup);
    world::wifi.connected = b.net == Net::kJoined;
    world::wifi.ssid = world::wifi.connected ? "Home" : "";
    world::wifi.ip_address = world::wifi.connected ? "192.168.1.20" : "";
    world::WifiEvent(world::wifi.connected ? wifi_service::State::kConnected : wifi_service::State::kDisconnected);
    world::gemini_ready = b.star;
    world::GeminiEvent();
    Settle();
}

// `card` on the glass under `bar` (by default the card's own), with greeting `greeting` (an index into kGreetings; -1 the card's own: the
// extremes' two lines for P3, else the second greeting), as a person sees it on coming back to Home.
void Show(Card card, int greeting = -1, BarState bar = BarState::kWalk, bool own_bar = true)
{
    SetWorld(card, own_bar ? BarOf(card) : bar);
    router::PopToRoot();
    folloup::home::Apply(folloup::Home(), folloup::Status());
    if (greeting < 0) {
        greeting = card == Card::kP3 ? 0 : 1;
    }
    folloup::home::SetGreeting(static_cast<size_t>(greeting));
    Settle();
}

void ShowUnder(Card card, BarState bar, int greeting = -1) { Show(card, greeting, bar, false); }

// A screen with the global footer, for the moves.
lv_obj_t *s_page_footer = nullptr;
lv_obj_t *s_page_root = nullptr;
int s_pages_built = 0;  // a new screen may reuse a deleted one's address: count them
class Page final : public router::Screen {
public:
    explicit Page(folloup::Here here) : here_(here) {}
    void OnCreate(lv_obj_t *root, lv_group_t *) override
    {
        ui::StyleScreen(root);
        s_page_footer = folloup::MakeFooter(root, here_);
        s_page_root = root;
        ++s_pages_built;
    }

private:
    folloup::Here here_;
};
std::unique_ptr<router::Screen> MakePage(const char *) { return std::make_unique<Page>(folloup::Here::kNone); }
std::unique_ptr<router::Screen> MakeHere(const char *) { return std::make_unique<Page>(folloup::Here::kSettings); }
constexpr router::Route kCoverRoute[] = {{"cover", MakePage}, {"cover.here", MakeHere}};
constexpr router::Route kNotesRoute[] = {{"notes", MakePage}};
constexpr router::Route kSettingsRoute[] = {{"settings", MakePage}};
constexpr router::Route kWifiRoute[] = {{"settings.wifi", MakePage}};
constexpr router::Route kTimeRoute[] = {{"settings.time", MakePage}};

// The pixels of a box, for the ink checks.
uint8_t At(const std::vector<uint8_t> &px, int x, int y) { return px[y * kW + x]; }

// The ring on a stop, as a press of UP or DOWN shows it: the stop focused and ringed, drawn, then taken off.
Frame DrawRinged(lv_obj_t *stop)
{
    lv_group_focus_obj(stop);
    lv_obj_add_state(stop, LV_STATE_FOCUS_KEY);
    Settle();
    const Frame f = Draw();
    lv_obj_remove_state(stop, LV_STATE_FOCUS_KEY);
    Settle();
    return f;
}

lv_obj_t *Tile(size_t k) { return widgets::NavFooterTile(folloup::home::Footer(), k); }

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// Whether an L8 code is a dither a keyline clears: the light dither (`band`, and any grey that reads level 2) or the chrome's staggered
// eighth — read from the frame's own codes, since the greyscale reading takes the chrome for white and would find none.
bool IsDitherGround(uint8_t v)
{
    return (v >> 6) == 2 || v == lvgl_display::kDitherEighthDiamond;
}

// Ink pixels (level 0) with a dither ground (the light dither or the chrome) within 2 px, in a region: the keyline's whole point is that there are none.
int GreyNearInk(const Frame &f, Box r)
{
    int bad = 0;
    for (int y = r.y1; y <= r.y2; ++y) {
        for (int x = r.x1; x <= r.x2; ++x) {
            if ((f.l8[y * kW + x] >> 6) != 0) {
                continue;
            }
            bool on_grey = false;
            for (int dy = -2; dy <= 2 && !on_grey; ++dy) {
                for (int dx = -2; dx <= 2 && !on_grey; ++dx) {
                    const int xx = x + dx, yy = y + dy;
                    on_grey = xx >= 0 && yy >= 0 && xx < kW && yy < kH && IsDitherGround(f.l8[yy * kW + xx]);
                }
            }
            bad += on_grey;
        }
    }
    return bad;
}

// The runs of columns that hold ink in a band of rows of the greyscale frame, runs closer than `merge` px joined: one glyph, one word.
std::vector<std::pair<int, int>> InkGroups(const Frame &f, int y1, int y2, int x1, int x2, int merge)
{
    std::vector<std::pair<int, int>> groups;
    for (int x = x1; x <= x2; ++x) {
        bool ink = false;
        for (int y = y1; y <= y2 && !ink; ++y) {
            ink = At(f.full, x, y) == 0;
        }
        if (!ink) {
            continue;
        }
        if (!groups.empty() && x - groups.back().second - 1 < merge) {
            groups.back().second = x;
        } else {
            groups.push_back({x, x});
        }
    }
    return groups;
}

// Whether the pixel (x, y) is inside the pill (a stadium, `rounded.full` clamped to half the height) of `box`, inset by `inset` px all
// round — in whole numbers, on doubled coordinates, so no pixel waits on a rounding.
bool InPill(const Box &box, int x, int y, int inset)
{
    const int X = 2 * (x - box.x1) + 1, Y = 2 * (y - box.y1) + 1;  // the pixel's centre, doubled
    const int h2 = box.H(), w2 = 2 * box.W();                     // the doubled radius is the height
    const int cx = std::min(std::max(X, h2), w2 - h2);
    const int reach = h2 - 2 * inset;
    return (X - cx) * (X - cx) + (Y - h2) * (Y - h2) <= reach * reach;
}

// The bounding box of the pixels of `value` (0 black, 255 white) inside the pill of `box` inset by `inset`: the corners of a pill's box are
// the ground's, not the badge's, so a count's ink is measured inside the curve.
Box PillBounds(const Frame &f, const Box &box, uint8_t value, int inset)
{
    Box b = {box.x2, box.y2, box.x1, box.y1};
    for (int y = box.y1; y <= box.y2; ++y) {
        for (int x = box.x1; x <= box.x2; ++x) {
            if (At(f.partial, x, y) == value && InPill(box, x, y, inset)) {
                b = {std::min(b.x1, x), std::min(b.y1, y), std::max(b.x2, x), std::max(b.y2, y)};
            }
        }
    }
    return b;
}

std::string N(int v) { return std::to_string(v); }

void TestCards()
{
    mkdir("build/host/home", 0755);
    struct Case {
        Card card;
        const char *name;
    };
    const Case cases[] = {{Card::kP1, "p1"}, {Card::kP2, "p2"}, {Card::kP3, "p3"}, {Card::kE, "e"}, {Card::kN, "n"}};
    for (const Case &c : cases) {
        Show(c.card);
        const Frame f = Draw();
        Save(c.name, f);
        const std::string name = c.name;
        // The keyline: nothing inked on the bar, the banner or a tile has grey within 2 px.
        Check(GreyNearInk(f, {0, 0, 479, 43}) == 0, name + ": no ink on the status bar has grey within 2 px of it");
        Check(GreyNearInk(f, {0, 704, 479, 799}) == 0, name + ": no ink in the footer has grey within 2 px of it");
        if (folloup::Home().banner != folloup::Banner::kNone) {
            Check(GreyNearInk(f, {16, 208, 463, 281}) == 0, name + ": no ink in the banner has grey within 2 px of it");
        }
    }
    // A greeting of two lines, for the room it takes (the rows and tiles keep their distances: TestGeometry holds the figures).
    Show(Card::kP1, 0);
    Save("p1_two", Draw());
    Show(Card::kE, 0);
    Save("e_two", Draw());
}

// The blocks stand where the approved mock 6 puts them (home_mock6.md), the menu 16 under the block above and 440 wide (home_menu_top_mock1,
// home_medium_mock1), the footer's tiles where the plan says, and a stop is only a
// row or a tile.
void TestGeometry()
{
    Show(Card::kP1);
    const Box bar = Coords(Child(Root(), 0));
    Check(bar.x1 == 0 && bar.y1 == 0 && bar.x2 == 479 && bar.y2 == dt::kSpacingStatusBar - 1, "the status bar is the glass's width and 44 high at the top");
    const Box foot = Coords(folloup::home::Footer());
    Check(foot.x1 == 0 && foot.y1 == 704 && foot.x2 == 479 && foot.y2 == 799, "the footer is 96 high along the glass's foot");
    for (size_t k = 0; k < 5; ++k) {
        const Box t = Coords(Tile(k));
        Check(t.x1 == 112 + 72 * static_cast<int>(k) && t.y1 == 720 && t.W() == 64 && t.H() == 64,
              "tile " + N(static_cast<int>(k)) + " is 64 px at x " + N(112 + 72 * static_cast<int>(k)) + ", y 720 (" + N(t.x1) + "," + N(t.y1) + " " + N(t.W()) + "x" + N(t.H()) + ")");
    }
    // Rows: the old's 72 pitch, 60 high, 440 wide at 20 in (the 448 column less `xs` a side); the first at y 272, `md` under a 48 px tracker (the
    // `caption` line is 32 high).
    for (size_t i = 0; i < 5; ++i) {
        const Box r = Coords(folloup::home::Row(i));
        Check(r.x1 == 20 && r.W() == 440 && r.H() == dt::kSpacingListRowCompact && r.y1 == 272 + 72 * static_cast<int>(i),
              "row " + N(static_cast<int>(i)) + " is 440 x 60 at y " + N(272 + 72 * static_cast<int>(i)) + " (" + N(r.x1) + "," + N(r.y1) + " " + N(r.W()) + "x" + N(r.H()) + ")");
    }
    // The mic is a status glyph: its box is no stop, takes no touch, and its glyph none.
    lv_obj_t *mic = Child(folloup::home::Footer(), 0);
    Check(!lv_obj_has_flag(mic, LV_OBJ_FLAG_CLICKABLE) && !lv_obj_has_flag(Child(mic, 0), LV_OBJ_FLAG_CLICKABLE), "the mic is not clickable");
    Check(lv_obj_get_group(mic) == nullptr && lv_obj_get_group(Child(mic, 0)) == nullptr, "the mic is in no focus group");
    const Box m = Coords(mic);
    Check(m.x1 == 16 && m.y1 == 720 && m.W() == 64 && m.H() == 64, "the mic stands in a 64 px box at the left margin, level with the tiles");
    // The empty state moves the rows down by the banner's extra 26 over the tracker's 48, and a second line of greeting by 48.
    Show(Card::kE);
    Check(Coords(folloup::home::Row(0)).y1 == 298, "E: the first row is 26 lower, under the 74 px banner (" + N(Coords(folloup::home::Row(0)).y1) + ")");
    Show(Card::kP1, 0);
    Check(Coords(folloup::home::Row(0)).y1 == 272 + 48, "a two-line greeting moves the rows down 48");
    // The room left to the footer's tiles (a ring takes 8): the mock's own figures.
    Check(720 - (Coords(folloup::home::Row(4)).y2 + 1) == 52, "P1 with two lines leaves 52 px to the tiles");
    Show(Card::kE, 0);
    const int spare = 720 - (Coords(folloup::home::Row(4)).y2 + 1);
    Check(spare == 26 && spare >= 8, "E with two lines leaves 26 px to the tiles, over the ring's 8 (" + N(spare) + ")");
    Show(Card::kE, 1);
    Check(720 - (Coords(folloup::home::Row(4)).y2 + 1) == 74, "E with one line leaves 74 px");
}

// The walk: the five rows, then Settings, Wi-Fi, Time, Sticky, Home — and nothing else is a stop.
void TestFocusOrder()
{
    Show(Card::kP1);
    lv_group_t *g = lvgl_display::Group();
    Check(lv_group_get_obj_count(g) == 10, "ten stops: " + N(static_cast<int>(lv_group_get_obj_count(g))));
    for (uint32_t i = 0; i < lv_group_get_obj_count(g) && i < 10; ++i) {
        lv_obj_t *want = i < 5 ? folloup::home::Row(i) : Tile(i - 5);
        Check(lv_group_get_obj_by_index(g, i) == want, "stop " + N(static_cast<int>(i)) + " is " + (i < 5 ? "a row" : "a tile") + " in order");
    }
    Check(!lv_obj_has_state(folloup::home::Row(0), LV_STATE_FOCUS_KEY), "the first row is focused with no ring: a screen opens ringless");
    const widgets::DeviceStatus bar = folloup::Status();
    (void)bar;
}

// A menu row is drawn 60 px high and hit across 64, the floor for anything touchable: a tap 2 px past its top or its foot is its own, 3 px is not, and
// no row's reach meets the next one's.
void TestMenuRowHit()
{
    Show(Card::kP1);
    int previous_reach_y2 = -100;
    for (uint32_t i = 0; i < 5; ++i) {
        lv_obj_t *row = folloup::home::Row(i);
        const Box a = Coords(row);
        const std::string what = "menu row " + N(static_cast<int>(i));
        const int32_t x = (a.x1 + a.x2) / 2;
        const auto hits = [&](int32_t y) {
            const lv_point_t p = {x, y};
            return lv_obj_hit_test(row, &p);
        };
        Check(hits(a.y1) && hits(a.y2), what + ": its own pixels are hit");
        Check(hits(a.y1 - 2) && hits(a.y2 + 2), what + ": a tap 2 px past its top or its foot is its");
        Check(!hits(a.y1 - 3) && !hits(a.y2 + 3), what + ": 3 px past is not");
        Check((a.y2 + 2) - (a.y1 - 2) + 1 == dt::kSpacingTarget, what + ": the hit area is spacing.target high (" + N(a.y2 - a.y1 + 5) + ")");
        Check(a.y2 - a.y1 + 1 == dt::kSpacingListRowCompact, what + ": the drawn row is still 60 px");
        Check(a.y1 - 2 > previous_reach_y2, what + ": its reach does not meet the row above's");
        previous_reach_y2 = a.y2 + 2;
    }
}

void TestMovesAboveHome();

// The footer's moves, and a row's.
void TestMoves()
{
    router::PopToRoot();
    Settle();
    Check(router::Depth() == 1, "Home is the root");
    const auto click = [](lv_obj_t *stop) {
        lv_obj_send_event(stop, LV_EVENT_CLICKED, nullptr);
        Settle();
    };
    // A row opens its screen only once it is built: until then it ticks and opens nothing.
    click(folloup::home::Row(0));
    click(folloup::home::Row(3));
    Check(router::Depth() == 1, "Follow-ups and Notes open nothing while their routes are not registered");
    router::AddRoutes({kNotesRoute, 1});
    click(folloup::home::Row(3));
    Check(router::Depth() == 2, "Notes opens its screen once the route is registered");
    router::PopToRoot();
    Settle();
    click(folloup::home::Row(0));
    Check(router::Depth() == 1, "Follow-ups still opens nothing: its route is not registered");
    // Settings, Wi-Fi and Time have their own screens, the routes "settings", "settings.wifi" and "settings.time" (FOLLOUP_UI_PORT §15, §16, §17); a stand-in route, "cover", is no tile's.
    click(Tile(0));
    Check(router::Depth() == 1, "Settings opens nothing while its route is not registered");
    router::AddRoutes({kCoverRoute, 2});
    click(Tile(0));
    Check(router::Depth() == 1, "and the stand-in route does not stand in for it");
    click(Tile(1));
    Check(router::Depth() == 1, "Wi-Fi opens nothing while its route is not registered, and the stand-in route does not stand in for it");
    click(Tile(2));
    Check(router::Depth() == 1, "Time opens nothing while its route is not registered, and the stand-in route does not stand in for it");
    router::AddRoutes({kTimeRoute, 1});
    click(Tile(2));
    Check(router::Depth() == 2, "Time opens its screen once the route is registered");
    router::PopToRoot();
    Settle();
    router::AddRoutes({kWifiRoute, 1});
    click(Tile(1));
    Check(router::Depth() == 2, "Wi-Fi opens its screen once the route is registered");
    router::PopToRoot();
    Settle();
    router::AddRoutes({kSettingsRoute, 1});
    click(Tile(0));
    Check(router::Depth() == 2, "Settings opens its screen once the route is registered");
    router::PopToRoot();
    Settle();
    TestMovesAboveHome();
}

// The footer's destinations replace the screens above Home, Home pops them, Sticky opens its overlay and a tile on its own screen only ticks.
void TestMovesAboveHome()
{
    const auto click = [](lv_obj_t *stop) {
        lv_obj_send_event(stop, LV_EVENT_CLICKED, nullptr);
        Settle();
    };
    // Settings, Wi-Fi and Time replace the screens above Home: they never stack.
    click(Tile(0));
    const int built = s_pages_built;
    click(Child(s_page_footer, 2));  // Wi-Fi, on the page that is up
    Check(router::Depth() == 2, "a footer destination replaces the screen above Home, so the stack stays two deep");
    Check(s_pages_built == built + 1, "and builds the destination afresh");
    // Home pops everything above the root; the Sticky tile opens the overlay over the screen, which is no screen of its own.
    click(Child(s_page_footer, 5));
    Check(router::Depth() == 1, "Home pops to the root");
    click(Tile(3));
    Check(router::Depth() == 1 && folloup::sticky::IsOpen() && router::OverlayOpen(), "Sticky opens its overlay, and no screen is stacked for it");
    folloup::sticky::Close();
    Settle();
    Check(!router::OverlayOpen(), "and Close closes it");
    const int before = s_full_requests;
    click(Tile(4));
    Check(router::Depth() == 1 && s_full_requests == before + 1,
          "Home pressed on Home asks for one full refresh (" + N(s_full_requests - before) + ")");
    // Pressing the tile of the screen you are on only ticks.
    router::PopToRoot();
    Settle();
    router::PushRoute("cover.here");
    Settle();
    const int built_here = s_pages_built;
    click(Child(s_page_footer, 1));
    Check(router::Depth() == 2 && s_pages_built == built_here, "the Settings tile on the Settings screen only ticks: nothing is rebuilt");
    router::PopToRoot();
    Settle();
}

// The status bar in each of its five states, over P1's card: the right group's ink gaps are `step-gap`, 12. B4's clock not set leaves
// Home's date line unset with it: one clock feeds both.
void TestStatusBar()
{
    struct Case {
        BarState bar;
        const char *name;
        int glyphs;  // the star, Wi-Fi and battery that show
    };
    const Case cases[] = {{BarState::kB1, "B1 normal", 3},         {BarState::kB2, "B2 low and offline", 2},
                          {BarState::kB3, "B3 charging, phone setup", 2}, {BarState::kB4, "B4 clock unset", 2},
                          {BarState::kB5, "B5 widest", 3}};
    for (const Case &c : cases) {
        ShowUnder(Card::kP1, c.bar);
        const widgets::DeviceStatus &st = folloup::Status();
        const BarSpec &b = kBarSpecs[static_cast<size_t>(c.bar)];
        const widgets::WifiState wifi = b.net == Net::kJoined      ? widgets::WifiState::kConnected
                                        : b.net == Net::kOff       ? widgets::WifiState::kOff
                                        : b.net == Net::kNotJoined ? widgets::WifiState::kNotConnected
                                                                   : widgets::WifiState::kPhoneSetup;
        Check(st.wifi == wifi && st.gemini_ready == b.star && st.battery_percent == b.percent && st.charging == b.usb &&
                  (st.clock != nullptr) == (b.hour >= 0),
              std::string(c.name) + ": the live model's bar is the world's — Wi-Fi, the star, the level, the bolt, the clock");
        const Frame f = Draw();
        Save(std::string("p1_") + (c.name[1] == '1' ? "b1" : c.name[1] == '2' ? "b2" : c.name[1] == '3' ? "b3" : c.name[1] == '4' ? "b4" : "b5"), f);
        const std::vector<std::pair<int, int>> groups = InkGroups(f, 4, 40, 280, 479, 9);
        Check(static_cast<int>(groups.size()) >= c.glyphs + 1, std::string(c.name) + ": the glyphs and the percentage are there (" + N(static_cast<int>(groups.size())) + " inks)");
        for (int i = 0; i < c.glyphs && i + 1 < static_cast<int>(groups.size()); ++i) {
            const int gap = groups[i + 1].first - groups[i].second - 1;
            Check(gap == dt::kSpacingStepGap, std::string(c.name) + ": ink gap " + N(i + 1) + " is 12 (" + N(gap) + ")");
        }
        const Box bar = {0, 0, 479, 43};
        Check(GreyNearInk(f, bar) == 0, std::string(c.name) + ": no ink has grey within 2 px of it");
        // The right edge: the percentage ends `md` from the glass's edge.
        Check(groups.back().second <= 479 - dt::kSpacingMd + 1, std::string(c.name) + ": the percentage ends inside the margin");
    }
}

// SetStatusBars, the minute tick's (FOLLOUP_UI_PORT §19): every bar LVGL holds takes the status — Home's, and one on a
// screen not loaded — and a bar deleted with its screen is forgotten, so the next call touches nothing freed.
void TestStatusBars()
{
    Show(Card::kP1);
    lv_obj_t *home_bar = Child(Root(), 0);
    lv_obj_t *other = lv_obj_create(nullptr);
    lv_obj_t *other_bar = widgets::MakeStatusBar(other);
    widgets::DeviceStatus status = folloup::Status();
    status.clock = "9:07 PM";
    widgets::SetStatusBars(status);
    Check(std::string(widgets::StatusBarClockName(home_bar)) == "9:07 PM", "SetStatusBars: Home's bar says 9:07 PM");
    Check(std::string(widgets::StatusBarClockName(other_bar)) == "9:07 PM",
          "SetStatusBars: a bar on a screen not loaded says it too");
    lv_obj_delete(other);
    status.clock = nullptr;
    widgets::SetStatusBars(status);
    Check(std::string(widgets::StatusBarClockName(home_bar)) == "Time not set",
          "SetStatusBars after a bar's screen is deleted: the bars left are set, the deleted one forgotten");
    folloup::home::Apply(folloup::Home(), folloup::Status());
    Settle();
}

// The count badges, at rest and on a focused row: a pill at every count, never a circle — the box is 32 high and 48 wide at least, so "3", "5"
// and "12" stand as wide as each other in a column (DESIGN → Components → Count badge). The digits' ink is centred in it by ink: 7 px from
// the top and the bottom, and left and right within one pixel of each other (an odd ink in an even box is half a pixel off the middle at best,
// the odd pixel on the left) — 18 and 17 px for a single digit's 13 px of ink in 48, 10 and 9 for 29 px in 48 and 45 in 64 — and the focused
// badge's 2 px border does not move them (a child is laid out inside its parent's border). The box's four corners are the row's, so the ink is
// found inside the stadium inset by 3 px at rest and 5 focused.
struct Badge {
    Card v;
    size_t row;
    const char *count;
    int ink_w;
};

// A focused badge's border and face, by pixel.
void CheckFocusedBadgeEdges(const Frame &f, const Box &box, const std::string &what)
{
    // The face is white from 2 px inside the box's edge (the border is black, which the black row swallows), the border's own 2 px
    // black all round: look at the middle of each side, clear of the corners' curve.
    const int mx = (box.x1 + box.x2) / 2, my = (box.y1 + box.y2) / 2;
    bool border = true, face_edge = true;
    for (int d = 0; d < 2; ++d) {
        border = border && At(f.partial, box.x1 + d, my) == 0 && At(f.partial, box.x2 - d, my) == 0 && At(f.partial, mx, box.y1 + d) == 0 &&
                 At(f.partial, mx, box.y2 - d) == 0;
    }
    // The face is a pill itself, the box less the border, radius 14: white at the middle of each end and each side, black at its corner.
    face_edge = At(f.partial, box.x1 + 2, my) == 255 && At(f.partial, box.x2 - 2, my) == 255 && At(f.partial, mx, box.y1 + 2) == 255 &&
                At(f.partial, mx, box.y2 - 2) == 255 && At(f.partial, box.x1 + 2, box.y1 + 2) == 0 &&
                At(f.partial, box.x2 - 2, box.y2 - 2) == 0;
    Check(border, what + ": the box's 2 px border is black all round");
    Check(face_edge, what + ": the white face is a pill starting 2 px inside the box's edge");
}

// One badge, at rest or on a focused row.
void CheckBadge(const Badge &b, bool focused)
{
    Show(b.v);
    lv_obj_t *row = folloup::home::Row(b.row);
    const Frame f = focused ? DrawRinged(row) : Draw();
    lv_obj_t *badge = Child(row, 1);
    const Box box = Coords(badge);
    // At rest the digits are white on the black pill; focused they are black on the white face the pill leaves inside its border.
    const Box ink = focused ? PillBounds(f, box, 0, 5) : PillBounds(f, box, 255, 3);
    const std::string what = std::string("badge \"") + b.count + "\"" + (focused ? " on a focused row" : " at rest");
    Check(ink.W() == b.ink_w && ink.H() == 18, what + ": the digits' ink is " + N(b.ink_w) + " x 18 (" + N(ink.W()) + " x " + N(ink.H()) + ")");
    const int left = ink.x1 - box.x1, right = box.x2 - ink.x2;
    Check(left - right >= 0 && left - right <= 1 && ink.y1 - box.y1 == 7 && box.y2 - ink.y2 == 7,
          what + ": the ink is centred by ink — left and right within a pixel, 7 px from the top and the bottom (" + N(left) + ", " + N(right) + ", " +
              N(ink.y1 - box.y1) + ", " + N(box.y2 - ink.y2) + ")");
    // The row's word and its badge share one centre: the capitals' ink from their top to the baseline, against the pill's box, to the pixel. The word's ink
    // stood there before "p" and "q" went a cell deeper (the font's box grew below the baseline), and `SeatWord` holds it.
    lv_obj_t *word = Child(row, 0);
    const lv_area_t caps = ui::TextInk(lv_obj_get_style_text_font(word, LV_PART_MAIN), "H");
    const int caps_centre2 = 2 * (Coords(word).y1 + lv_obj_get_style_pad_top(word, LV_PART_MAIN)) + caps.y1 + caps.y2;  // the label's coordinates carry its translate
    Check(caps_centre2 == box.y1 + box.y2, what + ": the word's capitals and the badge's box share a centre, by ink (" + N(caps_centre2) + " against " + N(box.y1 + box.y2) + ", doubled)");
    Check(box.H() == dt::kSpacingXl && box.W() >= dt::kSpacing2xl, what + ": the box is 32 high and 48 wide at least (" + N(box.W()) + "x" + N(box.H()) + ")");
    Check(box.W() > box.H() && box.W() == std::max<int>(dt::kSpacing2xl, 16 * static_cast<int>(std::strlen(b.count)) + 2 * dt::kSpacingSm),
          what + ": a pill, wider than high at every count: 48 for one and two digits, 64 for three (" + N(box.W()) + ")");
    // A pill, not a box: the corner pixel is the row's own (white at rest, black on the focused row), the middle of each end is the badge's,
    // and the cap's first row starts 12 px in — a 16 px radius, as a one-bit circle steps it.
    const int my0 = (box.y1 + box.y2) / 2;
    const uint8_t row_ground = focused ? 0 : 255;
    Check(At(f.partial, box.x1, box.y1) == row_ground && At(f.partial, box.x2, box.y1) == row_ground &&
              At(f.partial, box.x1, box.y2) == row_ground && At(f.partial, box.x2, box.y2) == row_ground,
          what + ": the box's four corners are the row's, a pill's");
    if (!focused) {
        Check(At(f.partial, box.x1, my0) == 0 && At(f.partial, box.x2, my0) == 0, what + ": the middle of each end is the badge's black");
        Check(At(f.partial, box.x1 + 11, box.y1) == 255 && At(f.partial, box.x1 + 12, box.y1) == 0 &&
                  At(f.partial, box.x2 - 11, box.y1) == 255 && At(f.partial, box.x2 - 12, box.y1) == 0,
              what + ": the cap's top row starts 12 px in, a 16 px radius");
    }
    Check(box.x2 == 447, what + ": the box ends at the row's padding, `step-gap` 12 in from the row's end");
    if (focused) {
        CheckFocusedBadgeEdges(f, box, what);
    } else {
        Check(left >= 4 && right >= 4, what + ": the digits stand clear of the box's edge");
    }
}

void TestBadges()
{
    const Badge badges[] = {{Card::kP1, 0, "3", 13},   {Card::kP1, 3, "12", 29},  {Card::kP1, 4, "5", 13},
                            {Card::kP3, 0, "99", 29}, {Card::kP3, 3, "128", 45}, {Card::kP3, 4, "128", 45}};
    for (const Badge &b : badges) {
        for (const bool focused : {false, true}) {
            CheckBadge(b, focused);
        }
    }
}

// The chrome: the status bar's ground and the footer tiles' faces are the staggered eighth (DESIGN → Colors → Roles → chrome). On the
// glass's one-bit frame a patch clear of ink is exactly one black pixel in eight; a greyscale frame reads the sparse code as white, so the
// bar and the tiles have no fill there, only ink; and the tile's rounded corners stand outside it, white, as at every refresh.
// So the bar's 15 702 px of ground and each tile's about 2 800 vanish on a greyscale frame (counted on the host
// render), which no product screen draws (STICKY_EPAPER_WAVEFORMS §3.7; DESIGN → Exceptions → The chrome on a greyscale
// refresh).
void TestChrome()
{
    Show(Card::kP1);
    const Frame f = Draw();
    // A patch of the bar clear of its words and glyphs, a whole number of the pattern's 4 px periods each way: 88 x 44, 3872 px, 484 black.
    int black = 0, not_white_or_ink = 0;
    for (int y = 0; y < 44; ++y) {
        for (int x = 176; x < 264; ++x) {
            black += At(f.partial, x, y) == 0;
            not_white_or_ink += At(f.full, x, y) != 255;
        }
    }
    Check(black == 484, "the status bar's ground is one black pixel in eight (" + N(black) + " of 3872)");
    Check(not_white_or_ink == 0, "on a greyscale frame the bar's ground reads white (" + N(not_white_or_ink) + " pixels not)");
    // A strip of each tile above its glyph, 36 x 8, 288 px, 36 black; its greyscale reading white.
    for (size_t k = 0; k < 5; ++k) {
        const Box t = Coords(Tile(k));
        int tb = 0, tg = 0;
        for (int y = t.y1; y < t.y1 + 8; ++y) {
            for (int x = t.x1 + 14; x < t.x1 + 14 + 36; ++x) {
                tb += At(f.partial, x, y) == 0;
                tg += At(f.full, x, y) != 255;
            }
        }
        Check(tb == 36, "tile " + N(static_cast<int>(k)) + "'s face is one black pixel in eight (" + N(tb) + " of 288)");
        Check(tg == 0, "tile " + N(static_cast<int>(k)) + "'s face reads white on a greyscale frame (" + N(tg) + " pixels not)");
        Check(At(f.partial, t.x1, t.y1) == 255 && At(f.partial, t.x2, t.y2) == 255,
              "tile " + N(static_cast<int>(k)) + "'s corners are the glass's white: a rounded face, no blended pixel");
    }
}

// A focused menu row is black with white words, `rounded.lg`, the ring kept round it; an unfocused one is white. Only a menu row: the kit's
// other rows keep inversion for what is chosen (DESIGN → Exceptions → The menu row's focus fill).
struct FillCounts {
    int not_black = 0, not_white_at_rest = 0, white_words = 0;
};

// Every pixel of the row's box, clear of its corners (radius 12), the words' and the badge's inks aside, is black when focused; white at rest.
FillCounts CountFill(const Box &box, const Box &title, const Box &badge, const Frame &rest, const Frame &focused)
{
    FillCounts n;
    for (int y = box.y1; y <= box.y2; ++y) {
        for (int x = box.x1 + 12; x <= box.x2 - 12; ++x) {
            const bool in_title = x >= title.x1 - 2 && x <= title.x2 + 2 && y >= title.y1 && y <= title.y2;
            const bool in_badge = x >= badge.x1 - 2 && x <= badge.x2 + 2 && y >= badge.y1 - 2 && y <= badge.y2 + 2;
            if (in_title) {
                n.white_words += At(focused.partial, x, y) == 255;
            } else if (!in_badge) {
                n.not_black += At(focused.partial, x, y) != 0;
                n.not_white_at_rest += At(rest.partial, x, y) != 255 && y != box.y2 + 1;
            }
        }
    }
    return n;
}

// The ring is kept: 4 px black, 4 px out, over the white glass; the 4 px between the fill and the ring are white.
bool RingKept(const Frame &f, const Box &box)
{
    bool ring = true, gap = true;
    for (int x = box.x1 + 30; x < box.x2 - 30; ++x) {
        for (int d = 5; d <= 8; ++d) ring = ring && At(f.partial, x, box.y1 - d) == 0 && At(f.partial, x, box.y2 + d) == 0;
        for (int d = 1; d <= 4; ++d) gap = gap && At(f.partial, x, box.y1 - d) == 255 && At(f.partial, x, box.y2 + d) == 255;
    }
    return ring && gap;
}

void CheckFocusedRow(Card v, size_t r)
{
    Show(v);
    lv_obj_t *row = folloup::home::Row(r);
    const Box box = Coords(row);
    const Frame rest = Draw();
    const Frame f = DrawRinged(row);
    const std::string what = std::string(v == Card::kP1 ? "P1" : "N") + " row " + N(static_cast<int>(r));
    const FillCounts n = CountFill(box, Coords(Child(row, 0)), Coords(Child(row, 1)), rest, f);
    Check(n.not_black == 0, what + ": a focused row is black round its words (" + N(n.not_black) + " pixels not)");
    Check(n.white_words > 150, what + ": its words are white on the black (" + N(n.white_words) + " white pixels)");
    Check(n.not_white_at_rest == 0, what + ": the same row at rest is white (" + N(n.not_white_at_rest) + " pixels not)");
    Check(RingKept(f, box), what + ": the ring is kept, 4 px out and 4 px thick, with white between it and the fill");
    // The row's corners follow `rounded.lg`: 13.4 px from the arc's centre, a pixel 2 px in from the corner is in the white between the fill and
    // the ring, and the pixels 12 px along either edge are the fill's.
    Check(At(f.partial, box.x1 + 2, box.y1 + 2) == 255 && At(f.partial, box.x1 + 12, box.y1) == 0 && At(f.partial, box.x1, box.y1 + 12) == 0,
          what + ": the fill's corners are `rounded.lg`, 12 px");
}

void TestFocusedRowFill()
{
    for (Card v : {Card::kP1, Card::kN}) {
        for (size_t r : {0u, 2u, 4u}) {
            CheckFocusedRow(v, r);
        }
    }
    // A touch drops the ring and the fill with it: the keys' state alone.
    Show(Card::kP1);
    lv_obj_t *row = folloup::home::Row(1);
    lv_obj_add_state(row, LV_STATE_FOCUSED);
    Settle();
    const Frame touched = Draw();
    const Box box = Coords(row);
    Check(At(touched.partial, box.x1 + 380, box.y1 + 30) == 255, "a row focused without the keys (a touch) stays white: the fill follows the ring");
    lv_obj_remove_state(row, LV_STATE_FOCUSED);
    Settle();
}

// The status bar's right group is `step-gap`, 12 px, ink to ink in every state: each battery level and charging, with the star and without.
void TestBarGaps()
{
    struct Level {
        int percent;
        bool charging;
    };
    const Level levels[] = {{-1, false}, {8, false}, {25, false}, {45, false}, {70, false}, {100, false}, {60, true}, {5, true}};
    for (const bool star : {true, false}) {
        for (const Level &l : levels) {
            Show(Card::kP1);
            widgets::DeviceStatus st;
            st.clock = "12:00 PM";
            st.wifi = widgets::WifiState::kConnected;
            st.gemini_ready = star;
            st.battery_percent = l.percent;
            st.charging = l.charging;
            widgets::SetStatusBar(Child(Root(), 0), st);
            Settle();
            const Frame f = Draw();
            const std::vector<std::pair<int, int>> groups = InkGroups(f, 4, 40, 280, 479, 9);
            const int expect = (star ? 3 : 2) + 1;
            const std::string what = std::string(l.charging ? "charging " : "") + (l.percent < 0 ? "unknown" : N(l.percent) + " %") + (star ? " with the star" : " without it");
            Check(static_cast<int>(groups.size()) == expect, what + ": " + N(expect) + " inks in the right group (" + N(static_cast<int>(groups.size())) + ")");
            for (size_t i = 0; i + 1 < groups.size(); ++i) {
                const int gap = groups[i + 1].first - groups[i].second - 1;
                Check(gap == dt::kSpacingStepGap, what + ": ink gap " + N(static_cast<int>(i) + 1) + " is 12 (" + N(gap) + ")");
            }
        }
    }
}

// The power mark (DESIGN → Components → Status bar): with `powering_off` it is one more ink group left of the leftmost glyph, 24 x 26, centred
// by its ink on the bar's 44 px, `step-gap` ink to ink from its neighbour; without it the bar is the same as before, and the one change between the
// two frames lies inside the mark's own box (plus its keyline).
void TestPowerMark()
{
    for (const bool star : {true, false}) {
        Frame frames[2];
        std::vector<std::pair<int, int>> groups[2];
        for (const bool off : {false, true}) {
            Show(Card::kP1);
            widgets::DeviceStatus st;
            st.clock = "12:00 PM";
            st.wifi = widgets::WifiState::kConnected;
            st.gemini_ready = star;
            st.battery_percent = 100;
            st.powering_off = off;
            widgets::SetStatusBar(Child(Root(), 0), st);
            Settle();
            frames[off] = Draw();
            groups[off] = InkGroups(frames[off], 4, 40, 160, 479, 9);
        }
        const std::string what = star ? "with the star" : "without the star";
        const int base = (star ? 3 : 2) + 1;
        Check(static_cast<int>(groups[0].size()) == base, std::string("power mark absent: ") + what + ", " + N(base) + " inks (" + N(static_cast<int>(groups[0].size())) + ")");
        Check(static_cast<int>(groups[1].size()) == base + 1, std::string("power mark shown: ") + what + ", one more ink group (" + N(static_cast<int>(groups[1].size())) + ")");
        if (groups[1].size() < 2) {
            continue;
        }
        const std::pair<int, int> mark = groups[1][0];
        Check(mark.second - mark.first + 1 == 24, what + ": the power mark is 24 wide (" + N(mark.second - mark.first + 1) + ")");
        Check(groups[1][1].first - mark.second - 1 == dt::kSpacingStepGap, what + ": the power mark is 12 ink to ink from its neighbour (" + N(groups[1][1].first - mark.second - 1) + ")");
        int top = -1, bottom = -1;
        for (int y = 0; y < dt::kSpacingStatusBar; ++y) {
            for (int x = mark.first; x <= mark.second; ++x) {
                if (At(frames[1].full, x, y) == 0) {
                    top = top < 0 ? y : top;
                    bottom = y;
                }
            }
        }
        Check(bottom - top + 1 == 26, what + ": the power mark is 26 high (" + N(bottom - top + 1) + ")");
        Check(top + bottom == dt::kSpacingStatusBar - 1, what + ": the power mark is centred by its ink on the bar (rows " + N(top) + " to " + N(bottom) + ")");
        // Everything outside the mark's box and its 2 px keyline is as it was without it.
        int outside = 0;
        for (int y = 0; y < kH; ++y) {
            for (int x = 0; x < kW; ++x) {
                const bool in_box = x >= mark.first - 2 && x <= mark.second + 2 && y < dt::kSpacingStatusBar;
                if (!in_box && (At(frames[0].full, x, y) != At(frames[1].full, x, y) || At(frames[0].partial, x, y) != At(frames[1].partial, x, y))) {
                    ++outside;
                }
            }
        }
        Check(outside == 0, what + ": the glass differs from the bar without the mark only inside the mark's box (" + N(outside) + " px outside)");
        Check(GreyNearInk(frames[1], {0, 0, 479, 43}) == 0, what + ": no ink of the power mark has grey within 2 px of it");
    }
}

// The sleep mark (DESIGN → Components → Status bar): with `asleep` it is one more ink group in the power mark's place, left of the leftmost
// glyph, 24 x 24 (the leaf cut at its 34 px art box), centred by its ink on the bar's 44 px, `step-gap` ink to ink from its neighbour; without it
// the bar is the same as before, the one change between the two frames lies inside the mark's own box (plus its keyline), and the power mark,
// when both are set, is the one drawn.
// Home's first greeting — the frame the approved mock drew — under a bar with the star or not, asleep or not, powering off
// or not.
Frame DrawSleepBar(bool star, bool asleep, bool powering_off)
{
    Show(Card::kP1, 0);
    widgets::DeviceStatus st;
    st.clock = "10:42 AM";
    st.wifi = widgets::WifiState::kConnected;
    st.gemini_ready = star;
    st.battery_percent = 82;
    st.powering_off = powering_off;
    st.asleep = asleep;
    widgets::SetStatusBar(Child(Root(), 0), st);
    Settle();
    return Draw();
}

// The pixels two frames differ by, on either refresh, outside the bar's columns `x0`–`x1` (the mark's box).
int PixelsOutside(const Frame &a, const Frame &b, int x0, int x1)
{
    int outside = 0;
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            const bool in_box = x >= x0 && x <= x1 && y < dt::kSpacingStatusBar;
            if (!in_box && (At(a.full, x, y) != At(b.full, x, y) || At(a.partial, x, y) != At(b.partial, x, y))) {
                ++outside;
            }
        }
    }
    return outside;
}

// The sleep mark (DESIGN → Components → Status bar): `asleep` shows the earlier firmware's leaf, 24 × 24, in the power
// mark's place, `step-gap` ink to ink from the leftmost glyph and centred by its ink on the bar, with the star and
// without it; absent when the flag is off; the mark's box and keyline the only pixels that change; and the power mark
// wins when both are set. It compares no mock.
void TestSleepMark()
{
    for (const bool star : {true, false}) {
        Frame frames[2];
        std::vector<std::pair<int, int>> groups[2];
        for (const bool asleep : {false, true}) {
            frames[asleep] = DrawSleepBar(star, asleep, false);
            groups[asleep] = InkGroups(frames[asleep], 4, 40, 160, 479, 9);
            if (asleep && star) {
                Save("p1_asleep_b1", frames[asleep]);
            }
        }
        const std::string what = star ? "with the star" : "without the star";
        const int base = (star ? 3 : 2) + 1;
        Check(static_cast<int>(groups[0].size()) == base, std::string("sleep mark absent: ") + what + ", " + N(base) + " inks (" + N(static_cast<int>(groups[0].size())) + ")");
        Check(static_cast<int>(groups[1].size()) == base + 1, std::string("sleep mark shown: ") + what + ", one more ink group (" + N(static_cast<int>(groups[1].size())) + ")");
        if (groups[1].size() < 2) {
            continue;
        }
        const std::pair<int, int> mark = groups[1][0];
        Check(mark.second - mark.first + 1 == 24, what + ": the sleep mark is 24 wide (" + N(mark.second - mark.first + 1) + ")");
        Check(groups[1][1].first - mark.second - 1 == dt::kSpacingStepGap, what + ": the sleep mark is 12 ink to ink from its neighbour (" + N(groups[1][1].first - mark.second - 1) + ")");
        int top = -1, bottom = -1;
        for (int y = 0; y < dt::kSpacingStatusBar; ++y) {
            for (int x = mark.first; x <= mark.second; ++x) {
                if (At(frames[1].full, x, y) == 0) {
                    top = top < 0 ? y : top;
                    bottom = y;
                }
            }
        }
        Check(bottom - top + 1 == 24, what + ": the sleep mark is 24 high (" + N(bottom - top + 1) + ")");
        Check(top + bottom == dt::kSpacingStatusBar - 1, what + ": the sleep mark is centred by its ink on the bar (rows " + N(top) + " to " + N(bottom) + ")");
        const int outside = PixelsOutside(frames[0], frames[1], mark.first - 2, mark.second + 2);
        Check(outside == 0, what + ": the glass differs from the bar without the mark only inside the mark's box (" + N(outside) + " px outside)");
        Check(GreyNearInk(frames[1], {0, 0, 479, 43}) == 0, what + ": no ink of the sleep mark has grey within 2 px of it");

        // Both set: the power mark wins, and the frame is the power mark's alone.
        const Frame both = DrawSleepBar(star, true, true);
        const Frame power = DrawSleepBar(star, false, true);
        Check(both.full == power.full && both.partial == power.partial, what + ": with the power mark and asleep both set, the frame is the power mark's alone");
    }
}

// The banner: one shape. Inside it nothing is off its dither between the disc and the words; outside it nothing but white, on both refreshes.
void TestBanner()
{
    constexpr int kX = 16, kY = 208, kWide = 448, kHigh = 74, kR = kHigh / 2, kRr = 8;
    const auto inside = [&](int px, int py) {  // doubled coordinates, as the widget's
        const int x = 2 * px + 1, y = 2 * py + 1;
        if (x < 2 * kR) return (x - 2 * kR) * (x - 2 * kR) + (y - 2 * kR) * (y - 2 * kR) <= 4 * kR * kR;
        if (x > 2 * (kWide - kRr)) {
            const int dx = x - 2 * (kWide - kRr);
            const int dy = y < 2 * kRr ? 2 * kRr - y : (y > 2 * (kHigh - kRr) ? y - 2 * (kHigh - kRr) : 0);
            return dx * dx + dy * dy <= 4 * kRr * kRr;
        }
        return true;
    };
    for (Card v : {Card::kE, Card::kN}) {
        Show(v);
        const Frame f = Draw();
        const std::string name = v == Card::kE ? "E" : "N";
        int off_dither = 0, not_white_outside = 0, outside_full = 0, grey_full_off = 0;
        for (int py = 0; py < kHigh; ++py) {
            for (int px = 0; px < kWide; ++px) {
                const int x = kX + px, y = kY + py;
                const bool in = inside(px, py);
                // Between the disc (x 24..81) and the words (x 98...): the shape's own dither, as the glass draws it.
                const bool between = x >= 84 && x <= 94;  // the words' keyline starts 2 px left of the first letter, at x 96
                if (in && between) {
                    const uint8_t want = lvgl_display::OneBitWhite(lvgl_display::kDitherLight, kH - 1 - y, x) ? 255 : 0;
                    off_dither += At(f.partial, x, y) != want;
                    grey_full_off += At(f.full, x, y) != 0xAA;
                }
                if (!in) {
                    not_white_outside += At(f.partial, x, y) != 255;
                    outside_full += At(f.full, x, y) != 255;
                }
            }
        }
        Check(off_dither == 0 && grey_full_off == 0, name + ": between the disc and the words every pixel of the banner is its own dither, none blended to white (" + N(off_dither) + ", " + N(grey_full_off) + ")");
        Check(not_white_outside == 0 && outside_full == 0, name + ": outside the shape's edge nothing but white, on both refreshes (" + N(not_white_outside) + ", " + N(outside_full) + ")");
    }
}

// A focused row's ring stands over the divider beside it: its strokes solid, the 4 px inside it white.
void TestRingsOverDividers()
{
    for (size_t r : {0u, 2u, 4u}) {
        Show(Card::kP1);
        const Frame f = DrawRinged(folloup::home::Row(r));
        const Box row = Coords(folloup::home::Row(r));
        bool bottom = true, top = true, inside_bottom = true, inside_top = true;
        for (int x = 150; x < 330; ++x) {
            for (int y = row.y2 + 1 + 4; y < row.y2 + 1 + 8; ++y) bottom = bottom && At(f.partial, x, y) == 0;
            for (int y = row.y1 - 8; y < row.y1 - 4; ++y) top = top && At(f.partial, x, y) == 0;
            for (int y = row.y2 + 1; y < row.y2 + 1 + 4; ++y) inside_bottom = inside_bottom && At(f.partial, x, y) == 255;
            for (int y = row.y1 - 4; y < row.y1; ++y) inside_top = inside_top && At(f.partial, x, y) == 255;
        }
        const std::string name = "row " + N(static_cast<int>(r));
        Check(bottom && top, name + ": the ring's strokes are solid over the dividers beside it");
        Check(inside_bottom && inside_top, name + ": the 4 px inside the ring are white: no divider shows inside it");
    }
}

// The ring on a stop, as a press of UP or DOWN shows it: the stop focused and ringed, drawn, then taken off.
void TestRings()
{
    Show(Card::kP1);
    for (size_t r : {0u, 2u, 3u, 4u}) {
        Save("p1_ring_row" + std::to_string(r), DrawRinged(folloup::home::Row(r)));
    }
    // The extremes' badges (99, 128, 128) focused, for the gate-2 sheet's margins.
    Show(Card::kP3);
    for (size_t r : {0u, 3u, 4u}) {
        Save("p3_ring_row" + std::to_string(r), DrawRinged(folloup::home::Row(r)));
    }
    Show(Card::kP1);
    for (size_t k : {0u, 2u, 4u}) {
        const Frame f = DrawRinged(Tile(k));
        Save("p1_ring_tile" + std::to_string(k), f);
        // A tile's ring is whole, drawn over its neighbour's edge: 4 px thick, 4 px out, solid.
        const Box t = Coords(Tile(k));
        bool solid = true;
        for (int x = t.x1 + 12; x < t.x2 - 12; ++x) {
            for (int y = t.y1 - 8; y < t.y1 - 4; ++y) solid = solid && At(f.partial, x, y) == 0;
            for (int y = t.y2 + 5; y < t.y2 + 9; ++y) solid = solid && At(f.partial, x, y) == 0;
        }
        Check(solid, "tile " + N(static_cast<int>(k)) + ": the ring's top and bottom strokes are whole, solid black");
    }
}

// The mic's three states are the footer's: ready is the plain microphone, recording a black tile, unavailable the slashed one.
void TestMic()
{
    Show(Card::kP1);
    lv_obj_t *mic = Child(folloup::home::Footer(), 0);
    const Frame ready = Draw();
    Save("mic_ready", ready);
    folloup::SetFooterMic(folloup::home::Footer(), widgets::MicState::kRecording);
    Settle();
    const Frame recording = Draw();
    Save("mic_recording", recording);
    folloup::SetFooterMic(folloup::home::Footer(), widgets::MicState::kUnavailable);
    Settle();
    const Frame slashed = Draw();
    Save("mic_slashed", slashed);
    const Box m = Coords(mic);
    int black = 0, black_ready = 0;
    for (int y = m.y1 + 8; y <= m.y2 - 8; ++y) {
        for (int x = m.x1 + 8; x <= m.x2 - 8; ++x) {
            black += At(recording.partial, x, y) == 0;
            black_ready += At(ready.partial, x, y) == 0;
        }
    }
    Check(black > 1000 && black_ready < 600, "recording is a black tile (" + N(black) + " black), ready the glyph alone (" + N(black_ready) + ")");
    Check(At(recording.partial, m.x1 + 10, m.y1 + 10) == 0, "the tile is black right up to its corner's curve");
    Check(Coords(Child(mic, 0)).x1 >= m.x1 && lv_obj_get_group(mic) == nullptr, "the tile is still no stop");
    Show(Card::kP1);
}

// What Home() and Status() return (FOLLOUP_UI_PORT §19): the live model's data from the card, the clock and the gauge, and a
// write on the card reaching Home once the archive tells it.
void TestLiveData()
{
    Show(Card::kP1);
    const folloup::HomeData &home = folloup::Home();
    Check(home.todos == 5 && home.todos_total == 5 && home.todos_done == 2 && home.notes == 12 && home.followups == 3 &&
              home.banner == folloup::Banner::kNone,
          "P1's card: 5 to-dos, 2 done, 12 notes, 3 follow-ups, no banner");
    Check(home.date_set && std::strcmp(home.weekday, "Sunday") == 0 && std::strcmp(home.date, "Nov 29, 2026") == 0 &&
              folloup::Status().clock != nullptr && std::strcmp(folloup::Status().clock, "10:42 AM") == 0,
          "the date line and the bar's time from the clock");
    world::listing.back().metadata.follow_up = true;  // a note marked for follow-up, written on another task
    world::ArchiveChanged();
    world::Poll();
    Settle();
    Check(folloup::Home().followups == 4, "a follow-up marked on the card reaches Home's badge (" + N(folloup::Home().followups) + ")");
}

// Home on the card the walk read (7, 17, 8, 2 of 8 done), its battery part-charged, before and after USB is plugged in:
// the bolt the live model sets at the next poll changes the status bar's ink and nothing below it. Saved as
// build/host/home/live_charging_* and live_battery_*, the frames the bolt is judged by.
void TestLiveCharging()
{
    Show(Card::kWalk, 0);
    const Frame resting = Draw();
    Save("live_battery", resting);
    world::usb = true;
    world::Poll();
    Settle();
    Check(folloup::Status().charging && folloup::Status().battery_percent == 37, "USB plugged in: the next poll sets the bolt");
    const Frame charging = Draw();
    Save("live_charging", charging);
    int bar_changed = 0, below_changed = 0;
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            if (resting.partial[y * kW + x] != charging.partial[y * kW + x]) {
                ++(y < 40 ? bar_changed : below_changed);
            }
        }
    }
    Check(bar_changed > 0, "live data, charging: the status bar draws the bolt (" + N(bar_changed) + " px changed)");
    Check(below_changed == 0, "live data, charging: nothing below the status bar changes (" + N(below_changed) + " px)");
}

// LVGL, its display, the keypad and its group, ui and the router; false, having said why, when one does not start.
bool StartLvgl()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("home test: LVGL took no more memory\n");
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
    lv_indev_set_read_cb(s_keys, [](lv_indev_t *, lv_indev_data_t *data) { data->state = LV_INDEV_STATE_RELEASED; });
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("home test: ui or the router did not start\n");
        return false;
    }
    return true;
}

// Home as the shell builds it; false, having said why, when it does not build.
bool BuildHome()
{
    // Home as the shell builds it: a feature registers its builders and the live model its boot steps (world::Boot's
    // Install, before the seal), the board comes up over P1's card, and the root is built and entered.
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    world::Reset();
    world::listing = Recordings(5, 2, 12, 3);
    world::Boot();
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("home test: home did not build\n");
        return false;
    }
    Settle();
    return true;
}

// Home in Chinese, as language_home_zh_mock1 draws it: the date stands before the weekday, and every word is whole on
// every card (APP_ARCHITECTURE §13).
void TestChinese()
{
    language::Show(language::Language::kChinese);
    router::Rebuild();
    struct Case {
        Card card;
        const char *name;
    };
    const Case cases[] = {{Card::kP1, "zh_p1"}, {Card::kP3, "zh_p3"}, {Card::kE, "zh_e"}, {Card::kN, "zh_n"}};
    for (const Case &c : cases) {
        Show(c.card, 2);  // "What's the plan?", the mock's
        const std::string faults = glass_words::Faults();
        Check(faults.empty(), std::string(c.name) + ": every word of Home is whole in Chinese" + faults);
        Save(c.name, Draw());
    }
    for (size_t i = 0; i < folloup::kGreetingCount; ++i) {
        Show(Card::kP1, static_cast<int>(i));
        const std::string faults = glass_words::Faults();
        Check(faults.empty(), "greeting " + std::to_string(i) + " is whole in Chinese" + faults);
    }
    language::Show(language::Language::kEnglish);
    router::Rebuild();
    Settle();
}

void RunTests()
{
    TestCards();
    TestGeometry();
    TestFocusOrder();
    TestMenuRowHit();
    TestMoves();
    TestStatusBar();
    TestStatusBars();
    TestBadges();
    TestChrome();
    TestFocusedRowFill();
    TestBarGaps();
    TestPowerMark();
    TestSleepMark();
    TestBanner();
    TestRingsOverDividers();
    TestRings();
    TestMic();
    TestLiveData();
    TestLiveCharging();
    TestChinese();
}

}  // namespace

int main()
{
    if (!StartLvgl() || !BuildHome()) {
        return 1;
    }
    RunTests();
    std::printf("home test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
