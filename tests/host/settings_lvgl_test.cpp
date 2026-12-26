// Host test of Settings (components/folloup/settings.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router and the kit's Toast and Dialog, on the computer with no
// board: every state the approved draft draws — at rest, the Wi-Fi toggle ringed, Wi-Fi off, the access point on with its network and address under its row, no card, each button
// ringed, the confirm dialog, the wait, each outcome — drawn as the glass draws it, partial and full, to build/host/settings/*.pgm for the gate-2 sheet beside the approved mock, and what
// must hold of them: the column and its gaps, the walk (exactly the old Settings' controls, then the footer) and where it opens, the two toggles and their coupling, the storage status, Format SD
// and its dialog, its busy button and each outcome with its sound, the Setup guide, touch on the controls, the footer's Settings tile, an outcome that lands under a screen pushed over
// Settings and is told when Settings is back, and the model's writes (FOLLOUP_UI_PORT §15). The live card: its words
// and Format SD, a change drawn on top, held under the dialog, shown on return (FOLLOUP_UI_PORT §19). The access point's failed start: the toggle Off and the error toast in one refresh,
// silent under another screen or a dialog (TestAccessPointFailed).
// Every state is drawn from the live model over the services' stand-ins (FOLLOUP_UI_PORT §6, step 3b): the card's space
// and a format's steps from the storage stand-in, Wi-Fi's join and the Gemini star from their services' events, the clock
// and the gauge for the bar; the toggles and Format SD are pressed as a person presses them, and never a mock's variant.
// host-sources: @tests/host/stand_ins/live.sources
// Build and run: bash tests/host/run.sh settings_lvgl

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
#include "../../components/folloup/home.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/settings.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/welcome.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"

// The toast's three marks, to tell a done, an info and an error apart.
extern "C" const lv_image_dsc_t widgets_mark_glyph_toast_info;
extern "C" const lv_image_dsc_t widgets_mark_glyph_toast_done;
extern "C" const lv_image_dsc_t widgets_mark_glyph_toast_warning;

namespace dt = design_tokens;
namespace fs = folloup::settings;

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

// The rows the display was asked to flush since `ResetDirty`: the partial refresh's reach, which a person sees redrawn.
int s_dirty_y1 = kH, s_dirty_y2 = -1;
int s_refreshes = 0;  // the refresh cycles the display ran since `ResetDirty`: each ends in one flush that is the last, and is one refresh of the glass
void ResetDirty()
{
    s_dirty_y1 = kH;
    s_dirty_y2 = -1;
    s_refreshes = 0;
}
void Flush(lv_display_t *display, const lv_area_t *area, uint8_t *)
{
    s_dirty_y1 = std::min<int>(s_dirty_y1, area->y1);
    s_dirty_y2 = std::max<int>(s_dirty_y2, area->y2);
    s_refreshes += lv_display_flush_is_last(display) ? 1 : 0;
    lv_display_flush_ready(display);
}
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
lv_group_t *G() { return lvgl_display::Group(); }
fs::Parts P() { return fs::PartsNow(); }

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
    const fs::Parts p = P();
    if (s_geo == nullptr || p.root == nullptr) {
        return;
    }
    Boxes boxes{"{\"name\":\"" + name + "\""};
    boxes.Add("bar", p.bar);
    boxes.Add("title", p.title);
    boxes.Add("page", p.page);
    boxes.Add("h_network", p.h_network);
    boxes.Add("h_storage", p.h_storage);
    boxes.Add("wifi", p.wifi.root);
    boxes.Add("wifi_label", p.wifi.label);
    boxes.Add("wifi_state", p.wifi.state);
    boxes.Add("wifi_toggle", p.wifi.toggle);
    boxes.Add("rule", p.rule);
    boxes.Add("ap", p.access_point.root);
    boxes.Add("ap_label", p.access_point.label);
    boxes.Add("ap_state", p.access_point.state);
    boxes.Add("ap_toggle", p.access_point.toggle);
    boxes.Add("description", p.description);
    boxes.Add("sd_icon", p.sd_icon);
    boxes.Add("sd_bar", p.sd_bar.root);
    boxes.Add("sd_label", p.sd_label);
    boxes.Add("sd_free", p.sd_free);
    boxes.Add("format", p.format);
    boxes.Add("setup_guide", p.setup_guide);
    boxes.Add("footer", p.footer);
    if (widgets::DialogOpen()) {
        lv_obj_t *top = Child(lv_screen_active(), lv_obj_get_child_count(lv_screen_active()) - 1);
        if (Coords(top).W() >= kW && lv_obj_get_child_count(top) > 0) {  // the dialog's catcher fills the glass; its box is the first child
            top = Child(top, 0);
        }
        boxes.Add("dialog", top);
    }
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
    SavePgm("build/host/settings/" + name + "_partial.pgm", true);
    SavePgm("build/host/settings/" + name + "_full.pgm", false);
    SaveBoxes(name);
}

// --- Helpers ---------------------------------------------------------------------------------------------------------------------------

// The wait's words for the world's card, 30421 MiB, about 25 s (FOLLOUP_UI_PORT §19).
const std::string kWait25 = "Formatting SD card\xE2\x80\xA6 About 25 seconds. Nothing responds.";

constexpr uint64_t kGiB = 1ULL << 30;
constexpr uint64_t kMiB = 1ULL << 20;

void Click(lv_obj_t *obj);

// Wi-Fi's service does what the toggles asked of it and tells it, as its handlers' task does: on, it joins the saved
// network; off, it leaves it. Gemini's service then hears the network (SetNetworkState) and tells its change, so the
// bar's star follows the join.
void ServiceAnswers()
{
    if (world::wifi.wifi_enabled && !world::wifi.connected) {
        world::wifi.connected = true;
        world::wifi.ssid = "Home Studio";
        world::wifi.saved_ssid = "Home Studio";
        world::wifi.has_saved_credentials = true;
        world::wifi.ip_address = "192.168.1.42";
        world::wifi.netmask = "255.255.255.0";
        world::wifi.rssi = -45;
        world::WifiEvent(wifi_service::State::kConnected, "192.168.1.42");
    } else if (!world::wifi.wifi_enabled && world::wifi.connected) {
        world::wifi.connected = false;
        world::wifi.ssid.clear();
        world::wifi.ip_address.clear();
        world::wifi.netmask.clear();
        world::WifiEvent(wifi_service::State::kDisconnected, "WIFI OFF");
    }
    world::GeminiEvent();
    Settle();
}

// Settings built afresh through the router: Home under it, the screen on top, no ring.
void Open()
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    folloup::sticky::Close();
    router::PopToRoot();
    Settle();
    router::PushRoute("settings");
    Settle();
}

// The world at rest, as the approved draft's G1 stands: a 32 GB card with 28.4 GB free at 12 % used, the clock at 10:42
// AM, the gauge at 82 %, Wi-Fi joined to Home Studio and the Gemini key accepted, so the bar shows the star; the
// toggles Wi-Fi on and the access point off, set back on the screen as a person sets them where a test left them else.
void Ready()
{
    if (widgets::SelectSheetOpen()) widgets::CloseSelectSheet();
    if (widgets::DialogOpen()) widgets::CloseDialog();
    folloup::sticky::Close();
    router::PopToRoot();
    Settle();
    world::Reset();
    world::clock_valid = true;
    world::now = world::At(2026, 11, 29, 10, 42);
    world::percent = 82;
    world::gemini_ready = true;
    world::Boot();
    Settle();
    if (!folloup::Settings().wifi || folloup::Settings().access_point) {
        Open();
        if (folloup::Settings().access_point) {
            Click(fs::PartsNow().access_point.root);
        }
        if (!folloup::Settings().wifi) {
            Click(fs::PartsNow().wifi.root);
        }
        router::PopToRoot();
        Settle();
    }
    ServiceAnswers();
}

// The card's space read again after it changed, as the archive's rescan after a write makes it due.
void CardRead()
{
    world::ArchiveChanged();
    world::Poll();
    Settle();
}

// The card taken out, or put back: the status task's next poll finds the change.
void CardIn(bool in)
{
    world::mounted = in;
    world::card_changed = true;
    world::Poll();
    world::card_changed = false;
    Settle();
}

// The access point's toggle, as a tap on its row turns it, then Settings built afresh.
void AccessPointByTap(bool on)
{
    Open();
    if (folloup::Settings().access_point != on) {
        Click(fs::PartsNow().access_point.root);
        ServiceAnswers();
    }
    Open();
}

// Format SD pressed and its dialog's Format, as touch presses them (no ring), and the wait's frame drawn, so the card is
// asked: a format runs.
void StartFormatByTouch()
{
    Click(fs::PartsNow().format);
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    world::DrawFrame();
    Settle();
}

// The card's worker ends the format: it lets the card go and tells the outcome, which the status task's next poll lands.
void FormatEnds(storage_service::OperationPhase phase, esp_err_t error = ESP_OK)
{
    world::formatting = false;
    world::FormatStep(phase, error);
    world::Poll();
    Settle();
}

// A format that succeeds leaves the card all free: 32.0 GB at 1 % used.
void FormatSucceeds()
{
    world::free_bytes = 32 * kGiB;
    world::used_percent = 1;
    FormatEnds(storage_service::OperationPhase::kSucceeded);
}

