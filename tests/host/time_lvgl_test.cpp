// Host test of Time (components/folloup/time_page.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router, the kit's roller, dropdown, select sheet and Toast, on the
// computer with no board: every state the approved draft draws — at rest, the zone ringed and its sheet, each roller focused and open, Sync and Save focused, the toasts, the clock never set — drawn
// as the glass draws it, partial and full, to build/host/time/*.pgm for the gate-2 sheet beside the approved mock, and what must hold of them: the column, each box at its y and x, the
// walk and where it opens, each roller's open, step and keep, the circular wrap and the stop at an end, the Day roller's length by month and year with leap years, the zone's sheet, Save
// with and without Wi-Fi (never a sync), Sync with Wi-Fi, and disabled with no network joined (stepped over by the
// keys, following a drop and a join while the page is open), the sync's wait with Sync and Save disabled and their
// reason, news that lands under a covering screen, the rollers following the network's time only on a Sync pressed,
// never a join's, and leaving an edited or an open roller, the zone field and the rollers following the setup page's
// writes live with each part's edit kept, the clock never set, the footer's tile and the model's
// writes (FOLLOUP_UI_PORT §17). Every state is drawn
// from the live model over the services' stand-ins (tests/host/stand_ins/world.h, FOLLOUP_UI_PORT §6, step 3b): the
// clock, the zone, the gauge and Wi-Fi are set in the world, the person's Save and Sync, a refused clock write and the network's
// answer go through the live clock, and Wi-Fi is turned off and on by Settings' own toggle.
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh time_lvgl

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
#include "../../components/folloup/news.h"
#include "../../components/folloup/settings.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/time_page.h"
#include "../../components/folloup/time_rules.h"
#include "language/language.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
namespace tp = folloup::time_page;
namespace rules = folloup::time_rules;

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
int s_success = 0, s_error = 0, s_at_end = 0;

struct KeyRead {
    uint32_t key;
    bool pressed;
};
std::deque<KeyRead> s_reads;
uint32_t s_last_key = LV_KEY_ENTER;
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
lv_group_t *G() { return lvgl_display::Group(); }
tp::Parts P() { return tp::PartsNow(); }
// A roller's name, over it, and the three rows' words inside it (child 0 is the open band).
lv_obj_t *NameOf(const widgets::Roller &r) { return Child(r.frame, 0); }
std::string Rows(const widgets::Roller &r)
{
    std::string out;
    for (uint32_t i = 1; i <= 3; ++i) {
        out += std::string(i > 1 ? "," : "") + TextOf(Child(r.root, i));
    }
    return out;
}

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
    const tp::Parts p = P();
    if (s_geo == nullptr || p.root == nullptr) {
        return;
    }
    Boxes boxes{"{\"name\":\"" + name + "\""};
    boxes.Add("bar", p.bar);
    boxes.Add("title", p.title);
    boxes.Add("zone_name", Child(p.zone->frame, 0));
    boxes.Add("zone", p.zone->field);
    const std::pair<const char *, const widgets::Roller *> rollers[] = {{"hour", &p.hour}, {"minute", &p.minute}, {"meridiem", &p.meridiem}, {"month", &p.month}, {"day", &p.day}, {"year", &p.year}};
    for (const auto &[key, roller] : rollers) {
        boxes.Add(std::string(key) + "_name", NameOf(*roller));
        boxes.Add(key, roller->root);
    }
    boxes.Add("sync", p.sync);
    boxes.Add("save", p.save);
    boxes.Add("footer", p.footer);
    const widgets::ToastParts toast = widgets::ToastNow();
    boxes.Add("toast", toast.box);
    boxes.json += "}\n";
    std::fputs(boxes.json.c_str(), s_geo);
    std::fflush(s_geo);
}

void SaveFrame(const std::string &name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    SavePgm("build/host/time/" + name + "_partial.pgm", true);
    SavePgm("build/host/time/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

using folloup::TimePhase;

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

void Ok();
void Tap(int32_t x, int32_t y);

// --- The world each state is drawn from ------------------------------------------------------------------------------

constexpr int kPacific = 3, kEasternEurope = 9, kJapan = 10;  // indexes into the service's zones, as Time lists them

// What the services hold for one state: the clock (set or never), the zone, and Wi-Fi joined or turned off. The gauge
// reads 82 % off USB and Gemini's key is accepted, so the bar is the approved one: its star shows while Wi-Fi is joined.
struct Setup {
    bool clock_set;
    std::tm now;
    int zone;
    bool joined;
};
// At rest: 10:42 AM on 11/29/2026, Pacific Time, Wi-Fi joined.
Setup Rest() { return {true, world::At(2026, 11, 29, 10, 42), kPacific, true}; }
// The same with Wi-Fi turned off in Settings.
Setup WifiOff()
{
    Setup setup = Rest();
    setup.joined = false;
    return setup;
}
// The clock never set (no RTC time, no sync yet), Wi-Fi off.
Setup NeverSet() { return {false, std::tm{}, kPacific, false}; }
// The last day of February in a leap year, 9:15 PM, Wi-Fi off.
Setup Leap() { return {true, world::At(2028, 2, 29, 21, 15), kPacific, false}; }
// The widest zone and digits and the Year roller's last year: Eastern Europe Time, 12:59 PM on 12/31/2079, joined.
Setup Extremes() { return {true, world::At(2079, 12, 31, 12, 59), kEasternEurope, true}; }
// What the network gives: every roller differs from the rest clock, so a roller that follows shows it.
std::tm NetworkClock() { return world::At(2026, 12, 1, 15, 7); }

// Settings' Wi-Fi toggle, flipped by the person: Settings over what is on top, OK on the toggle when it is not `on`
// already, then back.
void FlipRadio(bool on)
{
    router::PushRoute("settings");
    Settle();
    lv_obj_t *toggle = folloup::settings::PartsNow().wifi.toggle;
    if (toggle != nullptr && lv_obj_has_state(toggle, LV_STATE_CHECKED) != on) {
        Ring(toggle);
        Ok();
    }
    router::Pop();
    Settle();
}

// The Wi-Fi service tells a join, and Gemini's service the network it now has, as each does on the device.
void Join()
{
    world::wifi.wifi_enabled = true;
    world::wifi.connected = true;
    world::wifi.ssid = "Home";
    world::wifi.ip_address = "192.168.1.20";
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.20");
    world::GeminiEvent();
    Settle();
}

// The Wi-Fi service tells the network left, and Gemini's service that it has none.
void Leave()
{
    world::wifi.connected = false;
    world::wifi.ssid.clear();
    world::wifi.ip_address.clear();
    world::WifiEvent(wifi_service::State::kDisconnected, "ASSOC LEAVE");
    world::GeminiEvent();
    Settle();
}

// The world set to `setup` and the live model booted over it, as a boot reads it; Wi-Fi then joined, or turned off in
// Settings and left.
void SetWorld(const Setup &setup)
{
    world::Reset();
    world::clock_valid = setup.clock_set;
    world::now = setup.now;
    world::zone = setup.zone;
    world::percent = 82;
    world::gemini_ready = true;
    world::Boot();
    Settle();
    if (setup.joined) {
        if (folloup::Status().wifi == widgets::WifiState::kOff) {
            FlipRadio(true);
        }
        Join();
    } else {
        if (folloup::Status().wifi != widgets::WifiState::kOff) {
            FlipRadio(false);
        }
        Leave();
    }
}

// Time over the world `setup`, built afresh through the router: Home under it, the screen on top, no ring.
void Open(const Setup &setup)
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    router::DismissOverlays();
    folloup::sticky::Close();
    widgets::ClearToast();
    router::PopToRoot();
    Settle();
    SetWorld(setup);
    widgets::ClearToast();
    router::PushRoute("settings.time");
    Settle();
}

// The network answers the sync: on success the service has set the clock to the network's time first. `asked` when
// Save's request started it, not a join's. The outcome lands on LVGL's next pass.
void NetworkAnswers(bool succeeded, bool asked)
{
    if (succeeded) {
        world::now = NetworkClock();
    }
    world::SyncEnds(succeeded, asked);
    Settle();
}

// Save and Sync pressed with OK, as the person does.
void SaveByKey();
void SyncByKey();

// Where the sync Sync started stands when Time is built afresh.
enum class SyncEnd : uint8_t { kRunning, kSucceeded, kFailed };

// Time at rest with Wi-Fi joined, Sync pressed so a sync starts, then Time built afresh while the sync runs, or after
// its outcome landed while Home covered Time: the screen opens on the wait, or on the outcome, with no ring.
void OpenAfterSync(SyncEnd end)
{
    Open(Rest());
    SyncByKey();
    router::PopToRoot();
    Settle();
    if (end != SyncEnd::kRunning) {
        NetworkAnswers(end == SyncEnd::kSucceeded, true);
    }
    widgets::ClearToast();
    router::PushRoute("settings.time");
    Settle();
}

// The keypad's read, through the router's hook as the shell feeds it: a queued press or release of a key.
void ReadKeys(lv_indev_t *indev, lv_indev_data_t *data)
{
    bool pressed = false;
    if (!s_reads.empty()) {
        s_last_key = s_reads.front().key;
        pressed = s_reads.front().pressed;
        s_reads.pop_front();
    }
    data->key = s_last_key;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (s_key_hook != nullptr) {
        s_key_hook(indev, data);
    }
}

// OK: a press and a release of the key, through LVGL's keypad processing.
void Ok()
{
    s_reads.push_back({LV_KEY_ENTER, true});
    lv_indev_read(s_keys);
    s_reads.push_back({LV_KEY_ENTER, false});
    lv_indev_read(s_keys);
    Settle();
}

// A key press with nothing queued behind it: the press observer runs, as a person's press does, and takes an outcome toast away.
void AnyPress()
{
    lv_indev_data_t down{}, up{};
    down.state = LV_INDEV_STATE_PRESSED;
    up.state = LV_INDEV_STATE_RELEASED;
    s_key_hook(s_keys, &down);
    s_key_hook(s_keys, &up);
    Settle();
}

// UP and DOWN while a roller is open are its own: the keys the group sends the focused roller.
void StepUp() { lv_group_send_data(G(), LV_KEY_UP); Settle(); }
void StepDown() { lv_group_send_data(G(), LV_KEY_DOWN); Settle(); }
// DOWN and UP as the walk takes them.
void Next() { lv_group_focus_next(G()); Settle(); }
void Prev() { lv_group_focus_prev(G()); Settle(); }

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

void Tap(int32_t x, int32_t y)
{
    Finger(x, y, true);
    Settle();
    Finger(x, y, false);
    Settle();
}

lv_obj_t *Tile(size_t k) { return widgets::NavFooterTile(P().footer, k); }
std::string ToastWords() { return widgets::ToastNow().words != nullptr ? TextOf(widgets::ToastNow().words) : std::string("(no toast)"); }
bool Ringed(lv_obj_t *o) { return lv_obj_has_state(o, LV_STATE_FOCUS_KEY); }
bool Disabled(lv_obj_t *o) { return lv_obj_has_state(o, LV_STATE_DISABLED); }
std::string Label(lv_obj_t *button) { return TextOf(Child(button, 0)); }
const folloup::TimeData &D() { return folloup::Time(); }
int HourV() { return widgets::RollerValue(P().hour); }
int MinuteV() { return widgets::RollerValue(P().minute); }
bool PmV() { return widgets::RollerSelected(P().meridiem) == 1; }
int MonthV() { return widgets::RollerValue(P().month); }
int DayV() { return widgets::RollerValue(P().day); }
int YearV() { return widgets::RollerValue(P().year); }

// The rollers as one string, the way the page reads them: "10:42 AM 11/29/2026".
std::string ShownClock()
{
    char buf[40];
    std::snprintf(buf, sizeof buf, "%02d:%02d %s %02d/%02d/%04d", HourV(), MinuteV(), PmV() ? "PM" : "AM", MonthV(), DayV(), YearV());
    return buf;
}

// The stops, as the group holds them.
std::vector<lv_obj_t *> Stops()
{
    std::vector<lv_obj_t *> out;
    for (uint32_t i = 0; i < lv_group_get_obj_count(G()); ++i) {
        out.push_back(lv_group_get_obj_by_index(G(), i));
    }
    return out;
}

// The walk the screen must have: the zone, the six rollers, Sync, Save, then the five tiles.
std::vector<lv_obj_t *> Walk()
{
    const tp::Parts p = P();
    std::vector<lv_obj_t *> walk = {p.zone->field, p.hour.root, p.minute.root, p.meridiem.root, p.month.root, p.day.root, p.year.root, p.sync, p.save};
    for (size_t k = 0; k < 5; ++k) walk.push_back(Tile(k));
    return walk;
}

// A box inside another, edges counted.
bool CoversWhole(const Box &outer, const Box &inner)
{
    return outer.x1 <= inner.x1 && outer.x2 >= inner.x2 && outer.y1 <= inner.y1 && outer.y2 >= inner.y2;
}

// No pixel of `button`'s box shows outside `toast` in the frame as drawn: every pixel of the button's rows above the toast's top is the white of the page, which the black button is not.
bool NoButtonShows(const Box &toast, const Box &button)
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    for (int y = button.y1; y <= button.y2 && y < toast.y1; ++y) {
        for (int x = button.x1; x <= button.x2; ++x) {
            if (!lvgl_display::OneBitWhite(s_l8[y * kW + x], kH - 1 - y, x)) {
                return false;
            }
        }
    }
    return true;
}

// An empty screen standing in for the routes the footer's other tiles open.
std::unique_ptr<router::Screen> StandIn()
{
    return router::MakeScreen([](lv_obj_t *root, lv_group_t *, void *) { ui::StyleScreen(root); });
}

// Opens a roller with OK and takes it to `value` with UP and DOWN, then keeps it with OK: the rollers' own keys, as the person gives them. `wrap` is the roller's list length when it
// goes round, so the shorter way is taken.
void SetBy(const widgets::Roller &roller, int value)
{
    Ring(roller.root);
    Ok();
    const int from = widgets::RollerSelected(roller);
    const int to = widgets::RollerSelected(roller) + (value - widgets::RollerValue(roller));
    for (int i = from; i < to; ++i) StepDown();
    for (int i = from; i > to; --i) StepUp();
    Ok();
}

void SaveByKey()
{
    Ring(P().save);
    Ok();
}

// Sync pressed with OK, as the person does.
void SyncByKey()
{
    Ring(P().sync);
    Ok();
}

// Save tapped, as the person does: a touch leaves no ring.
void TapSave()
{
    const Box save = Coords(P().save);
    Tap((save.x1 + save.x2) / 2, (save.y1 + save.y2) / 2);
}

// Sync tapped, as the person does.
void TapSync()
{
    const Box sync = Coords(P().sync);
    Tap((sync.x1 + sync.x2) / 2, (sync.y1 + sync.y2) / 2);
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// The column at rest: every box at the y and x the draft's values give on the 26 px scale, the walk and where it opens, and nothing beyond the page.
void TestLayout()
{
    Open(Rest());
    const tp::Parts p = P();
    Check(router::Depth() == 2 && p.root != nullptr, "Time is on top of Home");
    const Box title = Coords(p.title);
    Check(TextOf(p.title) == "Time" && title.x1 == 24 && title.y1 == 68 && title.H() == 48, "the title stands at the column's x, 24, `lg` under the status bar at y 68 (" + N(title.x1) + ", " + N(title.y1) + ")");
    const Box zone_name = Coords(Child(p.zone->frame, 0)), zone = Coords(p.zone->field);
    Check(TextOf(Child(p.zone->frame, 0)) == "Time zone" && zone_name.x1 == 24 && zone_name.y1 == 140 && zone_name.H() == 32, "\"Time zone\" stands `lg` 24 under the title, y 140, on a 32 px line (" + N(zone_name.y1) + ")");
    Check(zone.x1 == 24 && zone.W() == 432 && zone.H() == 64 && zone.y1 == zone_name.y2 + 1 + dt::kSpacingPairSm && zone.y1 == 180, "the field stands `pair-sm` 8 under its name: 432 by 64 at y 180 (" + N(zone.y1) + ")");
    Check(TextOf(p.zone->value) == "Pacific Time", "the field's value is the zone's name, Pacific Time");
    const struct {
        const char *name;
        const widgets::Roller *roller;
        int x1, w, y_name, y_roller;
    } rollers[] = {{"Hour", &p.hour, 24, 139, 268, 312},   {"Minute", &p.minute, 171, 138, 268, 312}, {"AM/PM", &p.meridiem, 317, 139, 268, 312},
                   {"Month", &p.month, 24, 139, 448, 492}, {"Day", &p.day, 171, 138, 448, 492},       {"Year", &p.year, 317, 139, 448, 492}};
    for (const auto &r : rollers) {
        const Box name = Coords(NameOf(*r.roller)), roller = Coords(r.roller->root);
        Check(TextOf(NameOf(*r.roller)) == r.name && name.y1 == r.y_name && name.H() == 32, std::string(r.name) + "'s name stands at y " + N(r.y_name) + " on a 32 px line (" + N(name.y1) + ")");
        Check(roller.x1 == r.x1 && roller.W() == r.w && roller.y1 == r.y_roller && roller.H() == 112,
              std::string(r.name) + " is " + N(r.w) + " by 112 at x " + N(r.x1) + ", y " + N(r.y_roller) + ", `step-gap` 12 under its name (" + N(roller.x1) + ", " + N(roller.y1) + ", " + N(roller.W()) + ")");
        Check(roller.y1 == name.y2 + 1 + dt::kSpacingStepGap, std::string(r.name) + " stands `step-gap` 12 under its name");
    }
    const Box hour = Coords(p.hour.root), minute = Coords(p.minute.root), meridiem = Coords(p.meridiem.root);
    Check(minute.x1 - hour.x2 - 1 == 8 && meridiem.x1 - minute.x2 - 1 == 8 && meridiem.x2 == 455 && hour.x1 == 24, "the three rollers of a row stand `sm` 8 apart and divide the 432 px (139, 138, 139)");
    Check(Coords(p.month.root).y1 - Coords(p.hour.root).y2 - 1 == 24 + 32 + 12, "the date row's names stand `lg` 24 under the time row's rollers");
    const Box sync = Coords(p.sync), save = Coords(p.save), footer = Coords(p.footer);
    Check(Label(p.sync) == "Sync" && sync.x1 == 24 && sync.W() == 210 && sync.H() == 64 && sync.y1 == 624, "Sync is half the column, 210 by 64 at x 24, y 624 (" + N(sync.x1) + ", " + N(sync.y1) + ", " + N(sync.W()) + ")");
    Check(Label(p.save) == "Save" && save.x1 == 246 && save.W() == 210 && save.H() == 64 && save.y1 == 624, "Save is the other half, 210 by 64 at x 246, y 624 (" + N(save.x1) + ", " + N(save.y1) + ", " + N(save.W()) + ")");
    Check(save.x1 - sync.x2 - 1 == dt::kSpacingStepGap && save.x2 == 455, "Sync and Save stand `step-gap` 12 apart and fill the 432 px");
    Check(save.y2 + 1 + dt::kSpacingXl == footer.y1 + 16 && footer.y1 == 704 && sync.y2 == save.y2, "the buttons stand `xl` 32 over the footer's tiles, which stand 16 into the footer from y 704");
    const int gap = save.y1 - Coords(p.year.root).y2 - 1;
    Check(gap == 20 && gap >= dt::kSpacingMd, "what is left between the date row and Save is 20 px, over `md` 16 (" + N(gap) + ")");
    Check(lv_obj_has_flag(p.save, LV_OBJ_FLAG_CLICKABLE) && lv_obj_has_flag(p.sync, LV_OBJ_FLAG_CLICKABLE) && lv_obj_get_group(p.title) == nullptr && lv_obj_get_group(NameOf(p.hour)) == nullptr, "the title and the names are no stops");
    Check(!Disabled(p.save) && !Disabled(p.sync), "Sync and Save are enabled at rest");
    const Box bar = Coords(p.bar);
    Check(bar.y1 == 0 && bar.H() == 44 && TextOf(Child(p.bar, 0)) == "10:42 AM", "the status bar reads 10:42 AM");
    Check(Stops() == Walk(),"the walk is the zone, the six rollers in reading order, Sync, Save, then the five tiles (" + N(static_cast<int>(lv_group_get_obj_count(G()))) + " stops)");
    Check(lv_group_get_focused(G()) == p.zone->field && !Ringed(p.zone->field), "Time opens on the zone with no ring");
    Check(lv_obj_get_scroll_bottom(p.root) <= 0 && lv_obj_get_scroll_top(p.root) <= 0, "nothing scrolls: one page");
    Check(ShownClock() == "10:42 AM 11/29/2026", "the rollers read the clock, 10:42 AM 11/29/2026 (" + ShownClock() + ")");
    Check(Rows(p.hour) == "09,10,11" && Rows(p.minute) == "41,42,43" && Rows(p.meridiem) == ",AM,PM" && Rows(p.month) == "10,11,12" && Rows(p.day) == "28,29,30" && Rows(p.year) == "2025,2026,2027",
          "the rollers show their neighbours: 09 10 11, 41 42 43, blank AM PM, 10 11 12, 28 29 30, 2025 2026 2027");
    SaveFrame("t1_rest");
}

// Pure rules: days in a month, leap years counted, and the 12-hour clock's two ways.
void TestRules()
{
    Check(rules::IsLeap(2020) && rules::IsLeap(2028) && !rules::IsLeap(2026) && !rules::IsLeap(2100) && rules::IsLeap(2000) && !rules::IsLeap(1900), "a leap year is every fourth but not a century that is not a fourth century");
    const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool ok = true;
    for (int m = 1; m <= 12; ++m) {
        ok = ok && rules::DaysInMonth(2027, m) == days[m - 1] && rules::DaysInMonth(2028, m) == (m == 2 ? 29 : days[m - 1]);
    }
    Check(ok, "each month's days in 2027 and in 2028, whose February has 29");
    Check(rules::DaysInMonth(2100, 2) == 28 && rules::DaysInMonth(2000, 2) == 29, "February of 2100 has 28 days, of 2000 has 29");
    char words[rules::kClockWordsSize];
    rules::ClockWords(words, sizeof words, 9, 5, true);
    Check(std::string(words) == "9:05 PM", "the bar's clock has no leading zero on the hour: 9:05 PM");
    language::Show(language::Language::kChinese);
    rules::ClockWords(words, sizeof words, 12, 59, false);
    Check(std::string(words) == "上午12:59", std::string("in Chinese AM stands before the time: ") + words);
    rules::ClockWords(words, sizeof words, 9, 5, true);
    Check(std::string(words) == "下午9:05", std::string("and PM: ") + words);
    language::Show(language::Language::kEnglish);
}

// The walk, one pass: the zone, the rollers, Sync, Save, the five tiles, and round; UP wraps the other way.
void TestWalk()
{
    // Sync's own neighbours are checked after the pass, below.
    Open(Rest());
    const std::vector<lv_obj_t *> walk = Walk();
    for (size_t i = 1; i < walk.size(); ++i) {
        Next();
        Check(lv_group_get_focused(G()) == walk[i], "DOWN step " + N(static_cast<int>(i)) + " reaches the next stop");
    }
    Next();
    Check(lv_group_get_focused(G()) == walk[0], "DOWN from the last tile wraps to the zone");
    Prev();
    Check(lv_group_get_focused(G()) == walk.back(), "UP from the zone wraps to Home's tile");
    // The buttons' own neighbours: UP from Save reaches Sync, UP from Sync reaches Year, UP from the first tile reaches Save, and from the open it is DOWN seven times to Sync, eight to Save.
    Open(Rest());
    const tp::Parts p = P();
    Ring(p.save);
    Prev();
    Check(lv_group_get_focused(G()) == p.sync, "UP from Save reaches Sync");
    Prev();
    Check(lv_group_get_focused(G()) == p.year.root, "UP from Sync reaches Year");
    Ring(Tile(0));
    Prev();
    Check(lv_group_get_focused(G()) == p.save, "UP from the first tile reaches Save");
    Open(Rest());
    for (int i = 0; i < 7; ++i) Next();
    Check(lv_group_get_focused(G()) == P().sync, "from the open on the zone, Sync is the 7th DOWN on");
    Next();
    Check(lv_group_get_focused(G()) == P().save, "and Save the 8th");
}

// The ring on the Month roller and on Save at rest, drawn as the draft draws them, and what a ring changes: nothing outside the control it stands on.
void TestFocusFrames()
{
    Open(Rest());
    const tp::Parts p = P();
    Ring(p.month.root);
    Check(Ringed(p.month.root) && lv_group_get_focused(G()) == p.month.root, "the ring stands on Month");
    SaveFrame("t1_month_focus");
    Ring(p.save);
    Check(Ringed(p.save), "the ring stands on Save");
    SaveFrame("t1_save_focus");
    Ring(p.sync);
    Check(Ringed(p.sync) && !Ringed(p.save), "the ring stands on Sync");
    SaveFrame("t1_sync_ring");
}

// Each roller opens on OK, steps with UP and DOWN, keeps on OK and reports one change; the footer is the same while one is open and carries no Cancel.
void TestRollerKeys()
{
    Open(Rest());
    const tp::Parts p = P();
    const size_t footer_children = lv_obj_get_child_count(p.footer);
    Ring(p.hour.root);
    SaveFrame("t1_hour_focus");
    Ok();
    Check(widgets::RollerOpen(p.hour) && lv_group_get_editing(G()), "OK opens the Hour roller for editing");
    Check(lv_obj_get_child_count(p.footer) == footer_children, "the footer is unchanged while a roller is open: no Cancel");
    SaveFrame("t1_hour_open");
    StepDown();
    Check(HourV() == 11 && Rows(p.hour) == "10,11,12", "DOWN steps to 11");
    StepUp();
    StepUp();
    Check(HourV() == 9, "UP steps to the value above: 09");
    Ok();
    Check(!widgets::RollerOpen(p.hour) && HourV() == 9, "OK keeps 09 and closes");
    Check(ShownClock() == "09:42 AM 11/29/2026", "only the hour changed (" + ShownClock() + ")");
    // A held-over minute: wrap at the ends with no at-end cue.
    const int ends = s_at_end;
    SetBy(p.minute, 42);  // opens and keeps with no change
    Ring(p.minute.root);
    Ok();
    SaveFrame("t1_minute_open");
    for (int i = 0; i < 18; ++i) StepDown();
    Check(MinuteV() == 0 && Rows(p.minute) == "59,00,01", "the Minute roller goes round past 59 to 00 (" + Rows(p.minute) + ")");
    StepUp();
    Check(MinuteV() == 59, "and round the other way");
    Ok();
    Check(s_at_end == ends, "a circular roller sounds no at-end cue");
    // The Hour wraps 12 to 01 and the Month 12 to 01.
    SetBy(p.hour, 12);
    Ring(p.hour.root);
    Ok();
    StepDown();
    Check(HourV() == 1 && Rows(p.hour) == "12,01,02", "the Hour roller goes round past 12 to 01");
    Ok();
    SetBy(p.month, 12);
    Ring(p.month.root);
    Ok();
    StepDown();
    Check(MonthV() == 1 && Rows(p.month) == "12,01,02", "the Month roller goes round past 12 to 01");
    SaveFrame("t1_month_open");
    Ok();
    Check(s_at_end == ends, "no wrap sounded the at-end cue");
}

// AM/PM has two values and stops at both; the Year stops at 2020 and at 2079, each step into an end sounding at-end; the Day stops at the month's last day.
void TestEnds()
{
    Open(Rest());
    const tp::Parts p = P();
    Ring(p.meridiem.root);
    SaveFrame("t1_meridiem_focus");
    Ok();
    SaveFrame("t1_meridiem_open");
    const int ends = s_at_end;
    StepUp();
    Check(!PmV() && s_at_end == ends + 1 && Rows(p.meridiem) == ",AM,PM", "UP at AM stops and sounds at-end: AM has a blank row above it");
    StepDown();
    Check(PmV() && Rows(p.meridiem) == "AM,PM,", "DOWN reaches PM, with a blank row below it");
    SaveFrame("t1_meridiem_open_pm");
    StepDown();
    Check(PmV() && s_at_end == ends + 2, "DOWN at PM stops and sounds at-end");
    Ok();
    Check(ShownClock() == "10:42 PM 11/29/2026", "PM is kept (" + ShownClock() + ")");
    // The Year runs 2020 to 2079 and stops at both.
    Ring(p.year.root);
    Ok();
    SaveFrame("t1_year_open");
    for (int i = 0; i < 80; ++i) StepDown();
    Check(YearV() == 2079 && Rows(p.year) == "2078,2079," && s_at_end == ends + 2 + 27, "the Year stops at 2079 with a blank row below, each step into the end sounding at-end");
    for (int i = 0; i < 80; ++i) StepUp();
    Check(YearV() == 2020 && Rows(p.year) == ",2020,2021", "and at 2020, a blank row above it");
    Ok();
    // The Day stops at the last day of November.
    Ring(p.day.root);
    Ok();
    StepDown();
    StepDown();
    Check(DayV() == 30 && Rows(p.day) == "29,30,", "the Day roller stops at 30 in November, a blank row below it");
    Ok();
    Check(widgets::RollerCount(p.day) == 30, "November's Day roller holds 30 values");
}

// The Day roller is as long as the month, leap years counted, and a month or a year that shortens it brings the day in to the last (the person's ruling).
void TestDayClamp()
{
    Open(Rest());
    const tp::Parts p = P();
    Check(widgets::RollerCount(p.day) == 30 && DayV() == 29, "November's Day roller has 30 values, at 29");
    SetBy(p.month, 2);
    Check(MonthV() == 2 && YearV() == 2026 && widgets::RollerCount(p.day) == 28 && DayV() == 28, "February of 2026 has 28 days, and the 29 comes in to 28 (" + N(widgets::RollerCount(p.day)) + ", " + N(DayV()) + ")");
    Check(Rows(p.day) == "27,28,", "the Day roller stops at 28, a blank row below");
    SaveFrame("t1_feb_2026");
    SetBy(p.year, 2028);
    Check(YearV() == 2028 && widgets::RollerCount(p.day) == 29 && DayV() == 28, "a leap year lengthens it to 29 and leaves the day at 28 (" + N(widgets::RollerCount(p.day)) + ", " + N(DayV()) + ")");
    SetBy(p.day, 29);
    Check(DayV() == 29 && Rows(p.day) == "28,29,", "February 29 of 2028 can be chosen: the roller stops at 29");
    SaveFrame("t1_feb_2028");
    SetBy(p.year, 2027);
    Check(widgets::RollerCount(p.day) == 28 && DayV() == 28, "back to a common year the 29 comes in to 28 again");
    SetBy(p.month, 3);
    Check(widgets::RollerCount(p.day) == 31, "March has 31");
    SetBy(p.day, 31);
    SetBy(p.month, 4);
    Check(widgets::RollerCount(p.day) == 30 && DayV() == 30, "April has 30 and the 31 comes in to it");
    // Every month of a leap and a common year.
    bool ok = true;
    for (int year : {2027, 2028}) {
        SetBy(p.year, year);
        for (int month = 1; month <= 12; ++month) {
            SetBy(p.month, month);
            ok = ok && widgets::RollerCount(p.day) == rules::DaysInMonth(year, month);
        }
    }
    Check(ok, "each month of 2027 and 2028 gives its own Day roller length");
    Open(Leap());
    Check(ShownClock() == "09:15 PM 02/29/2028" && widgets::RollerCount(P().day) == 29, "a clock on February 29, 2028 opens with a Day roller of 29");
    SaveFrame("t9_leap");
}

// The zone: OK opens the select sheet titled with the field's name, the chosen zone is checked, a choice changes the field and one change is reported, Cancel changes nothing.
void TestZoneSheet()
{
    Open(Rest());
    const tp::Parts p = P();
    Ring(p.zone->field);
    SaveFrame("t1_zone_focus");
    Ok();
    Check(widgets::SelectSheetOpen(), "OK on the zone opens the select sheet");
    SaveFrame("t1_zone_sheet");
    Check(lv_group_get_obj_count(G()) == folloup::kTimeZoneCount + 1, "the sheet's stops are the fifteen zones and Cancel (" + N(static_cast<int>(lv_group_get_obj_count(G()))) + ")");
    Check(widgets::DropdownSelected(p.zone) == 3, "the zone's chosen option is Pacific Time, index 3");
    // Cancel: the last stop.
    lv_obj_t *cancel = lv_group_get_obj_by_index(G(), lv_group_get_obj_count(G()) - 1);
    Click(cancel);
    Check(!widgets::SelectSheetOpen() && TextOf(p.zone->value) == "Pacific Time" && lv_group_get_focused(G()) == p.zone->field, "Cancel closes the sheet with Pacific Time still chosen and the focus back on the field");
    // Choose a zone: the sheet's rows are the stops before Cancel, in the table's order.
    Ok();
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(!widgets::SelectSheetOpen() && TextOf(p.zone->value) == "Eastern Time" && widgets::DropdownSelected(p.zone) == 0, "choosing the first row sets the field to Eastern Time and closes the sheet");
    Check(ShownClock() == "10:42 AM 11/29/2026" && D().zone == 3, "the rollers and the model's zone are untouched until Save");
    Ok();
    Click(lv_group_get_obj_by_index(G(), 12));
    Check(TextOf(p.zone->value) == "Australia Eastern", "the thirteenth zone is Australia Eastern, without \"Time\"");
    const char *const *names = folloup::TimeZoneNames();
    const char *want[folloup::kTimeZoneCount] = {"Eastern Time", "Central Time", "Mountain Time", "Pacific Time", "Alaska Time", "Hawaii Time", "UTC", "UK Time", "Central Europe Time", "Eastern Europe Time",
                                                  "Japan Time", "China Time", "Australia Eastern", "Australia Central", "Australia Western"};
    bool same = true;
    for (int i = 0; i < folloup::kTimeZoneCount; ++i) same = same && std::string(names[i]) == want[i];
    Check(same, "the fifteen zones are the table's, in the earlier firmware's order");
}

// Every zone's name fits the field beside the chevron; the widest are the two Europes at 19 characters.
void TestExtremes()
{
    Open(Extremes());
    const tp::Parts p = P();
    Check(TextOf(p.zone->value) == "Eastern Europe Time" && ShownClock() == "12:59 PM 12/31/2079" && Rows(p.year) == "2078,2079,", "the extremes open on Eastern Europe Time, 12:59 PM, 12/31/2079");
    const int room = lv_obj_get_content_width(p.zone->value);
    int widest = 0;
    bool fits = true;
    for (int i = 0; i < folloup::kTimeZoneCount; ++i) {
        const int w = ui::TextWidth(ui::Type::kLabel, folloup::TimeZoneNames()[i]);
        widest = w > widest ? w : widest;
        fits = fits && w <= room;
    }
    Check(fits, "every zone's name fits the field's value room of " + N(room) + " px; the widest is " + N(widest));
    Check(TextOf(Child(p.bar, 0)) == "12:59 PM", "the bar's widest clock reads 12:59 PM");
    SaveFrame("t10_extremes");
    widgets::SetDropdownSelected(p.zone, 8);
    SaveFrame("t10_central_europe");
}

// Save with no Wi-Fi keeps the zone and the rollers' time and tells "Time saved"; the page's parts, for what follows.
tp::Parts SaveNoWifiKept()
{
    Open(WifiOff());
    tp::Parts p = P();
    Check(!D().connected && folloup::Status().wifi == widgets::WifiState::kOff, "Wi-Fi turned off in Settings is off here");
    SetBy(p.hour, 3);
    SetBy(p.minute, 30);
    Ring(p.meridiem.root);
    Ok();
    StepDown();
    Ok();
    Check(ShownClock() == "03:30 PM 11/29/2026", "the person set 3:30 PM (" + ShownClock() + ")");
    Ring(p.zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 0));  // Eastern Time
    const int ok0 = s_success, bad0 = s_error;
    Ring(p.save);
    SaveFrame("t2_save_focus");
    Ok();
    Check(D().save.phase == TimePhase::kSucceeded && D().zone == 0 && D().clock.hour == 3 && D().clock.minute == 30 && D().clock.pm && D().clock_set, "Save keeps the zone and the rollers' time in the model");
    Check(widgets::ToastShowing() && ToastWords() == "Time saved" && s_success == ok0 + 1 && s_error == bad0, "the toast reads Time saved, with the success sound (" + ToastWords() + ")");
    Check(TextOf(Child(p.bar, 0)) == "3:30 PM", "and the bar's clock is the time kept, 3:30 PM (" + TextOf(Child(p.bar, 0)) + ")");
    Check(!Disabled(p.save) && D().sync.phase == TimePhase::kIdle, "no sync was asked for");
    Check(D().save.told && ShownClock() == "03:30 PM 11/29/2026", "told once, and the rollers stand as they were");
    SaveFrame("t2_saved");
    AnyPress();
    Check(!widgets::ToastShowing(), "the next press takes the outcome away");
    return p;
}