// The card taken out after the person confirmed: the worker tells the card not found.
void FormatLosesCard()
{
    world::mounted = false;
    FormatEnds(storage_service::OperationPhase::kFailed, ESP_ERR_NOT_FOUND);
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

// OK on a toggle: LVGL's checkable switch flips when the press is released.
void Flip(lv_obj_t *toggle)
{
    lv_obj_send_event(toggle, LV_EVENT_RELEASED, nullptr);
    Settle();
}

// The touch panel's read, through the router's hook as the shell feeds it: the router drops the ring as a contact begins.
void ReadTouch(lv_indev_t *indev, lv_indev_data_t *data)
{
    data->point = s_point;
    data->state = s_finger ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (s_touch_hook != nullptr) {
        s_touch_hook(indev, data);
    }
}

// One read of the finger at (x, y); LVGL's timers run after it.
void Finger(int32_t x, int32_t y, bool down)
{
    s_point = {x, y};
    s_finger = down;
    s_ms += 10;
    lv_indev_read(s_touch);
    lv_timer_handler();
}

// A tap at the middle of `box`: down and up in place.
void Tap(const Box &box)
{
    Finger((box.x1 + box.x2) / 2, (box.y1 + box.y2) / 2, true);
    Settle();
    Finger((box.x1 + box.x2) / 2, (box.y1 + box.y2) / 2, false);
    Settle();
}

// A button goes down and up: the two reads the router's hook sees, as the shell feeds them.
void KeyDown()
{
    for (const bool down : {true, false}) {
        lv_indev_data_t data{};
        data.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        s_key_hook(s_keys, &data);
    }
    Settle();
}

// DOWN and UP as the walk takes them.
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
bool On(const widgets::ToggleRow &row) { return lv_obj_has_state(row.toggle, LV_STATE_CHECKED); }
// The words of a button, its label.
std::string Label(lv_obj_t *button) { return TextOf(Child(button, 0)); }
// The dialog's parts while it is open: its stops are Cancel then the action.
lv_obj_t *DialogStop(uint32_t k) { return lv_group_get_obj_by_index(G(), k); }

// The ink of a region: the box of its black pixels in the frame as the glass draws it, for the checks of what is drawn.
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

// An empty screen: a stand-in route, `cover`, which a test pushes over Settings as another screen can, and Wi-Fi's, which its tile opens.
std::unique_ptr<router::Screen> StandIn()
{
    return router::MakeScreen([](lv_obj_t *root, lv_group_t *, void *) { ui::StyleScreen(root); });
}

// --- The checks ----------------------------------------------------------------------------------------------------------------------

// The column at rest: the title at the column's x `md` under the bar, the page under it to the footer, Network's two toggle rows, the storage status and its two buttons, each by its
// gap; the walk and where it opens.
void TestLayout()
{
    Ready();
    Open();
    const fs::Parts p = P();
    Check(router::Depth() == 2 && p.root != nullptr, "Settings is on top of Home");
    const Box title = Coords(p.title), band = Coords(p.page);
    Check(TextOf(p.title) == "Settings" && title.x1 == 24 && title.y1 == 60 && title.H() == 48, "the title stands at the column's x, 24, `md` under the status bar at y 60 (" + N(title.x1) + ", " + N(title.y1) + ")");
    Check(band.x1 == 0 && band.y1 == 108 && band.W() == 480 && band.y2 + 1 == Coords(p.footer).y1 && band.y1 == title.y2 + 1, "the page stands from the title's foot, 108, to the footer's top (" + N(band.y1) + ".." + N(band.y2) + ")");
    // The Network group: the heading `lg` under the title, the rows straight under it.
    const Box hn = Coords(p.h_network), wifi = Coords(p.wifi.root), ap = Coords(p.access_point.root);
    Check(TextOf(Child(p.h_network, 0)) == "Network" && hn.x1 == 24 && hn.y1 == 108 && hn.H() == 56, "the Network heading stands at x 24, its room `lg` 24 under the title and its line 32 (y " + N(hn.y1) + ", " + N(hn.H()) + " tall)");
    const Box hn_words = Coords(Child(p.h_network, 0));
    Check(hn_words.x1 == 24 && lv_obj_get_style_pad_left(Child(p.h_network, 0), LV_PART_MAIN) == 0 && lv_obj_get_style_pad_top(Child(p.h_network, 0), LV_PART_MAIN) == dt::kSpacingLg,
          "its words begin 24 under the title's foot, at the column's x (" + N(hn_words.x1) + ", " + N(hn_words.y1) + ")");
    Check(wifi.x1 == 24 && wifi.W() == 432 && wifi.H() == 64 && wifi.y1 == 164 && ap.x1 == 24 && ap.W() == 432 && ap.H() == 64 && ap.y1 == 228,
          "the Wi-Fi row stands at y 164 and the Access point row at 228, each 432 by 64 (" + N(wifi.y1) + ", " + N(ap.y1) + ")");
    Check(TextOf(p.wifi.label) == "Wi-Fi" && TextOf(p.wifi.state) == "On" && On(p.wifi) && TextOf(p.access_point.label) == "Access point" && TextOf(p.access_point.state) == "Off" && !On(p.access_point),
          "the rows read Wi-Fi On and Access point Off");
    const Box rule = Coords(p.rule);
    Check(rule.x1 == 28 && rule.x2 == 451 && rule.H() == 2 && rule.y1 == ap.y1 - 1, "the rule is a hairline `xs` in from the column's sides, over the rows' shared edge (" + N(rule.x1) + ".." + N(rule.x2) + ", y " + N(rule.y1) + ")");
    Check(Hidden(p.description), "the access point is off, so its description is not shown");
    // Storage: 24 under the rows, 12 to the status, 16 to Format SD, 12 to Setup guide.
    const Box hs = Coords(p.h_storage), icon = Coords(p.sd_icon), bar = Coords(p.sd_bar.root), label = Coords(p.sd_label), fr = Coords(p.sd_free), fmt = Coords(p.format), setup = Coords(p.setup_guide);
    Check(hs.y1 == ap.y2 + 1 && lv_obj_get_style_pad_top(Child(p.h_storage, 0), LV_PART_MAIN) == dt::kSpacingLg, "the Storage heading's words stand `lg` 24 under the Access point row (" + N(Coords(Child(p.h_storage, 0)).y1) + " against " + N(hs.y1) + ")");
    const int status_y = hs.y2 + 1 + dt::kSpacingStepGap;
    Check(bar.y1 == status_y && bar.x1 == 24 + 44 + 4 && bar.x2 == 455 && bar.H() == 12, "the bar stands `step-gap` 12 under the heading, `xs` after the glyph's 44 px box, to the column's right edge (" + N(bar.x1) + ".." + N(bar.x2) + ", y " + N(bar.y1) + ")");
    Check(icon.W() == 26 && icon.H() == 34 && icon.x1 == 24 + (44 - 26) / 2 && icon.y1 == status_y + (48 - 34) / 2, "the SD card glyph, 26 by 34, is centred in its 44 box and the status's 48 (" + N(icon.x1) + ", " + N(icon.y1) + ")");
    Check(TextOf(p.sd_label) == "SD card" && label.x1 == bar.x1 && label.y1 == bar.y2 + 1 + dt::kSpacingXs && label.H() == 32, "\"SD card\" stands under the bar's left, `xs` 4 down, on a 32 px line");
    Check(TextOf(p.sd_free) == "28.4 GB free" && fr.x2 == 455 && fr.y1 == label.y1, "\"28.4 GB free\" ends at the column's right edge on the same line (" + TextOf(p.sd_free) + ")");
    Check(fmt.x1 == 24 && fmt.W() == 432 && fmt.H() == 64 && fmt.y1 == status_y + 48 + dt::kSpacingMd, "Format SD stands `md` 16 under the status, the column wide (y " + N(fmt.y1) + ")");
    Check(setup.x1 == 24 && setup.W() == 432 && setup.H() == 64 && setup.y1 == fmt.y2 + 1 + dt::kSpacingStepGap, "Setup guide stands `step-gap` 12 under it (y " + N(setup.y1) + ")");
    Check(Label(p.format) == "Format SD" && Label(p.setup_guide) == "Setup guide" && !Disabled(p.format), "the buttons read Format SD and Setup guide, Format SD enabled");
    Check(setup.y2 + dt::kFocusRingReach < band.y2, "Setup guide and its ring end inside the page");
    // The walk is exactly the old Settings' controls, then the five tiles: Wi-Fi, Access point, Format SD, Setup guide; it opens on the Wi-Fi toggle with no ring.
    Check(lv_group_get_obj_count(G()) == 9, "nine stops: the four controls and the five tiles (" + N(static_cast<int>(lv_group_get_obj_count(G()))) + ")");
    lv_obj_t *order[] = {p.wifi.toggle, p.access_point.toggle, p.format, p.setup_guide};
    for (uint32_t i = 0; i < 4; ++i) {
        Check(lv_group_get_obj_by_index(G(), i) == order[i], "stop " + N(static_cast<int>(i)) + " is the screen's own, in the walk's order");
    }
    for (uint32_t i = 0; i < 5; ++i) {
        Check(lv_group_get_obj_by_index(G(), 4 + i) == Tile(i), "stop " + N(static_cast<int>(4 + i)) + " is footer tile " + N(static_cast<int>(i)));
    }
    Check(lv_obj_get_scroll_bottom(p.page) <= 0 && lv_obj_get_scroll_top(p.page) <= 0, "the page holds nothing beyond the glass: nothing scrolls");
    Check(lv_group_get_focused(G()) == p.wifi.toggle && !Ringed(p.wifi.toggle), "Settings opens on the Wi-Fi toggle with no ring");
    Check(lv_obj_get_group(p.title) == nullptr && lv_obj_get_group(p.h_network) == nullptr && lv_obj_get_group(p.sd_icon) == nullptr && lv_obj_get_group(p.description) == nullptr,
          "the title, the headings, the status and the description are no stops");
    SaveFrame("g1_rest");
    Ring(p.wifi.toggle);
    SaveFrame("g1_ring_wifi");
    Ring(p.access_point.toggle);
    SaveFrame("g1_ring_ap");
    Ring(p.format);
    SaveFrame("g1_ring_format");
    Ring(p.setup_guide);
    SaveFrame("g1_ring_setup");
}

// The ring of a toggle or a button on the page's right is whole, 8 px out, inside the glass (the draft's 24 px margins, the person's ruling).
void TestRings()
{
    Ready();
    Open();
    Ring(P().wifi.toggle);
    const Box toggle = Coords(P().wifi.toggle);
    constexpr int kGlassRight = kW - 1;
    const Box ring = Ink(toggle.x2 + 1, toggle.y1 - 12, kGlassRight, toggle.y2 + 12);
    Check(ring.x2 == toggle.x2 + dt::kFocusRingReach, "the Wi-Fi toggle's ring stands out its whole 8 px, ink to x " + N(ring.x2) + " from the toggle's " + N(toggle.x2));
    Ring(P().format);
    const Box fmt = Coords(P().format);
    const Box ring_f = Ink(fmt.x2 + 1, fmt.y1, kGlassRight, fmt.y2);
    Check(ring_f.x2 == fmt.x2 + dt::kFocusRingReach, "Format SD's ring stands out its whole 8 px, ink to x " + N(ring_f.x2));
    Ring(P().setup_guide);
    const Box setup = Coords(P().setup_guide);
    const Box ring_s = Ink(setup.x2 + 1, setup.y1, kGlassRight, setup.y2);
    Check(ring_s.x2 == setup.x2 + dt::kFocusRingReach, "Setup guide's ring stands out its whole 8 px, ink to x " + N(ring_s.x2));
}

// The access point on: its network, password and address are its own block under the row, `pair-md` under the name's line box, in the name's x, and Storage and its buttons follow down; the row stays
// 64 tall and the ring stays round the toggle.
void TestAccessPoint()
{
    Ready();
    AccessPointByTap(true);
    const fs::Parts p = P();
    const Box ap = Coords(p.access_point.root), desc = Coords(p.description), hs = Coords(p.h_storage), fmt = Coords(p.format), setup = Coords(p.setup_guide);
    Check(!Hidden(p.description) && TextOf(p.description) == "Join Followup-A1B2C3\nPassword k7m2x9pq4rtn\nThen open 192.168.4.1",
          "the description reads the network, the password and the address on three lines (" + TextOf(p.description) + ")");
    Check(TextOf(p.access_point.state) == "On" && On(p.access_point) && ap.H() == 64, "the Access point row reads On and stays 64 tall");
    Check(desc.x1 == 24 && desc.W() == 432 && desc.H() == 96, "the description stands in the name's x, 24, in three lines of 32 (" + N(desc.x1) + ", " + N(desc.W()) + " by " + N(desc.H()) + ")");
    Check(desc.y1 == 294 && desc.y2 == 389 && hs.y1 == 390 && fmt.y1 == 522 && setup.y1 == 598 && setup.y2 == 661,
          "the mock's places: the description y 294-389, the Storage heading from 390, Format SD at 522, Setup guide 598-661 (" + N(desc.y1) + ", " + N(hs.y1) + ", " + N(fmt.y1) + ", " + N(setup.y1) + ")");
    Check(desc.y1 == ap.y1 + (64 + 36) / 2 + dt::kSpacingPairMd && desc.y1 > ap.y2, "it stands `pair-md` 16 under the name's line box, below the row's own box (y " + N(desc.y1) + ", the row ends " + N(ap.y2) + ")");
    Check(hs.y1 == desc.y2 + 1, "the Storage heading's room starts at the description's foot, so its words stand `lg` 24 under it (" + N(hs.y1) + " against " + N(desc.y2 + 1) + ")");
    Check(fmt.y1 > Coords(p.sd_bar.root).y2 && setup.y2 + dt::kFocusRingReach <= 703, "Storage, Format SD and Setup guide follow it down and end inside the band");
    Check(setup.y1 == 500 + (desc.y2 + 1 - (ap.y2 + 1)), "Setup guide stands as far down from its place at rest as the description is tall and `pair-md` from the row (y " + N(setup.y1) + ")");
    Check(lv_obj_get_group(p.description) == nullptr, "the description is no stop");
    SaveFrame("g3_ap_on");
    Ring(p.access_point.toggle);
    SaveFrame("g3_ring_ap");
    Ring(p.format);
    SaveFrame("g3_ring_format");
    // The bar's Wi-Fi glyph says the access point (phone setup) and the star stays while Wi-Fi is on.
    Check(folloup::Status().wifi == widgets::WifiState::kPhoneSetup && folloup::Status().gemini_ready, "the bar's Wi-Fi glyph says phone setup, and the star stays");
}

// The password is on the glass only while the access point is on (e-paper keeps what it shows): the toggle turning it off redraws the three lines' rows, y 294 to 389, to plain white, and
// leaving Settings redraws them too. This pins what the host can see, the rows the display is asked to flush and their pixels; whether the glass keeps a ghost of them is the glass's to judge.
void TestPasswordLeavesTheGlass()
{
    Ready();
    AccessPointByTap(false);
    Settle();
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    const std::vector<uint8_t> rest(s_l8, s_l8 + sizeof s_l8);  // Settings at rest, the access point off
    AccessPointByTap(true);
    Settle();
    int inked = 0;
    for (int y = 294; y <= 389; ++y) {
        for (int x = 24; x <= 455; ++x) inked += s_l8[y * kW + x] != rest[y * kW + x];
    }
    Check(inked > 500, "with the access point on the rows y 294-389 differ from the rest frame: the three lines are inked (" + N(inked) + " px)");
    ResetDirty();
    Flip(P().access_point.toggle);
    ServiceAnswers();
    Settle();
    Check(!On(P().access_point) && Hidden(P().description) && folloup::Settings().ap_password[0] == '\0', "the toggle off hides the description and the model gives no password");
    Check(TextOf(P().description).empty(), "and the hidden label holds no copy of the password (SECRETS §5)");
    const int flushed_y1 = s_dirty_y1, flushed_y2 = s_dirty_y2;  // before the check below forces a whole redraw
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    int left = 0;
    for (int y = 294; y < 704; ++y) {
        for (int x = 0; x < kW; ++x) left += s_l8[y * kW + x] != rest[y * kW + x];
    }
    Check(left == 0, "after the toggle off the page from y 294 to the footer is the rest frame again, 0 px: no letter of the password is left (" + N(left) + " px differ)");
    Check(flushed_y1 <= 294 && flushed_y2 >= 389, "the toggle off redraws the rows y 294-389 (flushed y " + N(flushed_y1) + " to " + N(flushed_y2) + ")");
    // Leaving with it on: Home covers the whole page, the three lines' rows included.
    AccessPointByTap(true);
    ResetDirty();
    router::PopToRoot();
    Settle();
    Check(s_dirty_y1 <= 294 && s_dirty_y2 >= 389, "leaving Settings with the access point on redraws the rows y 294-389 (flushed y " + N(s_dirty_y1) + " to " + N(s_dirty_y2) + ")");
}

// The toggles follow the earlier firmware's logic: the access point on turns Wi-Fi on, Wi-Fi off turns the access point off, and the bar follows.
void TestToggles()
{
    Ready();
    Open();
    Ring(P().access_point.toggle);
    Flip(P().access_point.toggle);
    Check(On(P().access_point) && folloup::Settings().access_point && folloup::Settings().wifi, "OK on the Access point toggle turns it on");
    Check(!Hidden(P().description) && TextOf(P().access_point.state) == "On", "its description appears and the row reads On");
    Check(folloup::Status().wifi == widgets::WifiState::kPhoneSetup, "the bar says phone setup");
    Flip(P().wifi.toggle);
    Check(!world::wifi.wifi_enabled, "turning Wi-Fi off asks the service to turn the radio off");
    ServiceAnswers();  // the station leaves the network, and Gemini hears the network go
    Check(!On(P().wifi) && !folloup::Settings().wifi && !folloup::Settings().access_point, "turning Wi-Fi off turns the access point off with it");
    Check(!On(P().access_point) && TextOf(P().access_point.state) == "Off" && TextOf(P().wifi.state) == "Off" && Hidden(P().description), "both rows read Off and the description goes");
    Check(folloup::Status().wifi == widgets::WifiState::kOff && !folloup::Status().gemini_ready, "the bar says Wi-Fi off and shows no star");
    Check(Coords(P().format).y1 == 424 && Coords(P().setup_guide).y1 == 500, "Storage and its buttons return to their places (Format SD at y " + N(Coords(P().format).y1) + ")");
    SaveFrame("g2_wifi_off");
    Ring(P().access_point.toggle);
    Flip(P().access_point.toggle);
    Check(On(P().wifi) && On(P().access_point) && world::wifi.wifi_enabled, "turning the access point on turns Wi-Fi on");
    ServiceAnswers();  // the station joins the saved network again, and Gemini hears it
    Check(folloup::Status().wifi == widgets::WifiState::kPhoneSetup && folloup::Status().gemini_ready, "the bar says phone setup with the star");
    // A tap anywhere on the row flips the toggle: the whole row acts.
    Click(P().wifi.root);
    Check(!On(P().wifi) && !On(P().access_point), "a tap on the Wi-Fi row flips it, and the access point goes with it");
    ServiceAnswers();
    // Settings built again with Wi-Fi off shows it off from the start.
    Open();
    Check(!On(P().wifi) && TextOf(P().wifi.state) == "Off" && folloup::Status().wifi == widgets::WifiState::kOff, "built with Wi-Fi off, it reads Off, the bar too");
    SaveFrame("g2_rest");
    Ring(P().wifi.toggle);
    SaveFrame("g2_ring_wifi");
}

// The storage status: with a card the bar's fill and "28.4 GB free", with none an empty bar and "No card"; the glyph, the bar and the words are one block.
void TestStorage()
{
    Ready();
    CardIn(false);
    Open();
    const fs::Parts p = P();
    Check(TextOf(p.sd_label) == "SD card" && TextOf(p.sd_free) == "No card", "with no card the row reads SD card and No card (" + TextOf(p.sd_free) + ")");
    Check(Hidden(Child(p.sd_bar.root, 1)) || Coords(Child(p.sd_bar.root, 1)).W() <= 1, "the bar is empty with no card");
    Check(folloup::Status().wifi == widgets::WifiState::kConnected && widgets::NavFooterMicName(p.footer) != nullptr && std::string(widgets::NavFooterMicName(p.footer)) == "Can\xE2\x80\x99t record: no SD card",
          "the footer's mic is slashed with no card");
    Check(!Disabled(p.format), "Format SD stays enabled with no card (the earlier firmware's logic)");
    SaveFrame("g4_nocard");
    Ring(p.format);
    SaveFrame("g4_ring_format");
    // The extremes: the card nearly full, 512.0 MB free at 96 % used, with the access point on.
    Ready();
    world::free_bytes = 512 * kMiB;
    world::used_percent = 96;
    CardRead();
    AccessPointByTap(true);
    Check(TextOf(P().sd_free) == "512.0 MB free", "a nearly full card reads 512.0 MB free");
    const Box free = Coords(P().sd_free), label = Coords(P().sd_label);
    Check(free.x2 == 455 && free.x1 > label.x2 + 16, "the widest free words stand clear of the label (" + N(free.x1) + " against " + N(label.x2) + ")");
    SaveFrame("g7_extremes");
}

// The walk, one page: DOWN goes Wi-Fi, Access point, Format SD, Setup guide, then the five tiles, and wraps; UP wraps the other way. Nothing else takes the focus, and nothing scrolls.
void TestWalk()
{
    Ready();
    Open();
    const fs::Parts p = P();
    lv_obj_t *order[] = {p.wifi.toggle, p.access_point.toggle, p.format, p.setup_guide, Tile(0), Tile(1), Tile(2), Tile(3), Tile(4), p.wifi.toggle};
    Check(lv_group_get_focused(G()) == order[0], "Settings opens on the Wi-Fi toggle");
    for (size_t i = 1; i < sizeof order / sizeof order[0]; ++i) {
        Down();
        Check(lv_group_get_focused(G()) == order[i], "DOWN step " + N(static_cast<int>(i)) + " reaches the next of Wi-Fi, Access point, Format SD, Setup guide and the five tiles, and wraps at the end");
    }
    Up();
    Check(lv_group_get_focused(G()) == Tile(4), "UP from the Wi-Fi toggle wraps to Home");
    Check(lv_obj_get_scroll_y(p.page) == 0, "no step scrolled the page");
}

// Setup guide opens Welcome over Settings, on its first card, and Skip comes back; the controls take touch.
void TestRows()
{
    Ready();
    Open();
    Tap(Coords(P().format));
    Check(widgets::DialogOpen(), "a tap on Format SD opens its dialog");
    Click(DialogStop(0));
    Tap(Coords(P().wifi.root));
    Check(!On(P().wifi), "a tap on the Wi-Fi row flips it");
    Click(P().setup_guide);
    Check(router::Depth() == 3 && lv_screen_active() == folloup::welcome::Root() && !widgets::ToastShowing() && !widgets::DialogOpen(), "Setup guide opens Welcome over Settings, and says nothing");
    Check(folloup::Welcome().from_settings && folloup::Welcome().card == 0 && widgets::CarouselIndex(folloup::welcome::PartsNow().carousel) == 0, "Welcome opened from Setup guide stands on card 1");
    Click(folloup::welcome::PartsNow().carousel.skip);
    Check(router::Depth() == 2 && lv_screen_active() == P().root, "Skip on Welcome returns to Settings");
}

// Format SD with no card says so as an error toast and opens nothing: the button stays enabled, as the earlier firmware's does.
void TestFormatNoCard()
{
    Ready();
    CardIn(false);
    Open();
    const int bad0 = s_error;
    Ring(P().format);
    Click(P().format);
    Check(!widgets::DialogOpen() && widgets::ToastShowing() && ToastWords() == "No SD card. Insert one to format it." && s_error == bad0 + 1, "Format SD with no card tells so, with the error sound and no dialog (" + ToastWords() + ")");
    Check(Ringed(P().format) && !Disabled(P().format), "the ring stays on Format SD, which stays enabled");
    SaveFrame("g4_nocard_press");
    const int draws = widgets::ToastDraws();
    Click(P().format);
    Check(widgets::ToastShowing() && widgets::ToastDraws() == draws, "a second OK on Format SD says it again and draws nothing");
    Down();
    Check(!widgets::ToastShowing(), "the focus moving off Format SD takes the error away at once (" + ToastWords() + ")");
}

// With a card Format SD asks first, on Cancel, and Cancel changes nothing. The dialog is opened by a key, so Cancel carries the ring in the frame.
void TestFormatConfirm()
{
    Ready();
    Open();
    const folloup::FormatRequest before = folloup::Settings().format;
    Ring(P().format);
    Click(P().format);
    Check(widgets::DialogOpen() && lv_group_get_obj_count(G()) == 2 && lv_group_get_focused(G()) == DialogStop(0), "Format SD asks first: the dialog's stops are Cancel and Format, and it opens on Cancel");
    Check(Label(DialogStop(0)) == "Cancel" && Label(DialogStop(1)) == "Format", "its buttons read Cancel and Format");
    Ring(DialogStop(0));
    SaveFrame("g6_confirm");
    Click(DialogStop(0));
    world::DrawFrame();
    Check(!widgets::DialogOpen() && folloup::Settings().format.phase == before.phase && folloup::Settings().format.generation == before.generation && !world::formatting &&
              !widgets::ToastShowing(),
          "Cancel closes it and nothing changes: the card is never asked");
    Check(lv_group_get_focused(G()) == P().format, "the focus is back on Format SD");
}

// Format starts the request: the button reads Formatting\xE2\x80\xA6 disabled with the wait toast as its reason, and the ring waits on Setup guide.
void TestFormatWait()
{
    Ready();
    // A to-do on the card, which the format wipes (TestFormatDone).
    world::listing = {world::Recording("20261129-091500-aa01", recording_archive_service::RecordingTag::kTask, world::At(2026, 11, 29, 9, 15), 4000, "Buy milk")};
    CardRead();
    Check(folloup::Home().todos == 1, "the card holds a to-do before the format");
    Open();
    Ring(P().format);
    Click(P().format);
    const int ok0 = s_success;
    Click(DialogStop(1));
    Check(!widgets::DialogOpen() && folloup::Settings().format.phase == folloup::FormatPhase::kStarted, "Format closes it and starts the format");
    Check(Disabled(P().format) && Label(P().format) == "Formatting\xE2\x80\xA6", "Format SD is disabled and reads Formatting\xE2\x80\xA6");
    Check(widgets::ToastShowing() && ToastWords() == kWait25 && s_success == ok0, "the wait toast says how long, and that nothing responds, with no sound (" + ToastWords() + ")");
    Check(widgets::ToastLinesFor(kWait25.c_str()) == 3 &&
              widgets::ToastLinesFor("Formatting SD card\xE2\x80\xA6 About 995 seconds. Nothing responds.") <= 3,
          "the wait takes three lines, the longest estimate too (" + N(widgets::ToastLinesFor(kWait25.c_str())) + ")");
    Check(widgets::DisabledReason(P().format) == widgets::ToastNow().words, "its reason is the wait toast's words");
    Check(lv_group_get_focused(G()) == P().setup_guide, "the focus waits on Setup guide beside it");
    const Box toast = Coords(widgets::ToastNow().box);
    Check(toast.x1 == 16 && toast.W() == 448 && toast.y2 + 1 + dt::kSpacingLg == 720, "the toast stands over the footer's tiles, its foot `lg` over them (" + N(toast.y1) + ".." + N(toast.y2) + ")");
    SaveFrame("g5_formatting");
    Check(world::input_held && !world::formatting, "from the yes every press is dropped, and the card is not asked before the wait is on the glass");
    world::DrawFrame();
    Check(world::formatting, "once the wait's frame is whole, the card is asked to format");
    Click(P().format);
    Check(!widgets::DialogOpen(), "a press on the disabled Format SD opens nothing");
}

// The outcome lands: the card is empty again, the button enabled and the ring back where it was; the wait of TestFormatWait is still running.
void TestFormatDone()
{
    const int ok0 = s_success;
    FormatSucceeds();
    Check(ToastWords() == "SD card formatted" && s_success == ok0 + 1, "the toast says SD card formatted, with the success sound (" + ToastWords() + ")");
    Check(!Disabled(P().format) && Label(P().format) == "Format SD" && TextOf(P().sd_free) == "32.0 GB free", "Format SD is enabled again and the card reads 32.0 GB free");
    Check(widgets::DisabledReason(P().format) == nullptr && !world::input_held, "and it has no reason, and presses act again");
    Check(world::listing.empty() && folloup::Home().todos_total == 0 && folloup::Home().banner == folloup::Banner::kFirstCapture, "the card is empty again: Home asks for a first capture");
    SaveFrame("g5_done");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes the outcome away");
}

// A failure for no reason the logic knows leaves the card as it was; a screen built after it tells nothing.
void TestFormatFailed()
{
    Ready();
    Open();
    StartFormatByTouch();
    const int bad1 = s_error;
    Check(widgets::ToastShowing() && ToastWords() == kWait25 && Disabled(P().format), "a format running: the wait toast and Format SD disabled");
    FormatEnds(storage_service::OperationPhase::kFailed, ESP_FAIL);
    Check(ToastWords() == "Couldn\xE2\x80\x99t format the SD card. Try again." && s_error == bad1 + 1 && !Disabled(P().format), "a failure tells Couldn\xE2\x80\x99t format the SD card. Try again., with the error sound (" + ToastWords() + ")");
    Check(folloup::Settings().card && TextOf(P().sd_free) == "28.4 GB free", "the card is as it was");
    SaveFrame("g5_failed");
    // Built again after the outcome, Settings tells nothing and sounds nothing.
    router::PopToRoot();
    Settle();
    router::PushRoute("settings");
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad1 + 1, "a screen built again after the outcome shows no toast and sounds nothing");
    const folloup::FormatRequest ended = folloup::Settings().format;
    const int ok1 = s_success;
    FormatEnds(storage_service::OperationPhase::kSucceeded);
    Check(folloup::Settings().format.phase == folloup::FormatPhase::kFailed && folloup::Settings().format.generation == ended.generation && !widgets::ToastShowing() && s_success == ok1,
          "no format is in flight once it ended: a late outcome is dropped");
}