// On the same page, `p`: a failed write tells so and keeps nothing, the next save writes, and a zone-only save writes no clock.
void SaveNoWifiRefused(const tp::Parts &p)
{
    // A failed write: the clock refuses it, told, and no time kept.
    world::clock_write_ok = false;
    SetBy(p.hour, 5);
    const int bad1 = s_error;
    Ring(p.save);
    Ok();
    Check(D().save.phase == TimePhase::kFailed && D().clock.hour == 3 && D().zone == 0, "a save the clock refuses keeps no time: the clock stays at 3:30, the zone Eastern");
    Check(widgets::ToastShowing() && ToastWords() == "Couldn\xE2\x80\x99t save the time. Try again." && s_error == bad1 + 1, "the toast reads Couldn\xE2\x80\x99t save the time. Try again., with the error sound (" + ToastWords() + ")");
    Check(ShownClock() == "05:30 PM 11/29/2026", "the rollers keep what the person chose");
    Check(TextOf(Child(p.bar, 0)) == "3:30 PM", "the bar's clock is the one kept");
    SaveFrame("t2_save_failed");
    AnyPress();
    // The next save succeeds: the clock takes writes again.
    world::clock_write_ok = true;
    Ring(p.save);
    Ok();
    Check(D().save.phase == TimePhase::kSucceeded && D().clock.hour == 5, "the failure left the rollers' time edited, so the next Save writes it");
    AnyPress();
    // A Save of the zone alone writes no clock (the person, 2026-12-21: "Write only if edited"). The Hour roller is
    // moved with no event, a time the person did not keep, so a clock written from the rollers would show.
    widgets::SetRollerValue(p.hour, 9);
    Ring(p.zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 7));  // UK Time
    Ring(p.save);
    Ok();
    Check(D().save.phase == TimePhase::kSucceeded && D().zone == 7 && D().clock.hour == 5 && D().clock.minute == 30,
          "a zone-only Save keeps the zone and leaves the clock at 5:30");
}