// The card taken out after the person confirmed: the status says so, and no format starts with no card or while one runs.
void TestFormatCardGone()
{
    Ready();
    Open();
    StartFormatByTouch();
    const int bad2 = s_error;
    FormatLosesCard();
    Check(ToastWords() == "Couldn\xE2\x80\x99t format: no SD card. Insert one and try again." && s_error == bad2 + 1, "a card taken out tells Couldn\xE2\x80\x99t format: no SD card. Insert one and try again. (" + ToastWords() + ")");
    Check(!folloup::Settings().card && TextOf(P().sd_free) == "No card" && std::string(widgets::NavFooterMicName(P().footer)) == "Can\xE2\x80\x99t record: no SD card", "the status says No card and the mic is slashed");
    Check(widgets::ToastNow().box != nullptr && Coords(widgets::ToastNow().box).H() <= 128, "the toast is three lines at most (" + N(Coords(widgets::ToastNow().box).H()) + " px)");
    SaveFrame("g5_gone");
    // A second format cannot start with no card or while one runs.
    const uint32_t gone = folloup::Settings().format.generation;
    Click(P().format);
    Check(!widgets::DialogOpen() && ToastWords() == "No SD card. Insert one to format it." && folloup::Settings().format.generation == gone, "no format starts with no card");
    Ready();
    Open();
    StartFormatByTouch();
    const uint32_t running = folloup::Settings().format.generation;
    Click(P().format);
    Check(!widgets::DialogOpen() && folloup::Settings().format.generation == running, "no second format starts while one runs");
    FormatSucceeds();
}

// The toast covers Setup guide when three lines stand over it, and the ring then comes off it as Summary's does; a press takes the toast away and shows the ring again.
void TestRingUnderToast()
{
    Ready();
    AccessPointByTap(true);
    Ring(P().setup_guide);
    fs::OpenFormatDialog();
    Settle();
    Click(DialogStop(1));
    world::DrawFrame();
    Check(lv_group_get_focused(G()) == P().setup_guide, "Setup guide keeps the focus while the format runs");
    FormatLosesCard();
    const Box toast = Coords(widgets::ToastNow().box), setup = Coords(P().setup_guide);
    const bool covers = toast.y1 <= setup.y2 + 8;
    Check(covers == !Ringed(P().setup_guide), "the ring is off Setup guide exactly while the toast reaches its ring (toast y " + N(toast.y1) + ", Setup guide ends " + N(setup.y2) + ")");
    SaveFrame("g3_gone_toast");
    KeyDown();
    Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == P().setup_guide, "the next press takes the toast away and the focus stays");
}

// An outcome that lands while a screen pushed over Settings covers it is not told on the hidden screen: it stays untold, and Settings tells it once, when it
// is back on top. A wait that still runs shows again.
void TestOutcomeUnderCover()
{
    Ready();
    Open();
    StartFormatByTouch();
    Check(widgets::ToastShowing() && ToastWords() == kWait25, "a format running tells the wait");
    router::PushRoute("cover");
    Settle();
    Check(router::Depth() == 3, "another screen covers Settings");
    router::Pop();
    Settle();
    Check(widgets::ToastShowing() && ToastWords() == kWait25 && Disabled(P().format) && widgets::DisabledReason(P().format) == widgets::ToastNow().words,
          "back on top, a wait that still runs is told again, and is Format SD's reason");
    router::PushRoute("cover");
    Settle();
    const int ok0 = s_success;
    FormatSucceeds();
    Check(ToastWords() != "SD card formatted" && !folloup::Settings().format.told && s_success == ok0, "an outcome landing under the cover draws no toast, sounds nothing and stays untold (" + ToastWords() + ")");
    router::Pop();
    Settle();
    Check(ToastWords() == "SD card formatted" && folloup::Settings().format.told && s_success == ok0 + 1, "back on top, Settings tells it once, with the sound (" + ToastWords() + ")");
    Check(!Disabled(P().format) && TextOf(P().sd_free) == "32.0 GB free", "and the screen shows the card as the outcome left it");
    KeyDown();
    Check(!widgets::ToastShowing(), "the next press takes it away");
    router::PushRoute("cover");
    Settle();
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing() && s_success == ok0 + 1, "a second return tells nothing: the outcome was told once");
}