// Those two outcomes on a page at rest, Save tapped: kept, and refused by the clock after a roller was changed and
// changed back, an edit Save must write.
void SaveNoWifiTapped()
{
    Open(WifiOff());
    TapSave();
    Check(widgets::ToastShowing() && ToastWords() == "Time saved" && D().save.told, "Save tapped at rest tells Time saved");
    SaveFrame("t7_saved");
    Open(WifiOff());
    SetBy(P().hour, 11);
    SetBy(P().hour, 10);
    world::clock_write_ok = false;
    TapSave();
    Check(widgets::ToastShowing() && ToastWords() == "Couldn\xE2\x80\x99t save the time. Try again." && ShownClock() == "10:42 AM 11/29/2026", "a refused save tapped at 10:42 tells the failed save's toast");
    Check(widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() == 96, "the two-line error toast is 96 px");
    SaveFrame("t8_save_failed");
    world::clock_write_ok = true;
}

// Save with no Wi-Fi keeps the zone and the rollers' time and tells "Time saved"; a failed write tells so and keeps nothing.
void TestSaveNoWifi()
{
    const tp::Parts p = SaveNoWifiKept();
    SaveNoWifiRefused(p);
    SaveNoWifiTapped();
}

// Sync with Wi-Fi connected keeps the zone and asks the network: the wait stands with Sync and Save disabled and the wait their reason, then "Time synced", or the failure alone.
void SyncWifiSynced()
{
    Open(Rest());
    const tp::Parts p = P();
    Check(D().connected && folloup::Status().wifi == widgets::WifiState::kConnected, "a network joined is connected here");
    Ring(p.zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 7));  // UK Time
    const int ok0 = s_success, bad0 = s_error;
    const uint32_t saves = D().save.generation;
    Ring(p.sync);
    SaveFrame("t1_sync_focus");
    Ok();
    Check(D().sync.phase == TimePhase::kStarted && D().zone == 7 && world::zone == 7 && D().save.generation == saves, "Sync keeps the zone and starts the sync, with no save of the rollers' time");
    Check(widgets::ToastShowing() && widgets::ToastWaiting() && ToastWords() == "Syncing time\xE2\x80\xA6" && s_success == ok0 && s_error == bad0, "the wait toast reads Syncing time\xE2\x80\xA6, with no sound (" + ToastWords() + ")");
    Check(Disabled(p.sync) && Label(p.sync) == "Sync" && Disabled(p.save) && Label(p.save) == "Save", "Sync and Save are both disabled and still read Sync and Save");
    Check(widgets::DisabledReason(p.sync) == widgets::ToastNow().words && widgets::DisabledReason(p.save) == widgets::ToastNow().words, "their reason is the wait toast's words");
    Check(lv_group_get_focused(G()) == p.year.root && Ringed(p.year.root), "the ring waits on the Year roller before it");
    const Box toast = Coords(widgets::ToastNow().box);
    const Box sync_box = Coords(p.sync), save_box = Coords(p.save);
    Check(toast.x1 == 16 && toast.W() == 448 && toast.y2 == save_box.y2 && toast.y2 == sync_box.y2, "the toast's foot is the buttons' foot, y 688, `xl` over the footer's tiles (" + N(toast.y1) + ".." + N(toast.y2) + ")");
    Check(CoversWhole(toast, save_box) && CoversWhole(toast, sync_box) && toast.y1 == save_box.y1 && NoButtonShows(toast, save_box) && NoButtonShows(toast, sync_box),
          "a one-line toast is as tall as the buttons and covers both whole: no strip of either shows above it (" + N(toast.y1) + ")");
    SaveFrame("t1_syncing");
    // A second press while the sync runs does nothing, on either button.
    const uint32_t generation = D().sync.generation;
    Click(p.sync);
    Click(p.save);
    Check(D().sync.generation == generation && D().save.generation == saves, "a press on a disabled Sync or Save starts no second sync and saves nothing");
    // The network answers.
    NetworkAnswers(true, true);
    Check(ToastWords() == "Time synced" && !widgets::ToastWaiting() && s_success == ok0 + 1 && D().sync.told, "the toast reads Time synced, with the success sound, told once (" + ToastWords() + ")");
    Check(!Disabled(p.sync) && !Disabled(p.save) && widgets::DisabledReason(p.sync) == nullptr && widgets::DisabledReason(p.save) == nullptr, "Sync and Save are enabled again and have no reason");
    Check(lv_group_get_focused(G()) == p.sync && Ringed(p.sync) == false, "the ring goes back to Sync, where a toast covers it, so it shows at the next press");
    Check(ShownClock() == "03:07 PM 12/01/2026" && TextOf(Child(p.bar, 0)) == "3:07 PM", "the rollers and the bar follow the network's time: 3:07 PM 12/01/2026 (" + ShownClock() + ")");
    SaveFrame("t1_synced");
    AnyPress();
    Check(!widgets::ToastShowing(), "the next press takes the outcome away");
}

// The page at rest with Wi-Fi joined, Sync pressed: the wait with both buttons disabled, the same with the toast taken away, and the outcome — the frames the draft draws.
void SyncWifiFrames()
{
    Open(Rest());
    Ring(P().sync);
    Ok();
    SaveFrame("t13_syncing");
    widgets::ClearToast();
    Settle();
    SaveFrame("t13_syncing_faces");
    NetworkAnswers(true, true);
    SaveFrame("t13_synced");
}

// Save was the button the ring stood on when the sync started some other way (a touch on Sync leaves no ring); the ring on Save waits on Year the same, and goes back to Save.
void SyncWifiRingOnSave()
{
    Open(Rest());
    const tp::Parts p = P();
    Ring(p.save);
    // The sync starts under Save's ring: another screen's request asks the model directly.
    folloup::SyncTime(D().zone);
    tp::Apply(D(), folloup::Status());
    Settle();
    Check(Disabled(p.save) && Disabled(p.sync) && lv_group_get_focused(G()) == p.year.root && Ringed(p.year.root), "a ring on Save waits on Year while a sync runs");
    NetworkAnswers(true, true);
    Check(!Disabled(p.save) && lv_group_get_focused(G()) == p.save, "and goes back to Save when it ends");
}

// A touch on Sync leaves no ring: the focus waits on Year unringed, and Sync is enabled again with the focus on Year (nothing was ringed to go back to).
void SyncWifiTapped()
{
    Open(Rest());
    TapSync();
    Check(D().sync.phase == TimePhase::kStarted && Disabled(P().sync) && Disabled(P().save) && !Ringed(P().year.root), "Sync tapped starts the sync, with no ring showing anywhere");
    NetworkAnswers(true, true);
    Check(ToastWords() == "Time synced" && !Disabled(P().sync), "and ends in Time synced with Sync enabled again");
}

// The network does not answer: the failure alone, the zone kept.
void SyncWifiFailed()
{
    Open(Rest());
    const tp::Parts p = P();
    Ring(p.zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 8));  // Central Europe Time
    const uint32_t saves = D().save.generation;
    const int done0 = s_success;
    Ring(p.sync);
    Ok();
    const int bad1 = s_error;
    NetworkAnswers(false, true);
    Check(ToastWords() == "Couldn\xE2\x80\x99t sync the time. Try again." && s_error == bad1 + 1 && D().sync.phase == TimePhase::kFailed, "a sync that is not answered tells Couldn\xE2\x80\x99t sync the time. Try again., with the error sound (" + ToastWords() + ")");
    Check(D().zone == 8 && D().save.generation == saves && s_success == done0, "the zone is kept and the failure stands alone: no \"Time saved\"");
    Check(ShownClock() == "10:42 AM 11/29/2026" && !Disabled(P().save) && !Disabled(P().sync), "the rollers are as they were and Sync and Save are enabled");
    SaveFrame("t1_sync_failed");
}

// Sync with no network joined is disabled, in the kit's disabled face; Save is not, since it keeps the rollers' time with no network (the person, 2026-12-25: "sync with no wifi saves nothing, should
// be disabled button"). The page at rest with Wi-Fi turned off in Settings, and with Wi-Fi on and no network joined.
void OfflineRest()
{
    Open(WifiOff());
    const tp::Parts p = P();
    Check(!D().connected && folloup::Status().wifi == widgets::WifiState::kOff, "Wi-Fi turned off in Settings is off here");
    Check(Disabled(p.sync) && !Disabled(p.save), "with no network Sync is disabled and Save is enabled");
    Check(Label(p.sync) == "Sync" && Label(p.save) == "Save", "their words stay Sync and Save");
    Check(widgets::DisabledReason(p.sync) == nullptr && !widgets::ToastShowing(), "no line is linked as Sync's reason and no toast stands: the status bar's Wi-Fi mark is the cause the screen shows");
    Check(lv_group_get_focused(G()) == p.zone->field && !Ringed(p.zone->field) && !Ringed(p.sync), "the page opens on the zone with no ring");
    const Box sync = Coords(p.sync), save = Coords(p.save);
    Check(sync.x1 == 24 && sync.W() == 210 && sync.H() == 64 && sync.y1 == 624 && save.x1 == 246 && save.W() == 210 && save.y1 == 624, "Sync and Save keep their size and place: the disabled face moves nothing");
    SaveFrame("t14_nowifi_rest");
    // Wi-Fi on, no network joined: the same, with the bar's other glyph.
    FlipRadio(true);
    Check(!D().connected && folloup::Status().wifi == widgets::WifiState::kNotConnected && Disabled(P().sync) && !Disabled(P().save), "Wi-Fi on with no network joined is not connected: Sync stays disabled");
    SaveFrame("t14_nowifi_notjoined");
    FlipRadio(false);
}

// The ring by keys with no network: a disabled control is never a stop, so UP and DOWN step over Sync (DESIGN → Components → States → Disabled).
void OfflineWalk()
{
    Open(WifiOff());
    const tp::Parts p = P();
    Ring(p.year.root);
    SaveFrame("t14_nowifi_year_focus");
    Next();
    Check(lv_group_get_focused(G()) == p.save, "DOWN from Year steps over the disabled Sync and reaches Save");
    Ring(p.save);
    Check(Ringed(p.save) && !Ringed(p.sync), "the ring stands on Save");
    SaveFrame("t14_nowifi_save_focus");
    Prev();
    Check(lv_group_get_focused(G()) == p.year.root, "UP from Save steps over Sync and reaches Year");
    Ring(Tile(0));
    SaveFrame("t14_nowifi_tile_focus");
    Prev();
    Check(lv_group_get_focused(G()) == p.save, "UP from the first tile reaches Save");
    Next();
    Next();
    Check(lv_group_get_focused(G()) == Tile(1), "and DOWN from Save runs on through the tiles");
    Open(WifiOff());
    for (int i = 0; i < 7; ++i) Next();
    Check(lv_group_get_focused(G()) == P().save, "from the open on the zone, Save is the 7th DOWN on, one fewer than with a network");
    Check(Stops().size() == Walk().size(), "Sync stays in the group: only the walk skips it");
    // The whole walk round, never landing on Sync.
    Open(WifiOff());
    bool landed = false;
    for (size_t i = 0; i < Walk().size() * 2; ++i) {
        Next();
        landed = landed || lv_group_get_focused(G()) == P().sync;
    }
    Check(!landed, "a full round of DOWN never stops on Sync");
}

// A touch on the disabled Sync: the tick alone, no pressed look, no toast, nothing asked of the network.
void OfflineTouched()
{
    Open(WifiOff());
    const int ok0 = s_success, bad0 = s_error;
    const uint32_t syncs = D().sync.generation;
    const TimePhase phase = D().sync.phase;
    TapSync();
    Check(!widgets::ToastShowing() && s_success == ok0 && s_error == bad0, "a touch on the disabled Sync tells nothing and sounds no result (the tick is the press's own)");
    Check(D().sync.phase == phase && D().sync.generation == syncs && !lv_obj_has_state(P().sync, LV_STATE_PRESSED) && Disabled(P().sync), "it asks nothing of the network, leaves no pressed look and stays disabled");
    Check(!Ringed(P().sync) && !Ringed(P().save), "and it rings nothing");
}

// The network goes and comes back while Time is open: Sync follows in the frame that draws the bar's glyph.
void OfflineFollows()
{
    Open(Rest());
    tp::Parts p = P();
    Check(!Disabled(p.sync) && folloup::Status().wifi == widgets::WifiState::kConnected, "Time opens joined with Sync enabled");
    Leave();
    Check(!D().connected && folloup::Status().wifi == widgets::WifiState::kNotConnected, "the service tells the network left");
    Check(Disabled(p.sync) && !Disabled(p.save) && !widgets::ToastShowing(), "Sync goes disabled with it, Save stays enabled, nothing is told");
    SaveFrame("t14_dropped");
    Join();
    Check(!Disabled(p.sync) && !Disabled(p.save) && D().connected, "a join while Time is open enables Sync again");
    SaveFrame("t14_rejoined");
    // The ring on Sync when the network goes: it moves to Year, still showing, and is not given back when the network returns.
    Ring(p.sync);
    Leave();
    Check(Disabled(p.sync) && lv_group_get_focused(G()) == p.year.root && Ringed(p.year.root) && !Ringed(p.sync), "a ring on Sync moves to Year, showing, when the network goes");
    SaveFrame("t14_dropped_ringed");
    Join();
    Check(!Disabled(p.sync) && lv_group_get_focused(G()) == p.year.root && Ringed(p.year.root), "and stays on Year when the network returns: a button disabled for a cause gets no ring back");
    Next();
    Check(lv_group_get_focused(G()) == p.sync, "DOWN from Year reaches the enabled Sync again");
    // The ring on Save is not touched.
    Ring(p.save);
    Leave();
    Check(Disabled(p.sync) && lv_group_get_focused(G()) == p.save && Ringed(p.save), "a ring on Save stays on Save when the network goes");
    Join();
    // The radio turned off in Settings over Time, and back on with no network joined: Sync follows under the covering screen.
    FlipRadio(false);
    Check(Disabled(P().sync) && !Disabled(P().save) && folloup::Status().wifi == widgets::WifiState::kOff, "Wi-Fi turned off in Settings disables Sync under it");
    FlipRadio(true);
    Check(Disabled(P().sync), "Wi-Fi on with no network joined leaves it disabled");
    Join();
    Check(!Disabled(P().sync), "and the join enables it");
}

// The network goes while a sync runs: both buttons stay disabled for the sync; when it ends, Sync stays disabled for the missing network and Save is enabled, with no ring given back.
void OfflineMidSync()
{
    Open(Rest());
    const tp::Parts p = P();
    SyncByKey();
    Check(Disabled(p.sync) && Disabled(p.save) && D().sync.phase == TimePhase::kStarted, "the sync runs with both buttons disabled");
    Leave();
    Check(Disabled(p.sync) && Disabled(p.save), "the network going changes nothing while the sync runs");
    NetworkAnswers(false, true);
    Check(D().sync.phase == TimePhase::kFailed && ToastWords() == "Couldn\xE2\x80\x99t sync the time. Try again.", "the sync ends in its own failure");
    Check(Disabled(p.sync) && !Disabled(p.save), "Save is enabled again and Sync stays disabled: no network");
    Join();
    Check(!Disabled(p.sync), "the join enables Sync");
}

// With no network the model's guard stands, though the page never reaches it: Sync lands at once as offline and tells nothing here.
void OfflineGuard()
{
    Open(WifiOff());
    const int bad0 = s_error;
    Check(folloup::SyncTime(D().zone) && D().sync.phase == TimePhase::kOffline, "the model's guard lands an offline Sync at once");
    tp::Apply(D(), folloup::Status());
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad0 && Disabled(P().sync), "the page tells nothing of it: no toast, no error sound");
}

// Those three states, Time built afresh over them: the sync running, and its two outcomes landed while Home covered it.
void SyncWifiReopened()
{
    OpenAfterSync(SyncEnd::kRunning);
    Check(widgets::ToastWaiting() && ToastWords() == "Syncing time\xE2\x80\xA6" && Disabled(P().save) && Disabled(P().sync), "built while the sync runs, Time opens on the wait with Sync and Save disabled");
    SaveFrame("t4_syncing");
    OpenAfterSync(SyncEnd::kSucceeded);
    Check(ToastWords() == "Time synced" && ShownClock() == "03:07 PM 12/01/2026", "built after the sync landed, Time opens on Time synced, the rollers on the network's time");
    SaveFrame("t5_synced");
    OpenAfterSync(SyncEnd::kFailed);
    Check(ToastWords() == "Couldn\xE2\x80\x99t sync the time. Try again." && Coords(widgets::ToastNow().box).H() == 96, "built after the sync failed, Time opens on the failed sync's two-line toast");
    Check(Coords(widgets::ToastNow().box).y2 == Coords(P().save).y2 && CoversWhole(Coords(widgets::ToastNow().box), Coords(P().save)) && NoButtonShows(Coords(widgets::ToastNow().box), Coords(P().save)) &&
              CoversWhole(Coords(widgets::ToastNow().box), Coords(P().sync)) && NoButtonShows(Coords(widgets::ToastNow().box), Coords(P().sync)),
          "the two-line toast grows up from the buttons' foot and covers both whole");
    SaveFrame("t6_sync_failed");
}

void TestSyncWifi()
{
    SyncWifiSynced();
    SyncWifiFrames();
    SyncWifiRingOnSave();
    SyncWifiTapped();
    SyncWifiFailed();
    SyncWifiReopened();
}

void TestSyncOffline()
{
    OfflineRest();
    OfflineWalk();
    OfflineTouched();
    OfflineFollows();
    OfflineMidSync();
    OfflineGuard();
}

// Save with Wi-Fi connected keeps the zone and the rollers' time, as with none, and asks the network for nothing: "Time saved", no wait, no sync, and the clock the rollers' until Sync.
void TestSaveWithWifi()
{
    Open(Rest());
    const tp::Parts p = P();
    SetBy(p.hour, 3);
    SetBy(p.minute, 30);
    Ring(p.zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 7));  // UK Time
    const int ok0 = s_success;
    const uint32_t syncs = D().sync.generation;
    Ring(p.save);
    SaveFrame("t12_save_wifi_focus");
    Ok();
    Check(D().connected && D().save.phase == TimePhase::kSucceeded && D().zone == 7 && D().clock.hour == 3 && D().clock.minute == 30, "Save with Wi-Fi joined keeps the zone and the rollers' time in the model");
    Check(world::zone == 7 && world::now.tm_hour == 3 && world::now.tm_min == 30, "and in the services");
    Check(D().sync.generation == syncs && D().sync.phase == TimePhase::kIdle && !widgets::ToastWaiting(), "no sync was asked for, and no wait stands");
    Check(ToastWords() == "Time saved" && s_success == ok0 + 1 && !Disabled(p.save) && !Disabled(p.sync), "the toast reads Time saved, with the success sound; Sync and Save stay enabled");
    Check(TextOf(Child(p.bar, 0)) == "3:30 AM", "and the bar's clock is the time kept (" + TextOf(Child(p.bar, 0)) + ")");
    AnyPress();
    // A Save of the zone alone leaves the clock as it runs, on Wi-Fi too.
    widgets::SetRollerValue(p.hour, 9);  // moved with no event: a time the person did not keep
    Ring(p.zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 8));  // Central Europe Time
    Ring(p.save);
    Ok();
    Check(D().save.phase == TimePhase::kSucceeded && D().zone == 8 && D().clock.hour == 3, "a zone-only Save with Wi-Fi keeps the zone and leaves the clock at 3:30");
}

// A failed save keeps the rollers' edit pending for the next Save, with or without Wi-Fi. Sync then takes the edit off the rollers for the network's time; if that sync fails, the edit is given back
// and Save still keeps it, and if it succeeds the network's time stands in the rollers.
void TestSaveAfterFailThenSync()
{
    Open(Rest());
    tp::Parts p = P();
    SetBy(p.hour, 5);
    world::clock_write_ok = false;
    Ring(p.save);
    Ok();
    Check(D().save.phase == TimePhase::kFailed && D().clock.hour == 10 && D().sync.phase == TimePhase::kIdle, "the edited Save fails on Wi-Fi, with no sync, the clock at 10:42");
    AnyPress();
    world::clock_write_ok = true;
    SyncByKey();
    Check(D().sync.phase == TimePhase::kStarted && D().save.phase == TimePhase::kFailed, "Sync asks the network; the failed save's phase still stands");
    NetworkAnswers(false, true);
    AnyPress();
    Check(ShownClock() == "05:42 AM 11/29/2026", "the sync failed: the rollers keep the edit that nothing replaced (" + ShownClock() + ")");
    Ring(p.save);
    Ok();
    Check(D().save.phase == TimePhase::kSucceeded && D().clock.hour == 5, "and Save keeps it");
    AnyPress();
    // A Sync that succeeds replaces an edit that was never kept.
    SetBy(p.hour, 8);
    SyncByKey();
    NetworkAnswers(true, true);
    Check(ShownClock() == "03:07 PM 12/01/2026" && D().clock.hour == 3, "a Sync with the rollers edited and unsaved replaces them with the network's time (" + ShownClock() + ")");
    AnyPress();
    // The edit is spent: a Save of the zone alone then writes no clock.
    widgets::SetRollerValue(p.hour, 9);  // moved with no event
    Ring(p.save);
    Ok();
    Check(D().save.phase == TimePhase::kSucceeded && D().clock.hour == 3 && D().clock.minute == 7, "and a Save after it writes no clock: the edit was spent on the Sync");
}

// A failed Sync gives back only the rollers' edit. A zone picked alone was kept by Sync, so it is no longer pending,
// and a join's network time leaves the rollers. A roller edited while the sync ran
// stays edited when it fails, and Save writes it.
void TestFailedSyncRestore()
{
    Open(Rest());
    tp::Parts p = P();
    Ring(p.zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 1));  // Central Time, picked and not saved
    SyncByKey();
    Check(world::zone == 1 && D().sync.phase == TimePhase::kStarted, "Sync keeps the zone that was picked and starts");
    NetworkAnswers(false, true);
    AnyPress();
    Check(D().sync.phase == TimePhase::kFailed && D().zone == 1 && TextOf(p.zone->value) == "Central Time", "the sync failed, the zone stays kept");
    const std::string before = ShownClock();
    NetworkAnswers(true, false);  // a join's sync brings the network's time
    Check(ShownClock() == before && D().clock.hour == 3,
          "after a failed Sync of a zone-only pick a join's network time sets the clock and leaves the rollers (" +
              ShownClock() + ")");
    // A roller edited during the sync.
    Open(Rest());
    p = P();
    SyncByKey();
    SetBy(p.hour, 5);  // the rollers stay live while the sync runs
    Check(Disabled(p.sync) && ShownClock() == "05:42 AM 11/29/2026", "a roller is edited while the sync runs");
    NetworkAnswers(false, true);
    AnyPress();
    Check(D().sync.phase == TimePhase::kFailed && ShownClock() == "05:42 AM 11/29/2026", "the sync failed: the roller edited meanwhile stays edited (" + ShownClock() + ")");
    NetworkAnswers(true, false);
    Check(ShownClock() == "05:42 AM 11/29/2026", "and the network's time does not overwrite it");
    Ring(p.save);
    Ok();
    Check(D().save.phase == TimePhase::kSucceeded && D().clock.hour == 5 && D().clock.minute == 42, "Save writes it");
}

// The wait and the outcome are told once, only while Time is on top: an outcome that lands under a covering screen is told when Time is on top again, and a screen built after it tells nothing.
void TestUnderCover()
{
    Open(Rest());
    SyncByKey();  // the sync starts
    router::PushRoute("cover");
    Settle();
    Check(router::Depth() == 3, "another screen covers Time");
    const int ok0 = s_success;
    NetworkAnswers(true, true);
    Check(ToastWords() != "Time synced" && !D().sync.told && s_success == ok0, "a sync landing under the cover draws no toast, sounds nothing and stays untold (" + ToastWords() + ")");
    router::Pop();
    Settle();
    Check(ToastWords() == "Time synced" && D().sync.told && s_success == ok0 + 1, "back on top, Time tells it once, with the sound (" + ToastWords() + ")");
    Check(ShownClock() == "03:07 PM 12/01/2026", "and the rollers show the network's time");
    AnyPress();
    router::PushRoute("cover");
    Settle();
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing() && s_success == ok0 + 1, "a second return tells nothing");
    // A wait shows whenever the screen is built while it lasts.
    Open(Rest());
    SyncByKey();
    router::PopToRoot();
    Settle();
    router::PushRoute("settings.time");
    Settle();
    Check(widgets::ToastWaiting() && ToastWords() == "Syncing time\xE2\x80\xA6" && Disabled(P().save) && Disabled(P().sync) && widgets::DisabledReason(P().save) == widgets::ToastNow().words &&
              widgets::DisabledReason(P().sync) == widgets::ToastNow().words,
          "a screen built while the sync lasts tells the wait again, and Sync and Save are disabled with it as their reason");
    router::PopToRoot();
    Settle();
    NetworkAnswers(false, true);  // lands while Home covers Time
    widgets::ClearToast();
    router::PushRoute("settings.time");
    Settle();
    Check(ToastWords() == "Couldn\xE2\x80\x99t sync the time. Try again." && D().sync.told, "an outcome that landed while Home covered Time is told when it is built, once");
    router::PopToRoot();
    Settle();
    widgets::ClearToast();
    router::PushRoute("settings.time");
    Settle();
    Check(!widgets::ToastShowing(), "and a screen built after that tells nothing");
}