// The footer's Settings tile: from Home it goes to Settings and replaces what is above Home; on Settings it only ticks; Wi-Fi opens its own screen.
void TestFooterTile()
{
    Ready();
    Check(router::Depth() == 1, "Home is the root");
    router::PushRoute("settings");
    Settle();
    Check(router::Depth() == 2 && P().root != nullptr, "the route settings builds the screen over Home");
    const size_t depth = router::Depth();
    Click(Tile(0));
    Check(router::Depth() == depth && P().root != nullptr, "the Settings tile of Settings only ticks");
    Click(Tile(1));
    Check(router::Depth() == 2, "Wi-Fi replaces Settings with its own screen (a stand-in route here)");
    router::PopToRoot();
    Settle();
}

// The model the screen reads, from the world: the card's space, the toggles' coupling, no card, and a format's request —
// its start once, its outcome landing untold under a cover, told on return.
void TestModel()
{
    Ready();
    const folloup::SettingsData d = folloup::Settings();
    Check(d.wifi && !d.access_point && d.card && std::string(d.free_words) == "28.4 GB free" && d.used_percent == 12 && std::string(d.ap_name) == "Followup-A1B2C3" && std::string(d.ap_address) == "192.168.4.1",
          "at rest: Wi-Fi on, the access point off, a card with 28.4 GB free at 12 %");
    Open();
    Click(P().access_point.root);
    Check(folloup::Settings().wifi && folloup::Settings().access_point, "the access point on sets Wi-Fi");
    Click(P().wifi.root);
    Check(!folloup::Settings().wifi && !folloup::Settings().access_point && !world::wifi.wifi_enabled, "Wi-Fi off clears the access point, and the service's radio is off");
    CardIn(false);
    Check(!folloup::Settings().card && folloup::Settings().free_words == nullptr && folloup::Settings().used_percent == 0, "with the card out: no card and no free words");
    const uint32_t before = folloup::Settings().format.generation;
    Click(P().format);
    world::DrawFrame();
    Check(!widgets::DialogOpen() && folloup::Settings().format.generation == before && !world::formatting, "with no card a format never starts");
    Ready();
    Open();
    StartFormatByTouch();
    const uint32_t started = folloup::Settings().format.generation;
    Check(folloup::Settings().format.phase == folloup::FormatPhase::kStarted && started == before + 1 && world::formatting, "a format starts: the generation up one, the card asked");
    Click(P().format);
    Check(!widgets::DialogOpen() && folloup::Settings().format.generation == started, "it starts once");
    router::PushRoute("cover");
    Settle();
    FormatSucceeds();
    Check(folloup::Settings().format.phase == folloup::FormatPhase::kSucceeded && folloup::Settings().format.generation == started + 1 && !folloup::Settings().format.told && std::string(folloup::Settings().free_words) == "32.0 GB free",
          "its outcome lands: the generation up, untold, the card all free");
    router::Pop();
    Settle();
    Check(folloup::Settings().format.told, "told once Settings is back on top");
}

// The live card (FOLLOUP_UI_PORT §19): Settings reads the card the status task read, Format SD asks it, and a change
// the status task reads is drawn at once on top, held under the dialog until it closes, and shown on return from a
// screen pushed over Settings. A 50 GiB card waits about 40 s.
uint64_t Tenths(int tenths_of_gib) { return static_cast<uint64_t>(tenths_of_gib) * kGiB / 10; }

void TestLiveCard()
{
    Ready();
    world::total_bytes = 50 * kGiB;
    world::free_bytes = Tenths(75);
    world::used_percent = 40;
    CardRead();
    Open();
    Check(TextOf(P().sd_free) == "7.5 GB free", "the card's words, as the status task read them");
    world::free_bytes = Tenths(74);
    CardRead();
    Check(TextOf(P().sd_free) == "7.4 GB free", "a change on top is drawn at once");
    Click(P().format);
    world::free_bytes = Tenths(73);
    CardRead();
    Check(widgets::DialogOpen() && TextOf(P().sd_free) == "7.4 GB free", "held while the dialog covers it");
    Click(DialogStop(0));
    Check(TextOf(P().sd_free) == "7.3 GB free", "drawn when the dialog closes");
    const uint32_t before = folloup::Settings().format.generation;
    Click(P().format);
    Click(DialogStop(1));
    world::DrawFrame();
    Check(folloup::Settings().format.generation == before + 1 && world::formatting && Disabled(P().format), "Format asks the card once, and the button waits");
    Check(ToastWords() == "Formatting SD card\xE2\x80\xA6 About 40 seconds. Nothing responds.",
          "the wait says the card's estimate (" + ToastWords() + ")");
    router::PushRoute("cover");
    Settle();
    world::free_bytes = 30 * kGiB;
    FormatEnds(storage_service::OperationPhase::kSucceeded);
    Check(lv_screen_active() != P().root && TextOf(P().sd_free) == "7.3 GB free", "not drawn under the cover");
    router::Pop();
    Settle();
    Check(TextOf(P().sd_free) == "30.0 GB free" && ToastWords() == "SD card formatted" && folloup::Settings().format.told,
          "back on top: the card's words and the outcome, told");
    Check(!fs::ShowIfStale(), "nothing left to draw");
    router::PopToRoot();
    Settle();
}

// Settings opened in the boot's window, after Home is up and before kReady installs Wi-Fi's table: the model has no
// radio and no access point's name, so the Wi-Fi row reads Off. The table installed, Settings on top is drawn again
// from it: Wi-Fi on, the access point named. Runs first: kReady runs once in a test's life.
void TestBootWindow()
{
    Open();
    Check(!folloup::Settings().wifi && std::string(folloup::Settings().ap_name).empty(), "before kReady: no radio and no access point's name");
    Check(!On(P().wifi) && TextOf(P().wifi.state) == "Off", "before kReady: the Wi-Fi row reads Off");
    world::board_up_only = false;
    world::Boot();  // kReady: Wi-Fi's table installed
    Settle();
    Check(lv_screen_active() == P().root, "Settings is still on top");
    Check(On(P().wifi) && TextOf(P().wifi.state) == "On", "once Wi-Fi's table is installed, Settings on top is drawn again: the Wi-Fi row reads On (" + TextOf(P().wifi.state) + ")");
    Check(std::string(folloup::Settings().ap_name) == "Followup-A1B2C3", "the access point is named");
    router::PopToRoot();
    Settle();
}

// An access point needs the radio: with the radio off and the service refusing to turn it on, a tap on Access point
// leaves it off, with no description under its row.
void TestAccessPointNeedsRadio()
{
    Ready();
    Open();
    Click(P().wifi.root);
    ServiceAnswers();
    Check(!On(P().wifi) && !folloup::Settings().wifi, "the radio is off");
    world::wifi_accept = false;
    Click(P().access_point.root);
    Check(!folloup::Settings().access_point && !On(P().access_point) && TextOf(P().access_point.state) == "Off",
          "the service refusing the radio, a tap on Access point leaves it off");
    Check(Hidden(P().description), "and no description shows under its row");
    Check(!On(P().wifi) && folloup::Status().wifi == widgets::WifiState::kOff, "the radio stays off, and the bar says Wi-Fi off");
    world::wifi_accept = true;
    router::PopToRoot();
    Settle();
}

// The access point's start the person asked fails (FOLLOUP_UI_PORT §19, The access point; the approved ap_fail_mock2): Settings on top draws the toggle Off and tells the error toast in
// the same pass, so the display refreshes once; under another screen or an overlay it stays silent and shows the toggle Off when it is back; an older event tells nothing; a format's
// wait under it is replaced and comes back, and a format's outcome keeps the glass.
const std::string kApFailed = "Access point didn\xE2\x80\x99t start. Try again.";

// The person turns the access point on, by touch (no ring) or by a key press (the ring on its toggle): the ask stands, the three lines show, the service has not answered.
void AccessPointAsked(bool by_keys)
{
    if (by_keys) {
        Ring(P().access_point.toggle);
        Flip(P().access_point.toggle);
    } else {
        Click(P().access_point.root);
    }
}

// The service says the start failed, as its handlers' task does, and LVGL's next passes run.
void AccessPointFails()
{
    world::wifi.access_point = false;
    world::WifiEvent(wifi_service::State::kIdle, "ACCESS_POINT_FAILED");
    Settle();
}

// By keys: the toggle's revert and the toast are one refresh, the ring stays on the toggle.
void TestAccessPointFailedByKeys()
{
    Ready();
    Open();
    AccessPointAsked(true);
    Check(On(P().access_point) && !Hidden(P().description) && !widgets::ToastShowing(), "the ask stands: the toggle On, its three lines shown, no toast");
    int bad = s_error, draws = widgets::ToastDraws();
    ResetDirty();
    AccessPointFails();
    Check(s_refreshes == 1, "the failure is ONE refresh of the glass: the toggle's revert and the toast together (" + N(s_refreshes) + " refreshes)");
    Check(!On(P().access_point) && TextOf(P().access_point.state) == "Off" && Hidden(P().description), "the toggle is back Off and its three lines are gone");
    Check(widgets::ToastShowing() && ToastWords() == kApFailed && widgets::ToastDraws() == draws + 1 && s_error == bad + 1,
          "the toast tells \"" + kApFailed + "\" once, with one error sound (" + ToastWords() + ", +" + N(s_error - bad) + " sounds)");
    const Box toast = Coords(widgets::ToastNow().box), toggle = Coords(P().access_point.toggle);
    Check(toast.y1 == 600 && toast.y2 == 695 && toast.x1 == 16 && toast.x2 == 463 && widgets::ToastLinesFor(ToastWords().c_str()) == 2,
          "the card stands where the mock draws it, 448 by 96 at y 600-695, two lines (" + N(toast.x1) + "," + N(toast.y1) + " to " + N(toast.x2) + "," + N(toast.y2) + ")");
    Check(lv_group_get_focused(G()) == P().access_point.toggle && Ringed(P().access_point.toggle) && toggle.y2 < toast.y1, "the ring stays on the toggle, which the card does not cover");
    Check(s_dirty_y1 <= toggle.y1 && s_dirty_y2 >= toast.y2, "the one refresh reaches the toggle's row and the card's foot (rows " + N(s_dirty_y1) + " to " + N(s_dirty_y2) + ")");
    SaveFrame("ap_fail_key");
    // No raiser: any press takes it away, the ring stays; the toggle asks again at OK.
    KeyDown();
    Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == P().access_point.toggle && Ringed(P().access_point.toggle) && !On(P().access_point),
          "a press takes the toast away, the ring stays on the toggle, the toggle stays Off");
    Flip(P().access_point.toggle);
    Check(On(P().access_point) && !Hidden(P().description) && !widgets::ToastShowing(), "OK on the toggle asks again: On, its three lines, no toast");
    // Told again, once more, for the new ask.
    bad = s_error;
    AccessPointFails();
    Check(widgets::ToastShowing() && ToastWords() == kApFailed && s_error == bad + 1, "a second failure is told again, once");
}

// By touch: no ring, the same toast.
void TestAccessPointFailedByTouch()
{
    Ready();
    Open();
    AccessPointAsked(false);
    const int bad = s_error;
    ResetDirty();
    AccessPointFails();
    Check(s_refreshes == 1 && widgets::ToastShowing() && ToastWords() == kApFailed && s_error == bad + 1 && !On(P().access_point) && !Ringed(P().access_point.toggle),
          "by touch: one refresh, the toast, one sound, the toggle Off, no ring");
    SaveFrame("ap_fail_touch");
}

// Another screen on top, or an overlay over Settings: nothing told, nothing sounded; back on Settings the toggle reads
// Off and no toast shows, then or after.
void TestAccessPointFailedCovered()
{
    Ready();
    Open();
    AccessPointAsked(false);
    router::PushRoute("cover");
    Settle();
    int bad = s_error;
    const int draws = widgets::ToastDraws();
    AccessPointFails();
    Check(!widgets::ToastShowing() && s_error == bad && widgets::ToastDraws() == draws, "under another screen the failure is silent: no toast, no sound");
    router::Pop();
    Settle();
    Check(!On(P().access_point) && Hidden(P().description) && !widgets::ToastShowing() && s_error == bad && widgets::ToastDraws() == draws,
          "back on Settings the toggle reads Off, and no toast shows");
    router::PushRoute("cover");
    Settle();
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing() && s_error == bad, "a later return tells nothing either");

    // An overlay over Settings (Format SD's dialog) is not Settings on top: silent, the toggle Off when it closes.
    Ready();
    Open();
    AccessPointAsked(false);
    fs::OpenFormatDialog();
    Settle();
    bad = s_error;
    AccessPointFails();
    Check(widgets::DialogOpen() && !widgets::ToastShowing() && s_error == bad, "under a dialog the failure is silent too");
    widgets::CloseDialog();
    Settle();
    Check(!On(P().access_point) && !widgets::ToastShowing() && s_error == bad, "the dialog closed: the toggle Off, no toast");
}