// A recording's outcome can replace the sync's wait; at the next press the wait comes back as the buttons' reason while the sync still runs, and not after it ends.
void TestWaitComesBack()
{
    Open(Rest());
    SyncByKey();
    const tp::Parts p = P();
    widgets::ShowToast(p.root, widgets::ToastKind::kError, "Couldn\xE2\x80\x99t save the recording. Check the SD card.", folloup::kFootButtonToastLowest);
    Check(!widgets::ToastWaiting() && Disabled(p.save) && Disabled(p.sync), "a recording's outcome replaces the wait");
    AnyPress();
    Check(widgets::ToastWaiting() && ToastWords() == "Syncing time\xE2\x80\xA6" && widgets::DisabledReason(p.save) == widgets::ToastNow().words && widgets::DisabledReason(p.sync) == widgets::ToastNow().words,
          "the next press takes it away and the wait comes back as the buttons' reason (" + ToastWords() + ")");
    NetworkAnswers(true, true);
    widgets::ShowToast(p.root, widgets::ToastKind::kError, "Couldn\xE2\x80\x99t save the recording. Check the SD card.", folloup::kFootButtonToastLowest);
    AnyPress();
    Check(!widgets::ToastShowing(), "once the sync has ended nothing comes back");
}

// The network's time arrives with no press: the bar follows it, the rollers stand where the page opened, and nothing is
// told (the person, 2026-12-27: "should only sync once on page enter or when users clicks on sync"). A Sync pressed
// then brings the rollers onto it.
void FollowShown()
{
    Open(Rest());
    tp::Parts p = P();
    const int ok0 = s_success;
    const uint32_t generation = D().sync.generation;
    NetworkAnswers(true, false);  // a join's sync, which no Sync asked for
    Check(D().sync.generation == generation && D().clock.hour == 3,
          "the network's time arrives, with no sync of Sync's landing");
    Check(ShownClock() == "10:42 AM 11/29/2026" && TextOf(Child(p.bar, 0)) == "3:07 PM",
          "the bar follows it and the rollers stay where the page opened (" + ShownClock() + ")");
    Check(widgets::RollerCount(p.day) == 30, "the Day roller stays a November's 30");
    Check(!widgets::ToastShowing() && s_success == ok0, "a time that arrives with no press shows no toast");
    SyncByKey();
    NetworkAnswers(true, true);
    Check(ShownClock() == "03:07 PM 12/01/2026",
          "a Sync pressed brings the rollers onto the network's time (" + ShownClock() + ")");
    Check(Rows(p.day) == ",01,02", "the Day roller follows too: 01 with a blank row above it (" + Rows(p.day) + ")");
    Check(widgets::RollerCount(p.day) == 31, "December's Day roller holds 31");
}

// The page's clock, by hand: 2:32 PM on 12/20/2026, every roller apart from the rest clock.
constexpr const char *kPageShown = "02:32 PM 12/20/2026";
void PageSetsClock()
{
    world::now = world::At(2026, 12, 20, 14, 32);
    world::PageSetsTime(false);
    Settle();
}
void PageSetsZone(int zone)
{
    world::zone = zone;  // the wall clock kept
    world::PageSetsTime(true);
    Settle();
}
// The clock as the services hold it, the rollers' way: what Save wrote, or the page's when Save wrote no time.
std::string HeldClock()
{
    char buf[40];
    const std::tm &t = world::now;
    std::snprintf(buf, sizeof buf, "%02d:%02d %s %02d/%02d/%04d", t.tm_hour % 12 == 0 ? 12 : t.tm_hour % 12, t.tm_min,
                  t.tm_hour >= 12 ? "PM" : "AM", t.tm_mon + 1, t.tm_mday, t.tm_year + 1900);
    return buf;
}

// The setup page sets the clock, then the zone, with Time open and nothing edited: the bar, the six rollers and the
// zone's field follow it in place, with no ring moved and no toast, and each write sounds success; Save then writes
// nothing the screen does not show (the person, 2026-12-27: "Follow, keep my edits"; FOLLOUP_UI_PORT §17).
void FollowPage()
{
    Open(Rest());
    tp::Parts p = P();
    const int ok0 = s_success, bad0 = s_error;
    const uint32_t saves = D().save.generation, syncs = D().sync.generation;
    lv_obj_t *const focused = lv_group_get_focused(G());
    PageSetsClock();
    Check(ShownClock() == kPageShown && TextOf(Child(p.bar, 0)) == "2:32 PM",
          "the page's clock: the bar and all six rollers follow it (" + ShownClock() + ")");
    Check(widgets::RollerCount(p.day) == 31 && widgets::DropdownSelected(p.zone) == kPacific,
          "the Day roller takes December's 31, and the zone's field stays: the zone did not move");
    PageSetsZone(kEasternEurope);
    Check(widgets::DropdownSelected(p.zone) == kEasternEurope && ShownClock() == kPageShown,
          "the page's zone: the zone's field follows it");
    Check(!widgets::ToastShowing() && s_success == ok0 + 2 && s_error == bad0 && D().save.generation == saves &&
              D().sync.generation == syncs,
          "no toast, one success sound each, and no Save's or Sync's outcome lands");
    Check(lv_group_get_focused(G()) == focused && !lv_obj_has_state(focused, LV_STATE_FOCUS_KEY),
          "no ring moves: the focus stays on the zone, unringed");

    // Save and Sync with no zone picked on Time write none: the page's zone is never written back (the person,
    // 2026-12-27: "Write only a picked zone").
    SaveByKey();
    Check(D().save.phase == TimePhase::kSucceeded && world::zone == kEasternEurope && HeldClock() == kPageShown,
          "Save with nothing edited: done, the page's zone stands and no time is written");
    SyncByKey();
    Check(D().sync.phase == TimePhase::kStarted && world::zone == kEasternEurope,
          "Sync with no zone picked: started, and the page's zone stands");
    NetworkAnswers(true, true);
    Check(widgets::DropdownSelected(p.zone) == kEasternEurope, "Sync's answer moves the zone's field to the page's zone");
}

// The zone on the sheet, by OK.
void PickZone(int row)
{
    Ring(P().zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), row));
}

// A pick lives until Save or Sync takes it: a later zone from the page stands, a re-tapped checked row is a pick, and a
// failed save keeps the pick for the retry (the person, 2026-12-27: "Write only a picked zone").
void FollowPagePicked()
{
    Open(Rest());
    const tp::Parts p = P();
    PickZone(kJapan);
    SaveByKey();
    Check(world::zone == kJapan, "a picked zone is saved");
    world::zone = kEasternEurope;
    world::PageSetsTime(true);
    Settle();
    SaveByKey();
    Check(world::zone == kEasternEurope && widgets::DropdownSelected(p.zone) == kEasternEurope,
          "Save took the pick: the field follows the page's later zone, and Save leaves it standing");
    PickZone(kEasternEurope);  // the checked row, tapped
    PageSetsZone(kJapan);
    Check(widgets::DropdownSelected(p.zone) == kEasternEurope, "the checked row tapped is a pick: the field keeps it");
    SaveByKey();
    Check(world::zone == kEasternEurope, "and Save writes it over the page's later zone");
    PickZone(kJapan);
    SaveByKey();
    Check(world::zone == kJapan, "another row picked: Save writes it");

    world::zone = kEasternEurope;
    world::PageSetsTime(true);
    Settle();
    PickZone(kJapan);
    SetBy(p.minute, 30);
    world::clock_write_ok = false;
    SaveByKey();
    world::clock_write_ok = true;
    Check(D().save.phase == TimePhase::kFailed, "the clock refused: the save fails");
    world::zone = kEasternEurope;
    world::PageSetsTime(true);
    Settle();
    SaveByKey();
    Check(D().save.phase == TimePhase::kSucceeded && world::zone == kJapan, "the failed save kept the pick: the retry writes it");

    PickZone(kPacific);
    SyncByKey();
    NetworkAnswers(true, true);
    world::zone = kEasternEurope;
    world::PageSetsTime(true);
    Settle();
    SaveByKey();
    Check(world::zone == kEasternEurope, "Sync took the pick: the page's later zone stands through the next Save");
}

// The brief's four rows: each part keeps its own edit. Whatever is unsaved on Time, Save writes nothing the screen
// does not show (the person, 2026-12-27: "Each on its own").
void FollowPageEdits()
{
    // Rollers edited: the field follows the page's zone and Save writes the rollers' time in it; the page's clock
    // leaves the rollers, and Save puts the person's time over it.
    Open(Rest());
    tp::Parts p = P();
    SetBy(p.minute, 30);
    PageSetsZone(kJapan);
    Check(widgets::DropdownSelected(p.zone) == kJapan && ShownClock() == "10:30 AM 11/29/2026",
          "rollers edited, the page's zone: the field follows, the rollers keep the edit");
    PageSetsClock();
    Check(ShownClock() == "10:30 AM 11/29/2026", "rollers edited, the page's clock: the rollers keep the edit");
    SaveByKey();
    Check(world::zone == kJapan && HeldClock() == "10:30 AM 11/29/2026",
          "Save writes the rollers' time, read in the page's zone, and no zone");

    // A zone picked: the field keeps it against the page's zone, the rollers follow the page's clock, and Save writes
    // the person's zone and no time.
    Open(Rest());
    p = P();
    PickZone(kJapan);
    PageSetsZone(kEasternEurope);
    Check(widgets::DropdownSelected(p.zone) == kJapan, "a zone picked, the page's zone: the field keeps the pick");
    PageSetsClock();
    Check(ShownClock() == kPageShown, "a zone picked, the page's clock: the rollers follow it, the pick holds them not");
    SaveByKey();
    Check(world::zone == kJapan && HeldClock() == kPageShown, "Save writes the person's zone, and no time");

    // Both: both keep, and Save writes both.
    Open(Rest());
    p = P();
    PickZone(kJapan);
    SetBy(p.minute, 30);
    PageSetsZone(kEasternEurope);
    PageSetsClock();
    Check(widgets::DropdownSelected(p.zone) == kJapan && ShownClock() == "10:30 AM 11/29/2026",
          "both edited: the field and the rollers keep");
    SaveByKey();
    Check(world::zone == kJapan && HeldClock() == "10:30 AM 11/29/2026", "Save writes both over the page's");

    // A Save that landed ends the edit: the next page write moves both again.
    PageSetsZone(kEasternEurope);
    PageSetsClock();
    Check(widgets::DropdownSelected(p.zone) == kEasternEurope && ShownClock() == kPageShown,
          "after a Save the field and the rollers follow the page again");
}

// An open roller is left alone: kept with a change, it is an edit; closed with none, it shows the page's time. The
// zone's open sheet is left alone, and cancelled the field shows the page's zone.
void FollowPageOpen()
{
    Open(Rest());
    tp::Parts p = P();
    Ring(p.hour.root);
    Ok();
    StepDown();  // 11, not kept yet
    PageSetsClock();
    Check(widgets::RollerOpen(p.hour) && HourV() == 11 && lv_group_get_focused(G()) == p.hour.root,
          "an open Hour roller keeps what the person is on, 11, and its ring");
    Check(MinuteV() == 32 && PmV() && MonthV() == 12 && DayV() == 20, "the other five follow the page (" + ShownClock() + ")");
    Ok();  // keeps 11: an edit
    Check(ShownClock() == "11:32 PM 12/20/2026", "kept, 11 is the person's edit (" + ShownClock() + ")");
    world::now = world::At(2026, 12, 21, 9, 5);
    world::PageSetsTime(false);
    Settle();
    Check(ShownClock() == "11:32 PM 12/20/2026", "and the rollers hold it against the page's next clock");

    Open(Rest());
    p = P();
    Ring(p.hour.root);
    Ok();
    PageSetsClock();
    Check(widgets::RollerOpen(p.hour) && HourV() == 10 && MinuteV() == 32, "open with no change: it stays on 10");
    Ok();
    Check(!widgets::RollerOpen(p.hour) && ShownClock() == kPageShown, "closed with no change, it shows the page's 2 PM");

    // A zone picked holds the field alone: an open roller closed unchanged still shows the page's time.
    Open(Rest());
    p = P();
    PickZone(kJapan);
    Ring(p.hour.root);
    Ok();
    PageSetsClock();
    Ok();
    Check(ShownClock() == kPageShown && widgets::DropdownSelected(p.zone) == kJapan,
          "a zone picked: the roller closed unchanged shows the page's time, the field keeps the pick");

    // The zone's sheet open: left as it is; the field under it follows, so Cancel shows the page's zone.
    Open(Rest());
    p = P();
    Ring(p.zone->field);
    Ok();
    PageSetsZone(kEasternEurope);
    Check(widgets::SelectSheetOpen() && widgets::DropdownSelected(p.zone) == kEasternEurope,
          "the sheet stays open, and the field under it follows the page");
    Click(lv_group_get_obj_by_index(G(), lv_group_get_obj_count(G()) - 1));
    Check(!widgets::SelectSheetOpen() && TextOf(p.zone->value) == "Eastern Europe Time",
          "cancelled, the field shows the page's zone");
    SaveByKey();
    Check(world::zone == kEasternEurope, "and Save writes no zone");
    Ring(p.zone->field);
    Ok();
    PageSetsZone(kJapan);
    Click(lv_group_get_obj_by_index(G(), kEasternEurope));  // a row kept on the open sheet
    Check(widgets::DropdownSelected(p.zone) == kEasternEurope, "a row kept on the sheet is a pick");
    SaveByKey();
    Check(world::zone == kEasternEurope, "and Save writes it over the page's");
}