// An event older than the press carries no failure word: the ask stands and nothing is told.
void TestAccessPointFailedStale()
{
    Ready();
    Open();
    AccessPointAsked(false);
    const int bad = s_error;
    world::wifi.access_point = false;
    world::WifiEvent(wifi_service::State::kIdle);
    Settle();
    Check(On(P().access_point) && !widgets::ToastShowing() && s_error == bad, "a stale event: the toggle stays On, no toast, no sound");
    AccessPointFails();
    Check(!On(P().access_point) && ToastWords() == kApFailed && s_error == bad + 1, "the failure after it is told once");
}

// A format's toast and the failure: a standing wait is replaced and back after the press; a standing outcome, told
// only once, keeps the glass, even one drawn in the failure's own refresh.
void TestAccessPointFailedFormat()
{
    Ready();
    Open();
    StartFormatByTouch();
    Check(ToastWords() == kWait25 && Disabled(P().format), "a format runs, its wait told");
    AccessPointAsked(false);
    int bad = s_error;
    AccessPointFails();
    Check(ToastWords() == kApFailed && s_error == bad + 1 && Disabled(P().format) && !On(P().access_point), "the failure replaces the wait toast, once, with one sound; Format SD stays disabled");
    KeyDown();
    Check(ToastWords() == kWait25 && Disabled(P().format) && widgets::DisabledReason(P().format) == widgets::ToastNow().words, "the press takes it away and the wait shows again, Format SD's reason");
    FormatSucceeds();

    // A format's outcome toast stands when the failure comes: replaced, and not told again after.
    Ready();
    Open();
    StartFormatByTouch();
    FormatSucceeds();
    Check(ToastWords() == "SD card formatted", "the format's outcome is told");
    AccessPointAsked(false);
    bad = s_error;
    AccessPointFails();
    Check(ToastWords() == "SD card formatted" && s_error == bad && !On(P().access_point),
          "the format's outcome, told only once, keeps the toast: no error sound, the toggle Off");
    KeyDown();
    Check(!widgets::ToastShowing() && !Disabled(P().format), "the press takes it away and nothing returns");

    // The format ends and the start fails before LVGL's next pass: the outcome is drawn as it lands, and the failure
    // after it in the same refresh leaves it.
    Ready();
    Open();
    StartFormatByTouch();
    AccessPointAsked(false);
    bad = s_error;
    const int done = s_success;
    world::wifi.access_point = false;
    world::WifiEvent(wifi_service::State::kIdle, "ACCESS_POINT_FAILED");
    world::free_bytes = 32 * kGiB;
    world::used_percent = 1;
    world::formatting = false;
    world::FormatStep(storage_service::OperationPhase::kSucceeded, ESP_OK);
    world::Poll();
    Settle();
    Check(ToastWords() == "SD card formatted" && s_success == done + 1 && s_error == bad && !On(P().access_point),
          "an outcome drawn in the failure's pass keeps the toast: told once, no error sound, the toggle Off (" +
              ToastWords() + ")");
}

void TestAccessPointFailed()
{
    TestAccessPointFailedByKeys();
    TestAccessPointFailedByTouch();
    TestAccessPointFailedCovered();
    TestAccessPointFailedStale();
    TestAccessPointFailedFormat();
}

// --- The Gemini key's news (FOLLOUP_UI_PORT §19, The Gemini key's news) -------------------------------------------------------------------------------
//
// The setup page stores or erases the key through gemini_service (its stand-in here is the service's own in what it sets and tells), Google answers the check, and live_gemini raises the news on
// LVGL's next pass; Settings tells it as the kit's Toast, with the toast's own sound. Everything is driven through those services, never by calling Settings.

const std::string kKeySaved = "Gemini key saved";
const std::string kKeyDeleted = "Gemini key deleted";
const std::string kKeyRefused = "Gemini didn\xE2\x80\x99t accept the key. Check it on the setup page.";

const void *ToastMark() { return widgets::ToastNow().mark != nullptr ? lv_image_get_src(widgets::ToastNow().mark) : nullptr; }
bool ToastIsDone() { return ToastMark() == &widgets_mark_glyph_toast_done; }
bool ToastIsInfo() { return ToastMark() == &widgets_mark_glyph_toast_info; }
bool ToastIsWarning() { return ToastMark() == &widgets_mark_glyph_toast_warning; }

// The setup page saves a key, the page deletes it, Google answers the check: the service tells each, and LVGL's passes run.
void KeySaves()
{
    (void)gemini_service::SetApiKey("a key");
    Settle();
}
void KeyDeletes()
{
    (void)gemini_service::ClearStoredApiKey();
    Settle();
}
void GoogleAnswers(world::GeminiAnswer answer)
{
    world::GeminiAnswers(answer);
    Settle();
}

// The key erased, under another screen so the news is dropped, and the world back to no key, so the next scenario starts as the first did (live_gemini keeps what it saw of the key across Ready()).
void KeyForgotten()
{
    if (widgets::DialogOpen()) widgets::CloseDialog();
    router::PushRoute("cover");
    Settle();
    if (world::gemini_configured) {
        KeyDeletes();
    }
    router::PopToRoot();
    Settle();
}

// A key already stored when a scene opens, with no toast standing and no ring: stored under another screen, where the news is dropped, and Settings on top again. `accepted`: Google has answered yes.
void KeyStoredQuietly(bool accepted)
{
    router::PushRoute("cover");
    Settle();
    KeySaves();
    if (accepted) {
        GoogleAnswers(world::GeminiAnswer::kAccepted);
    }
    router::Pop();
    Settle();
}

// What a key's news did on the glass since `Marks`: the toast drawn, the sounds.
struct Marks {
    int ok = s_success, bad = s_error, draws = widgets::ToastDraws();
    int Ok() const { return s_success - ok; }
    int Bad() const { return s_error - bad; }
    int Draws() const { return widgets::ToastDraws() - draws; }
};

void TestKeySaved()
{
    Ready();
    AccessPointByTap(true);  // the phone is on the access point: the only state a key arrives in
    SaveFrame("key_rest");
    const Marks before;
    ResetDirty();
    KeySaves();
    Check(widgets::ToastShowing() && ToastWords() == kKeySaved && ToastIsDone(), "a key stored: the done toast \"" + kKeySaved + "\" (" + ToastWords() + ")");
    Check(before.Draws() == 1 && before.Ok() == 1 && before.Bad() == 0, "told once, with one success sound (draws " + N(before.Draws()) + ", +" + N(before.Ok()) + " success, +" + N(before.Bad()) + " error)");
    const Box box = Coords(widgets::ToastNow().box);
    Check(box.x1 == 16 && box.y1 == 632 && box.x2 == 463 && box.y2 == 695 && widgets::ToastLinesFor(ToastWords().c_str()) == 1,
          "one line, where the draft stands: 448 by 64 at 16,632 (" + N(box.x1) + "," + N(box.y1) + " to " + N(box.x2) + "," + N(box.y2) + ")");
    Check(s_refreshes == 1 && s_dirty_y2 >= box.y2, "the news and the bar's star going out with the key are ONE refresh of the glass (" + N(s_refreshes) + ")");
    Check(!folloup::Status().gemini_ready && folloup::Settings().key.kind == folloup::KeyNewsKind::kSaved && folloup::Settings().key.told, "the star is off until Google answers, and the news is told");
    SaveFrame("key_saved_checking");
    // Google accepts: the star shows, and nothing is told or sounded.
    const Marks accepted;
    GoogleAnswers(world::GeminiAnswer::kAccepted);
    Check(folloup::Status().gemini_ready && ToastWords() == kKeySaved && accepted.Draws() == 0 && accepted.Ok() == 0 && accepted.Bad() == 0, "Google accepting the key shows the star only: no toast, no sound");
    SaveFrame("key_saved");
    KeyDown();
    Check(!widgets::ToastShowing(), "a press takes the toast away");
    // A key stored over a key stored is news again.
    const Marks again;
    KeySaves();
    Check(ToastWords() == kKeySaved && again.Draws() == 1 && again.Ok() == 1, "a key stored over a key stored is told again, once, with its sound");
    KeyForgotten();
}

void TestKeyDeleted()
{
    Ready();
    AccessPointByTap(true);
    KeyStoredQuietly(true);
    Check(!widgets::ToastShowing() && folloup::Status().gemini_ready && folloup::Settings().key.kind == folloup::KeyNewsKind::kSaved && folloup::Settings().key.told, "a key stands, accepted, and no toast");
    const Marks before;
    ResetDirty();
    KeyDeletes();
    Check(widgets::ToastShowing() && ToastWords() == kKeyDeleted && ToastIsInfo(), "a key erased: the info toast \"" + kKeyDeleted + "\" (" + ToastWords() + ")");
    Check(before.Draws() == 1 && before.Ok() == 1 && before.Bad() == 0, "told once, with the success sound (info sounds success) (+" + N(before.Ok()) + " success, +" + N(before.Bad()) + " error)");
    const Box box = Coords(widgets::ToastNow().box);
    Check(box.x1 == 16 && box.y1 == 632 && box.x2 == 463 && box.y2 == 695 && widgets::ToastLinesFor(ToastWords().c_str()) == 1, "one line, 448 by 64 at 16,632");
    Check(s_refreshes == 1, "one refresh of the glass (" + N(s_refreshes) + ")");
    Check(!folloup::Status().gemini_ready, "the star goes with the key");
    SaveFrame("key_deleted");
    // Erasing with no key stored tells nothing.
    KeyDown();
    const Marks none;
    KeyDeletes();
    Check(!widgets::ToastShowing() && none.Draws() == 0 && none.Ok() == 0, "erasing no key is no news");
    KeyForgotten();
}

void TestKeyRefused()
{
    Ready();
    AccessPointByTap(true);
    KeyStoredQuietly(false);
    const Marks before;
    ResetDirty();
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && ToastIsWarning(), "Google refuses the key: the error toast, the warning mark (" + ToastWords() + ")");
    Check(before.Draws() == 1 && before.Bad() == 1 && before.Ok() == 0, "told once, with the error sound (+" + N(before.Bad()) + " error, +" + N(before.Ok()) + " success)");
    const Box box = Coords(widgets::ToastNow().box);
    Check(box.x1 == 16 && box.y1 == 568 && box.x2 == 463 && box.y2 == 695 && widgets::ToastLinesFor(ToastWords().c_str()) == 3,
          "three lines, where the draft stands: 448 by 128 at 16,568 (" + N(box.x1) + "," + N(box.y1) + " to " + N(box.x2) + "," + N(box.y2) + ")");
    Check(s_refreshes == 1, "one refresh of the glass (" + N(s_refreshes) + ")");
    SaveFrame("key_refused");
    // The same refusal heard again is not told again; a press takes it away and nothing returns.
    const Marks again;
    world::GeminiEvent();
    Settle();
    Check(again.Draws() == 0 && again.Bad() == 0, "the same refusal in another event is not told twice");
    KeyDown();
    Check(!widgets::ToastShowing(), "a press takes it away");
    // The ring on Format SD, which the three-line toast covers, comes off while it stands and the focus stays (the kit's rule).
    KeyDeletes();
    KeySaves();
    KeyDown();
    Ring(P().format);
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && lv_group_get_focused(G()) == P().format && !Ringed(P().format), "the ring on Format SD comes off under the toast, the focus stays");
    KeyDown();
    Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == P().format, "and the press takes the toast away, the focus where it was");
    KeyForgotten();
}

// A no-answer, a 429 or a 5xx says nothing of the key, and Google accepting is the star's alone.
void TestKeyNoNews()
{
    Ready();
    AccessPointByTap(true);
    KeySaves();
    KeyDown();
    const Marks marks;
    GoogleAnswers(world::GeminiAnswer::kNone);
    Check(!widgets::ToastShowing() && marks.Draws() == 0 && marks.Ok() == 0 && marks.Bad() == 0, "no answer, a 429 or a 5xx: no toast, no sound");
    GoogleAnswers(world::GeminiAnswer::kAccepted);
    Check(!widgets::ToastShowing() && folloup::Status().gemini_ready && marks.Draws() == 0 && marks.Ok() == 0 && marks.Bad() == 0, "accepted: the star, no toast, no sound");
    KeyForgotten();
}

// Under another screen, a saved and a deleted are dropped and a refusal is held and told once, when Settings is next on top.
void TestKeyCovered()
{
    Ready();
    Open();
    router::PushRoute("cover");
    Settle();
    Marks marks;
    KeySaves();
    Check(!widgets::ToastShowing() && marks.Draws() == 0 && marks.Ok() == 0 && marks.Bad() == 0, "under another screen a saved key is silent");
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing() && marks.Draws() == 0 && marks.Ok() == 0, "and back on Settings it is not told: dropped");
    router::PushRoute("cover");
    Settle();
    KeyDeletes();
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing() && marks.Draws() == 0 && marks.Ok() == 0, "an erased key under another screen is dropped too");

    KeySaves();  // on top again: told
    KeyDown();
    marks = Marks();
    router::PushRoute("cover");
    Settle();
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(!widgets::ToastShowing() && marks.Bad() == 0, "under another screen a refusal is silent");
    router::Pop();
    Settle();
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && ToastIsWarning() && marks.Bad() == 1, "back on Settings the held refusal is told, with its sound (+" + N(marks.Bad()) + ")");
    KeyDown();
    router::PushRoute("cover");
    Settle();
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing() && marks.Bad() == 1, "and once: the next return tells nothing");
    Open();
    Check(!widgets::ToastShowing() && marks.Bad() == 1, "nor does Settings built again");
    KeyForgotten();

    // Settings not built at all: Home on top. The refusal waits for the first time Settings opens.
    Ready();
    KeySaves();
    marks = Marks();
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(fs::Root() == nullptr && marks.Bad() == 0 && marks.Ok() == 0, "with Settings not built the refusal is silent");
    Open();
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && marks.Bad() == 1, "Settings opened tells the held refusal, once");
    KeyForgotten();

    // A refusal held, then the key erased: the news of a key that is gone is dropped, and nothing is told when Settings opens.
    Ready();
    KeySaves();
    GoogleAnswers(world::GeminiAnswer::kRefused);
    marks = Marks();
    KeyDeletes();
    Open();
    Check(!widgets::ToastShowing() && marks.Bad() == 0 && marks.Ok() == 0, "a key erased after its refusal was held: nothing is told, the news is the key gone");
    KeyForgotten();
}

// Under a dialog Settings is not on top: a saved is dropped, and a refusal waits and is told when the dialog closes.
void TestKeyUnderDialog()
{
    Ready();
    Open();
    fs::OpenFormatDialog();
    Settle();
    Marks marks;
    KeySaves();
    Check(widgets::DialogOpen() && !widgets::ToastShowing() && marks.Ok() == 0, "under a dialog a saved key is silent");
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(widgets::DialogOpen() && !widgets::ToastShowing() && marks.Bad() == 0, "under a dialog a refusal is silent");
    widgets::CloseDialog();
    Settle();
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && marks.Bad() == 1, "the dialog closed: the held refusal is told, once");
    KeyForgotten();
    // A dialog closed after a dropped saved tells nothing.
    Ready();
    Open();
    fs::OpenFormatDialog();
    Settle();
    marks = Marks();
    KeySaves();
    widgets::CloseDialog();
    Settle();
    Check(!widgets::ToastShowing() && marks.Ok() == 0, "the dialog closed after a saved key: nothing told");
    KeyForgotten();
}

// A format running or its outcome standing keeps the glass: the key's refusal waits, told once the press takes the
// outcome away, and a saved is dropped.
void TestKeyDuringFormat()
{
    Ready();
    Open();
    StartFormatByTouch();
    Check(ToastWords() == kWait25 && Disabled(P().format), "a format runs, its wait told");
    Marks marks;
    KeySaves();
    Check(ToastWords() == kWait25 && marks.Ok() == 0, "a key stored during the format: the wait stays, nothing sounds");
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(ToastWords() == kWait25 && marks.Bad() == 0 && Disabled(P().format), "a refusal during the format waits: the wait stays, no error sound");
    FormatSucceeds();
    Check(ToastWords() == "SD card formatted" && marks.Ok() == 1 && marks.Bad() == 0, "the format's outcome is told, once, and the refusal still waits");
    KeyDown();
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && marks.Bad() == 1,
          "the press that takes the outcome away tells the held refusal in its place, with the error sound");
    KeyDown();
    Check(!widgets::ToastShowing() && marks.Bad() == 1, "the next press takes it away, and it is told no more");
    Open();
    Check(!widgets::ToastShowing() && marks.Bad() == 1, "Settings opened again tells nothing");
    KeyForgotten();
}

void TestKeyNews()
{
    TestKeySaved();
    TestKeyDeleted();
    TestKeyRefused();
    TestKeyNoNews();
    TestKeyCovered();
    TestKeyUnderDialog();
    TestKeyDuringFormat();
}

void RunChecks()
{
    TestBootWindow();
    TestAccessPointNeedsRadio();
    TestLayout();
    TestRings();
    TestAccessPoint();
    TestAccessPointFailed();
    TestKeyNews();
    TestPasswordLeavesTheGlass();
    TestToggles();
    TestStorage();
    TestWalk();
    TestRows();
    TestFormatNoCard();
    TestFormatConfirm();
    TestFormatWait();
    TestFormatDone();
    TestFormatFailed();
    TestFormatCardGone();
    TestRingUnderToast();
    TestOutcomeUnderCover();
    TestFooterTile();
    TestModel();
    TestLiveCard();
}

}  // namespace

int main()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("settings test: LVGL took no more memory\n");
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
        std::printf("settings test: ui or the router did not start\n");
        return 1;
    }
    app_hooks::OnHomeBuilt(folloup::home::Build);
    app_hooks::OnHomeEntered(folloup::home::Enter);
    // The live model installs its boot steps before the hooks are sealed, as the firmware's features do; each test then
    // boots it again over its own world (Ready). The first boot stops after kBoardUp, as the device stands with Home
    // up and Wi-Fi's table not yet installed (TestBootWindow).
    world::Reset();
    world::board_up_only = true;
    world::Boot();
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("settings test: home did not build\n");
        return 1;
    }
    // A stand-in route, `cover`, is an empty screen a test pushes over Settings; the Wi-Fi route's stand-in is the Wi-Fi tile's.
    static const router::Route kRoutes[] = {{"settings", router::NoParam<fs::Make>}, {"cover", router::NoParam<StandIn>}, {"settings.wifi", router::NoParam<StandIn>},
                                            {"welcome", router::NoParam<folloup::welcome::Make>}};
    router::AddRoutes({kRoutes, 4});
    Settle();
    mkdir("build/host/settings", 0755);
    s_geo = std::fopen("build/host/settings/geometry.jsonl", "w");

    RunChecks();
    if (s_geo != nullptr) {
        std::fclose(s_geo);
    }
    std::printf("settings test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