// While a Sync pressed on Time runs, the rollers it took an edit from hold the person's time against the page's, so a
// failed Sync gives it back; with no edit, the rollers follow the page during the Sync too.
void FollowPageSync()
{
    Open(Rest());
    tp::Parts p = P();
    SetBy(p.minute, 30);
    SyncByKey();
    Check(D().sync.phase == TimePhase::kStarted, "Sync runs, the rollers' edit taken");
    PageSetsClock();
    Check(ShownClock() == "10:30 AM 11/29/2026", "the page's clock during the Sync leaves the person's time");
    NetworkAnswers(false, true);
    Check(ShownClock() == "10:30 AM 11/29/2026", "the Sync fails: the person's time is still there");
    SaveByKey();
    Check(HeldClock() == "10:30 AM 11/29/2026", "and Save writes it");

    Open(Rest());
    SyncByKey();
    PageSetsClock();
    Check(ShownClock() == kPageShown, "with no edit, the page's clock during a Sync moves the rollers");
    NetworkAnswers(true, true);
    Check(ShownClock() == "03:07 PM 12/01/2026", "and the Sync's answer then brings the network's time");

    // The checked row tapped again while the Sync runs is a pick, though it chose no new zone: the page's zone leaves
    // the field, and so does the Sync's landing, so Save writes the zone the field shows.
    Open(Rest());
    p = P();
    SyncByKey();
    PickZone(kPacific);  // the checked row
    PageSetsZone(kJapan);
    NetworkAnswers(true, true);
    Check(widgets::DropdownSelected(p.zone) == kPacific, "the Sync's landing keeps the field on the zone picked");
    SaveByKey();
    Check(world::zone == kPacific, "and Save writes it over the page's");
}

// The Hour roller open for editing when a Sync's answer lands is never overwritten, and what waited for it shows when
// it closes unchanged. The rollers stay live while the sync runs, so Sync is pressed first and the roller opened after.
void FollowOpenHour()
{
    Open(Rest());
    tp::Parts p = P();
    SyncByKey();
    Ring(p.hour.root);
    Ok();
    StepDown();  // 11, not kept yet
    NetworkAnswers(true, true);
    Check(widgets::RollerOpen(p.hour) && HourV() == 11, "an open Hour roller keeps what the person is on, 11");
    Check(MinuteV() == 7 && PmV() && MonthV() == 12 && DayV() == 1, "and every other roller follows the network (" + ShownClock() + ")");
    Ok();  // keeps 11: a change, so the page is edited
    Check(HourV() == 11 && ShownClock() == "11:07 PM 12/01/2026", "keeping 11 leaves the rest on the network's time (" + ShownClock() + ")");
    // An unchanged roller that was open: the network's time shows when it closes.
    Open(Rest());
    p = P();
    SyncByKey();
    Ring(p.hour.root);
    Ok();
    NetworkAnswers(true, true);
    Check(HourV() == 10 && MinuteV() == 7, "the Hour roller is open and stays on 10 while the others follow");
    Ok();
    Check(!widgets::RollerOpen(p.hour) && HourV() == 3 && ShownClock() == "03:07 PM 12/01/2026", "closed with no change, it shows the network's time too (" + ShownClock() + ")");
}

// Each other roller, open when a Sync's answer arrives, keeps its own value and the rest follow; closed with no change
// it shows the network's time too.
void FollowOpenOthers()
{
    tp::Parts p;
    const struct {
        const char *name;
        widgets::Roller tp::Parts::*roller;
        const char *own;       // the shown clock while it is open and the rest follow
        const char *closed;    // after OK with no step
    } open_cases[] = {{"Minute", &tp::Parts::minute, "03:42 PM 12/01/2026", "03:07 PM 12/01/2026"},
                      {"AM/PM", &tp::Parts::meridiem, "03:07 AM 12/01/2026", "03:07 PM 12/01/2026"},
                      {"Day", &tp::Parts::day, "03:07 PM 12/29/2026", "03:07 PM 12/01/2026"},
                      {"Year", &tp::Parts::year, "03:07 PM 12/01/2079", "03:07 PM 12/01/2026"}};  // the Year case opens on the extremes' 2079, so the network's 2026 differs
    for (const auto &c : open_cases) {
        Open(std::string(c.name) == "Year" ? Extremes() : Rest());
        p = P();
        SyncByKey();
        Ring((p.*c.roller).root);
        Ok();
        NetworkAnswers(true, true);
        Check(widgets::RollerOpen(p.*c.roller) && ShownClock() == c.own, std::string("an open ") + c.name + " roller keeps its value and the rest follow (" + ShownClock() + ")");
        Ok();
        Check(!widgets::RollerOpen(p.*c.roller) && ShownClock() == c.closed, std::string("closed with no change, ") + c.name + " shows the network's time (" + ShownClock() + ")");
    }
}

// Month open when a Sync's answer arrives: the Day roller's length follows the month that is shown.
void FollowOpenMonth()
{
    // Month open on November's value: the Day roller keeps November's 30 while it is open, and holds December's 31 once it closes unchanged.
    Open(Rest());
    tp::Parts p = P();
    SyncByKey();
    Ring(p.month.root);
    Ok();
    NetworkAnswers(true, true);
    Check(widgets::RollerOpen(p.month) && MonthV() == 11 && widgets::RollerCount(p.day) == 30 && DayV() == 1, "an open Month roller keeps 11 and the Day roller stays a November's 30 (" + ShownClock() + ", " + N(widgets::RollerCount(p.day)) + ")");
    Ok();
    Check(MonthV() == 12 && widgets::RollerCount(p.day) == 31 && ShownClock() == "03:07 PM 12/01/2026", "closed with no change, the pending month shows and the Day roller holds December's 31 (" + ShownClock() + ", " + N(widgets::RollerCount(p.day)) + ")");
    // Month open and stepped to February: the person's choice stands, the rest follow, and the Day roller is February's 28 once it is kept.
    Open(Rest());
    p = P();
    SyncByKey();
    Ring(p.month.root);
    Ok();
    for (int i = 0; i < 9; ++i) StepUp();  // 11 up to 02
    NetworkAnswers(true, true);
    Check(widgets::RollerOpen(p.month) && MonthV() == 2 && DayV() == 1, "an open Month roller stepped to 02 keeps it while the rest follow (" + ShownClock() + ")");
    Ok();
    Check(MonthV() == 2 && DayV() == 1 && widgets::RollerCount(p.day) == 28, "kept, February's Day roller holds 28 and the day stays 01 (" + ShownClock() + ", " + N(widgets::RollerCount(p.day)) + ")");
}

// An edited, unsaved page is not overwritten and a chosen zone counts as an edit. A Sync pressed lets the rollers follow again; Save keeps the edit,
// and after it they still wait for a Sync pressed, never a join's.
void FollowEdited()
{
    Open(Rest());
    tp::Parts p = P();
    SetBy(p.minute, 50);
    NetworkAnswers(true, false);
    Check(ShownClock() == "10:50 AM 11/29/2026", "a roller the person changed and did not save is not overwritten, nor are the others (" + ShownClock() + ")");
    // A chosen zone marks the page edited as the earlier firmware's does.
    Open(Rest());
    p = P();
    Ring(p.zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 1));
    NetworkAnswers(true, false);
    Check(ShownClock() == "10:42 AM 11/29/2026" && TextOf(p.zone->value) == "Central Time", "a zone chosen and not saved keeps the rollers where they are, as the earlier firmware's page does");
    // Sync keeps the chosen zone and asks the network: the rollers follow again, and the answer is the network's time.
    Ring(p.sync);
    Ok();
    Check(world::zone == 1 && D().zone == 1, "Sync keeps the zone that was chosen and not saved");
    NetworkAnswers(true, true);
    Check(ShownClock() == "03:07 PM 12/01/2026" && TextOf(p.zone->value) == "Central Time", "after Sync the rollers follow the network again, the zone kept (" + ShownClock() + ")");
    // Save keeps the edit as well: a join's sync then leaves the rollers, and a Sync pressed brings the network's time.
    Open(Rest());
    p = P();
    Ring(p.zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 1));
    Ring(p.save);
    Ok();
    AnyPress();
    NetworkAnswers(true, false);
    Check(ShownClock() == "10:42 AM 11/29/2026",
          "after Save a join's network time leaves the rollers (" + ShownClock() + ")");
    SyncByKey();
    NetworkAnswers(true, true);
    Check(ShownClock() == "03:07 PM 12/01/2026", "and a Sync pressed brings them onto it (" + ShownClock() + ")");
    // A join's sync that fails moves nothing and tells nothing.
    Open(Rest());
    const int told = s_error;
    NetworkAnswers(false, false);
    Check(ShownClock() == "10:42 AM 11/29/2026" && !widgets::ToastShowing() && s_error == told, "a join's sync that fails leaves the rollers and tells nothing");
    // The clock is shown by a screen that is up.
    Open(Rest());
    tp::Apply(D(), folloup::Status());
    Check(ShownClock() == "10:42 AM 11/29/2026", "a screen applied again with no change leaves the rollers");
}

// The rollers follow the network's time only when the person's Sync brings it, never a join's; an open roller and an
// edited, unsaved page are left alone, and the network's time that waited for an open roller shows when it closes.
// The setup page's writes are followed live: the zone field unless a zone was picked, the rollers unless they hold an
// edit, each part on its own.
void TestFollowNetwork()
{
    FollowShown();
    FollowPage();
    FollowPagePicked();
    FollowPageEdits();
    FollowPageOpen();
    FollowPageSync();
    FollowOpenHour();
    FollowOpenOthers();
    FollowOpenMonth();
    FollowEdited();
}

// The clock never set: --:-- with the accessible name "Time not set"; the rollers start on 12:00 AM, 01/01/2020; Save keeps what the person set.
void TestNeverSet()
{
    Open(NeverSet());
    const tp::Parts p = P();
    Check(TextOf(Child(p.bar, 0)) == "--:--" && std::string(widgets::StatusBarClockName(p.bar)) == "Time not set", "the bar reads --:-- and its name is Time not set");
    Check(ShownClock() == "12:00 AM 01/01/2020" && !D().clock_set, "the rollers start on 12:00 AM, 01/01/2020");
    Check(Rows(p.hour) == "11,12,01" && Rows(p.minute) == "59,00,01" && Rows(p.meridiem) == ",AM,PM" && Rows(p.month) == "12,01,02" && Rows(p.day) == ",01,02" && Rows(p.year) == ",2020,2021",
          "the neighbours stand round it: 11 12 01, 59 00 01, blank AM PM, 12 01 02, blank 01 02, blank 2020 2021");
    SaveFrame("t3_never_set");
    Ring(p.month.root);
    SaveFrame("t3_month_focus");
    Ring(p.save);
    Ok();
    Check(D().clock_set && TextOf(Child(p.bar, 0)) == "12:00 AM" && std::string(widgets::StatusBarClockName(p.bar)) == "12:00 AM", "Save keeps 12:00 AM, and the bar says so, with its own words for a name");
    // A clock that is set has no such name.
    Open(Rest());
    Check(std::string(widgets::StatusBarClockName(P().bar)) == "10:42 AM", "a clock that is set is its own name");
}

// The accessible names, kept for a tool and never drawn.
void TestAccessibleNames()
{
    Open(Rest());
    const tp::Parts p = P();
    char buf[64];
    const struct {
        lv_obj_t *control;
        const char *name;
    } names[] = {{p.zone->field, "Time zone, Pacific Time"}, {p.hour.root, "Hour, 10"}, {p.minute.root, "Minute, 42"}, {p.meridiem.root, "AM or PM, AM"},
                 {p.month.root, "Month, November"},         {p.day.root, "Day, 29"},   {p.year.root, "Year, 2026"},   {p.sync, "Sync time"}, {p.save, "Save time"}};
    for (const auto &n : names) {
        Check(std::string(tp::AccessibleName(n.control, buf, sizeof buf)) == n.name, std::string("the accessible name is \"") + n.name + "\" (" + tp::AccessibleName(n.control, buf, sizeof buf) + ")");
    }
    Check(std::string(tp::AccessibleName(p.title, buf, sizeof buf)).empty(), "an object that is no control has none");
    Open(NeverSet());
    Check(std::string(tp::AccessibleName(P().hour.root, buf, sizeof buf)) == "Hour, 12" && std::string(tp::AccessibleName(P().day.root, buf, sizeof buf)) == "Day, 1", "the names speak the value without its zero: Hour, 12 and Day, 1");
}

// A tap opens a closed roller; no word of instruction is drawn anywhere on the page.
void TestTouchAndWords()
{
    Open(Rest());
    const tp::Parts p = P();
    const Box hour = Coords(p.hour.root);
    Tap((hour.x1 + hour.x2) / 2, (hour.y1 + hour.y2) / 2);
    Check(widgets::RollerOpen(p.hour), "a tap on a closed roller opens it");
    Ok();
    Check(!widgets::RollerOpen(p.hour), "and OK keeps it");
    // The words on the page: the title, the names, the rollers' values, the zone and Save; no key legend.
    bool legend = false;
    std::vector<lv_obj_t *> todo = {p.root};
    while (!todo.empty()) {
        lv_obj_t *o = todo.back();
        todo.pop_back();
        if (lv_obj_check_type(o, &lv_label_class)) {
            const std::string words = lv_label_get_text(o);
            legend = legend || words.find("UP") != std::string::npos || words.find("DOWN") != std::string::npos || words.find("OK") != std::string::npos || words.find("Cancel") != std::string::npos;
        }
        for (uint32_t i = 0; i < lv_obj_get_child_count(o); ++i) todo.push_back(Child(o, i));
    }
    Check(!legend, "no key legend, instruction or Cancel stands anywhere on the page, a roller open or not");
    Ring(p.hour.root);
    Ok();
    Check(lv_obj_get_child_count(p.footer) == 6, "the footer holds the mic and five tiles while a roller is open");
    Ok();
}

// The footer's tile: from Home the Time tile opens Time and replaces what is above Home; on Time it only ticks; another tile replaces it; a stand-in route is no tile's.
void TestFooterTile()
{
    router::PopToRoot();
    Settle();
    SetWorld(Rest());
    lv_obj_send_event(widgets::NavFooterTile(folloup::home::Footer(), 2), LV_EVENT_CLICKED, nullptr);
    Settle();
    Check(router::Depth() == 2 && P().root != nullptr, "the Time tile on Home opens Time over it");
    lv_obj_t *root = P().root;
    Click(Tile(2));
    Check(router::Depth() == 2 && P().root == root, "the Time tile on Time only ticks: nothing is rebuilt");
    Click(Tile(0));
    Check(router::Depth() == 2 && P().root == nullptr && folloup::settings::Root() != nullptr, "the Settings tile replaces Time with Settings");
    router::PopToRoot();
    Settle();
    Check(router::FindRoute("cover") != nullptr, "a stand-in route, `cover`, is registered, and no tile opens it");
    lv_obj_send_event(widgets::NavFooterTile(folloup::home::Footer(), 2), LV_EVENT_CLICKED, nullptr);
    Settle();
    Check(P().root != nullptr, "Time opens by its own route, never the stand-in's");
    router::PopToRoot();
    Settle();
}

// The world at rest, and a Sync with Wi-Fi: the zone kept and a sync started, whose outcome lands.
void ModelSyncWithWifi()
{
    Open(Rest());
    const folloup::TimeData &d = folloup::Time();
    Check(d.zone == 3 && d.clock_set && d.clock.hour == 10 && d.clock.minute == 42 && !d.clock.pm && d.clock.year == 2026 && d.clock.month == 11 && d.clock.day == 29 && d.connected,
          "the world at rest reads 10:42 AM, 11/29/2026, Pacific Time, Wi-Fi joined");
    const uint32_t idle = folloup::Time().sync.generation;
    NetworkAnswers(false, true);
    Check(folloup::Time().sync.generation == idle && folloup::Time().sync.phase != TimePhase::kStarted, "no sync of Sync's lands with none running");
    // Sync with Wi-Fi: Eastern Europe Time chosen, then Sync.
    Ring(P().zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), kEasternEurope));
    SyncByKey();
    Check(folloup::Time().sync.phase == TimePhase::kStarted && world::zone == 9 && folloup::Time().zone == 9 && folloup::Time().clock.hour == 10, "Sync with Wi-Fi keeps the zone in the service and starts a sync, leaving the clock");
    const uint32_t started = folloup::Time().sync.generation;
    Click(P().sync);
    Check(folloup::Time().sync.generation == started && world::zone == 9, "a second Sync while a sync runs does nothing");
    NetworkAnswers(true, true);
    Check(folloup::Time().sync.phase == TimePhase::kSucceeded && folloup::Time().sync.generation == started + 1 && folloup::Time().clock.hour == 3, "the sync's outcome lands: the generation up, the clock the network's");
    Check(folloup::Time().sync.told, "told by Time on top");
    AnyPress();
}

// Save with no Wi-Fi: the zone alone, then the zone and a roller.
void ModelSaveNoWifi()
{
    Open(WifiOff());
    Check(!folloup::Time().connected && folloup::Status().wifi == widgets::WifiState::kOff, "Wi-Fi turned off in Settings is off in the model");
    Ring(P().zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 4));  // Alaska Time
    SaveByKey();
    Check(folloup::Time().save.phase == TimePhase::kSucceeded && folloup::Time().clock.year == 2026 && folloup::Time().clock.hour == 10 && world::zone == 4,
          "a Save of the zone alone keeps the zone and leaves the clock (the person, 2026-12-21: \"Write only if edited\")");
    AnyPress();
    const uint32_t syncs = folloup::Time().sync.generation;
    SetBy(P().year, 2027);
    Ring(P().zone->field);
    Ok();
    Click(lv_group_get_obj_by_index(G(), 2));  // Mountain Time
    SaveByKey();
    Check(folloup::Time().save.phase == TimePhase::kSucceeded && world::now.tm_year + 1900 == 2027 && folloup::Time().clock.year == 2027 && world::zone == 2 && folloup::Time().sync.generation == syncs,
          "Save with no Wi-Fi keeps the zone and the rollers' time in the services at once, and asks no sync");
    Check(folloup::Time().save.told, "told");
    AnyPress();
}

// The clock never set, the extremes, a leap day, and the connection Settings' toggle and the Wi-Fi service keep.
void ModelWorlds()
{
    SetWorld(NeverSet());
    Check(!folloup::Time().clock_set && folloup::Time().clock.hour == 12 && folloup::Time().clock.year == 2020 && std::string(folloup::Status().clock == nullptr ? "(none)" : folloup::Status().clock) == "(none)",
          "a clock never set: the rollers start on 12:00 AM, 01/01/2020, and the bar has none");
    SetWorld(Extremes());
    Check(folloup::Time().zone == 9 && folloup::Time().clock.year == 2079 && folloup::Time().connected, "the extremes: Eastern Europe Time, 2079, joined");
    SetWorld(Leap());
    Check(folloup::Time().clock.month == 2 && folloup::Time().clock.day == 29 && folloup::Time().clock.year == 2028, "a clock on February 29, 2028");
    // The shared connection: Settings' toggle is the radio, and the service's join and leave the network.
    SetWorld(Rest());
    FlipRadio(false);
    Leave();
    Check(!folloup::Time().connected && folloup::Status().wifi == widgets::WifiState::kOff, "Wi-Fi turned off in Settings is off here");
    FlipRadio(true);
    Join();
    Check(folloup::Time().connected && folloup::Status().wifi == widgets::WifiState::kConnected, "and on again, joined, connected");
    Leave();
    Check(!folloup::Time().connected && folloup::Status().wifi == widgets::WifiState::kNotConnected, "a network the service left is not connected here");
    router::PopToRoot();
    Settle();
}

// The model as the live clock fills it from the world: the clock and the zone the services hold, a Save and a sync
// through the screen landing in the services, the clock never set, and the connection Settings' toggle and the Wi-Fi
// service keep.
void TestModel()
{
    ModelSyncWithWifi();
    ModelSaveNoWifi();
    ModelWorlds();
}

// Time in Chinese, as language_time_zh_mock1 draws it: AM or PM before the hour and the year before the month and the
// day, the walk as the rollers are drawn, and every word whole (APP_ARCHITECTURE §13).
void TestChinese()
{
    Open(Rest());
    language::Show(language::Language::kChinese);
    router::Rebuild();
    Settle();
    tp::Parts p = P();
    Check(Coords(p.meridiem.root).x1 < Coords(p.hour.root).x1 && Coords(p.hour.root).x1 < Coords(p.minute.root).x1,
          "in Chinese the time row is AM or PM, the hour, the minute");
    Check(Coords(p.year.root).x1 < Coords(p.month.root).x1 && Coords(p.month.root).x1 < Coords(p.day.root).x1,
          "and the date row the year, the month, the day");
    Open(Rest());
    p = P();
    std::vector<lv_obj_t *> walk = {p.zone->field, p.meridiem.root, p.hour.root, p.minute.root, p.year.root, p.month.root, p.day.root, p.sync, p.save};
    for (size_t k = 0; k < 5; ++k) walk.push_back(Tile(k));
    Check(lv_group_get_focused(G()) == walk[0], "it opens on the zone");
    for (size_t i = 1; i < walk.size(); ++i) {
        Next();
        Check(lv_group_get_focused(G()) == walk[i], "in Chinese DOWN step " + N(static_cast<int>(i)) + " follows what is drawn");
    }
    std::string faults = glass_words::Faults();
    Check(faults.empty(), "every word of Time is whole in Chinese" + faults);
    const int room = lv_obj_get_content_width(p.zone->value);
    bool fits = true;
    for (int i = 0; i < folloup::kTimeZoneCount; ++i) {
        fits = fits && ui::TextWidth(ui::Type::kLabel, folloup::TimeZoneNames()[i]) <= room;
    }
    Check(fits, "every zone's Chinese name fits the field");
    Open({true, world::At(2026, 11, 29, 10, 42), 0, true});  // the mock's zone, Eastern
    SaveFrame("zh_time");
    Open(Rest());
    SyncByKey();
    Check(lv_group_get_focused(G()) == P().day.root, "Sync ringed then disabled: the ring waits on the day, the roller before it");
    faults = glass_words::Faults();
    Check(faults.empty(), "the sync's wait is whole in Chinese" + faults);
    SaveFrame("zh_time_syncing");
    NetworkAnswers(true, true);
    faults = glass_words::Faults();
    Check(faults.empty(), "the synced news is whole in Chinese" + faults);
    language::Show(language::Language::kEnglish);
    router::Rebuild();
    Settle();
}

void RunChecks()
{
    TestRules();
    TestLayout();
    TestWalk();
    TestFocusFrames();
    TestRollerKeys();
    TestEnds();
    TestDayClamp();
    TestZoneSheet();
    TestExtremes();
    TestSaveNoWifi();
    TestSaveWithWifi();
    TestSaveAfterFailThenSync();
    TestFailedSyncRestore();
    TestSyncWifi();
    TestSyncOffline();
    TestUnderCover();
    TestWaitComesBack();
    TestFollowNetwork();
    TestNeverSet();
    TestAccessibleNames();
    TestTouchAndWords();
    TestFooterTile();
    TestModel();
    TestChinese();
}

}  // namespace

int main()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("time test: LVGL took no more memory\n");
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
        std::printf("time test: ui or the router did not start\n");
        return 1;
    }
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    // The live model installs its boot steps before the shell seals the tables, and boots over the world at rest.
    SetWorld(Rest());
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("time test: home did not build\n");
        return 1;
    }
    // Time's and Settings' routes, whose toggle turns Wi-Fi off and on, and an empty screen standing in for another
    // screen over Time (`cover`) and for Wi-Fi.
    static const router::Route kRoutes[] = {{"settings.time", router::NoParam<tp::Make>}, {"cover", router::NoParam<StandIn>}, {"settings", router::NoParam<folloup::settings::Make>}, {"settings.wifi", router::NoParam<StandIn>}};
    router::AddRoutes({kRoutes, 4});
    Settle();
    mkdir("build/host/time", 0755);
    s_geo = std::fopen("build/host/time/geometry.jsonl", "w");

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("time test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
