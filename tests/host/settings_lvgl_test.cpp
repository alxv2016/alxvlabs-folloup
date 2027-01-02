// Host test of Settings (components/folloup/settings.cpp) on LVGL's real objects, the real fonts, the real widgets, the real router and the kit's Toast and Dialog, on the computer with no
// board: every state the approved draft draws — at rest, the Wi-Fi toggle ringed, Wi-Fi off, the access point on with its network and address under its row, Mic off, the page at its end,
// no card, each button ringed, the confirm dialog, the wait, each outcome — drawn as the glass draws it, partial and full, to build/host/settings/*.pgm for the gate-2 sheet beside the
// approved mock, and what must hold of them: the column and its gaps, the walk (the old Settings' controls and Voice's two, then the footer) and where it opens, the two Network toggles and
// their coupling, the Voice toggles and what Mic off disables (TestVoice), the page's move by rows, by key and by swipe, with its indicator (TestTurn), the storage status, Format SD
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
#include <utility>
#include <vector>

#include "app_hooks.h"
#include "design_tokens.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/archive_news.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/greetings.h"
#include "../../components/folloup/hands_free.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/lock_screen.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/news.h"
#include "../../components/folloup/record.h"
#include "../../components/folloup/settings.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/welcome.h"
#include "language/language.h"
#include "language/strings.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/language_choice.h"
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
int s_success = 0, s_error = 0, s_at_end = 0;
int s_unlocks = 0;                    // sound.unlock's cues
uint32_t s_unlock_ms = 0, s_error_ms = 0;  // LVGL's clock at the last unlock and the last error cue: the buzzer keeps only the latest request
int s_voice_stores = 0;                          // how many times Settings had the voice settings kept
folloup::VoiceData s_voice_stored = {true, true};  // what was kept last
bool s_voice_refuses = false;                      // the store answers false and keeps nothing, as a refused NVS write
bool s_listening = false;                          // what the wake word's listener was last asked
bool s_heard = false;                              // the phrase heard since the last look, taken by it
bool s_full_asked = false;                         // RequestFull since the last frame: the next frame is a full refresh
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
void RequestFull() { s_full_asked = true; }
void PlayCue(Cue cue)
{
    s_success += cue == Cue::kSuccess;
    s_error += cue == Cue::kError;
    s_at_end += cue == Cue::kAtEnd;
    s_unlocks += cue == Cue::kUnlock;
    s_unlock_ms = cue == Cue::kUnlock ? s_ms : s_unlock_ms;
    s_error_ms = cue == Cue::kError ? s_ms : s_error_ms;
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
int s_frames = 0;     // of those, the cycles whose frame differs from the one before: the display sends no frame identical to the glass
int s_full_frames = 0;  // of those frames, the full refreshes: RequestFull asked before each
int s_last_full = 0;    // which of those frames, counted from 1, was the last full one; 0 for none
uint8_t s_sent[kW * kH];
void ResetDirty()
{
    s_dirty_y1 = kH;
    s_dirty_y2 = -1;
    s_refreshes = 0;
    s_frames = 0;
    s_full_frames = 0;
    s_last_full = 0;
    s_full_asked = false;
    std::memcpy(s_sent, s_l8, sizeof s_sent);
}
void Flush(lv_display_t *display, const lv_area_t *area, uint8_t *)
{
    s_dirty_y1 = std::min<int>(s_dirty_y1, area->y1);
    s_dirty_y2 = std::max<int>(s_dirty_y2, area->y2);
    s_refreshes += lv_display_flush_is_last(display) ? 1 : 0;
    if (lv_display_flush_is_last(display) && std::memcmp(s_l8, s_sent, sizeof s_sent) != 0) {
        ++s_frames;
        if (s_full_asked) {
            ++s_full_frames;
            s_last_full = s_frames;
            s_full_asked = false;
        }
        std::memcpy(s_sent, s_l8, sizeof s_sent);
    }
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
    boxes.Add("page", p.view.frame);
    boxes.Add("h_network", p.h_network);
    boxes.Add("h_voice", p.h_voice);
    boxes.Add("mic", p.mic.root);
    boxes.Add("mic_label", p.mic.label);
    boxes.Add("mic_state", p.mic.state);
    boxes.Add("mic_toggle", p.mic.toggle);
    boxes.Add("voice_rule", p.voice_rule);
    boxes.Add("wake", p.wake_word.root);
    boxes.Add("wake_label", p.wake_word.label);
    boxes.Add("wake_state", p.wake_word.state);
    boxes.Add("wake_toggle", p.wake_word.toggle);
    boxes.Add("wake_reason", p.wake_word.reason);
    boxes.Add("lane", p.view.indicator.lane);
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
    boxes.Add("archive", p.archive);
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
void PollAfter(int seconds);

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
    s_voice_refuses = false;
    folloup::SetMic(true);  // a new Sticky's
    folloup::SetWakeWord(true);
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

// A finger dragged up (`dir` +1, the next position) or down (-1) across the page from `y`, and lifted.
void Finger(int32_t x, int32_t y, bool down);
void Swipe(int dir, int32_t y = 500, int32_t x = 240)
{
    const int32_t travel = -dir * 220;
    Finger(x, y, true);
    for (int i = 1; i <= 8; ++i) {
        Finger(x, y + travel * i / 8, true);
    }
    Finger(x, y + travel, false);
    Settle();
}

// The page at Storage, as a finger turns to it; nothing when it stands there.
void ShowStorageBySwipe()
{
    if (widgets::SectionViewPosition(fs::PartsNow().view) == 0) {
        Swipe(+1);
    }
}

// Format SD pressed and its dialog's Format, as touch presses them (no ring), and the wait's frame drawn, so the card is
// asked: a format runs.
void StartFormatByTouch()
{
    ShowStorageBySwipe();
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

// The page one section down, Network at its top and Scan files on the glass, as a walk to Wake word leaves it: the
// focus on Mic, no ring.
void NetworkAtTop()
{
    lv_group_focus_obj(fs::PartsNow().wake_word.toggle);
    Settle();
    lv_group_focus_obj(fs::PartsNow().mic.toggle);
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

// DOWN (LV_KEY_NEXT) or UP (LV_KEY_PREV) pressed and released through the keypad, as the buttons are: the router's hook reads it first, then
// LVGL moves the focus, so a move shows the ring as a key's move does.
uint32_t s_key = 0;
bool s_key_down = false;
void ReadKey(lv_indev_t *indev, lv_indev_data_t *data)
{
    data->key = s_key;
    data->state = s_key_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (s_key_hook != nullptr) {
        s_key_hook(indev, data);
    }
}
void PressKey(uint32_t key)
{
    s_key = key;
    for (const bool down : {true, false}) {
        s_key_down = down;
        s_ms += 10;
        lv_indev_read(s_keys);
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

// Which of the places the page can stand at it stands at, and how far down the page that is, px.
int Position() { return widgets::SectionViewPosition(P().view); }
int Offset() { return lv_obj_get_scroll_y(P().view.root); }
// The scroll indicator's black thumb and the glass's lane, in the glass's coordinates.
Box Thumb() { return Coords(P().view.indicator.thumb); }

// The column at rest: the title at the column's x `md` under the bar, the page under it to the footer; at the top Network's and Voice's two toggle rows each, each by its gap, Storage under
// them with Setup guide cut at the foot; the lane.
void TestLayout()
{
    Ready();
    Open();
    const fs::Parts p = P();
    Check(router::Depth() == 2 && p.root != nullptr, "Settings is on top of Home");
    const Box title = Coords(p.title), band = Coords(p.view.frame);
    Check(TextOf(p.title) == "Settings" && title.x1 == 24 && title.y1 == 60 && title.H() == 48, "the title stands at the column's x, 24, `md` under the status bar at y 60 (" + N(title.x1) + ", " + N(title.y1) + ")");
    Check(band.x1 == 24 && band.y1 == 108 && band.W() == 432 && band.y2 + 1 == Coords(p.footer).y1 && band.y1 == title.y2 + 1, "the page stands from the title's foot, 108, to the footer's top (" + N(band.y1) + ".." + N(band.y2) + ")");
    // The Language section: its heading `lg` under the title and, `xs` under the heading, the field alone, which the
    // heading names (APP_ARCHITECTURE §13).
    const Box hl = Coords(p.h_language), field = Coords(p.language->field);
    Check(TextOf(Child(p.h_language, 0)) == "Language" && hl.x1 == 24 && hl.y1 == 108 && hl.H() == 56, "the Language heading stands at x 24, `lg` under the title (y " + N(hl.y1) + ")");
    Check(field.x1 == 24 && field.W() == 432 && field.H() == 64 && field.y1 == 168 && field.y2 == 231, "the field stands `xs` under its heading, 432 by 64, at y 168 to 231 (" + N(field.y1) + ", " + N(field.W()) + " by " + N(field.H()) + ")");
    Check(TextOf(p.language->value) == "English" && lv_obj_get_child_count(p.language->frame) == 2 && Hidden(Child(p.language->field, 0)), "it reads the language shown, and no name of its own");
    // The Network group: the heading `lg` under the field, the rows straight under it.
    const Box hn = Coords(p.h_network), wifi = Coords(p.wifi.root), ap = Coords(p.access_point.root);
    Check(TextOf(Child(p.h_network, 0)) == "Network" && hn.x1 == 24 && hn.y1 == 232 && hn.H() == 56, "the Network heading stands at x 24, its room `lg` 24 under the field and its line 32 (y " + N(hn.y1) + ", " + N(hn.H()) + " tall)");
    const Box hn_words = Coords(Child(p.h_network, 0));
    Check(hn_words.x1 == 24 && lv_obj_get_style_pad_left(Child(p.h_network, 0), LV_PART_MAIN) == 0 && lv_obj_get_style_pad_top(Child(p.h_network, 0), LV_PART_MAIN) == dt::kSpacingLg,
          "its words begin 24 under the field's foot, at the column's x (" + N(hn_words.x1) + ", " + N(hn_words.y1) + ")");
    Check(wifi.x1 == 24 && wifi.W() == 432 && wifi.H() == 64 && wifi.y1 == 288 && ap.x1 == 24 && ap.W() == 432 && ap.H() == 64 && ap.y1 == 352,
          "the Wi-Fi row stands at y 288 and the Access point row at 352, each 432 by 64 (" + N(wifi.y1) + ", " + N(ap.y1) + ")");
    Check(TextOf(p.wifi.label) == "Wi-Fi" && TextOf(p.wifi.state) == "On" && On(p.wifi) && TextOf(p.access_point.label) == "Access point" && TextOf(p.access_point.state) == "Off" && !On(p.access_point),
          "the rows read Wi-Fi On and Access point Off");
    const Box rule = Coords(p.rule);
    Check(rule.x1 == 28 && rule.x2 == 451 && rule.H() == 2 && rule.y1 == ap.y1 - 1, "the rule is a hairline `xs` in from the column's sides, over the rows' shared edge (" + N(rule.x1) + ".." + N(rule.x2) + ", y " + N(rule.y1) + ")");
    Check(Hidden(p.description), "the access point is off, so its description is not shown");
    // Voice: its heading `lg` under the Access point row, the two rows straight under it.
    const Box hv = Coords(p.h_voice), mic = Coords(p.mic.root), wake = Coords(p.wake_word.root), vrule = Coords(p.voice_rule);
    Check(TextOf(Child(p.h_voice, 0)) == "Voice" && hv.x1 == 24 && hv.y1 == ap.y2 + 1 && hv.y1 == 416 && lv_obj_get_style_pad_top(Child(p.h_voice, 0), LV_PART_MAIN) == dt::kSpacingLg,
          "the Voice heading stands `lg` 24 under the Access point row, from y 416 (" + N(hv.y1) + ")");
    Check(mic.x1 == 24 && mic.W() == 432 && mic.H() == 64 && mic.y1 == 472 && wake.W() == 432 && wake.H() == 64 && wake.y1 == 536, "Mic stands at y 472 and Wake word at 536, each 432 by 64 (" + N(mic.y1) + ", " + N(wake.y1) + ")");
    Check(TextOf(p.mic.label) == "Mic" && TextOf(p.mic.state) == "On" && On(p.mic) && TextOf(p.wake_word.label) == "Wake word" && TextOf(p.wake_word.state) == "On" && On(p.wake_word),
          "the rows read Mic On and Wake word On, a new Sticky's");
    Check(vrule.x1 == 28 && vrule.x2 == 451 && vrule.H() == 2 && vrule.y1 == wake.y1 - 1, "the same hairline stands between them (y " + N(vrule.y1) + ")");
    Check(Hidden(p.wake_word.reason), "no reason under Wake word while Mic is on");
    // Storage follows at once: the page is one column, the card's status is cut by its foot and Scan files is past it.
    Check(Coords(p.h_storage).y1 == 600 && Coords(p.scan).y1 == 732 && Coords(p.scan).y1 > band.y2 &&
              Coords(p.sd_icon).y1 < band.y2,
          "Storage stands under Voice from y 600, the card's status under it and Scan files past the foot (" +
              N(Coords(p.h_storage).y1) + ", " + N(Coords(p.scan).y1) + ")");
    Check(mic.y1 - ap.y2 - 1 == 56&& Coords(p.wifi.toggle).W() == 72 && Coords(p.wifi.toggle).H() == 32 && Coords(p.wifi.toggle).x2 == 455 && Coords(p.wifi.toggle).y1 == wifi.y1 + 16,
          "the toggle is 72 by 32 at the column's right edge, 16 over and under it");
    // The lane: seven places to stand, the thumb at the top end, x 467 to 474, 248 long, centred on the view.
    const Box lane = Coords(p.view.indicator.lane);
    Check(widgets::SectionViewPositions(p.view) == 7 && Position() == 0 && Offset() == 0 &&
              !Hidden(p.view.indicator.lane),
          "seven places to stand, at the top one (" + N(widgets::SectionViewPositions(p.view)) + ")");
    Check(lane.x1 == 467 && lane.W() == 8 && lane.H() == 248 && lane.y1 == 282 && Thumb().y1 == 282 &&
              Thumb().y2 == 434,
          "the lane at x 467, 248 long from y 282, the thumb at y 282-434 (" + N(lane.x1) + ", " + N(lane.y1) + ", " +
              N(Thumb().y1) + "-" + N(Thumb().y2) + ")");
    SaveFrame("g1_rest");
}

// The rows of the glass from the title's foot up to the page's top: the ring's room over the view, where nothing of the page may show.
std::vector<uint8_t> OverPage()
{
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    return std::vector<uint8_t>(s_l8 + 100 * kW, s_l8 + 108 * kW);
}

// The end of the page, four item steps down: Network has left, Mic stands at the top and Storage whole under the Voice
// rows: 12 to the status, 16 to Scan files, to Archive recordings and to Format SD, 12 to Setup guide.
void TestLayoutStorage()
{
    Ready();
    Open();
    const fs::Parts p = P();
    const Box band = Coords(p.view.frame), lane = Coords(p.view.indicator.lane);
    const std::vector<uint8_t> over = OverPage();
    Swipe(+1);
    Check(Position() == 6 && Offset() == 364 && Thumb().y2 == lane.y2,
          "a swipe up stands the page at its end, 364 down, the thumb at the lane's foot (" + N(Offset()) + ", " +
              N(Thumb().y1) + ")");
    const Box hs = Coords(p.h_storage), icon = Coords(p.sd_icon), bar = Coords(p.sd_bar.root),
              label = Coords(p.sd_label), fr = Coords(p.sd_free), scan = Coords(p.scan), arch = Coords(p.archive),
              fmt = Coords(p.format), setup = Coords(p.setup_guide);
    Check(hs.y1 == 236 && hs.y1 == Coords(p.wake_word.root).y2 + 1 &&
              lv_obj_get_style_pad_top(Child(p.h_storage, 0), LV_PART_MAIN) == dt::kSpacingLg,
          "the Storage heading stands `lg` 24 under the Wake word row, from y 236 (" + N(hs.y1) + ")");
    Check(lv_obj_get_style_opa(p.h_network, LV_PART_MAIN) == LV_OPA_TRANSP && OverPage() == over, "what has gone off the top is not drawn: the title's foot is as at the top");
    Check(Coords(p.mic.root).y1 == 108 && lv_obj_get_style_opa(p.mic.root, LV_PART_MAIN) == LV_OPA_COVER &&
              lv_obj_get_style_opa(p.h_voice, LV_PART_MAIN) == LV_OPA_TRANSP,
          "Mic stands at the page's top, the Voice heading gone off it");
    Check(scan.y1 == 368 && arch.y1 == 448 && fmt.y1 == 528 && setup.y1 == 604 && setup.y2 == 667,
          "Scan files at y 368, Archive recordings at 448, Format SD at 528 and Setup guide at 604 to 667 (" +
              N(scan.y1) + ", " + N(arch.y1) + ", " + N(fmt.y1) + ", " + N(setup.y1) + ")");
    const int status_y = hs.y2 + 1 + dt::kSpacingStepGap;
    Check(bar.y1 == status_y && bar.x1 == 24 + 44 + 4 && bar.x2 == 455 && bar.H() == 12, "the bar stands `step-gap` 12 under the heading, `xs` after the glyph's 44 px box, to the column's right edge (" + N(bar.x1) + ".." + N(bar.x2) + ", y " + N(bar.y1) + ")");
    Check(icon.W() == 26 && icon.H() == 34 && icon.x1 == 24 + (44 - 26) / 2 && icon.y1 == status_y + (48 - 34) / 2, "the SD card glyph, 26 by 34, is centred in its 44 box and the status's 48 (" + N(icon.x1) + ", " + N(icon.y1) + ")");
    Check(TextOf(p.sd_label) == "SD card" && label.x1 == bar.x1 && label.y1 == bar.y2 + 1 + dt::kSpacingXs && label.H() == 32, "\"SD card\" stands under the bar's left, `xs` 4 down, on a 32 px line");
    Check(TextOf(p.sd_free) == "28.4 GB free" && fr.x2 == 455 && fr.y1 == label.y1, "\"28.4 GB free\" ends at the column's right edge on the same line (" + TextOf(p.sd_free) + ")");
    Check(scan.x1 == 24 && scan.W() == 432 && scan.H() == 64 && scan.y1 == status_y + 48 + dt::kSpacingMd,
          "Scan files stands `md` 16 under the status, the column wide (y " + N(scan.y1) + ")");
    Check(arch.x1 == 24 && arch.W() == 432 && arch.H() == 64 && arch.y1 == scan.y2 + 1 + dt::kSpacingMd,
          "Archive recordings stands `md` 16 under it (y " + N(arch.y1) + ")");
    Check(fmt.x1 == 24 && fmt.W() == 432 && fmt.H() == 64 && fmt.y1 == arch.y2 + 1 + dt::kSpacingMd, "Format SD stands `md` 16 under it (y " + N(fmt.y1) + ")");
    Check(setup.x1 == 24 && setup.W() == 432 && setup.H() == 64 && setup.y1 == fmt.y2 + 1 + dt::kSpacingStepGap, "Setup guide stands `step-gap` 12 under Format SD (y " + N(setup.y1) + ")");
    Check(Label(p.scan) == "Scan files" && Label(p.archive) == "Archive recordings" &&
              Label(p.format) == "Format SD" && Label(p.setup_guide) == "Setup guide" && !Disabled(p.scan) &&
              !Disabled(p.archive) && !Disabled(p.format),
          "the buttons read Scan files, Archive recordings, Format SD and Setup guide, each enabled");
    Check(setup.y2 + dt::kFocusRingReach < band.y2, "Setup guide and its ring end inside the page");
    SaveFrame("g1_store");
    Swipe(-1);
    Check(Position() == 0 && Offset() == 0 && lv_obj_get_style_opa(p.h_network, LV_PART_MAIN) == LV_OPA_COVER, "a swipe down stands the page at its top again, the Network heading back");
}

// A button the page cuts at its foot takes no tap until it is whole; a swipe that starts on it still moves the page.
void TestCutButton()
{
    Ready();
    Open();
    NetworkAtTop();
    const fs::Parts p = P();
    const Box cut = Coords(p.archive);
    lv_obj_t *focused = lv_group_get_focused(G());
    ResetDirty();
    Finger(240, cut.y1 + 10, true);
    Settle();
    Finger(240, cut.y1 + 10, false);
    Settle();
    Check(!widgets::DialogOpen() && lv_group_get_focused(G()) == focused &&
              !lv_obj_has_state(p.archive, LV_STATE_PRESSED) && s_frames == 0 && Offset() == 124,
          "a tap on the cut Archive recordings does nothing: no dialog, no focus, no pressed look, no refresh (" +
              N(s_frames) + " frames)");
    Swipe(+1, cut.y1 + 10);
    Check(router::Depth() == 2 && !widgets::DialogOpen() && Offset() == 364,
          "a swipe starting on it moves the page and opens nothing");
    Tap(Coords(p.setup_guide));
    Check(router::Depth() == 3 && lv_screen_active() == folloup::welcome::Root(), "whole, Setup guide takes the tap");
    Click(folloup::welcome::PartsNow().carousel.skip);
    Check(router::Depth() == 2 && Offset() == 364, "and Settings keeps its place");
}

// The walk is the old Settings' controls with Voice's two between them, then the five tiles; it opens on the Wi-Fi toggle with no ring.
void TestStops()
{
    Ready();
    Open();
    const fs::Parts q = P();
    Check(lv_group_get_obj_count(G()) == 14, "fourteen stops: the nine controls and the five tiles (" +
                                                 N(static_cast<int>(lv_group_get_obj_count(G()))) + ")");
    lv_obj_t *order[] = {q.language->field, q.wifi.toggle, q.access_point.toggle, q.mic.toggle, q.wake_word.toggle,
                         q.scan,            q.archive,     q.format,              q.setup_guide};
    for (uint32_t i = 0; i < 9; ++i) {
        Check(lv_group_get_obj_by_index(G(), i) == order[i], "stop " + N(static_cast<int>(i)) + " is the screen's own, in the walk's order");
    }
    for (uint32_t i = 0; i < 5; ++i) {
        Check(lv_group_get_obj_by_index(G(), 9 + i) == Tile(i),
              "stop " + N(static_cast<int>(9 + i)) + " is footer tile " + N(static_cast<int>(i)));
    }
    Check(lv_group_get_focused(G()) == q.wifi.toggle && !Ringed(q.wifi.toggle) && Position() == 0, "Settings opens at the top, on the Wi-Fi toggle with no ring");
    Check(lv_obj_get_group(q.title) == nullptr && lv_obj_get_group(q.h_network) == nullptr && lv_obj_get_group(q.h_voice) == nullptr && lv_obj_get_group(q.sd_icon) == nullptr && lv_obj_get_group(q.description) == nullptr &&
              lv_obj_get_group(q.view.indicator.lane) == nullptr,
          "the title, the headings, the status, the description and the lane are no stops");
    Ring(q.wifi.toggle);
    SaveFrame("g1_ring_wifi");
    Ring(q.access_point.toggle);
    SaveFrame("g1_ring_ap");
    Ring(q.mic.toggle);
    SaveFrame("g1_ring_mic");
    Ring(q.wake_word.toggle);
    SaveFrame("g1_ring_wake");
    Ring(q.scan);
    SaveFrame("g1_ring_scan");
    Ring(q.archive);
    SaveFrame("g1_ring_archive");
    Ring(q.format);
    SaveFrame("g1_ring_format");
    Ring(q.setup_guide);
    SaveFrame("g1_ring_setup");
}

// The ring of a toggle or a button on the page's right is whole, 8 px out, inside the glass (the draft's 24 px margins, the person's ruling).
void TestRings()
{
    Ready();
    Open();
    // The ink is read up to the lane, x 467: the ring ends at x 463, 3 px clear of it (the draft, L8).
    constexpr int kBeforeLane = 466;
    Ring(P().wifi.toggle);
    const Box toggle = Coords(P().wifi.toggle);
    const Box ring = Ink(toggle.x2 + 1, toggle.y1 - 12, kBeforeLane, toggle.y2 + 12);
    Check(ring.x2 == toggle.x2 + dt::kFocusRingReach && ring.x2 == 463, "the Wi-Fi toggle's ring stands out its whole 8 px, ink to x " + N(ring.x2) + " from the toggle's " + N(toggle.x2));
    Ring(P().scan);
    const Box scan = Coords(P().scan);
    const Box ring_c = Ink(scan.x2 + 1, scan.y1, kBeforeLane, scan.y2);
    Check(ring_c.x2 == scan.x2 + dt::kFocusRingReach,
          "Scan files' ring stands out its whole 8 px, ink to x " + N(ring_c.x2));
    Ring(P().archive);
    const Box arch = Coords(P().archive);
    const Box ring_a = Ink(arch.x2 + 1, arch.y1, kBeforeLane, arch.y2);
    Check(ring_a.x2 == arch.x2 + dt::kFocusRingReach, "Archive recordings' ring stands out its whole 8 px, ink to x " + N(ring_a.x2));
    Ring(P().format);
    const Box fmt = Coords(P().format);
    const Box ring_f = Ink(fmt.x2 + 1, fmt.y1, kBeforeLane, fmt.y2);
    Check(ring_f.x2 == fmt.x2 + dt::kFocusRingReach, "Format SD's ring stands out its whole 8 px, ink to x " + N(ring_f.x2));
    Ring(P().setup_guide);
    const Box setup = Coords(P().setup_guide);
    const Box ring_s = Ink(setup.x2 + 1, setup.y1, kBeforeLane, setup.y2);
    Check(ring_s.x2 == setup.x2 + dt::kFocusRingReach, "Setup guide's ring stands out its whole 8 px, ink to x " + N(ring_s.x2));
}

// The access point on: its network, password and address are its own block under the row, `pair-md` under the name's line box, in the name's x, and Storage and its buttons follow down; the row stays
// 64 tall and the ring stays round the toggle.
void TestAccessPoint()
{
    Ready();
    AccessPointByTap(true);
    const fs::Parts p = P();
    const Box ap = Coords(p.access_point.root), desc = Coords(p.description), hv = Coords(p.h_voice), mic = Coords(p.mic.root);
    Check(!Hidden(p.description) && TextOf(p.description) == "Join Followup-A1B2C3\nPassword k7m2x9pq4rtn\nThen open 192.168.4.1",
          "the description reads the network, the password and the address on three lines (" + TextOf(p.description) + ")");
    Check(TextOf(p.access_point.state) == "On" && On(p.access_point) && ap.H() == 64, "the Access point row reads On and stays 64 tall");
    Check(desc.x1 == 24 && desc.W() == 432 && desc.H() == 96, "the description stands in the name's x, 24, in three lines of 32 (" + N(desc.x1) + ", " + N(desc.W()) + " by " + N(desc.H()) + ")");
    Check(desc.y1 == 418 && desc.y2 == 513 && hv.y1 == 514 && mic.y1 == 570 && Coords(p.wake_word.root).y1 == 634,
          "the mock's places, 124 lower under the Language section: the description y 418-513, the Voice heading from 514, Mic at 570, Wake word at 634 (" + N(desc.y1) + ", " + N(hv.y1) + ", " + N(mic.y1) + ", " + N(Coords(p.wake_word.root).y1) + ")");
    Check(desc.y1 == ap.y1 + (64 + 36) / 2 + dt::kSpacingPairMd && desc.y1 > ap.y2, "it stands `pair-md` 16 under the name's line box, below the row's own box (y " + N(desc.y1) + ", the row ends " + N(ap.y2) + ")");
    Check(hv.y1 == desc.y2 + 1, "the Voice heading's room starts at the description's foot, so its words stand `lg` 24 under it (" + N(hv.y1) + " against " + N(desc.y2 + 1) + ")");
    Check(widgets::SectionViewPositions(p.view) == 7 && Position() == 0 && Thumb().y1 == 282 && Thumb().y2 == 420,
          "with the access point on the page has seven places to stand, the thumb at y 282-420 (" +
              N(widgets::SectionViewPositions(p.view)) + ", " + N(Thumb().y2) + ")");
    Check(lv_obj_get_group(p.description) == nullptr, "the description is no stop");
    SaveFrame("g3_ap_on");
    Ring(p.access_point.toggle);
    SaveFrame("g3_ring_ap");
    Ring(p.format);
    Check(Position() == 6 && Offset() == 462 && Coords(p.format).y1 == 528 && Coords(p.setup_guide).y2 == 667,
          "Setup guide, the stop after Format SD, whole: the page stands 462 down, its end (" + N(Offset()) +
              ", Format SD at " + N(Coords(p.format).y1) + ")");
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
    Check(Coords(P().h_voice).y1 == 416 && Coords(P().mic.root).y1 == 472,"Voice returns to its place (the heading at y " + N(Coords(P().h_voice).y1) + ")");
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
    Check(folloup::Voice().mic && folloup::Voice().wake_word && On(p.wake_word) && TextOf(p.wake_word.state) == "On" &&
              !Disabled(p.wake_word.toggle),
          "with no card Wake word is still On and enabled");
    SaveFrame("g4_nocard");
    Ring(p.format);
    SaveFrame("g4_ring_format");
    // The card goes and comes back while Settings stands: the storage status and the footer's mic follow it in one frame
    // (FOLLOUP_UI_PORT §19).
    Ready();
    Open();
    const fs::Parts q = P();
    ResetDirty();
    CardIn(false);
    Check(TextOf(q.sd_free) == "No card" && s_frames == 1, "the card taken out is drawn in one frame (" + N(s_frames) + ")");
    Check(std::string(widgets::NavFooterMicName(q.footer)) == "Can\xE2\x80\x99t record: no SD card", "and the footer's mic is slashed for no card");
    ResetDirty();
    CardIn(true);
    Check(TextOf(q.sd_free) == "28.4 GB free" && s_frames == 1, "the card put back is drawn in one frame (" + N(s_frames) + ")");
    Check(std::string(widgets::NavFooterMicName(q.footer)) == "Ready to record", "and the footer's mic is ready again");
    // With the page at its end, on Format SD, a card change moves nothing.
    Ring(q.format);
    const int storage_y = Coords(q.h_storage).y1;
    CardIn(false);
    Check(Position() == 6 && Coords(q.h_storage).y1 == storage_y && lv_group_get_focused(G()) == q.format &&
              Ringed(q.format),
          "the card taken out with the page at its end leaves the page and the ring where they were (" + N(Coords(q.h_storage).y1) + ")");
    CardIn(true);
    Check(Position() == 6 && Coords(q.h_storage).y1 == storage_y, "and put back, the same");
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

// The walk: DOWN goes Wi-Fi, Access point, Mic, Wake word, Scan files, Archive recordings, Format SD, Setup guide, then
// the five tiles, and wraps; UP wraps the other way. The page moves by items, as far as keeps the stop on each side of
// the ring whole: one place at Scan files, to its end at Format SD, where it stays while the tiles are walked, and to
// its top at Wi-Fi.
void TestWalk()
{
    Ready();
    Open();
    const fs::Parts p = P();
    lv_obj_t *order[] = {p.wifi.toggle, p.access_point.toggle, p.mic.toggle,   p.wake_word.toggle, p.scan,
                         p.archive,     p.format,              p.setup_guide,  Tile(0),            Tile(1),
                         Tile(2),       Tile(3),               Tile(4),        p.language->field,  p.wifi.toggle};
    const int position[] = {0, 0, 0, 2, 3, 5, 6, 6, 6, 6, 6, 6, 6, 0, 0};
    Check(lv_group_get_focused(G()) == order[0], "Settings opens on the Wi-Fi toggle");
    for (size_t i = 1; i < sizeof order / sizeof order[0]; ++i) {
        Down();
        Check(lv_group_get_focused(G()) == order[i],
              "DOWN step " + N(static_cast<int>(i)) + " reaches the next of Wi-Fi, Access point, Mic, Wake word, " +
                  "Scan files, Archive recordings, Format SD, Setup guide and the five tiles, and wraps");
        Check(Position() == position[i], "DOWN step " + N(static_cast<int>(i)) + " leaves the page at position " + N(position[i]) + " (" + N(Position()) + ")");
    }
    Up();
    Check(lv_group_get_focused(G()) == p.language->field && Position() == 0, "UP from the Wi-Fi toggle reaches the Language field, turning nothing");
    Up();
    Check(lv_group_get_focused(G()) == Tile(4) && Position() == 0, "UP from the Language field wraps to Home, turning nothing");
    Up();
    Up();
    Up();
    Up();
    Up();
    Check(lv_group_get_focused(G()) == p.setup_guide && Position() == 6,
          "UP from the tiles reaches Setup guide at the page's end (" + N(Position()) + ")");
    Up();
    Up();
    Up();
    Up();
    Check(lv_group_get_focused(G()) == p.wake_word.toggle && Position() == 6,
          "UP to Wake word finds the stop on each side whole, and the page stays (" + N(Position()) + ")");
    Up();
    Up();
    Check(lv_group_get_focused(G()) == p.access_point.toggle && Position() == 3,
          "UP to the Access point row moves the page as far as keeps Wi-Fi whole (" + N(Position()) + ")");
    Up();
    Check(lv_group_get_focused(G()) == p.wifi.toggle && Position() == 1, "UP to Wi-Fi keeps the Language field, the stop before it, whole (" + N(Position()) + ")");
    Up();
    Check(lv_group_get_focused(G()) == p.language->field && Position() == 0, "UP to the Language field, the first stop, stands the page at its top, its heading shown");
}

// The walk with the access point on, the page's seven places: one stop is kept whole ahead of the ring, down and up, and
// the page moves as far as that needs.
void TestWalkAccessPoint()
{
    Ready();
    AccessPointByTap(true);
    const fs::Parts p = P();
    lv_obj_t *down[] = {p.wifi.toggle, p.access_point.toggle, p.mic.toggle, p.wake_word.toggle,
                        p.scan,        p.archive,             p.format,     p.setup_guide};
    const int down_at[] = {0, 0, 0, 244, 406, 406, 462, 462};
    for (size_t i = 1; i < 8; ++i) {
        Down();
        Check(lv_group_get_focused(G()) == down[i] && Offset() == down_at[i], "access point on, DOWN step " + N(static_cast<int>(i)) + " stands the page " + N(down_at[i]) + " down (" + N(Offset()) + ")");
    }
    const int up_at[] = {462, 462, 462, 462, 244, 180, 60};
    for (size_t i = 0; i < 7; ++i) {
        Up();
        Check(lv_group_get_focused(G()) == down[6 - i] && Offset() == up_at[i],
              "access point on, UP step " + N(static_cast<int>(i)) + " stands the page " + N(up_at[i]) + " down (" +
                  N(Offset()) + ")");
    }
    Up();
    Check(lv_group_get_focused(G()) == p.language->field && Offset() == 0, "access point on, UP to the Language field stands the page at its top (" + N(Offset()) + ")");
    // A swipe is a screenful less one row, so from the top it reaches the end; the focus, gone off the top, goes to the first control whole in view with no ring.
    Swipe(+1);
    Check(Offset() == 462 && lv_group_get_focused(G()) == p.mic.toggle && !Ringed(p.mic.toggle),
          "a swipe up reaches the end, the focus on Mic, the first control whole in view (" + N(Offset()) + ")");
    Swipe(-1, 130);  // from the Voice heading: a finger that lands on a control moves the focus to it
    Check(Offset() == 0 && lv_group_get_focused(G()) == p.mic.toggle, "a swipe down reaches the top, the focus where it was, still whole");
    // With Mic off the keys skip Wake word, so the stop kept ahead of Mic is Scan files.
    folloup::SetMic(false);
    Open();
    Ring(P().mic.toggle);
    Check(Offset() == 244 && Coords(P().scan).y2 <= Coords(P().view.frame).y2,
          "with Mic off, Mic ringed keeps Scan files whole, the stop after it (" + N(Offset()) + ")");
    folloup::SetMic(true);
    Open();
}

// The page moving by key and by swipe: one refresh a step, the ring in the same frame; a swipe drops the ring and leaves the focus on a control still whole, the next key ringing it; a focus
// the swipe takes off the glass goes to the first control whole in view; at an end it sounds at-end and moves nothing; a swipe that starts on a control neither presses nor flips it.
void TestTurn()
{
    Ready();
    Open();
    const fs::Parts p = P();
    Ring(p.wake_word.toggle);
    Settle();
    ResetDirty();
    PressKey(LV_KEY_NEXT);
    Check(Offset() == 180 && lv_group_get_focused(G()) == p.scan && Ringed(p.scan) && s_refreshes == 1,
          "DOWN from Wake word rings Scan files and steps the page in ONE refresh (" + N(s_refreshes) + ")");
    Check(s_dirty_y1 <= 116 && s_dirty_y2 >= 691, "the refresh reaches the view (rows " + N(s_dirty_y1) + " to " + N(s_dirty_y2) + ")");
    SaveFrame("turn_key");
    ResetDirty();
    PressKey(LV_KEY_PREV);
    Check(Offset() == 180 && lv_group_get_focused(G()) == p.wake_word.toggle && Ringed(p.wake_word.toggle) && s_refreshes == 1,
          "UP back to Wake word moves the ring alone: every stop beside it is whole (" + N(s_refreshes) + ")");

    // A swipe down stands the page at its top; the ring goes, and the focus, still whole, stays on Wake word.
    const int at_end = s_at_end;
    ResetDirty();
    // From y 440, the Storage heading there and the Wake word row at the top: no button, so no pressed look is drawn.
    Swipe(-1, 440);
    // Two frames that differ: the finger down takes the ring, the lift moves the page. The display sends no frame identical to the glass.
    Check(Offset() == 0 && !Ringed(p.wake_word.toggle) && s_at_end == at_end && s_frames == 2 && lv_group_get_focused(G()) == p.wake_word.toggle,
          "a swipe drops the ring and moves the page, two frames, the focus where it was (" + N(s_frames) + " frames, " + N(Offset()) + ")");
    ResetDirty();
    Swipe(+1, 440);
    Check(Offset() == 364 && s_frames == 1, "a swipe, no ring: one frame (" + N(s_frames) + ", " + N(Offset()) + ")");
    KeyDown();
    Check(lv_group_get_focused(G()) == p.wake_word.toggle && Ringed(p.wake_word.toggle) && !widgets::DialogOpen(), "the next key rings the focus where it is and presses nothing");
    // A focus the swipe leaves cut or gone goes to the first control whole in view.
    Ring(p.setup_guide);
    Swipe(-1, 250);
    Check(Offset() == 0 && lv_group_get_focused(G()) == p.language->field && !Ringed(p.language->field), "Setup guide, cut at the top position, hands the focus to the Language field, no ring");
    KeyDown();
    Check(lv_group_get_focused(G()) == p.language->field && Ringed(p.language->field), "the next key rings the field");

    // At each end: at-end, no move, and nothing wraps.
    Swipe(-1);
    Check(Offset() == 0 && s_at_end == at_end + 1, "a swipe down at the top moves nothing and sounds at-end");
    Swipe(+1);
    Swipe(+1, 640);
    Check(Offset() == 364 && s_at_end == at_end + 2, "a swipe up at the end moves nothing and sounds at-end");

    // A drag that starts on a control is the swipe's, not a press.
    const Box setup = Coords(p.setup_guide);
    Swipe(-1, (setup.y1 + setup.y2) / 2);
    Check(Offset() == 0 && router::Depth() == 2 && !widgets::DialogOpen(), "a swipe starting on Setup guide moves the page and opens nothing");
    const bool mic_was = folloup::Voice().mic;
    const Box mic = Coords(p.mic.toggle);
    Swipe(+1, (mic.y1 + mic.y2) / 2, (mic.x1 + mic.x2) / 2);
    Check(Offset() == 364 && folloup::Voice().mic == mic_was && On(p.mic), "a swipe from Mic flips nothing");
    Swipe(-1, 250);

    // With focus on a tile the swipe leaves it there.
    Ring(Tile(2));
    Swipe(+1, 500);
    Check(Position() == 6 && lv_group_get_focused(G()) == Tile(2), "a tile keeps the focus (" + N(Position()) + ")");
}

// Mic and Wake word: each kept at once; Mic off disables Wake word, which keeps and shows its state with the reason under its name, is
// skipped by the keys and takes no tap, and slashes the footer's mic.
void TestVoice()
{
    Ready();
    Open();
    const fs::Parts p = P();
    const auto Name = [&] { return std::string(widgets::NavFooterMicName(P().footer)); };
    Check(Name() == "Ready to record", "with Mic on the footer's mic is ready (" + Name() + ")");

    // Wake word off: kept.
    Ring(p.wake_word.toggle);
    int stores = s_voice_stores;
    Flip(p.wake_word.toggle);
    Check(!folloup::Voice().wake_word && s_voice_stores == stores + 1 && !s_voice_stored.wake_word && s_voice_stored.mic, "OK on Wake word turns it off and keeps it at once");
    Check(TextOf(p.wake_word.state) == "Off" && !On(p.wake_word) && Ringed(p.wake_word.toggle), "the row reads Off, the ring kept");
    SaveFrame("v_wake_off");
    Flip(p.wake_word.toggle);
    Check(folloup::Voice().wake_word && On(p.wake_word) && TextOf(p.wake_word.state) == "On", "on again, the row reads On");

    // Mic off, by a tap on its row: one refresh for the row, Wake word's and the footer's mic.
    Ready();
    Open();
    const fs::Parts q = P();
    stores = s_voice_stores;
    ResetDirty();
    Tap(Coords(q.mic.root));
    Check(!folloup::Voice().mic && folloup::Voice().wake_word && s_voice_stores == stores + 1 && !s_voice_stored.mic && s_voice_stored.wake_word, "a tap on the Mic row turns Mic off and keeps it; Wake word is remembered");
    Check(TextOf(q.mic.state) == "Off" && !On(q.mic), "the Mic row reads Off");
    Check(Disabled(q.wake_word.toggle) && TextOf(q.wake_word.state) == "On" && On(q.wake_word) && !Hidden(q.wake_word.reason) && TextOf(q.wake_word.reason) == "Mic is off",
          "Wake word is disabled, shows its remembered On, and says Mic is off (" + TextOf(q.wake_word.reason) + ")");
    Check(Name() == "Can\xE2\x80\x99t record: mic is off", "the footer's mic is slashed, named for Mic off (" + Name() + ")");
    const char *home_mic = widgets::NavFooterMicName(folloup::home::Footer());
    Check(home_mic != nullptr && std::string(home_mic) == "Can\xE2\x80\x99t record: mic is off",
          "Home's footer under Settings is slashed too, with no screen rebuilt (RefreshFooterMics)");
    Check(Coords(q.wake_word.root).H() == 72 && Coords(q.wake_word.root).y1 == 536,"the Wake word row grows to 72 to hold its reason (" + N(Coords(q.wake_word.root).H()) + ")");
    Check(s_dirty_y1 <= Coords(q.mic.root).y1 + 16 && s_dirty_y2 >= Coords(q.footer).y1 + 40, "the tap's frames reach the Mic row and the footer's mic (rows " + N(s_dirty_y1) + " to " + N(s_dirty_y2) + ")");
    SaveFrame("v_micoff");
    Tap(Coords(q.wake_word.root));
    Check(folloup::Voice().wake_word && On(q.wake_word), "a tap on the disabled Wake word row does nothing");
    Open();
    const fs::Parts r = P();
    Check(!On(r.mic) && Disabled(r.wake_word.toggle) && std::string(widgets::NavFooterMicName(r.footer)) == "Can\xE2\x80\x99t record: mic is off", "built with Mic off, Settings shows it from the start");
    // The keys skip it: DOWN from Mic reaches Scan files, and UP from there reaches Mic, ringed.
    Ring(r.mic.toggle);
    PressKey(LV_KEY_NEXT);
    Check(lv_group_get_focused(G()) == r.scan && Position() == 3,
          "DOWN from Mic skips Wake word to Scan files (" + N(Position()) + ")");
    PressKey(LV_KEY_PREV);
    Check(lv_group_get_focused(G()) == r.mic.toggle && Ringed(r.mic.toggle) && Position() == 3,
          "UP from Scan files skips Wake word back to Mic, the ring on it, the page as it stood (" +
              N(Position()) + ")");
    SaveFrame("v_micoff_ring_mic");
    Flip(r.mic.toggle);
    Check(folloup::Voice().mic && !Disabled(r.wake_word.toggle) && Hidden(r.wake_word.reason) && Coords(r.wake_word.root).H() == 64, "Mic on again brings Wake word back as it was");
    Check(std::string(widgets::NavFooterMicName(r.footer)) == "Ready to record", "and the footer's mic is ready");
}

// Focus left on Wake word by a finger goes to Mic as Wake word is disabled; with Mic off and no card, the card's reason names the slash.
void TestVoiceFocus()
{
    Ready();
    Open();
    const fs::Parts s = P();
    lv_group_focus_obj(s.wake_word.toggle);
    Tap(Coords(s.mic.root));
    Check(lv_group_get_focused(G()) == s.mic.toggle && !Ringed(s.mic.toggle), "focus on a Wake word just disabled goes to Mic, with no ring after a touch");
    // Mic off with no card: the card's reason comes first.
    CardIn(false);
    Check(std::string(widgets::NavFooterMicName(P().footer)) == "Can\xE2\x80\x99t record: no SD card", "with no card the slash says no card");
    CardIn(true);
    folloup::SetMic(true);
    Open();
}

// Setup guide opens Welcome over Settings, on its first card, and Skip comes back; the controls take touch.
void TestRows()
{
    Ready();
    Open();
    Tap(Coords(P().wifi.root));
    Check(!On(P().wifi), "a tap on the Wi-Fi row flips it");
    ShowStorageBySwipe();
    Tap(Coords(P().format));
    Check(widgets::DialogOpen(), "a tap on Format SD opens its dialog");
    Click(DialogStop(0));
    Tap(Coords(P().setup_guide));
    Check(router::Depth() == 3 && lv_screen_active() == folloup::welcome::Root() && !widgets::ToastShowing() && !widgets::DialogOpen(), "Setup guide opens Welcome over Settings, and says nothing");
    Check(folloup::Welcome().from_settings && folloup::Welcome().card == 0 && widgets::CarouselIndex(folloup::welcome::PartsNow().carousel) == 0, "Welcome opened from Setup guide stands on card 1");
    Click(folloup::welcome::PartsNow().carousel.skip);
    Check(router::Depth() == 2 && lv_screen_active() == P().root, "Skip on Welcome returns to Settings");
    Check(Position() == 6, "on the Storage position it left (" + N(Position()) + ")");
}

// Format SD with no card says so as an error toast and opens nothing: the button stays enabled, as the earlier firmware's does.
void TestFormatNoCard()
{
    Ready();
    CardIn(false);
    Open();
    const std::string no_card = "No SD card. Insert one to format it.";
    const int bad0 = s_error;
    Ring(P().format);
    ResetDirty();
    PressKey(LV_KEY_ENTER);
    Check(!widgets::DialogOpen() && widgets::ToastShowing() && ToastWords() == no_card && s_error == bad0 + 1, "Format SD with no card tells so, with the error sound and no dialog (" + ToastWords() + ")");
    Check(s_refreshes == 1, "the toast and the ring going are ONE refresh (" + N(s_refreshes) + ")");
    // The keys stand the page at its end on Format SD, 9 px above the card: inside the toast's 10 px reach for a ring,
    // so the ring comes off until the card goes; the focus stays.
    const Box card = Coords(widgets::ToastNow().box), format = Coords(P().format);
    Check(format.y2 < card.y1 && !Ringed(P().format) && lv_group_get_focused(G()) == P().format &&
              !Disabled(P().format),
          "the card stands under Format SD within its ring's reach, so the ring is off; Format SD stays enabled "
          "(card y " +
              N(card.y1) + ", Format SD " + N(format.y1) + ".." + N(format.y2) + ")");
    SaveFrame("g4_nocard_press");
    const int bad2 = s_error;
    PressKey(LV_KEY_ENTER);
    Check(!widgets::ToastShowing() && !widgets::DialogOpen() && s_error == bad2 && Ringed(P().format),
          "the next OK takes the card away and rings Format SD, pressing nothing");
    PressKey(LV_KEY_NEXT);
    Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == P().setup_guide && Ringed(P().setup_guide),
          "DOWN there moves to Setup guide");
    SaveFrame("g4_nocard_gone");
    // By touch: no ring at any point, a finger on Format SD leaves the card standing, a finger anywhere else takes it down.
    Open();
    ShowStorageBySwipe();
    Tap(Coords(P().format));
    Check(widgets::ToastShowing() && !Ringed(P().format), "a tap on Format SD with no card tells so, with no ring");
    const int tap_draws = widgets::ToastDraws(), bad1 = s_error;
    Tap(Coords(P().format));
    Check(widgets::ToastShowing() && widgets::ToastDraws() == tap_draws && s_error == bad1 + 1 && !widgets::DialogOpen(),
          "a second tap on Format SD says it again: one error sound, nothing drawn anew (" + N(s_error - bad1) + ")");
    Tap(Coords(P().title));
    Check(!widgets::ToastShowing() && !Ringed(P().format), "a tap elsewhere takes it away, with no ring");
}

// The dialog Format SD opened is closed by Cancel: no card stands, then or after.
void CancelWithNoCardNews(const std::string &how)
{
    Check(widgets::DialogOpen() && !widgets::ToastShowing(), how + "Format SD asks, and the stale \"No SD card\" card is gone");
    Click(DialogStop(0));
    Check(!widgets::DialogOpen() && !widgets::ToastShowing() && lv_group_get_focused(G()) == P().format, how + "Cancel leaves no card, the focus on Format SD");
}

// The card says there is no SD card, and one has gone in since. The card stands until a press or its 5 s; a press on
// Format SD now asks to format, so it takes the card down with it.
void TestFormatStaleNoCard()
{
    const std::string no_card = "No SD card. Insert one to format it.";
    for (const bool access_point : {false, true}) {
        const std::string how = std::string("by key, access point ") + (access_point ? "on: " : "off: ");
        Ready();
        if (access_point) {
            AccessPointByTap(true);
        }
        CardIn(false);
        Open();
        Ring(P().format);
        PressKey(LV_KEY_ENTER);
        CardIn(true);
        Check(ToastWords() == no_card && !Ringed(P().format),
              how + "the card goes in and the news stands until a press");
        PressKey(LV_KEY_ENTER);  // takes the card down and rings Format SD
        Check(!widgets::ToastShowing() && !widgets::DialogOpen() && Ringed(P().format),
              how + "the first OK only takes the stale card away and rings Format SD");
        PressKey(LV_KEY_ENTER);
        CancelWithNoCardNews(how);
        Check(Ringed(P().format), how + "and ringed again");
    }
    AccessPointByTap(false);
    Ready();
    CardIn(false);
    Open();
    ShowStorageBySwipe();
    Tap(Coords(P().format));
    CardIn(true);
    const Box format = Coords(P().format), card = Coords(widgets::ToastNow().box);
    Check(ToastWords() == no_card && format.y2 < card.y1, "by touch: the card stands under Format SD");
    Tap(format);
    CancelWithNoCardNews("by touch: ");
}

// A tap on a card only takes it away. At the page's top a refused Mic flip's card stands over Scan files,
// which the tap must not press, and a swipe
// that starts on the card moves nothing.
void TestTapOnToast()
{
    for (const bool by_keys : {false, true}) {
        const std::string how = by_keys ? "raised by key: " : "raised by touch: ";
        Ready();
        Open();
        NetworkAtTop();  // Scan files stands where the card comes
        s_voice_refuses = true;
        if (by_keys) {
            Ring(P().mic.toggle);
            PressKey(LV_KEY_ENTER);
        } else {
            Tap(Coords(P().mic.root));
        }
        const Box card = Coords(widgets::ToastNow().box), scan = Coords(P().scan);
        Check(widgets::ToastShowing() && scan.y1 > card.y1 && scan.y2 < card.y2,
              how + "the card stands over the whole of Scan files (card " + N(card.y1) + ".." + N(card.y2) +
                  ", button " + N(scan.y1) + ".." + N(scan.y2) + ")");
        const int stores = s_voice_stores, draws = widgets::ToastDraws(), bad = s_error, scans = world::scans_started;
        const lv_obj_t *focus = lv_group_get_focused(G());  // the Mic toggle after a key, Wi-Fi's after taps
        Tap(scan);
        Check(!widgets::ToastShowing() && !widgets::DialogOpen() && router::Depth() == 2 &&
                  s_voice_stores == stores && s_error == bad && widgets::ToastDraws() == draws &&
                  world::scans_started == scans,
              how + "a tap on the card over Scan files takes it away and starts nothing");
        Check(!Ringed(P().mic.toggle) && !Ringed(P().scan) && lv_group_get_focused(G()) == focus,
              how + "with no ring, the focus where it was");
        Tap(scan);
        world::DrawFrame();  // the scan's task starts once a frame is out
        Settle();
        Check(world::scans_started == scans + 1,
              how + "the next tap presses Scan files (" + N(world::scans_started - scans) + ")");
        world::ScanEnds(recording_archive_service::ScanOutcome::kDone, 1);
        PollAfter(0);
        widgets::ClearToast();
        Settle();
    }
    Ready();
    Open();
    NetworkAtTop();
    s_voice_refuses = true;
    Tap(Coords(P().mic.root));
    const Box card = Coords(widgets::ToastNow().box);
    Swipe(+1, (card.y1 + card.y2) / 2);
    Check(!widgets::ToastShowing() && Offset() == 124 &&router::Depth() == 2 && !widgets::DialogOpen(), "a swipe that starts on the card takes it away and moves nothing");
    Swipe(+1, (card.y1 + card.y2) / 2);
    Check(Offset() == 364, "the next swipe from there moves the page (" + N(Offset()) + ")");
    Ready();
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

// A format asked by keys with OK on Format SD, and its end: the ring waits on Setup guide, under the wait's card, and is Format SD's again when the
// format ends, clear of the outcome's card at either end of the page.
void FormatByKeysEnds(bool access_point, bool succeeds)
{
    const std::string how = std::string(access_point ? "access point on, " : "access point off, ") + (succeeds ? "success: " : "failure: ");
    Ready();
    if (access_point) {
        AccessPointByTap(true);
    }
    Open();
    Ring(P().format);
    PressKey(LV_KEY_ENTER);
    PressKey(LV_KEY_NEXT);
    PressKey(LV_KEY_ENTER);
    world::DrawFrame();
    Settle();
    Check(Disabled(P().format) && lv_group_get_focused(G()) == P().setup_guide && !Ringed(P().setup_guide),
          how + "the focus waits on Setup guide, its ring held by the wait's card");
    if (succeeds) {
        FormatSucceeds();
    } else {
        FormatEnds(storage_service::OperationPhase::kFailed, ESP_FAIL);
    }
    const Box card = Coords(widgets::ToastNow().box), format = Coords(P().format);
    Check(lv_group_get_focused(G()) == P().format && !Ringed(P().setup_guide),
          how + "the focus is back on Format SD (Format SD " + N(format.y1) + ".." + N(format.y2) + ", card y " + N(card.y1) + ")");
    if (succeeds) {
        Check(card.y1 > format.y2 + dt::kFocusRingReach + 2 && Ringed(P().format),
              how + "the one-line card is clear of Format SD and its ring, so it is ringed at once");
        return;
    }
    // The two-line error stands 9 px under Format SD, inside the toast's 10 px reach for a ring: the ring is back when
    // the card goes.
    Check(card.y1 > format.y2 && !Ringed(P().format),
          how + "the two-line card stands within Format SD's ring's reach, so the ring is off");
    widgets::ClearToast();
    Settle();
    Check(Ringed(P().format), how + "and comes back as the card goes");
}

// The outcome lands: the card is empty again and the button enabled; the wait of TestFormatWait is still running. Then the focus and ring a format
// asked by keys ends with (FormatByKeysEnds).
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
    for (const bool access_point : {false, true}) {
        for (const bool succeeds : {true, false}) {
            FormatByKeysEnds(access_point, succeeds);
        }
    }
    AccessPointByTap(false);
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

// Whether nothing has started over Settings: no recording, no overlay, Settings on top with its wait standing, and no sound.
void CheckNothingStarts(const std::string &what, int error0, const std::string &wait = kWait25)
{
    Check(folloup::Record().phase == folloup::RecordPhase::kIdle && !router::OverlayOpen() && lv_screen_active() == P().root &&
              ToastWords() == wait && s_error == error0,
          what + ": nothing records, nothing covers Settings, the wait stands and nothing sounds (" + ToastWords() + ")");
}

// "This should not be possible during a SD format" (the person, 2026-12-28): from the yes to the outcome nothing leaves Settings, covers it or locks the
// Sticky. Every press is dropped (lvgl_display::HoldInput, TestFormatWait); what no press starts is refused too. The wake word stops listening, and a
// phrase heard as the format began starts no recording. A hold whose OK went down before the yes, told after it, records nothing. Both before the card
// is asked, and after its worker let it go with the outcome not yet landed: then the card reads in and mounted, so the card's own rule lets them by.
void TestFormatHoldsVoice()
{
    namespace hf = folloup::hands_free;
    Ready();
    Open();
    hf::ReleaseMic();
    hf::Poll();
    Check(s_listening, "on Settings at rest, the wake word listens");
    ShowStorageBySwipe();
    Click(P().format);
    Click(DialogStop(1));
    Check(folloup::Formatting() && !world::formatting && ToastWords() == kWait25, "Format chosen: the wait stands, the card not yet asked");
    const int error0 = s_error;
    s_heard = true;
    hf::Poll();
    Settle();
    Check(!s_listening, "the format's yes stops the wake word, the card not yet asked");
    CheckNothingStarts("a phrase heard as the format begins", error0);
    folloup::record::Begin();
    Settle();
    CheckNothingStarts("a hold told after the yes", error0);
    folloup::record::BeginHandsFree();
    Settle();
    CheckNothingStarts("a hands-free start after the yes", error0);

    world::DrawFrame();
    Settle();
    world::formatting = false;  // the worker has let the card go; the status task has not yet landed the outcome
    s_heard = true;
    hf::Poll();
    folloup::record::Begin();
    Settle();
    Check(folloup::Formatting() && !s_listening, "the card let go with no outcome yet: the format still runs, and the wake word still waits");
    CheckNothingStarts("a phrase or a hold between the card's release and the outcome", error0);

    FormatSucceeds();
    hf::Poll();
    Check(!folloup::Formatting() && s_listening && ToastWords() == "SD card formatted", "the outcome shows, and the wake word listens again");
    KeyDown();
    hf::ReleaseMic();
}

// "It should fail and give up, show a toast and allow the user to ether try again or move on" (the person, 2026-12-28), for a format whose card was
// never asked — the wait's frame never whole, so nothing was erased: past its bound, three times its estimate and at least 2 min, it is given up as
// failed, with the failure's toast and its sound, Format SD enabled, presses acting and the wake word listening again. A frame after asks nothing, and
// Format SD runs as ever.
void TestFormatGivesUp()
{
    namespace hf = folloup::hands_free;
    const std::string failed = "Couldn\xE2\x80\x99t format the SD card. Try again.";
    const int64_t past_bound = 121LL * 1000 * 1000;
    Ready();
    Open();
    hf::ReleaseMic();
    hf::Poll();
    Check(s_listening, "on Settings at rest, the wake word listens");
    ShowStorageBySwipe();
    Click(P().format);
    Click(DialogStop(1));
    hf::Poll();
    Settle();
    Check(folloup::Formatting() && world::input_held && !s_listening && ToastWords() == kWait25, "Format chosen: the wait, presses held, the wake word waits");
    const int error0 = s_error;
    host_stub::g_now_us += past_bound;
    world::Poll();
    Settle();
    Check(!folloup::Formatting() && !world::input_held, "the card never asked, past the bound: given up, presses act again");
    Check(ToastWords() == failed && s_error == error0 + 1, "the failure's toast, with its sound (" + ToastWords() + ")");
    Check(!Disabled(P().format) && Label(P().format) == "Format SD", "Format SD enabled again");
    hf::Poll();
    Check(s_listening, "the wake word listens again");
    world::DrawFrame();
    Settle();
    Check(!world::formatting, "a frame after the give-up asks the card nothing");
    KeyDown();
    Click(P().format);
    Click(DialogStop(1));
    world::DrawFrame();
    Settle();
    Check(folloup::Formatting() && world::input_held && world::formatting && ToastWords() == kWait25, "try again: the format runs, the card asked");
    FormatSucceeds();
    Check(ToastWords() == "SD card formatted" && !world::input_held, "and its outcome shows");
    KeyDown();
}

// "Wait for the card" (the person, 2026-12-28): once the card is asked, no bound gives the format up, since the Sticky cannot tell a slow card from a
// stuck one. Long past the bound the wait stands, Format SD disabled, presses held and the wake word waiting, with no failure told or sounded; the
// card's own outcome ends it with its toast and its sound, as ever.
void TestFormatWaitsForCard()
{
    namespace hf = folloup::hands_free;
    Ready();
    Open();
    hf::ReleaseMic();
    hf::Poll();
    Check(s_listening, "on Settings at rest, the wake word listens");
    ShowStorageBySwipe();
    Click(P().format);
    Click(DialogStop(1));
    world::DrawFrame();
    Settle();
    Check(world::formatting && world::input_held, "the card asked");
    const int error0 = s_error, ok0 = s_success;
    host_stub::g_now_us += 600LL * 1000 * 1000;  // ten minutes: five times the bound
    world::Poll();
    hf::Poll();
    Settle();
    Check(folloup::Formatting() && world::input_held && !s_listening && Disabled(P().format) && ToastWords() == kWait25 && s_error == error0,
          "ten minutes on: the wait stands, presses held, the wake word waits, no failure told (" + ToastWords() + ")");
    FormatSucceeds();
    Check(ToastWords() == "SD card formatted" && s_success == ok0 + 1 && !world::input_held && !Disabled(P().format),
          "the card's outcome ends it, told with its sound (" + ToastWords() + ")");
    KeyDown();
}

// At the page's end Setup guide stands over the footer, where a three-line toast reaches its ring: the ring comes off while the toast covers it (DESIGN → Exceptions → The toast covers
// what is under it), and the next press takes the toast away and shows the ring again, the focus where it was.
void TestToastOverSetupGuide()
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
    Check(toast.y1 <= setup.y2 + 8 && !Ringed(P().setup_guide) && lv_group_get_focused(G()) == P().setup_guide,
          "the toast reaches Setup guide's ring, so the ring is off and the focus stays (toast y " + N(toast.y1) + ", Setup guide ends " + N(setup.y2) + ")");
    SaveFrame("g3_gone_toast");
    KeyDown();
    Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == P().setup_guide && Ringed(P().setup_guide), "the next press takes the toast away and rings Setup guide again");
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

// A section view and a list view deleted with the focus on one of their controls: LVGL sends the view's delete before it
// deletes its controls, and a control leaving the group can move the focus to another, so the view's state is gone by
// then and its user data says so; the focus callbacks read nullptr and do nothing. A list's page stops are the frame's,
// so they outlive the band: they let go of it as it goes.
bool s_stop_calls_band = false;
const lv_obj_t *s_deleted_band = nullptr;  // a static, so the probe's own user data never names the band

// A stop being deleted counts the callbacks it still holds that name the band: none may be left once the band is gone.
void StopProbe(lv_event_t *e)
{
    lv_obj_t *stop = lv_event_get_target_obj(e);
    for (uint32_t i = 0; i < lv_obj_get_event_count(stop); ++i) {
        if (lv_event_dsc_get_user_data(lv_obj_get_event_dsc(stop, i)) == s_deleted_band) {
            s_stop_calls_band = true;
        }
    }
}

// A list of facts, one a page, in `holder`: each page is a stop, a child of the frame that outlives the band. Each stop
// gets StopProbe, the first takes the screen group's focus, and the count of stops comes back in `stops`.
widgets::ListView FactsWithProbedStops(lv_obj_t *holder, int &stops)
{
    const widgets::ListView facts = widgets::MakeListView(holder, 1, dt::kSpacingTarget);
    lv_obj_create(facts.root);
    lv_obj_create(facts.root);
    widgets::UpdateListView(facts);
    stops = 0;
    for (uint32_t i = 0; i < lv_group_get_obj_count(G()); ++i) {
        lv_obj_t *obj = lv_group_get_obj_by_index(G(), i);
        if (lv_obj_get_parent(obj) == facts.frame) {
            lv_obj_add_event_cb(obj, StopProbe, LV_EVENT_DELETE, nullptr);
            if (stops++ == 0) {
                lv_group_focus_obj(obj);
            }
        }
    }
    return facts;
}

void TestViewTeardown()
{
    Ready();
    const auto Probe = [](lv_event_t *e) {
        *static_cast<bool *>(lv_event_get_user_data(e)) = lv_obj_get_user_data(lv_event_get_target_obj(e)) == nullptr;
    };
    lv_obj_t *holder = lv_obj_create(lv_screen_active());
    // Each view's controls have a group of their own, and the first holds the focus: deleting it moves the focus back, which
    // wraps to the second, inside a view whose state LVGL has already freed.
    lv_group_t *own = lv_group_create();
    lv_group_t *rows = lv_group_create();
    const widgets::SectionView sections = widgets::MakeSectionView(holder, 300);
    lv_obj_t *first = lv_button_create(widgets::MakeSection(sections));
    lv_obj_t *second = lv_button_create(widgets::MakeSection(sections));
    lv_obj_set_height(lv_obj_get_parent(first), 300);
    lv_group_add_obj(own, first);
    lv_group_add_obj(own, second);
    widgets::UpdateSectionView(sections);
    const widgets::ListView list = widgets::MakeListView(holder, 1, dt::kSpacingTarget);
    lv_obj_t *row_a = lv_button_create(list.root);
    lv_obj_t *row_b = lv_button_create(list.root);
    lv_group_add_obj(rows, row_a);
    lv_group_add_obj(rows, row_b);
    widgets::UpdateListView(list);
    int stops = 0;
    const widgets::ListView facts = FactsWithProbedStops(holder, stops);
    lv_group_focus_obj(first);
    lv_group_focus_obj(row_a);
    bool sections_cleared = false, list_cleared = false, facts_cleared = false;
    s_stop_calls_band = false;
    s_deleted_band = facts.root;
    lv_obj_add_event_cb(sections.root, Probe, LV_EVENT_DELETE, &sections_cleared);
    lv_obj_add_event_cb(list.root, Probe, LV_EVENT_DELETE, &list_cleared);
    lv_obj_add_event_cb(facts.root, Probe, LV_EVENT_DELETE, &facts_cleared);
    lv_obj_delete(holder);
    lv_group_delete(own);
    lv_group_delete(rows);
    Check(stops == 2, "a list of facts on two pages has two stops");
    Check(sections_cleared && list_cleared && facts_cleared, "a deleted section view and list view leave no pointer to their freed state");
    Check(!s_stop_calls_band, "a list's page stops call back into no deleted band");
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
    const int timers = world::TimerCount(), locked = world::timers_made_locked;
    world::Boot();  // kReady: Wi-Fi's table installed
    Check(world::TimerCount() > timers && world::TimerCount() - timers == world::timers_made_locked - locked,
          "kReady's steps make each timer under LVGL's lock, its task already running (archive_news): " + std::to_string(world::TimerCount() - timers) +
              " made, " + std::to_string(world::timers_made_locked - locked) + " under the lock");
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
    // Wake word, the lowest stop of the top position with the access point on, ends over the three-line toast: its ring stays.
    KeyDeletes();
    KeySaves();
    KeyDown();
    Ring(P().wake_word.toggle);
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && Coords(P().wake_word.toggle).y2 + dt::kFocusRingReach < Coords(widgets::ToastNow().box).y1 &&
              lv_group_get_focused(G()) == P().wake_word.toggle && Ringed(P().wake_word.toggle),
          "the toast stands clear of Wake word, its ring kept");
    KeyDown();
    Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == P().wake_word.toggle, "and the press takes the toast away, the focus where it was");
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

// A format running or its outcome standing keeps the glass: the key's news waits, told once the press takes the outcome
// away. A saved held there is replaced by the refusal after it, the latest (TestKeyNewsAfterToast tells a saved alone).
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

// --- The setup page's cue (FOLLOUP_UI_PORT §19, The setup page's cue) ---------------------------------------------
// Every write the page makes sounds on the Sticky as its outcome lands — success once it happened, error when it
// failed — with its words on the page and no toast of its own on the glass. Driven through the live model's real
// handler (world::PageWrites, as the server's task tells it), live_wifi's real join tracking and live_gemini's real
// key news, with Settings the screen the key's toast is told on.

// A page write's outcome told, and LVGL's passes run.
void PageWrites(web_portal::PageWrite write, web_portal::WriteResult result, uint32_t join_generation = 0)
{
    web_portal::WriteOutcome outcome;
    outcome.write = write;
    outcome.result = result;
    outcome.join_generation = join_generation;
    world::PageWrites(outcome);
    Settle();
}

// The page stores a key, or erases it: the service changes and tells its event, then the route tells the outcome.
void PageKeySaves()
{
    (void)gemini_service::SetApiKey("a key");
    PageWrites(web_portal::PageWrite::kKeySave, web_portal::WriteResult::kDone);
}
void PageKeyDeletes()
{
    (void)gemini_service::ClearStoredApiKey();
    PageWrites(web_portal::PageWrite::kKeyDelete, web_portal::WriteResult::kDone);
}

// One sound for a key write: Settings' toast when it is told, the page's cue when it is dropped or there is none.
void TestPageKeyCue()
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    Ready();
    AccessPointByTap(true);
    Open();
    Marks marks;
    PageKeySaves();
    Check(ToastWords() == kKeySaved && marks.Ok() == 1 && marks.Bad() == 0,
          "a key saved from the page with Settings on top: its toast, and one success sound (+" + N(marks.Ok()) + ")");
    KeyDown();
    marks = Marks();
    PageKeyDeletes();
    Check(ToastWords() == kKeyDeleted && marks.Ok() == 1, "erased: its toast, one sound (+" + N(marks.Ok()) + ")");
    KeyDown();
    marks = Marks();
    PageKeyDeletes();
    Check(!widgets::ToastShowing() && marks.Ok() == 1 && marks.Draws() == 0,
          "erased with none saved: no toast, and the page's cue alone (+" + N(marks.Ok()) + ")");

    router::PushRoute("cover");
    Settle();
    marks = Marks();
    PageKeySaves();
    Check(!widgets::ToastShowing() && marks.Ok() == 1 && marks.Draws() == 0,
          "Settings covered: the toast dropped, the page's cue alone (+" + N(marks.Ok()) + ")");
    router::Pop();
    Settle();
    fs::OpenFormatDialog();
    Settle();
    marks = Marks();
    PageKeyDeletes();
    Check(marks.Ok() == 1 && marks.Draws() == 0, "under a dialog: the toast dropped, the page's cue alone");
    widgets::CloseDialog();
    Settle();

    marks = Marks();
    PageWrites(PageWrite::kKeySave, WriteResult::kFailed);
    Check(!widgets::ToastShowing() && marks.Bad() == 1 && marks.Ok() == 0, "a key refused or not stored: one error");
    KeyForgotten();
}

// The page's own join: one sound when it lands or fails, however long; silent while it runs, and for a join replaced,
// ended by a disconnect or the radio, the boot's rejoin and a later drop.
void PageJoinStarts(uint32_t generation)
{
    world::wifi.connected = false;
    world::wifi.ssid.clear();
    world::wifi.joining = true;
    world::wifi.failure.clear();
    world::wifi.join_generation = generation;
    PageWrites(web_portal::PageWrite::kJoin, web_portal::WriteResult::kStarted, generation);
}
void JoinLands()
{
    world::wifi.joining = false;
    world::wifi.connected = true;
    world::wifi.ssid = "Studio";
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.50");
    Settle();
}
void JoinFails(const char *detail)
{
    world::wifi.joining = false;
    world::wifi.connected = false;
    world::wifi.failure = detail;
    world::WifiEvent(wifi_service::State::kDisconnected, detail);
    Settle();
}

void PageJoinCueEnds();

void TestPageJoinCue()
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    Ready();
    Open();
    Marks marks;
    PageJoinStarts(5);
    world::WifiEvent(wifi_service::State::kConnecting, "Studio");
    Settle();
    Check(marks.Ok() == 0 && marks.Bad() == 0, "a join started (202) and running: nothing sounds");
    JoinLands();
    Check(marks.Ok() == 1 && marks.Bad() == 0 && !widgets::ToastShowing(), "it lands: one success, no toast");
    JoinFails("RECONNECT_EXHAUSTED");
    Check(marks.Ok() == 1 && marks.Bad() == 0, "a later drop of that network: silent");

    marks = Marks();
    PageJoinStarts(6);
    JoinFails("AUTH FAILED");
    Check(marks.Bad() == 1 && marks.Ok() == 0, "a page join refused its password: one error");

    marks = Marks();
    PageJoinStarts(7);
    world::wifi.join_generation = 8;  // a later join, the glass's or the page's, takes its place
    world::WifiEvent(wifi_service::State::kConnecting, "Other");
    Settle();
    JoinLands();
    Check(marks.Ok() == 0 && marks.Bad() == 0, "a join replaced by a later one: silent, and the later one's landing too");

    marks = Marks();
    PageJoinStarts(9);
    world::wifi.joining = false;  // a disconnect stands it down: no failure noted
    world::WifiEvent(wifi_service::State::kDisconnected, "DISCONNECTED_TEMP");
    Settle();
    PageWrites(PageWrite::kDisconnect, WriteResult::kDone);
    Check(marks.Ok() == 1 && marks.Bad() == 0, "a join ended by Disconnect: silent; the disconnect itself: one success");

    marks = Marks();
    PageJoinStarts(10);
    Click(fs::PartsNow().wifi.root);  // Wi-Fi off in Settings
    world::wifi.joining = false;
    world::WifiEvent(wifi_service::State::kIdle);
    Settle();
    Click(fs::PartsNow().wifi.root);
    world::wifi.wifi_enabled = true;
    JoinLands();  // the saved network rejoined once the radio is back
    Check(marks.Ok() == 0 && marks.Bad() == 0, "a join ended by Wi-Fi off: silent, and the rejoin after it too");

    marks = Marks();
    world::wifi.connected = false;
    JoinLands();  // a join nobody asked on the page: the boot's rejoin
    Check(marks.Ok() == 0, "the boot's rejoin: silent");
    PageJoinCueEnds();
}

// TestPageJoinCue's second half, on the state its first half left: a join that landed before its note, one a glass
// scan ended, and the writes that answer at once.
void PageJoinCueEnds()
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    Marks marks;
    world::wifi.join_generation = 11;
    world::wifi.joining = false;  // landed before the page's note reached the glass
    PageWrites(PageWrite::kJoin, WriteResult::kStarted, 11);
    Check(marks.Ok() == 1, "a join that landed before its note: its success, once");

    marks = Marks();
    PageJoinStarts(13);
    world::wifi.joining = false;  // the glass's scan ends the join in flight, with no failure and no event of its end
    Check(folloup::StartScan(), "the glass's scan starts during the page's join");
    world::WifiEvent(wifi_service::State::kScanning);
    Settle();
    JoinFails("AUTH FAILED");  // a later drop with a failure, at the same join count
    Check(marks.Ok() == 0 && marks.Bad() == 0, "a join ended by the glass's scan: silent, and nothing after it sounds");

    marks = Marks();
    PageWrites(PageWrite::kJoin, WriteResult::kFailed);
    PageWrites(PageWrite::kForget, WriteResult::kFailed);
    PageWrites(PageWrite::kForget, WriteResult::kDone);
    PageWrites(PageWrite::kTime, WriteResult::kDone);
    Check(marks.Bad() == 2 && marks.Ok() == 2 && marks.Draws() == 0,
          "a join refused at once and a forget refused: errors; a forget and a zone kept: successes; no toast");
}

// A recording open, start sound to stop sound: no cue, and no key toast on Settings, which stays on top under the hold
// of OK; the page shows the outcome. The lock screen lets it play.
void TestPageCueSilences()
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    Ready();
    Open();
    folloup::record::Begin();
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kRecording, "a recording is open over Settings");
    Marks marks;
    PageWrites(PageWrite::kDisconnect, WriteResult::kDone);
    PageWrites(PageWrite::kTime, WriteResult::kFailed);
    PageJoinStarts(12);
    JoinLands();
    Check(marks.Ok() == 0 && marks.Bad() == 0, "during a recording: no success and no error, the join's outcome too");
    PageKeySaves();
    PageKeyDeletes();
    Check(!widgets::ToastShowing() && marks.Ok() == 0 && marks.Bad() == 0 && marks.Draws() == 0,
          "a key saved and deleted from the page: no toast on Settings, no sound into the clip");
    world::session.duration_ms = 100;
    world::session.phase = recording_session_service::Phase::kFailed;
    world::session.last_error_code = "recording_too_short";
    folloup::record::End();
    Settle();
    KeyDown();
    Check(ToastWords() != kKeySaved && ToastWords() != "Gemini key deleted",
          "the recording closed: the key's news it covered is dropped, as under a screen, never told late");
    marks = Marks();
    PageWrites(PageWrite::kDisconnect, WriteResult::kDone);
    Check(marks.Ok() == 1, "the recording closed: the next write sounds again");
}

// Google refuses the key during a recording on Settings: nothing shows or sounds into the clip, and the refusal waits
// to be told once the recording has closed, as under a dialog.
void TestKeyRefusedInRecording()
{
    Ready();
    KeySaves();
    Open();
    KeyDown();
    folloup::record::Begin();
    Settle();
    Marks marks;
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(!widgets::ToastShowing() && marks.Bad() == 0 && marks.Draws() == 0,
          "a refusal during a recording: no toast and no sound into the clip");
    world::session.duration_ms = 100;
    world::session.phase = recording_session_service::Phase::kFailed;
    world::session.last_error_code = "recording_too_short";
    folloup::record::End();
    Settle();
    KeyDown();
    Settle();
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused,
          "the recording closed and its toast gone: the held refusal is told (" + ToastWords() + ")");
    KeyDown();
    router::PushRoute("cover");
    Settle();
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing() || ToastWords() != kKeyRefused, "and once: the next return tells it no more");
    KeyForgotten();
}

// The recording ends on the save sheet: the refusal waits through the sheet and "Saving recording…" (no toast shown there is ever seen), and is told,
// once and with its sound, when the save's outcome goes ("Fix it", FOLLOUP_UI_PORT §5). Discard on the sheet ends it too: the refusal is told once
// "Recording discarded" goes.
void TestKeyRefusedAfterSaveSheet()
{
    for (const bool discard : {false, true}) {
        const std::string what = discard ? "Discard: " : "Note: ";
        Ready();
        KeySaves();
        Open();
        KeyDown();
        folloup::record::Begin();
        Settle();
        Marks marks;
        GoogleAnswers(world::GeminiAnswer::kRefused);
        world::session.duration_ms = 3000;
        world::session.last_error_code = "";
        world::session.phase = recording_session_service::Phase::kAwaitingTagSelection;
        folloup::record::End();
        Settle();
        Check(widgets::SelectSheetOpen() && folloup::Record().phase == folloup::RecordPhase::kChoosing && marks.Bad() == 0,
              what + "the recording ends on the save sheet; the refusal still waits");
        Click(lv_group_get_obj_by_index(G(), discard ? 3 : 0));
        if (!discard) {
            Check(folloup::Record().phase == folloup::RecordPhase::kSaving && ToastWords() == "Saving recording\xE2\x80\xA6" && marks.Bad() == 0,
                  what + "the sheet closed: \"Saving recording\xE2\x80\xA6\", and the refusal neither shown nor sounded (" + N(marks.Bad()) + ")");
            world::DrawFrame();
            Settle();
            Check(folloup::Record().phase == folloup::RecordPhase::kIdle && ToastWords() != kKeyRefused && marks.Bad() == 0,
                  what + "the save lands: its outcome shows, not the refusal (" + ToastWords() + ")");
        } else {
            Check(ToastWords() == "Recording discarded" && marks.Bad() == 0, what + "\"Recording discarded\", not the refusal (" + ToastWords() + ")");
        }
        KeyDown();
        Settle();
        Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && marks.Bad() == 1,
              what + "the outcome gone: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
        KeyDown();
        router::PushRoute("cover");
        Settle();
        router::Pop();
        Settle();
        Check(marks.Bad() == 1 && (!widgets::ToastShowing() || ToastWords() != kKeyRefused), what + "and only once");
        KeyForgotten();
    }
}

// A refusal held through a recording that ends on the save sheet, saved as a Note: "Recording saved" stands on Settings, and the refusal waits. Returns
// the marks from before the refusal. `scene` sets Settings as the test needs it before the recording begins.
Marks RefusalHeldBehindSave(void (*scene)() = nullptr)
{
    Ready();
    KeySaves();
    Open();
    KeyDown();
    if (scene != nullptr) {
        scene();
    }
    folloup::record::Begin();
    Settle();
    const Marks marks;
    GoogleAnswers(world::GeminiAnswer::kRefused);
    world::session.duration_ms = 3000;
    world::session.last_error_code = "";
    world::session.phase = recording_session_service::Phase::kAwaitingTagSelection;
    folloup::record::End();
    Settle();
    Click(lv_group_get_obj_by_index(G(), 0));
    world::DrawFrame();
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kIdle && ToastWords() == "Recording saved" && marks.Bad() == 0,
          "the save lands: \"Recording saved\" stands, and the refusal waits (" + ToastWords() + ")");
    return marks;
}

// `ms` of LVGL's clock, its timers run every 20 ms: a toast's 5 s.
void Wait(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i += 20) {
        s_ms += 20;
        lv_timer_handler();
    }
}

// A redraw of Settings while "Recording saved" stands — the card's free space read again, or a Wi-Fi change — tells no held refusal over it: the
// save's outcome covers Settings as the format's does. The refusal is told when the outcome goes, once, with its sound ("Fix it", FOLLOUP_UI_PORT §5).
void TestKeyRefusedRedrawDuringSaveOutcome()
{
    const Marks marks = RefusalHeldBehindSave();
    (void)fs::StorageChanged();
    Settle();
    Check(ToastWords() == "Recording saved" && marks.Bad() == 0,
          "a storage redraw during the save's outcome tells no refusal over it (" + ToastWords() + ")");
    Wait(static_cast<uint32_t>(dt::kMotionToastDwellDelayMs));
    Settle();
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && marks.Bad() == 1,
          "the outcome gone: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    KeyDown();
    KeyForgotten();
}

// The save's outcome goes under an overlay — a dialog here, the lock screen on the board — so the refusal still waits; it is told when the overlay
// closes, after the press that closed it has done its own work.
void TestKeyRefusedOutcomeGoneUnderOverlay()
{
    const Marks marks = RefusalHeldBehindSave();
    fs::OpenFormatDialog();
    Settle();
    Wait(static_cast<uint32_t>(dt::kMotionToastDwellDelayMs));
    Settle();
    Check(widgets::DialogOpen() && ToastWords() != "Recording saved" && marks.Bad() == 0,
          "the save's outcome leaves under the dialog, and the refusal is not told under it (" + ToastWords() + ")");
    widgets::CloseDialog();
    Settle();
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && marks.Bad() == 1,
          "the dialog closed: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    KeyDown();
    KeyForgotten();
}

// The press that takes "Recording saved" down also leaves Settings — OK on the footer's Wi-Fi tile: the refusal is not told on the leaving screen, nor
// marked told; it waits, and is told the next time Settings is on top.
void TestKeyRefusedPressLeaves()
{
    const Marks marks = RefusalHeldBehindSave();
    Ring(Tile(1));
    PressKey(LV_KEY_ENTER);
    Check(router::Depth() == 2 && lv_screen_active() != P().root && marks.Bad() == 0 && !folloup::Settings().key.told,
          "OK on the Wi-Fi tile takes the outcome down and leaves Settings: the refusal is neither told nor sounded (" + N(marks.Bad()) + ")");
    Open();
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && marks.Bad() == 1,
          "Settings on top again: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    KeyDown();
    KeyForgotten();

    // The same by a finger on the tile: the tap lands with the outcome, which goes, and leaves Settings at its lift. The refusal waits for the lift, so
    // it is neither told on the leaving screen nor marked told.
    const Marks by_touch = RefusalHeldBehindSave();
    Tap(Coords(Tile(1)));
    Check(router::Depth() == 2 && lv_screen_active() != P().root && by_touch.Bad() == 0 && !folloup::Settings().key.told,
          "a tap on the Wi-Fi tile takes the outcome down and leaves Settings: the refusal is neither told nor sounded (" + N(by_touch.Bad()) + ")");
    Open();
    Check(widgets::ToastShowing() && ToastWords() == kKeyRefused && by_touch.Bad() == 1,
          "by touch, Settings on top again: the held refusal is told, with its sound, once (" + ToastWords() + ")");
    KeyDown();
    KeyForgotten();
}

// The 5 s take "Recording saved" away and the held refusal comes in its place in the same pass: one frame to the glass, not two.
void TestKeyRefusedOneFrame()
{
    const Marks marks = RefusalHeldBehindSave();
    lv_refr_now(nullptr);
    ResetDirty();
    Wait(static_cast<uint32_t>(dt::kMotionToastDwellDelayMs));
    Settle();
    Check(ToastWords() == kKeyRefused && marks.Bad() == 1 && s_frames == 1,
          "the 5 s end: the outcome goes and the refusal comes in one frame (" + N(s_frames) + " frames, " + ToastWords() + ")");
    KeyDown();
    KeyForgotten();
}

// A finger takes "Recording saved" down as it lands, and the refusal is told at its lift: a tap costs two frames, the outcome going and the refusal
// coming. A swipe that turns the page at its lift costs no more: the turn and the refusal are one frame. The glass is refreshed every 10 ms here, as
// the firmware's LVGL does (CONFIG_LV_DEF_REFR_PERIOD), so a frame can come between the lift and a later look at the finger.
void TestKeyRefusedFingerFrames()
{
    lv_timer_t *refresh = lv_display_get_refr_timer(lv_display_get_default());  // the display's refresh timer, set to the firmware's 10 ms period
    lv_timer_set_period(refresh, 10);
    Marks marks = RefusalHeldBehindSave();
    lv_refr_now(nullptr);
    ResetDirty();
    Tap(Coords(P().title));
    Check(ToastWords() == kKeyRefused && marks.Bad() == 1 && s_frames == 2,
          "a tap: the outcome goes at the landing, the refusal comes at the lift, two frames (" + N(s_frames) + ")");
    KeyDown();
    KeyForgotten();

    marks = RefusalHeldBehindSave();
    lv_refr_now(nullptr);
    const int before = widgets::SectionViewPosition(P().view);
    ResetDirty();
    Swipe(+1);
    Check(widgets::SectionViewPosition(P().view) != before && ToastWords() == kKeyRefused && marks.Bad() == 1,
          "a swipe takes the outcome down, turns the page and tells the refusal once (" + ToastWords() + ")");
    Check(s_frames == 2, "a swipe costs what a tap does: the outcome going, then the turn and the refusal in one frame (" + N(s_frames) + ")");
    KeyDown();
    KeyForgotten();
    lv_timer_set_period(refresh, LV_DEF_REFR_PERIOD);  // the rest of the test's
}

// The page at Storage with no card, as a finger turned to it, so Format SD stands clear of the toast.
void StorageNoCardScene()
{
    ShowStorageBySwipe();
}

// The press that takes "Recording saved" down raises its own toast: the refusal never takes its place. That toast stands its 5 s, and the refusal is
// told when it goes, once, with its sound. Format SD with no card says "No SD card…"; a refused Mic flip says it did not turn.
void TestKeyRefusedPressRaisesToast()
{
    const std::string no_card = "No SD card. Insert one to format it.";
    Marks marks = RefusalHeldBehindSave(StorageNoCardScene);
    CardIn(false);
    Check(ToastWords() == "Recording saved" && marks.Bad() == 0, "the card out under the save's outcome: it still stands (" + ToastWords() + ")");
    Tap(Coords(P().format));
    Check(ToastWords() == no_card && marks.Bad() == 1 && !folloup::Settings().key.told,
          "Format SD with no card: its own toast stands, the refusal held untold (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    Wait(static_cast<uint32_t>(dt::kMotionToastDwellDelayMs));
    Settle();
    Check(ToastWords() == kKeyRefused && marks.Bad() == 2 && folloup::Settings().key.told,
          "its 5 s over: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    KeyDown();
    router::PushRoute("cover");
    Settle();
    router::Pop();
    Settle();
    Check(marks.Bad() == 2, "and only once");
    CardIn(true);
    KeyForgotten();

    const std::string mic_off = "Mic didn\xE2\x80\x99t turn off. Try again.";
    marks = RefusalHeldBehindSave();
    Ring(P().mic.toggle);
    s_voice_refuses = true;
    PressKey(LV_KEY_ENTER);
    Check(ToastWords() == mic_off && marks.Bad() == 1 && !folloup::Settings().key.told,
          "a refused Mic flip: its error stands, the refusal held untold (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    Wait(static_cast<uint32_t>(dt::kMotionToastDwellDelayMs));
    Settle();
    Check(ToastWords() == kKeyRefused && marks.Bad() == 2 && folloup::Settings().key.told,
          "the flip's error gone: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    KeyDown();
    s_voice_refuses = false;
    KeyForgotten();

    // Wake word's refused flip holds it the same way: its error stands its 5 s, and the refusal is told when it goes.
    const std::string wake_off = "Wake word didn\xE2\x80\x99t turn off. Try again.";
    marks = RefusalHeldBehindSave();
    Ring(P().wake_word.toggle);
    s_voice_refuses = true;
    PressKey(LV_KEY_ENTER);
    Check(ToastWords() == wake_off && marks.Bad() == 1 && !folloup::Settings().key.told,
          "a refused Wake word flip: its error stands, the refusal held untold (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    Wait(static_cast<uint32_t>(dt::kMotionToastDwellDelayMs));
    Settle();
    Check(ToastWords() == kKeyRefused && marks.Bad() == 2 && folloup::Settings().key.told,
          "the Wake word flip's error gone: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    KeyDown();
    s_voice_refuses = false;
    KeyForgotten();
}

// A refusal held through a recording that ends with nothing to keep: the recording's error stands on Settings. Returns the marks after it.
Marks RefusalHeldBehindFailedRecording(const char *error_code)
{
    Ready();
    KeySaves();
    Open();
    KeyDown();
    folloup::record::Begin();
    Settle();
    GoogleAnswers(world::GeminiAnswer::kRefused);
    world::session.duration_ms = 100;
    world::session.phase = recording_session_service::Phase::kFailed;
    world::session.last_error_code = error_code;
    folloup::record::End();
    Settle();
    return Marks();
}

// Any outcome a recording ends with holds a refusal as "Recording saved" does: a redraw while it stands tells nothing over it, and the refusal is told
// once, with its sound, when it goes. A hold that Mic off refuses tells "Mic is off" in the outcome's place, and that holds it too.
void CheckRedrawHolds(const Marks &marks, const std::string &words)
{
    Check(ToastWords() == words && marks.Bad() == 0, "\"" + words + "\" stands (" + ToastWords() + ")");
    (void)fs::StorageChanged();
    Settle();
    Check(ToastWords() == words && marks.Bad() == 0 && !folloup::Settings().key.told,
          "a storage redraw during \"" + words + "\" tells no refusal over it (" + ToastWords() + ")");
    Wait(static_cast<uint32_t>(dt::kMotionToastDwellDelayMs));
    Settle();
    Check(ToastWords() == kKeyRefused && marks.Bad() == 1,
          "\"" + words + "\" gone: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    KeyDown();
}

void TestKeyRefusedRedrawDuringRecordingOutcome()
{
    CheckRedrawHolds(RefusalHeldBehindFailedRecording("recording_too_short"), "Recording too short to keep. Hold AI longer.");
    KeyForgotten();
    CheckRedrawHolds(RefusalHeldBehindFailedRecording("recording_too_quiet"), "No speech heard, so it wasn\xE2\x80\x99t kept. Speak closer.");
    KeyForgotten();

    (void)RefusalHeldBehindSave();
    folloup::SetMic(false);
    folloup::record::Begin();
    Settle();
    const Marks mic_off;
    // "Mic is off" sounded as it came: the marks start after it.
    CheckRedrawHolds(mic_off, "Mic is off. Turn it on in Settings.");
    folloup::SetMic(true);
    KeyForgotten();
}

// A refusal that lands under "Format SD card?" waits through the person's Format, by a finger and by OK: the dialog closes before it answers, so
// Settings is uncovered in the pass that starts the format, and a refusal told there would sound and be covered at once by the wait, never seen. It
// waits through the wait and the outcome, and is told, once, with its sound, when the outcome goes.
void TestKeyRefusedFormatChosen()
{
    for (const bool by_key : {false, true}) {
        const std::string what = by_key ? "by OK: " : "by touch: ";
        Ready();
        KeySaves();
        Open();
        KeyDown();
        ShowStorageBySwipe();
        Click(P().format);
        Check(widgets::DialogOpen(), what + "\"Format SD card?\" is open");
        const Marks marks;
        GoogleAnswers(world::GeminiAnswer::kRefused);
        Check(widgets::DialogOpen() && marks.Bad() == 0 && !folloup::Settings().key.told, what + "a refusal under the dialog waits");
        (void)fs::StorageChanged();  // the card's space read again under the dialog: Settings is redrawn as it closes, and tells nothing there
        lv_obj_t *format = lv_group_get_obj_by_index(G(), 1);
        if (by_key) {
            Ring(format);
            PressKey(LV_KEY_ENTER);
        } else {
            Click(format);
        }
        world::DrawFrame();
        Settle();
        Check(!widgets::DialogOpen() && ToastWords() == kWait25 && marks.Bad() == 0 && !folloup::Settings().key.told,
              what + "Format chosen: the wait stands, and the refusal is neither told nor sounded (" + ToastWords() + ", " + N(marks.Bad()) + ")");
        FormatSucceeds();
        Check(ToastWords() == "SD card formatted" && marks.Bad() == 0 && !folloup::Settings().key.told,
              what + "the format's outcome is told, and the refusal still waits (" + ToastWords() + ")");
        KeyDown();
        Check(ToastWords() == kKeyRefused && marks.Bad() == 1 && folloup::Settings().key.told,
              what + "the outcome gone: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
        KeyDown();
        KeyForgotten();
    }
}

// A finger takes "Recording saved" down as it lands on Format SD, and a redraw of Settings — the card's space, a Wi-Fi change — comes while it is
// still down: the refusal waits for the lift, which opens "Format SD card?". Format chosen, it waits through the wait and the outcome, and is told,
// once, with its sound, when the outcome goes — never told under the finger only to be replaced by the wait.
void TestKeyRefusedRedrawUnderFinger()
{
    const Marks marks = RefusalHeldBehindSave(StorageNoCardScene);
    const Box format = Coords(P().format);
    const int32_t x = (format.x1 + format.x2) / 2, y = (format.y1 + format.y2) / 2;
    Finger(x, y, true);
    Settle();
    Check(ToastWords() != "Recording saved" && marks.Bad() == 0, "the finger lands: the outcome goes, the refusal waits for the lift (" + ToastWords() + ")");
    (void)fs::StorageChanged();
    Settle();
    Check(marks.Bad() == 0 && !folloup::Settings().key.told,
          "a redraw while the finger is down tells no refusal (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    Finger(x, y, false);
    Settle();
    Check(widgets::DialogOpen() && marks.Bad() == 0 && !folloup::Settings().key.told, "the lift opens \"Format SD card?\"; the refusal still waits");
    Click(DialogStop(1));
    world::DrawFrame();
    Settle();
    Check(ToastWords() == kWait25 && marks.Bad() == 0 && !folloup::Settings().key.told,
          "Format chosen: the wait stands, the refusal neither told nor sounded (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    FormatSucceeds();
    Check(ToastWords() == "SD card formatted" && marks.Bad() == 0 && !folloup::Settings().key.told,
          "the format's outcome is told, and the refusal still waits (" + ToastWords() + ")");
    KeyDown();
    Check(ToastWords() == kKeyRefused && marks.Bad() == 1 && folloup::Settings().key.told,
          "the outcome gone: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    KeyDown();
    KeyForgotten();
}

// The Sticky unlocked on Settings with a refusal held and the lock screen holding news of its own: the lock's news is told after the unlock sound, and
// the refusal waits behind it, told, once, with its sound, when that news goes — never told at the unlock only to be replaced.
void TestKeyRefusedUnlock()
{
    namespace ls = folloup::lock_screen;
    Ready();
    KeySaves();
    Open();
    KeyDown();
    ls::Show();
    Settle();
    const Marks marks;
    GoogleAnswers(world::GeminiAnswer::kRefused);
    folloup::ShowNews(lv_screen_active(), widgets::ToastKind::kDone, "Transcript saved", folloup::kFooterToastLowest);
    Settle();
    Check(ls::Locked() && marks.Bad() == 0 && !folloup::Settings().key.told, "locked: the refusal and the lock's news both wait");
    ls::Hide(true);
    Settle();
    Check(!ls::Locked() && ToastWords() != kKeyRefused && marks.Bad() == 0 && !folloup::Settings().key.told,
          "unlocked: the refusal is not told while the lock's news waits for the unlock sound to end (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    Wait(1000);
    Settle();
    Check(ToastWords() == "Transcript saved" && marks.Bad() == 0 && !folloup::Settings().key.told,
          "the lock's news is told, and the refusal waits behind it (" + ToastWords() + ")");
    Wait(static_cast<uint32_t>(dt::kMotionToastDwellDelayMs));
    Settle();
    Check(ToastWords() == kKeyRefused && marks.Bad() == 1 && folloup::Settings().key.told,
          "the lock's news gone: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    KeyDown();
    KeyForgotten();
}

// How long sound.unlock plays: its notes' sum.
uint32_t UnlockSoundMs()
{
    uint32_t ms = 0;
    for (const dt::SoundNote &note : dt::kSoundUnlock) {
        ms += note.ms;
    }
    return ms;
}

// The Sticky unlocked on Settings by the double press, a refusal held and no news of the lock's own: the refusal waits for the unlock sound to end, as
// the lock's news does. Its error cue in the unlock's pass would replace the unlock sound, since the buzzer keeps only the latest request.
void TestKeyRefusedUnlockAlone()
{
    namespace ls = folloup::lock_screen;
    Ready();
    KeySaves();
    Open();
    KeyDown();
    ls::Show();
    Settle();
    const Marks marks;
    const int unlocks = s_unlocks;
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(ls::Locked() && marks.Bad() == 0 && !folloup::Settings().key.told, "locked: the refusal waits");
    lv_refr_now(nullptr);
    ResetDirty();
    ls::OnDoublePress();
    Wait(1000);
    Settle();
    Check(!ls::Locked() && s_unlocks == unlocks + 1, "the double press unlocks, with sound.unlock (" + N(s_unlocks - unlocks) + ")");
    Check(s_frames == 2 && s_full_frames == 1 && s_last_full == 1,
          "two frames: the unlock's full refresh, then the refusal's one partial (" + N(s_frames) + " frames, " + N(s_full_frames) + " full, the full one " +
              N(s_last_full) + ")");
    Check(ToastWords() == kKeyRefused && marks.Bad() == 1 && folloup::Settings().key.told,
          "unlocked: the held refusal is told, with its sound, once (" + ToastWords() + ", " + N(marks.Bad()) + ")");
    Check(s_error_ms >= s_unlock_ms + UnlockSoundMs(),
          "the refusal's error cue comes after the unlock sound has played, not in its pass (unlock at " + N(static_cast<int>(s_unlock_ms)) +
              " ms, error at " + N(static_cast<int>(s_error_ms)) + " ms, the sound " + N(static_cast<int>(UnlockSoundMs())) + " ms)");
    KeyDown();
    KeyForgotten();
}

// "Show it after" (the person, 2026-12-28): a key saved or deleted while another toast stands on Settings is never dropped. It waits as a held refusal
// does and is told, once, with its sound, when that toast goes. The setup page's cue still sounds as the write lands, since no toast sounded for it then.
void TestKeyNewsAfterToast()
{
    using web_portal::PageWrite;
    using web_portal::WriteResult;
    const std::string no_card = "No SD card. Insert one to format it.";
    // Behind Format SD's "No SD card…": saved from the page.
    Ready();
    Open();
    ShowStorageBySwipe();
    CardIn(false);
    Tap(Coords(P().format));
    Check(ToastWords() == no_card, "Format SD with no card: its toast stands (" + ToastWords() + ")");
    Marks marks;
    PageKeySaves();
    Check(ToastWords() == no_card && marks.Ok() == 1 && marks.Draws() == 0 && !folloup::Settings().key.told,
          "a key saved from the page: \"No SD card\" stays, the page's cue sounds once, and the news waits (+" + N(marks.Ok()) + ")");
    Wait(static_cast<uint32_t>(dt::kMotionToastDwellDelayMs));
    Settle();
    Check(ToastWords() == kKeySaved && ToastIsDone() && marks.Ok() == 2 && marks.Draws() == 1 && folloup::Settings().key.told,
          "its 5 s over: \"" + kKeySaved + "\" is told, with its own sound, once (+" + N(marks.Ok()) + ", " + ToastWords() + ")");
    KeyDown();
    router::PushRoute("cover");
    Settle();
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing() && marks.Ok() == 2 && marks.Draws() == 1, "and only once");

    // The latest wins: saved, then deleted, both behind the toast: only the deletion is told, once.
    Tap(Coords(P().format));
    marks = Marks();
    PageKeySaves();
    PageKeyDeletes();
    Check(ToastWords() == no_card && marks.Ok() == 2 && marks.Draws() == 0, "saved, then deleted, behind the toast: two cues, the news waits");
    Wait(static_cast<uint32_t>(dt::kMotionToastDwellDelayMs));
    Settle();
    Check(ToastWords() == kKeyDeleted && ToastIsInfo() && marks.Ok() == 3 && marks.Draws() == 1,
          "the toast gone: only the latest, \"" + kKeyDeleted + "\", is told, once (" + ToastWords() + ")");
    KeyDown();
    CardIn(true);
    KeyForgotten();
}

// "Show it on return" (the person, 2026-12-28): a key saved behind a toast, then Settings left by the press that takes the toast down — a tap on the
// footer's Wi-Fi tile — is told the next time Settings is on top, as a held refusal is.
void TestKeyNewsHeldAsSettingsLeft()
{
    const std::string no_card = "No SD card. Insert one to format it.";
    Ready();
    Open();
    ShowStorageBySwipe();
    CardIn(false);
    Tap(Coords(P().format));
    const Marks marks;
    KeySaves();
    Check(ToastWords() == no_card && marks.Ok() == 0 && !folloup::Settings().key.told, "a key saved behind the toast waits");
    Tap(Coords(Tile(1)));
    Check(lv_screen_active() != P().root && marks.Ok() == 0 && !folloup::Settings().key.told,
          "a tap on the Wi-Fi tile takes the toast down and leaves Settings: the news is neither told nor sounded");
    Open();
    Check(ToastWords() == kKeySaved && marks.Ok() == 1 && folloup::Settings().key.told, "Settings on top again: told, with its sound, once (" + ToastWords() + ")");
    KeyDown();
    CardIn(true);
    KeyForgotten();
}

// A key saved during a format waits behind its wait and its outcome, and is told when the outcome goes.
void TestKeyNewsAfterFormat()
{
    Ready();
    Open();
    StartFormatByTouch();
    const Marks marks;
    KeySaves();
    Check(ToastWords() == kWait25 && marks.Ok() == 0 && !folloup::Settings().key.told, "a key saved during a format: the wait stays, the news waits");
    FormatSucceeds();
    Check(ToastWords() == "SD card formatted" && marks.Ok() == 1 && !folloup::Settings().key.told, "the format's outcome is told; the news still waits");
    KeyDown();
    Check(ToastWords() == kKeySaved && marks.Ok() == 2 && folloup::Settings().key.told,
          "the outcome gone: \"" + kKeySaved + "\" is told, with its sound (" + ToastWords() + ")");
    KeyDown();
    KeyForgotten();
}

// --- A Mic or Wake word flip whose write is refused (FOLLOUP_UI_PORT §20) ---------------------------------------

struct Refusal {
    bool mic_row;  // the Mic row's flip, else Wake word's
    bool was;      // where the switch stands before the flip
    const char *words;
    const char *what;
};
const Refusal kRefusals[] = {
    {true, true, "Mic didn\xE2\x80\x99t turn off. Try again.", "Mic on to off"},
    {true, false, "Mic didn\xE2\x80\x99t turn on. Try again.", "Mic off to on"},
    {false, true, "Wake word didn\xE2\x80\x99t turn off. Try again.", "Wake word on to off"},
    {false, false, "Wake word didn\xE2\x80\x99t turn on. Try again.", "Wake word off to on"},
};

std::vector<uint8_t> Frame() { return std::vector<uint8_t>(s_l8, s_l8 + sizeof s_l8); }

// The pixels of the glass that differ from `before` outside the toast: its box and the offset below and right of it.
int ChangedOutsideToast(const std::vector<uint8_t> &before)
{
    const Box box = Coords(widgets::ToastNow().box);
    int changed = 0;
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            const bool in_x = x >= box.x1 && x <= box.x2 + dt::kSpacingSm;
            const bool in_y = y >= box.y1 && y <= box.y2 + dt::kSpacingSm;
            changed += !(in_x && in_y) && s_l8[y * kW + x] != before[y * kW + x];
        }
    }
    return changed;
}

// One refused flip under test: its row, pressed by OK or by a finger on it, and the words a failed check names it by.
struct Flipping {
    const Refusal &c;
    bool by_keys;
    fs::Parts p;
    const widgets::ToggleRow &Row() const { return c.mic_row ? p.mic : p.wake_word; }
    std::string How() const { return std::string(c.what) + (by_keys ? " by key" : " by touch") + ": "; }
    void Press() const
    {
        if (by_keys) {
            PressKey(LV_KEY_ENTER);
        } else {
            Tap(Coords(Row().root));
        }
    }
};

// The first refused press: the switch goes back, nothing else on the page changes, and the error toast says so with its one sound, in one frame. Returns
// the frame before the press.
std::vector<uint8_t> CheckRefused(const Flipping &f, const folloup::VoiceData &voice)
{
    const Refusal &c = f.c;
    const bool by_keys = f.by_keys;
    const fs::Parts &p = f.p;
    const widgets::ToggleRow &row = f.Row();
    const std::string how = f.How();
    const folloup::VoiceData kept = s_voice_stored;
    const std::string state = TextOf(row.state), name = widgets::NavFooterMicName(p.footer);
    const std::string home_name = widgets::NavFooterMicName(folloup::home::Footer());
    const int thumb = Coords(Child(row.toggle, 0)).x1, wake_h = Coords(p.wake_word.root).H(), stores = s_voice_stores;
    const bool wake_off = Disabled(p.wake_word.toggle), no_reason = Hidden(p.wake_word.reason);
    Check(On(row) == c.was && state == (c.was ? "On" : "Off") && wake_off == !voice.mic,
          how + "the scene stands as asked");
    lv_refr_now(nullptr);
    const std::vector<uint8_t> before = Frame();

    s_voice_refuses = true;
    const Marks marks;
    ResetDirty();
    f.Press();
    Check(s_voice_stores == stores + 1 && s_voice_stored.mic == kept.mic && s_voice_stored.wake_word == kept.wake_word,
          how + "the store is asked once and keeps what it had");
    Check(folloup::Voice().mic == voice.mic && folloup::Voice().wake_word == voice.wake_word,
          how + "Voice() is unchanged");
    Check(On(row) == c.was && TextOf(row.state) == state && Coords(Child(row.toggle, 0)).x1 == thumb,
          how + "the switch, its thumb and its word are back (" + TextOf(row.state) + ")");
    Check(widgets::ToastShowing() && ToastWords() == c.words && ToastIsWarning(),
          how + "the error toast says \"" + c.words + "\" (" + ToastWords() + ")");
    Check(marks.Draws() == 1 && marks.Bad() == 1 && marks.Ok() == 0,
          how + "told once, with one error sound (+" + N(marks.Bad()) + " error, +" + N(marks.Ok()) + " success)");
    Check(s_frames == 1, how + "one frame to the glass (" + N(s_frames) + ")");
    Check(widgets::NavFooterMicName(P().footer) == name &&
              widgets::NavFooterMicName(folloup::home::Footer()) == home_name,
          how + "both footers' mics are as they were");
    Check(Disabled(p.wake_word.toggle) == wake_off && Hidden(p.wake_word.reason) == no_reason &&
              Coords(p.wake_word.root).H() == wake_h,
          how + "the Wake word row is enabled or disabled as it was");
    if (widgets::ToastShowing()) {
        const Box toast = Coords(widgets::ToastNow().box), toggle = Coords(row.toggle);
        Check(toast.x1 == 16 && toast.x2 == 463 && toast.y1 == 600 && toast.y2 == 695,
              how + "the card stands where the access point's does, 448 by 96 at y 600-695 (y " + N(toast.y1) + ".." +
                  N(toast.y2) + ")");
        Check(toggle.y2 + dt::kFocusRingReach < toast.y1, how + "the card is clear of the toggle and its ring");
        const int changed = ChangedOutsideToast(before);
        Check(changed == 0, how + "outside the card the glass is as before the press (" + N(changed) + " px differ)");
    }
    Check(Ringed(row.toggle) == by_keys && (!by_keys || lv_group_get_focused(G()) == row.toggle),
          how + "the ring is as the input left it");
    if (by_keys && !c.mic_row && c.was) {
        SaveFrame("v_wake_fail");
    }
    return before;
}

// The card goes as the focus leaves the switch, or as a finger lands elsewhere; the glass is then `before`, the one before the flip, to the pixel.
void CheckCardGoes(const Flipping &f, const std::vector<uint8_t> &before)
{
    const std::string how = f.How();
    // UP and back, not DOWN: the step after Wake word, or after Mic with Wake word skipped, moves the page to keep Setup guide whole.
    if (f.by_keys) {
        PressKey(LV_KEY_PREV);
        Check(!widgets::ToastShowing(), how + "UP moves off the switch and takes the toast away");
        PressKey(LV_KEY_NEXT);
        Check(!widgets::ToastShowing() && Frame() == before,
              how + "back on the switch the glass is as before the flip");
    } else {
        Tap(Coords(f.p.title));
        Check(!widgets::ToastShowing() && On(f.Row()) == f.c.was,
              how + "a tap elsewhere takes the toast away, the switch where it was");
    }
    f.Press();  // refused, so the card stands again
    Check(On(f.Row()) == f.c.was && ToastWords() == f.c.words, how + "a refused flip after that is told again");
}

// The switch raised the card, so the same press again, by OK or by a finger on its row, leaves it standing: the kit draws nothing and sounds the
// kind again.
void CheckPressAgain(const Flipping &f)
{
    const Refusal &c = f.c;
    const bool by_keys = f.by_keys;
    const widgets::ToggleRow &row = f.Row();
    const std::string how = f.How();
    const Marks again;
    ResetDirty();
    f.Press();
    Check(On(row) == c.was && widgets::ToastShowing() && ToastWords() == c.words && again.Bad() == 1 && again.Ok() == 0,
          how + "a second refused press on it says the same, with one error sound (+" + N(again.Bad()) + ")");
    Check(again.Draws() == 0 && s_frames == 0, how + "the toast stands and nothing redraws (draws " + N(again.Draws()) +
                                                   ", frames " + N(s_frames) + ")");
    if (!by_keys) {
        // On the switch itself, not the row's name: the same.
        const Marks on_switch;
        ResetDirty();
        Tap(Coords(row.toggle));
        Check(widgets::ToastShowing() && on_switch.Draws() == 0 && on_switch.Bad() == 1 && s_frames == 0,
              how + "a tap on the switch leaves it standing too, drawing nothing (frames " + N(s_frames) + ")");
    }
}

// The store takes the next flip: the switch turns and the card goes, in one frame. `voice` is what stood before the refusals.
void CheckKept(const Flipping &f, const folloup::VoiceData &voice)
{
    const Refusal &c = f.c;
    const widgets::ToggleRow &row = f.Row();
    const std::string how = f.How();
    s_voice_refuses = false;
    const Marks works;
    ResetDirty();
    f.Press();
    Check(s_frames == 1, how + "the flip that is kept redraws the switch and drops the toast in one frame (" + N(s_frames) + ")");
    const bool mic = c.mic_row ? !c.was : voice.mic, wake = c.mic_row ? voice.wake_word : !c.was;
    Check(On(row) == !c.was && TextOf(row.state) == (c.was ? "Off" : "On"), how + "the next flip turns the switch");
    Check(folloup::Voice().mic == mic && folloup::Voice().wake_word == wake && s_voice_stored.mic == mic &&
              s_voice_stored.wake_word == wake,
          how + "and is in use and kept");
    Check(!widgets::ToastShowing() && works.Draws() == 0 && works.Bad() == 0 && works.Ok() == 0,
          how + "with no toast and no sound");
}

// A refused flip, start to end: told, gone, told again, standing through the same press, and at last kept.
void TestRefusedFlip(const Refusal &c, bool by_keys)
{
    Ready();
    folloup::SetMic(c.mic_row ? c.was : true);
    folloup::SetWakeWord(c.mic_row ? true : c.was);
    folloup::RefreshFooterMics();
    Open();
    const Flipping f{c, by_keys, P()};
    if (by_keys) {
        Ring(f.Row().toggle);
    }
    const folloup::VoiceData voice = folloup::Voice();
    const std::vector<uint8_t> before = CheckRefused(f, voice);
    CheckCardGoes(f, before);
    CheckPressAgain(f);
    CheckKept(f, voice);
}

void TestVoiceRefused()
{
    for (const Refusal &c : kRefusals) {
        TestRefusedFlip(c, true);
        TestRefusedFlip(c, false);
    }
    // Mic's card standing, then a Wake word refusal: one card, in Wake word's words. First with no press to take Mic's
    // away, then as a person gets there, by key and by touch.
    const std::string mic_off = kRefusals[0].words, wake_off = kRefusals[2].words;
    Ready();
    Open();
    Ring(P().mic.toggle);
    s_voice_refuses = true;
    PressKey(LV_KEY_ENTER);
    Check(ToastWords() == mic_off, "Mic's refusal stands (" + ToastWords() + ")");
    const Marks replace;
    Flip(P().wake_word.toggle);
    Check(ToastWords() == wake_off && replace.Draws() == 1 && replace.Bad() == 1,
          "a Wake word refusal while it stands replaces the words, with one error sound (" + ToastWords() + ")");

    Ready();
    Open();
    Ring(P().mic.toggle);
    s_voice_refuses = true;
    PressKey(LV_KEY_ENTER);
    PressKey(LV_KEY_NEXT);
    Check(!widgets::ToastShowing() && lv_group_get_focused(G()) == P().wake_word.toggle,
          "DOWN to Wake word takes Mic's toast away");
    PressKey(LV_KEY_ENTER);
    Check(ToastWords() == wake_off, "and OK there tells Wake word's (" + ToastWords() + ")");

    Ready();
    Open();
    s_voice_refuses = true;
    Tap(Coords(P().mic.root));
    Tap(Coords(P().wake_word.root));
    Check(ToastWords() == wake_off && On(P().mic) && On(P().wake_word),
          "by touch, Wake word's refusal stands in Mic's place (" + ToastWords() + ")");

    // With the access point on, Wake word stands lowest, at y 510: the card stays clear of it and its ring is kept.
    Ready();
    AccessPointByTap(true);
    Ring(P().wake_word.toggle);
    s_voice_refuses = true;
    PressKey(LV_KEY_ENTER);
    const bool clear = widgets::ToastShowing() &&
                       Coords(P().wake_word.toggle).y2 + dt::kFocusRingReach < Coords(widgets::ToastNow().box).y1;
    const lv_obj_t *wake = P().wake_word.toggle;
    Check(clear && Ringed(P().wake_word.toggle) && lv_group_get_focused(G()) == wake && On(P().wake_word),
          "with the access point on the card is clear of Wake word, its ring kept and its switch On");
    Ready();
}

// --- Archive recordings (APP_ARCHITECTURE §12; the draft archive_mock1) -------------------------------------------------------------------

const std::string kArchiveOlderNews = "Archive older recordings in Settings.";
const std::string kArchiveFailedWords = "Couldn\xE2\x80\x99t archive. Try again.";
const std::string kUnseenCardNews = "Recordings on the card.\nScan files in Settings.";

// `older` recordings past the newest 100 the card keeps, each one Archive may move, and the card read again.
void Recordings(int older)
{
    world::listing.clear();
    for (int i = 0; i < older + 100; ++i) {
        char id[32];
        std::snprintf(id, sizeof id, "rec_%d_0", 1000 + i);
        world::listing.push_back(world::Recording(id, recording_archive_service::RecordingTag::kNote, world::At(2026, 1, 1 + i / 100, i / 60 % 24, i % 60), 3000, ""));
    }
    world::Count();
    CardRead();
}

// Settings on top with `older` recordings Archive may move: put on the card with Settings up, where the news is never told.
void ArchiveReady(int older)
{
    widgets::ClearToast();
    Ready();
    Open();
    Recordings(older);
}

// DOWN until the focus is on `target`, as a person walks.
void WalkTo(lv_obj_t *target)
{
    for (int i = 0; i < 12; ++i) {
        PressKey(LV_KEY_NEXT);
        if (lv_group_get_focused(G()) == target) {
            return;
        }
    }
    Check(false, "DOWN reaches the control");
}

// The keys' path to the dialog's yes: OK on the ringed control, DOWN to Archive, OK. The wait's frame is not yet drawn.
void ArchiveByKeys()
{
    WalkTo(P().archive);
    PressKey(LV_KEY_ENTER);
    PressKey(LV_KEY_NEXT);
    PressKey(LV_KEY_ENTER);
}

// The status task's poll, `seconds` on.
void PollAfter(int seconds)
{
    host_stub::g_now_us += static_cast<int64_t>(seconds) * 1000 * 1000;
    world::Poll();
    Settle();
}

// The archive ends and the status task lands it.
void ArchiveFinishes(recording_archive_service::ArchiveOutcome outcome)
{
    world::ArchiveEnds(outcome);
    PollAfter(1);
}

// The dialog's message, its second child (widgets/dialog.h).
std::string DialogMessage()
{
    lv_obj_t *catcher = Child(lv_screen_active(), lv_obj_get_child_count(lv_screen_active()) - 1);
    return TextOf(Child(Child(Child(catcher, 0), 0), 1));
}

// The draft's frames, under its names, for the gate-2 sheet: at rest, at Storage, the ring on each button, the dialog, the wait and each word Archive says.
void TestArchiveFrames()
{
    ArchiveReady(105);
    SaveFrame("button_rest");
    ShowStorageBySwipe();
    SaveFrame("button_storage");

    ArchiveReady(105);
    WalkTo(P().archive);
    SaveFrame("button_ring_archive");
    PressKey(LV_KEY_NEXT);
    SaveFrame("button_ring_format");
    PressKey(LV_KEY_NEXT);
    SaveFrame("button_ring_setup");

    ArchiveReady(105);
    WalkTo(P().archive);
    PressKey(LV_KEY_ENTER);
    SaveFrame("button_dialog");
    Check(widgets::DialogOpen() && lv_group_get_focused(G()) == DialogStop(0) && Label(DialogStop(0)) == "Cancel" && Label(DialogStop(1)) == "Archive",
          "\"Archive recordings?\" opens on Cancel, its other button Archive");
    Check(DialogMessage() == "105 older recordings leave your lists but stay on the card. Open to-dos and follow-ups stay.", "it says how many would move (" + DialogMessage() + ")");
    PressKey(LV_KEY_NEXT);
    SaveFrame("button_dialog_action");
    const int started = world::archive_started;
    PressKey(LV_KEY_ENTER);
    SaveFrame("button_wait0");
    world::DrawFrame();
    Check(world::archive_started == started + 1, "once the wait's frame is whole, the archive starts");
    world::ArchiveMoves(40);
    PollAfter(5);
    SaveFrame("button_wait40");
    ArchiveFinishes(recording_archive_service::ArchiveOutcome::kDone);
    SaveFrame("button_done");

    // By touch: no ring; one recording, and a count of four digits.
    ArchiveReady(1);
    ShowStorageBySwipe();
    Click(P().archive);
    SaveFrame("button_dialog_one");
    Check(DialogMessage() == "1 older recording leaves your lists but stays on the card. Open to-dos and follow-ups stay.", "one recording reads in the singular (" + DialogMessage() + ")");
    Click(DialogStop(0));
    Recordings(1105);
    Click(P().archive);
    SaveFrame("button_dialog_big");
    Click(DialogStop(1));
    world::DrawFrame();
    world::ArchiveMoves(1000);
    PollAfter(5);
    SaveFrame("button_wait_big");
    ArchiveFinishes(recording_archive_service::ArchiveOutcome::kStopped);
    SaveFrame("button_stopped_big");
    Check(ToastWords() == "Archived 1000 of 1105. Try again for the rest.", "stopped part way, it says how many of how many (" + ToastWords() + ")");
    widgets::ClearToast();
}

// While recordings move, no phrase, hold, hands-free start or press starts anything over the wait `wait0`.
void TestArchiveWaitStartsNothing(const std::string &wait0)
{
    namespace hf = folloup::hands_free;
    // Nothing starts over it.
    const int error0 = s_error;
    s_heard = true;
    hf::Poll();
    Settle();
    Check(!s_listening, "the wake word does not listen while recordings move");
    CheckNothingStarts("a phrase heard while recordings move", error0, wait0);
    folloup::record::Begin();
    Settle();
    CheckNothingStarts("a hold told while recordings move", error0, wait0);
    folloup::record::BeginHandsFree();
    Settle();
    CheckNothingStarts("a hands-free start while recordings move", error0, wait0);
    Click(P().archive);
    Check(!widgets::DialogOpen(), "a press on the disabled Archive recordings asks nothing");
    Check(!folloup::settings::AccessPointFailed() && ToastWords() == wait0, "an access point that fails to start leaves the wait standing");
}

// The wait's count steps on the glass no faster than every 5 s, in one frame.
void TestArchiveWaitSteps(const std::string &wait0)
{
    world::ArchiveMoves(5);
    ResetDirty();
    PollAfter(1);
    Check(ToastWords() == wait0 && s_frames == 0, "1 s on, the count has not stepped on the glass (" + ToastWords() + ")");
    ResetDirty();
    PollAfter(4);
    Check(ToastWords() == "Archiving\xE2\x80\xA6 5 of 105. Nothing responds." && s_frames == 1, "5 s on, it steps in one frame (" + ToastWords() + ", " + N(s_frames) + ")");
    world::ArchiveMoves(5);
    PollAfter(2);
    Check(ToastWords() == "Archiving\xE2\x80\xA6 5 of 105. Nothing responds.", "2 s after a step it waits for the next one");
    PollAfter(3);
    Check(ToastWords() == "Archiving\xE2\x80\xA6 10 of 105. Nothing responds.", "and steps again 5 s after it");
}

// The outcome is told once, with its sound; presses act again and the ring goes back to Archive recordings.
void TestArchiveWaitEnds()
{
    namespace hf = folloup::hands_free;
    const Marks end;
    ArchiveFinishes(recording_archive_service::ArchiveOutcome::kDone);
    Check(ToastWords() == "Archived 105 recordings" && ToastIsDone() && end.Ok() == 1 && end.Bad() == 0, "the outcome, with the success sound (" + ToastWords() + ")");
    Check(!world::input_held && !folloup::Archiving() && !folloup::NothingResponds(), "presses act again");
    Check(!Disabled(P().archive) && Label(P().archive) == "Archive recordings" && widgets::DisabledReason(P().archive) == nullptr, "Archive recordings is as it was");
    Check(lv_group_get_focused(G()) == P().archive && Ringed(P().archive), "and ringed again, where the person left it");
    Check(world::listing.size() == 100, "the newest 100 stay on the card");
    const Marks again;
    Open();
    Check(!widgets::ToastShowing() && again.Ok() == 0, "Settings built again tells it no more");
    hf::Poll();
    Check(s_listening, "and the wake word listens again");
    hf::ReleaseMic();
}

// Cancel moves nothing. The yes: nothing responds until the outcome, as during a format; the button is disabled and reads "Archiving…" with the wait as its
// reason; the count steps no faster than every 5 s; the outcome is told once, with its sound, and the ring goes back to Archive recordings.
void TestArchiveWait()
{
    namespace hf = folloup::hands_free;
    const std::string wait0 = "Archiving\xE2\x80\xA6 0 of 105. Nothing responds.";
    ArchiveReady(105);
    const int started = world::archive_started;
    WalkTo(P().archive);
    PressKey(LV_KEY_ENTER);
    PressKey(LV_KEY_ENTER);  // Cancel
    world::DrawFrame();
    Check(!widgets::DialogOpen() && !widgets::ToastShowing() && !world::input_held && world::archive_started == started && !folloup::Archiving() &&
              lv_group_get_focused(G()) == P().archive,
          "Cancel closes it and nothing moves, the focus back on Archive recordings");

    hf::ReleaseMic();
    hf::Poll();
    Check(s_listening, "on Settings at rest, the wake word listens");
    const Marks marks;
    PressKey(LV_KEY_ENTER);
    PressKey(LV_KEY_NEXT);
    PressKey(LV_KEY_ENTER);
    Check(folloup::Archiving() && folloup::NothingResponds() && !folloup::Formatting() && world::input_held, "from the yes every press is dropped");
    Check(Disabled(P().archive) && Label(P().archive) == "Archiving\xE2\x80\xA6", "Archive recordings is disabled and reads Archiving\xE2\x80\xA6 (" + Label(P().archive) + ")");
    Check(ToastWords() == wait0 && marks.Ok() == 0 && marks.Bad() == 0, "the wait toast says how far, with no sound (" + ToastWords() + ")");
    Check(widgets::DisabledReason(P().archive) == widgets::ToastNow().words, "its reason is the wait toast's words");
    Check(lv_group_get_focused(G()) == P().setup_guide, "the focus waits on Setup guide");
    Check(world::archive_started == started, "nothing moves before the wait is on the glass");
    world::DrawFrame();
    Check(world::archive_started == started + 1 && world::ArchiveRunning(), "once the wait's frame is whole, the archive starts, once");

    TestArchiveWaitStartsNothing(wait0);
    TestArchiveWaitSteps(wait0);
    TestArchiveWaitEnds();
}

// An archive whose task never starts, or refuses to, is told as failed, and presses act again.
void TestArchiveStartFails()
{
    // The task that never starts: past the bound, given up as failed, and a late frame asks nothing.
    ArchiveReady(105);
    const int started = world::archive_started;
    ArchiveByKeys();
    const Marks marks;
    PollAfter(121);
    Check(ToastWords() == "Couldn\xE2\x80\x99t archive. Try again." && marks.Bad() == 1 && !world::input_held, "the wait's frame never whole: given up as failed (" + ToastWords() + ")");
    world::DrawFrame();
    Check(world::archive_started == started, "a frame after the give-up starts nothing");
    KeyDown();

    // The archive refuses to start.
    ArchiveReady(105);
    world::archive_starts = false;
    ArchiveByKeys();
    world::DrawFrame();
    PollAfter(1);
    Check(ToastWords() == "Couldn\xE2\x80\x99t archive. Try again." && !world::input_held, "a task that cannot start: failed (" + ToastWords() + ")");
    KeyDown();
}

// It ends while another screen covers Settings: told when Settings is back, once.
void TestArchiveEndsUnderCover()
{
    ArchiveReady(105);
    ArchiveByKeys();
    world::DrawFrame();
    router::PushRoute("cover");
    Settle();
    const Marks under;
    ArchiveFinishes(recording_archive_service::ArchiveOutcome::kDone);
    Check(under.Ok() == 0, "under another screen it sounds nothing");
    router::Pop();
    Settle();
    Check(ToastWords() == "Archived 105 recordings" && under.Ok() == 1, "back on Settings it is told (" + ToastWords() + ")");
    widgets::ClearToast();
}

// Each way it can end, in the draft's words, with its mark and sound, and presses acting again. A card taken out reads No card as the outcome shows.
void TestArchiveOutcomes()
{
    using Outcome = recording_archive_service::ArchiveOutcome;
    struct Case {
        const char *frame;
        int older, moved;
        Outcome outcome;
        const char *words;
        bool done, info;
    };
    const Case cases[] = {
        {"button_done_one", 1, 0, Outcome::kDone, "Archived 1 recording", true, false},
        {"button_stopped", 105, 40, Outcome::kStopped, "Archived 40 of 105. Try again for the rest.", false, false},
        {"button_failed", 105, 0, Outcome::kFailed, "Couldn\xE2\x80\x99t archive. Try again.", false, false},
        {"button_gone", 105, 0, Outcome::kNoCard, "Couldn\xE2\x80\x99t archive: no SD card. Insert one and try again.", false, false},
        {nullptr, 105, 0, Outcome::kNothing, "Nothing to archive. The newest 100 stay.", false, true},
    };
    for (const Case &c : cases) {
        const std::string what = std::string(c.words) + ": ";
        ArchiveReady(c.older);
        ArchiveByKeys();
        world::DrawFrame();
        world::ArchiveMoves(c.moved);
        if (c.outcome == Outcome::kNoCard) {
            CardIn(false);
        }
        const Marks marks;
        ArchiveFinishes(c.outcome);
        Check(ToastWords() == c.words, what + "the toast says it (" + ToastWords() + ")");
        Check(c.done ? ToastIsDone() && marks.Ok() == 1 && marks.Bad() == 0 : c.info ? ToastIsInfo() && marks.Ok() == 1 && marks.Bad() == 0 : ToastIsWarning() && marks.Bad() == 1 && marks.Ok() == 0,
              what + "with its mark and its sound (ok " + N(marks.Ok()) + ", error " + N(marks.Bad()) + ")");
        Check(!world::input_held && !folloup::Archiving() && !Disabled(P().archive) && Label(P().archive) == "Archive recordings", what + "presses act again, the button as it was");
        Check(lv_group_get_focused(G()) == P().archive, what + "the focus back on Archive recordings");
        if (c.outcome == Outcome::kNoCard) {
            Check(TextOf(P().sd_free) == "No card", what + "the status says No card");
        }
        if (c.frame != nullptr) {
            SaveFrame(c.frame);
        }
        KeyDown();
        Check(!widgets::ToastShowing(), what + "the next press takes it away");
    }
    TestArchiveStartFails();
    TestArchiveEndsUnderCover();
}

// What an earlier press was told is no longer true: the card goes back, and the press asks, the card gone with it.
void TestArchiveRefusalCardBack()
{
    ArchiveReady(105);
    CardIn(false);
    ShowStorageBySwipe();
    Click(P().archive);
    CardIn(true);
    Click(P().archive);
    Check(widgets::DialogOpen() && !widgets::ToastShowing(), "a card gone in since: the press asks, and the stale \"No SD card\" card is gone");
    Click(DialogStop(0));
}

// With no index of the card in, its first check running or failed, what Archive could move is not known: a press says
// it could not archive and asks nothing, and Settings shown again draws nothing.
void TestArchiveRefusalUnchecked()
{
    ArchiveReady(105);
    world::index_stands = false;
    ShowStorageBySwipe();
    const Marks marks;
    const int asked = world::checks_asked;
    Click(P().archive);
    Check(ToastWords() == kArchiveFailedWords && ToastIsWarning() && marks.Bad() == 1 && !widgets::DialogOpen(),
          "with the card not checked the press says it could not archive (" + ToastWords() + ")");
    Check(world::checks_asked == asked + 1, "and asks for a check, so the next press can (" + N(world::checks_asked - asked) + ")");
    world::index_stands = true;
    Click(P().archive);
    Check(widgets::DialogOpen() && !widgets::ToastShowing(), "checked since: the press asks, and that card is gone");
    Click(DialogStop(0));

    ArchiveReady(105);
    // Home's news may have been told as ArchiveReady passed it, and the cover is not Settings: both are on a timer's
    // phase, so clear the one and keep the mark for the other.
    folloup::KeepArchiveToldMark(100);
    widgets::ClearToast();
    router::PushRoute("cover");
    Settle();
    world::index_stands = false;
    router::Pop();
    Settle();
    Check(!widgets::ToastShowing(), "Settings back on top with the card not checked draws nothing");
    world::index_stands = true;
}

// A press that can move nothing asks nothing and says why, with the error sound, or with the info one's success sound: the button stays enabled and raised it.
void TestArchiveRefusals()
{
    struct Case {
        const char *frame, *words;
        bool info;
    };
    const Case cases[] = {
        {"button_nothing", "Nothing to archive. The newest 100 stay.", true},
        {"button_nocard", "No SD card. Insert one to archive.", false},
        {"button_unchecked", "Couldn\xE2\x80\x99t archive. Try again.", false},
        {"button_transcribing", "A recording is transcribing. Try again when it\xE2\x80\x99s done.", false},
    };
    for (const Case &c : cases) {
        const std::string what = std::string(c.words) + ": ";
        const std::string kind = c.frame;
        ArchiveReady(kind == "button_nothing" ? 0 : 105);
        if (kind == "button_nocard") {
            CardIn(false);
        }
        world::index_stands = kind != "button_unchecked";
        world::transcription_in_flight = kind == "button_transcribing";
        WalkTo(P().archive);
        const Marks marks;
        const int started = world::archive_started;
        PressKey(LV_KEY_ENTER);
        SaveFrame(c.frame);
        Check(!widgets::DialogOpen() && ToastWords() == c.words && !world::input_held && !Disabled(P().archive), what + "it asks nothing and says why (" + ToastWords() + ")");
        Check(c.info ? ToastIsInfo() && marks.Bad() == 0 && marks.Ok() == 1 : ToastIsWarning() && marks.Bad() == 1 && marks.Ok() == 0, what + "with its mark and sound");
        const Box card = Coords(widgets::ToastNow().box), button = Coords(P().archive);
        if (card.y1 <= button.y2 + 10) {  // the toast's reach for a ring
            Check(!Ringed(P().archive), what + "the card stands over the button or its ring, so no ring shows");
            PressKey(LV_KEY_ENTER);
            Check(!widgets::ToastShowing() && Ringed(P().archive) && !widgets::DialogOpen(), what + "the next press takes the card away and rings the button, pressing nothing");
        } else {
            const Marks again;
            PressKey(LV_KEY_ENTER);
            Check(again.Draws() == 0 && again.Bad() == (c.info ? 0 : 1) && again.Ok() == (c.info ? 1 : 0), what + "a second press says it again and draws nothing");
        }
        Check(world::archive_started == started, what + "nothing moves");
        widgets::ClearToast();
    }
    world::index_stands = true;
    world::transcription_in_flight = false;

    TestArchiveRefusalCardBack();
    TestArchiveRefusalUnchecked();
}

// Home at rest with `older` recordings that can move, the news looked for once.
void Home(int older)
{
    widgets::ClearToast();
    Ready();
    Recordings(older);
    Settle();
    folloup::archive_news::Poll();
    Settle();
}

// Whether the toast standing is the news that older recordings can be archived.
bool Told()
{
    return widgets::ToastShowing() && ToastWords() == kArchiveOlderNews;
}

// The news looked for again, and the glass settled.
void Look()
{
    folloup::archive_news::Poll();
    Settle();
}

// The draft's Home: three recordings, and the news as it draws it.
void TestArchiveNewsFrames()
{
    widgets::ClearToast();
    Ready();
    world::listing.push_back(world::Recording("20261129-091500-a001", recording_archive_service::RecordingTag::kNote, world::At(2026, 11, 29, 9, 15), 4000, "Call the plumber about the tap"));
    world::listing.push_back(world::Recording("20261128-181000-a002", recording_archive_service::RecordingTag::kTask, world::At(2026, 11, 28, 18, 10), 6000, "Buy oat milk", true));
    world::listing.push_back(world::Recording("20261127-080000-a003", recording_archive_service::RecordingTag::kIdea, world::At(2026, 11, 27, 8, 0), 9000, "A shelf for the hallway"));
    world::Count();
    CardRead();
    // Home picks its greeting at random: the draft's frames drew this one.
    for (size_t i = 0; i < folloup::kGreetingCount; ++i) {
        if (std::strcmp(*folloup::kGreetings[i], "Pick up where you left off") == 0) {
            folloup::home::SetGreeting(i);
        }
    }
    Settle();
    widgets::ClearToast();  // a reminder an earlier case left standing: Home at rest shows none
    Settle();
    Check(!widgets::ToastShowing(), "Home at rest, as the approved frame, shows no toast");
    SaveFrame("home_rest");
    folloup::ShowNews(lv_screen_active(), widgets::ToastKind::kInfo, kArchiveOlderNews.c_str(), folloup::kFooterToastLowest);
    Settle();
    SaveFrame("home_toast");
    widgets::ClearToast();
}

// The news at 25 recordings that can move and again at 50, each mark kept.
void TestArchiveNewsEvery25()
{
    Home(24);
    Check(!widgets::ToastShowing() && !world::arch_mark_stored, "24 that can move: nothing is said");
    const Marks marks;
    Recordings(25);
    Look();
    Check(Told() && ToastIsInfo() && marks.Ok() == 1 && marks.Bad() == 0, "25: \"Archive older recordings in Settings.\", an info with its success sound (" + ToastWords() + ")");
    Check(world::arch_mark_stored && world::arch_mark_value == 1, "the mark 25 is kept (" + N(world::arch_mark_value) + ")");
    widgets::ClearToast();
    Recordings(49);
    Look();
    Check(!widgets::ToastShowing(), "26 to 49 say nothing more");
    Recordings(50);
    Look();
    Check(Told() && world::arch_mark_value == 2, "50 says it again, the mark 50 kept (" + N(world::arch_mark_value) + ")");
    widgets::ClearToast();
}

// The mark is read back after a restart, and comes down with the count below it.
void TestArchiveNewsMarkKept()
{
    // A restart: the mark is read back.
    world::Boot();
    Settle();
    Look();
    Check(!widgets::ToastShowing() && world::arch_mark_value == 2, "after a restart, 50 is not told again");
    Recordings(74);
    Look();
    Check(!widgets::ToastShowing(), "nor anything under 75");
    Recordings(75);
    Look();
    Check(Told() && world::arch_mark_value == 3, "75 is");
    widgets::ClearToast();

    // Archived or deleted below the mark: the mark comes down with the count, and the next 25 more is told.
    Recordings(10);
    Look();
    Check(!widgets::ToastShowing() && world::arch_mark_value == 0, "below 25 the mark goes back to none (" + N(world::arch_mark_value) + ")");
    Recordings(25);
    Look();
    Check(Told(), "and 25 again is told");
    widgets::ClearToast();
}

// One thing the glass may hold that holds the news back: its name, and how it is put up and taken away.
struct Held {
    const char *what;
    void (*hold)();
    void (*release)();
};

// The news is held back while `held` stands, with no mark kept, and told once it has gone.
void CheckNewsHeldBy(const Held &held)
{
    const std::string what = held.what;
    Home(10);
    Check(!widgets::ToastShowing() && world::arch_mark_value == 0, what + ": the mark starts at none");
    held.hold();
    Settle();
    Recordings(30);
    Look();
    Check(!Told() && world::arch_mark_value == 0, what + " holds the news, and no mark is kept (" + ToastWords() + ")");
    held.release();
    Settle();
    Look();
    Check(Told() && world::arch_mark_value == 1, what + " gone, it is told (" + ToastWords() + ")");
    widgets::ClearToast();
    Settle();
}

// What may stand on the glass when the card's news is due.
const std::vector<Held> &GlassHolds()
{
    static const std::vector<Held> kHeld = {
        {"a transcription", [] { world::transcription_in_flight = true; }, [] { world::transcription_in_flight = false; }},
        {"another toast", [] { folloup::ShowNews(lv_screen_active(), widgets::ToastKind::kDone, "Saved as note", folloup::kFooterToastLowest); }, [] { widgets::ClearToast(); }},
        {"the Sticky card", [] { folloup::sticky::Open(); }, [] { folloup::sticky::Close(); }},
        {"the keyboard",
         [] {
             widgets::KeyboardConfig config{};
             config.title = "Device name";
             config.max_length = 63;
             config.action = "Save";
             (void)widgets::OpenKeyboard(config);
         },
         [] { lv_obj_send_event(lv_group_get_obj_by_index(G(), lv_group_get_obj_count(G()) - 2), LV_EVENT_CLICKED, nullptr); }},
        {"a dialog",
         [] {
             widgets::DialogConfig dialog{};
             dialog.title = "Delete recording?";
             dialog.message = "It is removed from the card.";
             dialog.action = "Delete";
             widgets::OpenDialog(dialog);
         },
         [] { widgets::CloseDialog(); }},
        {"the lock screen", [] { folloup::lock_screen::Show(); }, [] { folloup::lock_screen::Hide(false); }},
        {"Settings", [] { router::PushRoute("settings"); }, [] { router::PopToRoot(); }},
        {"a recording", [] { folloup::record::Begin(); },
         [] {
             world::session.duration_ms = 100;
             world::session.phase = recording_session_service::Phase::kFailed;
             world::session.last_error_code = "recording_too_short";
             folloup::record::End();
             Settle();
             widgets::ClearToast();
         }},
        {"a finger on the glass", [] { world::input_down = true; }, [] { world::input_down = false; }},
        {"Welcome",
         [] {
             folloup::OpenWelcome(true);
             router::PushRoute("welcome");
         },
         [] { router::PopToRoot(); }},
    };
    return kHeld;
}

// It waits for what the glass holds, and is told once that has gone.
void TestArchiveNewsWaits()
{
    for (const Held &held : GlassHolds()) {
        CheckNewsHeldBy(held);
    }
    Recordings(0);
    Look();
}

// --- The unseen card's news (APP_ARCHITECTURE §12; string 13 of the scan's table) ------------------------------------

// The card in holds recordings the Sticky never listed, by its identity; 0: every card is known.
void PutUnseenCard(uint64_t card)
{
    world::unseen_card = card;
}

bool ToldUnseen()
{
    return widgets::ToastShowing() && ToastWords() == kUnseenCardNews;
}

// Told once on Home, on two lines, with the info toast's success sound, and not again, after a restart too.
void TestUnseenCardTold()
{
    widgets::ClearToast();
    Ready();
    folloup::home::SetGreeting(0);  // the approved frame's (words_frames/unseen_rec.png)
    Settle();
    const Marks marks;
    PutUnseenCard(11);
    Look();
    Check(ToldUnseen() && ToastIsInfo() && marks.Ok() == 1 && marks.Bad() == 0,
          "an unseen card is told on Home, an info with its success sound (" + ToastWords() + ")");
    SaveFrame("home_unseen");
    const int height = Coords(widgets::ToastNow().box).H();
    widgets::ClearToast();
    folloup::ShowNews(lv_screen_active(), widgets::ToastKind::kInfo, "One.\nTwo.", folloup::kFooterToastLowest);
    Settle();
    Check(Coords(widgets::ToastNow().box).H() == height, "its words stand on their two lines (" + N(height) + " px)");
    widgets::ClearToast();
    Look();
    Check(!widgets::ToastShowing(), "told once: a later look says nothing");
    world::Boot();
    Settle();
    Look();
    Check(!ToldUnseen(), "nor after a restart");
}

// The unseen card's news waits as the archive's does, and is told once the glass is free.
void TestUnseenCardWaits()
{
    uint64_t card = 100;
    for (const Held &held : GlassHolds()) {
        const std::string what = held.what;
        Home(0);
        widgets::ClearToast();
        held.hold();
        Settle();
        PutUnseenCard(++card);
        Look();
        Check(!ToldUnseen(), what + " holds the unseen card's news (" + ToastWords() + ")");
        held.release();
        Settle();
        Look();
        Check(ToldUnseen(), what + " gone, it is told (" + ToastWords() + ")");
        widgets::ClearToast();
        Settle();
    }
}

// With both due the unseen card's comes first and the archive's follows; the archive's mark still comes down while the
// card's news waits; and a count not known stops nothing.
void TestUnseenCardBeforeArchive()
{
    Home(10);
    widgets::ClearToast();
    PutUnseenCard(21);
    Recordings(30);
    Look();
    Check(ToldUnseen() && world::arch_mark_value == 0, "both due: the unseen card's first (" + ToastWords() + ")");
    widgets::ClearToast();
    Look();
    Check(Told() && world::arch_mark_value == 1, "and the archive's after it (" + ToastWords() + ")");

    widgets::ClearToast();
    world::input_down = true;
    PutUnseenCard(31);
    Recordings(0);  // a full 25 under the mark
    Look();
    Check(!widgets::ToastShowing() && world::arch_mark_value == 0,
          "with the card's news waiting the mark still comes down (" + N(world::arch_mark_value) + ")");
    world::input_down = false;
    Look();
    Check(ToldUnseen(), "then it is told");

    widgets::ClearToast();
    Ready();
    world::index_stands = false;
    PutUnseenCard(41);
    Look();
    Check(ToldUnseen(), "with what Archive could move not known it is told all the same (" + ToastWords() + ")");
    world::index_stands = true;
    PutUnseenCard(0);
    widgets::ClearToast();
}

void TestUnseenCardNews()
{
    TestUnseenCardTold();
    TestUnseenCardWaits();
    TestUnseenCardBeforeArchive();
}

// The news on Home: once 25 recordings can move, then once at each 25 more, the mark kept through restarts; it waits for whatever the glass holds.
void TestArchiveNews()
{
    TestArchiveNewsFrames();
    TestArchiveNewsEvery25();
    TestArchiveNewsMarkKept();
    TestArchiveNewsWaits();
}

// The page at boot, its layout and rings, the access point, and the keys' news and refusals.
// --- Scan files (APP_ARCHITECTURE §12; FOLLOUP_UI_PORT §15) ----------------------------------------------------------

namespace archive_ns = recording_archive_service;
using ScanOutcome = archive_ns::ScanOutcome;

const std::string kWait40 = "Scanning\xE2\x80\xA6 40 of 206";
const std::string kScanFailed = "Couldn\xE2\x80\x99t scan the SD card. Try again.";
const std::string kScanStopped = "Scan stopped.\nNothing changed.";

// A press as lvgl_display's watcher takes it (input.cpp): nothing reaches LVGL while input is held, unless the hold
// lets it through.
bool WatchedKey(uint32_t key)
{
    const lvgl_display::Key named = key == LV_KEY_PREV   ? lvgl_display::Key::kUp
                                    : key == LV_KEY_NEXT ? lvgl_display::Key::kDown
                                                         : lvgl_display::Key::kOk;
    if (world::hold.DropsKey(named, false)) {
        return false;
    }
    PressKey(key);
    return true;
}

bool WatchedTap(const Box &box)
{
    if (world::hold.DropsTouch((box.x1 + box.x2) / 2, (box.y1 + box.y2) / 2)) {
        return false;
    }
    Tap(box);
    return true;
}

// Scan files pressed, by keys or by a tap, the press's frame drawn and the scan's task started.
void PressScan(bool keys)
{
    if (keys) {
        WalkTo(P().scan);
        PressKey(LV_KEY_ENTER);
    } else {
        if (Coords(P().scan).y1 > Coords(P().view.frame).y2) {
            NetworkAtTop();  // a finger swipes to it; the page stands one section down
        }
        Tap(Coords(P().scan));
    }
    world::DrawFrame();
    Settle();
}

void ScanFresh()
{
    widgets::ClearToast();
    Ready();
    Open();
}

// The first second runs out, and the frame with "Stop" is whole.
void FirstSecondEnds()
{
    Wait(dt::kMotionWaitIndicatorDelayMs);
    world::DrawFrame();
    Settle();
}

// A scan from Settings afresh, past its first second, 40 of 206 read.
void ScanRunningNow(bool keys)
{
    ScanFresh();
    PressScan(keys);
    world::ScanReads(40, 206);
    FirstSecondEnds();
}

void ScanOver(ScanOutcome outcome, int found = 0, int unread = 0)
{
    world::ScanEnds(outcome, found, unread);
    PollAfter(0);
}

// The first second: nothing drawn, the label as it was, every press dropped; the scan's task starts once the press's
// frame is whole.
void TestScanFirstSecond()
{
    ScanFresh();
    WalkTo(P().scan);
    const Marks marks;
    PressKey(LV_KEY_ENTER);
    Check(folloup::FileScanning() && folloup::NothingResponds() && world::input_held && world::hold.through.Empty(),
          "OK on Scan files: a scan, every press dropped, nothing let through");
    Check(!widgets::ToastShowing() && Label(P().scan) == "Scan files" && !Disabled(P().scan) &&
              !widgets::DialogOpen() && world::scans_started == 0,
          "no dialog, no toast, the label as it was, and the task not before a frame");
    world::DrawFrame();
    Settle();
    Check(world::scans_started == 1 && world::ScanRunning(), "the frame starts the scan");
    ResetDirty();
    Wait(400);
    const bool keys = WatchedKey(LV_KEY_NEXT) || WatchedKey(LV_KEY_PREV) || WatchedKey(LV_KEY_ENTER);
    const bool taps = WatchedTap(Coords(P().scan)) || WatchedTap(Coords(P().wifi.root));
    Check(!keys && !taps && world::hold.DropsKey(lvgl_display::Key::kOk, true),
          "UP, DOWN, OK, the chord and a tap anywhere are dropped");
    Check(lv_group_get_focused(G()) == P().scan && Ringed(P().scan) && world::scan_stops == 0 && s_frames == 0 &&
              marks.Draws() == 0 && marks.Ok() == 0 && marks.Bad() == 0,
          "nothing drawn, nothing sounds, the ring as it was (" + N(s_frames) + " frames)");
}

// A scan that ends within the first second shows its outcome alone: never "Stop" or the wait.
void TestScanEndsWithinSecond()
{
    ScanFresh();
    PressScan(true);
    const Marks marks;
    ScanOver(ScanOutcome::kDone, 3);
    Check(ToastWords() == "Found 3 recordings" && ToastIsDone() && marks.Ok() == 1 && marks.Draws() == 1 &&
              Label(P().scan) == "Scan files" && !world::input_held,
          "ended inside the second: the outcome, the button as it was, presses act (" + ToastWords() + ")");
    FirstSecondEnds();
    Check(ToastWords() == "Found 3 recordings" && Label(P().scan) == "Scan files" && marks.Draws() == 1 &&
              !world::input_held,
          "and the second running out draws nothing more");
}

// The wait: "Scanning…" until a total is known, then the count, stepping at most every 5 s; "Stop" and the toast in
// one refresh.
void TestScanWait()
{
    ScanFresh();
    PressScan(true);
    const Marks marks;
    ResetDirty();
    FirstSecondEnds();
    Check(Label(P().scan) == "Stop" && ToastWords() == "Scanning\xE2\x80\xA6" && s_frames == 1 && marks.Ok() == 0 &&
              marks.Bad() == 0,
          "at 1 s: \"Stop\" and \"Scanning\xE2\x80\xA6\" in one refresh, silent, with no total (" + ToastWords() +
              ", " + N(s_frames) + ")");
    Check(Ringed(P().scan) && lv_group_get_focused(G()) == P().scan && !Disabled(P().scan),
          "the ring stays on the control, never disabled");
    SaveFrame("scan_wait_unknown");
    world::ScanReads(3, 206);
    PollAfter(4);
    Check(ToastWords() == "Scanning\xE2\x80\xA6", "4 s on, the count has not stepped");
    ResetDirty();
    PollAfter(1);
    Check(ToastWords() == "Scanning\xE2\x80\xA6 3 of 206" && s_frames == 1,
          "5 s on, one step, one refresh (" + ToastWords() + ")");
    world::ScanReads(40, 206);
    PollAfter(4);
    Check(ToastWords() == "Scanning\xE2\x80\xA6 3 of 206", "4 s after a step, no other");
    PollAfter(1);
    Check(ToastWords() == kWait40, "5 s after it, the next (" + ToastWords() + ")");
    widgets::ShowToast(lv_screen_active(), widgets::ToastKind::kInfo, "Other news", folloup::kFooterToastLowest);
    Wait(dt::kMotionToastDwellDelayMs + 100);
    Check(ToastWords() == kWait40 && world::input_held,
          "a wait another card stood in for comes back as that card goes (" + ToastWords() + ")");
    PollAfter(120);
    Check(folloup::FileScanning() && ToastWords() == kWait40, "and it never times out");
    ScanOver(ScanOutcome::kDone, 206);
    Check(ToastWords() == "Found 206 recordings", "until the outcome");
}

// By keys with the ring: only OK passes, and stops; "Stop" takes a press only once its frame is whole.
void TestScanStopByKeys()
{
    ScanFresh();
    PressScan(true);
    world::ScanReads(40, 206);
    Wait(dt::kMotionWaitIndicatorDelayMs);
    Check(Label(P().scan) == "Stop" && world::hold.through.Empty() && !WatchedKey(LV_KEY_ENTER) &&
              world::scan_stops == 0,
          "before \"Stop\" is on the glass OK is dropped");
    world::DrawFrame();
    Settle();
    Check(!world::hold.through.Empty() && world::hold.through.ringed,
          "its frame whole, the hold lets Stop through, ringed");
    SaveFrame("scan_wait_keys");
    Check(!WatchedKey(LV_KEY_NEXT) && !WatchedKey(LV_KEY_PREV) && !WatchedTap(Coords(P().wifi.root)) &&
              world::hold.DropsKey(lvgl_display::Key::kOk, true),
          "DOWN, UP, the chord and a tap elsewhere are dropped");
    ResetDirty();
    Check(WatchedKey(LV_KEY_ENTER) && world::scan_stops == 1, "OK on the ringed Stop stops the scan");
    Check(s_frames == 0 && Label(P().scan) == "Stop" && world::hold.through.Empty() && !WatchedKey(LV_KEY_ENTER) &&
              world::scan_stops == 1,
          "no \"stopping\" frame, and a second OK is dropped");
    const Marks marks;
    ResetDirty();
    ScanOver(ScanOutcome::kStopped);
    Check(ToastWords() == kScanStopped && ToastIsInfo() && marks.Ok() == 1 && marks.Bad() == 0 && s_frames == 1,
          "the outcome in one refresh, info with the success sound (" + ToastWords() + ", " + N(s_frames) + ")");
    // The page did not move, so the two-line card stands over the button's foot and its ring is off until the card goes
    // (scan_files_strings1).
    Check(Label(P().scan) == "Scan files" && !world::input_held && !Ringed(P().scan) &&
              lv_group_get_focused(G()) == P().scan,
          "the button back, presses act, the focus kept");
    SaveFrame("scan_stopped_keys");
    KeyDown();
    Check(!widgets::ToastShowing() && Ringed(P().scan) && !folloup::FileScanning(),
          "the next press takes the card away and rings the button, pressing nothing");
    PressKey(LV_KEY_NEXT);
    Check(lv_group_get_focused(G()) == P().archive, "and the walk goes on");
}

// Started by a tap: no ring, the page moved clear of the wait; only Stop takes a tap.
void TestScanStopByTouch()
{
    ScanFresh();
    ResetDirty();
    PressScan(false);
    world::ScanReads(40, 206);
    ResetDirty();
    FirstSecondEnds();
    const Box scan = Coords(P().scan), card = Coords(widgets::ToastNow().box);
    Check(Offset() == 180 && scan.y2 + dt::kFocusRingReach < card.y1 && s_frames == 1 && !Ringed(P().scan),
          "a tap from Network's top: the page stands one item down, Stop and its ring clear above the wait, in one refresh, "
          "no ring (" +
              N(Offset()) + ", " + N(s_frames) + ")");
    SaveFrame("scan_wait_touch");
    Check(!WatchedTap(Coords(P().wifi.root)) && world::hold.DropsTouch(240, 500) &&
              world::hold.DropsTouch(scan.x1 - 1, scan.y1 + 8) && world::hold.DropsTouch(240, scan.y2 + 1),
          "a tap elsewhere and a swipe's start are dropped");
    Check(WatchedTap(scan) && world::scan_stops == 1 && !Ringed(P().scan), "a tap on Stop stops it, with no ring");
    ScanOver(ScanOutcome::kStopped);
    Check(ToastWords() == kScanStopped && Label(P().scan) == "Scan files" && !world::input_held && !Ringed(P().scan) &&
              Offset() == 180,
          "the outcome, no ring, the page where it stood");
    SaveFrame("scan_stopped_touch");
}

// Started by a tap, then the keys: the first press only rings Stop.
void TestScanStopNoRing()
{
    for (const uint32_t first : {static_cast<uint32_t>(LV_KEY_NEXT), static_cast<uint32_t>(LV_KEY_PREV),
                                 static_cast<uint32_t>(LV_KEY_ENTER)}) {
        ScanRunningNow(false);
        const std::string how = "first key " + N(static_cast<int>(first)) + ": ";
        Check(!world::hold.through.Empty() && !world::hold.through.ringed, how + "Stop is let through, unringed");
        Check(WatchedKey(first) && world::scan_stops == 0 && Ringed(P().scan) && lv_group_get_focused(G()) == P().scan,
              how + "it rings Stop and presses nothing");
        Check(world::hold.through.ringed && !WatchedKey(LV_KEY_NEXT) && !WatchedKey(LV_KEY_PREV),
              how + "then UP and DOWN are dropped");
        Check(WatchedKey(LV_KEY_ENTER) && world::scan_stops == 1, how + "and OK stops");
        ScanOver(ScanOutcome::kStopped);
    }
}

// The page's move at each start: only as far as Stop and its ring need to stand clear above the wait.
void TestScanPageMove()
{
    ScanFresh();
    WalkTo(P().scan);
    const int before = Offset();
    PressKey(LV_KEY_ENTER);
    world::DrawFrame();
    FirstSecondEnds();
    Check(before == 180 && Offset() == 180 &&
              Coords(P().scan).y2 + dt::kFocusRingReach < Coords(widgets::ToastNow().box).y1,
          "by keys the page is clear already and does not move (" + N(Offset()) + ")");
    ScanOver(ScanOutcome::kStopped);

    ScanFresh();
    Swipe(+1);
    const int end = Offset();
    PressScan(false);
    FirstSecondEnds();
    Check(end == 364 && Offset() == 364 && Label(P().scan) == "Stop",
          "a tap at the page's end moves nothing (" + N(Offset()) + ")");
    ScanOver(ScanOutcome::kStopped);

    AccessPointByTap(true);
    widgets::ClearToast();
    WalkTo(P().scan);
    const int with_ap = Offset();
    PressKey(LV_KEY_ENTER);
    world::DrawFrame();
    world::ScanReads(40, 206);
    FirstSecondEnds();
    Check(with_ap == 406 && Offset() == 406 &&
              Coords(P().scan).y2 + dt::kFocusRingReach < Coords(widgets::ToastNow().box).y1 && Ringed(P().scan),
          "access point on, by keys: the page does not move (" + N(with_ap) + ", " + N(Offset()) + ")");
    SaveFrame("scan_ap_wait");
    ScanOver(ScanOutcome::kStopped);
    AccessPointByTap(false);
}

struct Ending {
    const char *frame;
    ScanOutcome outcome;
    int found, unread;
    std::string words;
    int mark;  // 0 done, 1 info, 2 error
};

void CheckScanEnding(const Ending &e)
{
    const std::string what = std::string(e.frame) + ": ";
    ScanRunningNow(true);
    const Marks marks;
    ResetDirty();
    ScanOver(e.outcome, e.found, e.unread);
    Check(ToastWords() == e.words && (e.mark == 0   ? ToastIsDone()
                                      : e.mark == 1 ? ToastIsInfo()
                                                    : ToastIsWarning()),
          what + "its words and mark (" + ToastWords() + ")");
    Check(marks.Bad() == (e.mark == 2 ? 1 : 0) && marks.Ok() == (e.mark == 2 ? 0 : 1) && s_frames == 1,
          what + "its sound, in one refresh with the button (" + N(s_frames) + ")");
    Check(Label(P().scan) == "Scan files" && !world::input_held && !folloup::FileScanning() &&
              lv_group_get_focused(G()) == P().scan,
          what + "the button back, input let go, the focus kept");
    SaveFrame(e.frame);
    const Box card = Coords(widgets::ToastNow().box), scan = Coords(P().scan);
    Check(Ringed(P().scan) == (card.y1 > scan.y2 + 10),
          what + "the ring shows unless the card reaches it (card " + N(card.y1) + ", button " + N(scan.y2) + ")");
    widgets::ClearToast();
    Settle();
    Check(Ringed(P().scan), what + "and is there once the card goes");
}

void TestScanEndings()
{
    const std::string pulled = "Couldn\xE2\x80\x99t scan: no SD card. Insert one and try again.";
    const Ending kEndings[] = {
        {"scan_done", ScanOutcome::kDone, 206, 0, "Found 206 recordings", 0},
        {"scan_done_one", ScanOutcome::kDone, 1, 0, "Found 1 recording", 0},
        {"scan_done_unread", ScanOutcome::kDone, 205, 1, "Found 205 recordings.\n1 couldn\xE2\x80\x99t be read.", 0},
        {"scan_done_one_unread", ScanOutcome::kDone, 1, 2, "Found 1 recording.\n2 couldn\xE2\x80\x99t be read.", 0},
        {"scan_none", ScanOutcome::kNone, 0, 0, "No recordings found", 1},
        {"scan_stopped", ScanOutcome::kStopped, 0, 0, kScanStopped, 1},
        {"scan_pulled", ScanOutcome::kPulled, 0, 0, pulled, 2},
        {"scan_gone", ScanOutcome::kNoCard, 0, 0, pulled, 2},
        {"scan_failed", ScanOutcome::kFailed, 0, 0, kScanFailed, 2},
    };
    for (const Ending &e : kEndings) {
        CheckScanEnding(e);
    }
    ScanRunningNow(true);
    CardIn(false);
    ScanOver(ScanOutcome::kPulled);
    Check(ToastWords() == pulled && TextOf(P().sd_free) == "No card",
          "a card pulled mid-scan: the status says so under the outcome (" + ToastWords() + ")");
    SaveFrame("scan_pulled_card_out");
    CardIn(true);

    ScanFresh();
    PressScan(false);
    ScanOver(ScanOutcome::kDone, 1);
    Check(ToastWords() == "Found 1 recording" && !Ringed(P().scan), "by touch, no ring at the end either");
}

// Never disabled: a press it cannot act on says why, and starts nothing.
void CheckScanRefused(const std::string &words, const std::string &frame)
{
    WalkTo(P().scan);
    const Marks marks;
    PressKey(LV_KEY_ENTER);
    Check(ToastWords() == words && ToastIsWarning() && marks.Bad() == 1,
          frame + ": says why, with the error sound (" + ToastWords() + ")");
    Check(!folloup::FileScanning() && !world::input_held && !Disabled(P().scan) && Label(P().scan) == "Scan files" &&
              !world::FrameWaiting() && !widgets::DialogOpen(),
          frame + ": starts nothing, holds nothing, never disabled");
    SaveFrame(frame);
}

void TestScanRefusals()
{
    const std::string no_card = "No SD card. Insert one to scan it.";
    widgets::ClearToast();
    Ready();
    CardIn(false);
    Open();
    CheckScanRefused(no_card, "scan_nocard");
    CardIn(true);
    widgets::ClearToast();
    Settle();

    ScanFresh();
    world::transcription_in_flight = true;
    CheckScanRefused("A recording is transcribing. Try again when it\xE2\x80\x99s done.", "scan_transcribing");
    world::transcription_in_flight = false;

    // By touch, with the page moved so the card stands clear: a refusal gone stale is taken down by the press that
    // acts.
    widgets::ClearToast();
    Ready();
    CardIn(false);
    Open();
    Swipe(+1);
    Tap(Coords(P().scan));
    CardIn(true);
    Check(ToastWords() == no_card && Coords(widgets::ToastNow().box).y1 > Coords(P().scan).y2,
          "the card goes in and the news stands, clear of Scan files, until a press");
    Tap(Coords(P().scan));
    Check(folloup::FileScanning() && !widgets::ToastShowing(), "a tap starts the scan and the stale card goes");
    world::DrawFrame();
    ScanOver(ScanOutcome::kDone, 1);
}

// A scan that cannot start is given up as failed, and never leaves input held.
void TestScanNeverStarts()
{
    ScanFresh();
    world::scan_starts = false;
    const Marks marks;
    PressScan(true);  // the frame asks the task, which refuses: the scan's timer lands it on LVGL's next pass
    Check(ToastWords() == kScanFailed && marks.Bad() == 1 && !world::input_held && !folloup::FileScanning(),
          "the task cannot start: failed, input let go (" + ToastWords() + ")");

    ScanFresh();
    WalkTo(P().scan);
    PressKey(LV_KEY_ENTER);  // the press's frame never whole
    Wait(dt::kMotionWaitIndicatorDelayMs);
    Wait(dt::kMotionWaitIndicatorDelayMs);
    Check(Label(P().scan) == "Scan files" && !widgets::ToastShowing() && world::input_held,
          "not started yet: no \"Stop\" and no wait");
    PollAfter(119);
    Check(folloup::FileScanning() && world::input_held, "119 s: still waiting");
    PollAfter(2);
    Check(ToastWords() == kScanFailed && !world::input_held && !folloup::FileScanning() &&
              Label(P().scan) == "Scan files",
          "past 2 min: given up as failed, input let go (" + ToastWords() + ")");
    world::DrawFrame();
    Settle();
    Check(world::scans_started == 0, "a frame after the give-up starts nothing");
}

// A recording waiting to be saved holds the frame's one slot: Scan files answers Failed, and the save still lands.
void TestScanWhileSaving()
{
    ScanFresh();
    KeyDown();
    folloup::record::Begin();
    Settle();
    world::session.duration_ms = 3000;
    world::session.last_error_code = "";
    world::session.phase = recording_session_service::Phase::kAwaitingTagSelection;
    folloup::record::End();
    Settle();
    Click(lv_group_get_obj_by_index(G(), 0));
    Check(folloup::Record().phase == folloup::RecordPhase::kSaving, "a save waits for its frame");
    const Marks marks;
    Click(P().scan);
    Check(ToastWords() == kScanFailed && marks.Bad() == 1 && !folloup::FileScanning() && !world::input_held &&
              world::scans_started == 0,
          "Scan files answers Failed (" + ToastWords() + ")");
    world::DrawFrame();
    Settle();
    Check(folloup::Record().phase == folloup::RecordPhase::kIdle && world::scans_started == 0,
          "and the save lands as it would have");
}

// While a format or an Archive runs a press on Scan files does nothing and says nothing.
void TestScanDuringOtherWork()
{
    Ready();
    Open();
    ShowStorageBySwipe();
    Click(P().format);
    Click(DialogStop(1));
    Click(P().scan);
    Check(ToastWords() == kWait25 && !folloup::FileScanning(), "during a format: nothing, the format's wait stands");
    world::DrawFrame();
    FormatSucceeds();
    KeyDown();

    ArchiveReady(105);
    ArchiveByKeys();
    const Marks marks;
    Click(P().scan);
    Check(!folloup::FileScanning() && marks.Draws() == 0 && marks.Bad() == 0, "during an Archive: nothing");
    world::DrawFrame();
    ArchiveFinishes(archive_ns::ArchiveOutcome::kDone);
    KeyDown();
}

// Nothing starts by itself while the card is scanned: the wake word waits, a hold records nothing, and the page's news
// waits for the outcome.
void TestScanHoldsTheRest()
{
    namespace hf = folloup::hands_free;
    widgets::ClearToast();
    Ready();
    KeySaves();
    Open();
    hf::ReleaseMic();
    hf::Poll();
    Check(s_listening, "on Settings at rest, the wake word listens");
    PressScan(true);
    world::ScanReads(40, 206);
    FirstSecondEnds();
    const int error0 = s_error;
    s_heard = true;
    hf::Poll();
    Settle();
    Check(!s_listening, "the scan stops the wake word");
    CheckNothingStarts("a phrase heard while scanning", error0, kWait40);
    folloup::record::Begin();
    Settle();
    CheckNothingStarts("a hold told while scanning", error0, kWait40);
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(ToastWords() == kWait40 && s_error == error0,
          "the key's refusal waits behind the scan (" + ToastWords() + ")");
    ScanOver(ScanOutcome::kDone, 206);
    hf::Poll();
    Check(ToastWords() == "Found 206 recordings" && s_listening,
          "the outcome shows first, and the wake word listens again");
    KeyDown();
    Settle();
    Check(ToastWords() == kKeyRefused, "then the refusal is told (" + ToastWords() + ")");
    KeyDown();
    KeyForgotten();
    hf::ReleaseMic();
}

// Settings gone from under a scan, as code may pop it: the hold stays with no control let through, and the outcome
// still lets input go.
void TestScanAcrossScreens()
{
    ScanRunningNow(true);
    router::PopToRoot();
    Settle();
    Check(world::input_held && world::hold.through.Empty(), "Settings gone: every press dropped, Stop's place too");
    ScanOver(ScanOutcome::kDone, 4);
    Check(!world::input_held && !folloup::FileScanning(), "the outcome lands and input is let go");
    widgets::ClearToast();
    router::PushRoute("settings");
    Settle();
    Check(ToastWords() == "Found 4 recordings" && Label(P().scan) == "Scan files",
          "Settings back tells it once (" + ToastWords() + ")");

    ScanRunningNow(true);
    router::PushRoute("cover");
    Settle();
    router::Pop();
    Settle();
    Check(Label(P().scan) == "Stop" && ToastWords() == kWait40 && world::input_held,
          "covered and back: \"Stop\" and the wait as they were (" + ToastWords() + ")");
    ScanOver(ScanOutcome::kStopped);
    widgets::ClearToast();
}

// LVGL's clock and the board's by the same `ms`, the status task never polled.
void RunLvgl(uint32_t ms)
{
    host_stub::g_now_us += static_cast<int64_t>(ms) * 1000;
    Wait(ms);
}

// "Stop" turning back marks every press begun before it as stale (lvgl_display::DropStalePresses), once, however the
// scan ends; a scan over within its first second never read "Stop", and marks nothing.
void TestScanMarksStalePresses()
{
    ScanFresh();
    PressScan(true);
    int marks = world::stale_marks;
    ScanOver(ScanOutcome::kDone, 3);
    Check(world::stale_marks == marks, "over within the first second: no press is marked stale");

    ScanRunningNow(true);
    marks = world::stale_marks;
    ScanOver(ScanOutcome::kDone, 3);
    Check(world::stale_marks == marks + 1,
          "the outcome turning \"Stop\" back marks the presses made at it (" + N(world::stale_marks - marks) + ")");

    ScanRunningNow(false);
    marks = world::stale_marks;
    Check(WatchedTap(Coords(P().scan)) && world::stale_marks == marks, "a tap on Stop marks nothing itself");
    ScanOver(ScanOutcome::kStopped);
    Check(world::stale_marks == marks + 1, "and the stopped outcome does");
}

// The count and the outcome are landed by the scan's own timer on LVGL's task: the status task, busy reading a card
// just put in, is never needed. The timer goes with the outcome.
void TestScanNeedsNoStatusTask()
{
    ScanFresh();
    const int timers = world::TimerCount();
    PressScan(true);
    world::ScanReads(40, 206);
    RunLvgl(dt::kMotionWaitIndicatorDelayMs);
    world::DrawFrame();
    Settle();
    world::ScanReads(90, 206);
    RunLvgl(4000);
    Check(ToastWords() == kWait40, "4 s after the wait was drawn, the count has not stepped (" + ToastWords() + ")");
    ResetDirty();
    RunLvgl(1200);
    Check(ToastWords() == "Scanning\xE2\x80\xA6 90 of 206" && s_frames == 1,
          "with no poll of the status task the count steps, in one refresh (" + ToastWords() + ")");
    world::ScanEnds(ScanOutcome::kDone, 206);
    RunLvgl(120);
    Check(ToastWords() == "Found 206 recordings" && !world::input_held && !folloup::NothingResponds() &&
              Label(P().scan) == "Scan files",
          "and the outcome lands within 120 ms of the scan's end (" + ToastWords() + ")");
    widgets::ClearToast();
    Settle();
    Check(world::TimerCount() == timers, "no timer is left (" + N(world::TimerCount() - timers) + ")");

    ScanFresh();
    WalkTo(P().scan);
    PressKey(LV_KEY_ENTER);  // the press's frame never whole
    RunLvgl(119000);
    Check(folloup::FileScanning() && world::input_held, "119 s with no poll: still waiting");
    RunLvgl(1200);
    Check(ToastWords() == kScanFailed && !world::input_held && !folloup::FileScanning(),
          "past 2 min: given up with no poll (" + ToastWords() + ")");
    KeyDown();
}

// An access point that fails to start mid-scan takes its three lines away and moves Stop up: the hold is given its new
// place, so the Stop that is drawn takes the tap; the wait stays on the glass.
void TestScanStopMoves()
{
    ScanFresh();
    AccessPointAsked(true);
    PressScan(true);
    world::ScanReads(40, 206);
    FirstSecondEnds();
    world::DrawFrame();
    Settle();
    const Box before = Coords(P().scan);
    AccessPointFails();
    const Box after = Coords(P().scan), card = Coords(widgets::ToastNow().box);
    Check(before.y1 - after.y1 == 56 && ToastWords() == kWait40,
          "the failed access point moves Stop up 56, and the scan's wait stays (" + N(before.y1 - after.y1) + ", " +
              ToastWords() + ")");
    Check(after.y2 + dt::kFocusRingReach < card.y1, "Stop and its ring stand clear of the wait there");
    Check(!world::hold.DropsTouch((after.x1 + after.x2) / 2, after.y1 + 8) &&
              world::hold.DropsTouch((after.x1 + after.x2) / 2, before.y2 - 4),
          "the hold lets through where Stop is drawn, not where it was");
    Check(WatchedTap(after) && world::scan_stops == 1, "a tap on the drawn Stop stops the scan");
    ScanOver(ScanOutcome::kStopped);
    widgets::ClearToast();
    Settle();
}

// An access point that fails to start stays quiet behind a scan's first second and under its outcome, and the key's
// news waits through the first second too, before any toast of the scan's stands.
void TestScanKeepsItsGlass()
{
    ScanFresh();
    AccessPointAsked(true);
    PressScan(true);
    AccessPointFails();
    Check(!widgets::ToastShowing() && !On(P().access_point),
          "in the first second: the toggle reads Off, and no toast (" + ToastWords() + ")");
    ScanOver(ScanOutcome::kStopped);
    widgets::ClearToast();

    ScanFresh();
    AccessPointAsked(true);
    PressScan(true);
    ScanOver(ScanOutcome::kDone, 1);
    AccessPointFails();
    Check(ToastWords() == "Found 1 recording",
          "an access point failing after it leaves the outcome standing (" + ToastWords() + ")");
    widgets::ClearToast();

    widgets::ClearToast();
    Ready();
    KeyStoredQuietly(false);
    Open();
    PressScan(true);
    const int error0 = s_error;
    GoogleAnswers(world::GeminiAnswer::kRefused);
    Check(!widgets::ToastShowing() && s_error == error0,
          "a key refused in the first second: no toast, no sound (" + ToastWords() + ")");
    ScanOver(ScanOutcome::kStopped);
    KeyDown();
    Settle();
    Check(ToastWords() == kKeyRefused, "told once the scan's outcome is gone (" + ToastWords() + ")");
    KeyDown();
    KeyForgotten();
}

// The hold's ring follows the drawn one: a key brings it, a finger takes it away. And a finger that starts on Stop and
// swipes turns no page: the view is held where Stop stands clear.
void TestScanRingAndSwipe()
{
    ScanRunningNow(false);
    Check(!Ringed(P().scan) && !world::hold.through.ringed, "started by a tap: no ring, and the hold knows");
    KeyDown();
    Check(Ringed(P().scan) && world::hold.through.ringed, "a key brings the ring, and the hold knows");
    ScanOver(ScanOutcome::kStopped);

    ScanRunningNow(true);
    const int offset = Offset();
    const Box stop = Coords(P().scan);
    const int32_t x = (stop.x1 + stop.x2) / 2, y = (stop.y1 + stop.y2) / 2;
    Check(world::hold.through.ringed && !world::hold.DropsTouch(x, y), "a swipe that starts on Stop reaches LVGL");
    Swipe(+1, y, x);
    Check(Offset() == offset && world::scan_stops == 0,
          "swiped up from Stop: no page turns, and nothing stops (" + N(Offset() - offset) + ")");
    Check(Ringed(P().scan) == world::hold.through.ringed && !world::hold.through.ringed,
          "the finger took the ring, and the hold knows");
    Swipe(-1, y, x);
    Check(Offset() == offset && world::scan_stops == 0, "nor down (" + N(Offset() - offset) + ")");
    ScanOver(ScanOutcome::kStopped);
    widgets::ClearToast();
}

// The scan's task waits for the panel between two holds: the delays its handler takes. `busy_for` clears RefreshBusy
// after that many; `stop_at` presses OK on the ringed Stop during that one.
int s_delays = 0, s_busy_for = 0, s_stop_at = 0;
void CountDelay(TickType_t)
{
    ++s_delays;
    if (s_delays == s_stop_at) {
        (void)WatchedKey(LV_KEY_ENTER);
    }
    if (s_delays == s_busy_for) {
        world::refresh_busy = false;
    }
}
int DelaysWhileBusy(int busy_for, int stop_at, bool ends = false)
{
    s_delays = 0;
    s_busy_for = busy_for;
    s_stop_at = stop_at;
    world::refresh_busy = true;
    host_stub::g_task_delay = CountDelay;
    if (ends) {
        world::ScanEnds(ScanOutcome::kStopped);
    } else {
        world::ScanReads(40, 206);
    }
    host_stub::g_task_delay = nullptr;
    world::refresh_busy = false;
    return s_delays;
}

// A V1.0's scans and the card share one bus, so the scan's task reads no further while they drive the glass, for
// 1.5 s at most, and not at all after the scan's end or a Stop.
void TestScanWaitsForThePanel()
{
    ScanRunningNow(true);
    s_delays = 0;
    host_stub::g_task_delay = CountDelay;
    world::ScanReads(40, 206);
    host_stub::g_task_delay = nullptr;
    Check(s_delays == 0, "the panel idle: the scan reads on at once (" + N(s_delays) + ")");
    int delays = DelaysWhileBusy(7, 0);
    Check(delays == 7, "the panel busy for 7 steps of 20 ms: it waits them out (" + N(delays) + ")");
    delays = DelaysWhileBusy(1000, 0);
    Check(delays == 75, "a panel that stays busy holds it 1.5 s, no more (" + N(delays) + ")");
    delays = DelaysWhileBusy(1000, 3);
    Check(delays == 3 && world::scan_stops == 1,
          "a Stop asked during the wait ends it at once (" + N(delays) + " steps)");
    delays = DelaysWhileBusy(1000, 0);
    Check(delays == 0, "after a Stop it waits for no panel (" + N(delays) + ")");
    delays = DelaysWhileBusy(1000, 0, true);
    Check(delays == 0, "and the last call, with the outcome, never waits (" + N(delays) + ")");
    PollAfter(0);
    Check(!folloup::FileScanning(), "the outcome lands");
    widgets::ClearToast();

    ScanRunningNow(true);
    delays = DelaysWhileBusy(1000, 0);
    Check(delays == 75, "the next scan waits again (" + N(delays) + ")");
    ScanOver(ScanOutcome::kDone, 1);
    widgets::ClearToast();
    Settle();
}

// The states the gate-2 sheet shows at rest.
void TestScanFrames()
{
    ScanFresh();
    SaveFrame("scan_rest");
    WalkTo(P().scan);
    Check(Ringed(P().scan) && Offset() == 180, "the fifth DOWN rings Scan files, three items down");
    SaveFrame("scan_ringed");
    ScanFresh();
    Swipe(+1);
    SaveFrame("scan_end");
}

void RunScanChecks()
{
    TestScanFrames();
    TestScanFirstSecond();
    ScanOver(ScanOutcome::kStopped);
    TestScanEndsWithinSecond();
    TestScanWait();
    TestScanStopByKeys();
    TestScanStopByTouch();
    TestScanStopNoRing();
    TestScanPageMove();
    TestScanEndings();
    TestScanRefusals();
    TestScanNeverStarts();
    TestScanWhileSaving();
    TestScanDuringOtherWork();
    TestScanHoldsTheRest();
    TestScanAcrossScreens();
    TestScanMarksStalePresses();
    TestScanNeedsNoStatusTask();
    TestScanStopMoves();
    TestScanKeepsItsGlass();
    TestScanRingAndSwipe();
    TestScanWaitsForThePanel();
    widgets::ClearToast();
    Ready();
}

void RunLayoutAndKeyChecks()
{
    TestBootWindow();
    TestAccessPointNeedsRadio();
    TestLayout();
    TestLayoutStorage();
    TestCutButton();
    TestStops();
    TestRings();
    TestAccessPoint();
    TestAccessPointFailed();
    TestKeyNews();
    TestPageKeyCue();
    TestPageJoinCue();
    TestPageCueSilences();
    TestKeyRefusedInRecording();
    TestKeyRefusedAfterSaveSheet();
    TestKeyRefusedRedrawDuringSaveOutcome();
    TestKeyRefusedOutcomeGoneUnderOverlay();
    TestKeyRefusedPressLeaves();
    TestKeyRefusedOneFrame();
    TestKeyRefusedFingerFrames();
    TestKeyRefusedPressRaisesToast();
    TestKeyRefusedRedrawDuringRecordingOutcome();
    TestKeyRefusedFormatChosen();
    TestKeyRefusedRedrawUnderFinger();
    TestKeyRefusedUnlock();
    TestKeyRefusedUnlockAlone();
    TestKeyNewsAfterToast();
    TestKeyNewsHeldAsSettingsLeft();
    TestKeyNewsAfterFormat();
}

// The controls: the password, the toggles, Storage, the walk, the page's turn, Voice and the rows.
void RunControlChecks()
{
    TestPasswordLeavesTheGlass();
    TestToggles();
    TestStorage();
    TestWalk();
    TestWalkAccessPoint();
    TestTurn();
    TestVoice();
    TestVoiceFocus();
    TestVoiceRefused();
    TestRows();
}

// Format SD from its refusal to each outcome, and the toasts and outcomes around it.
void RunFormatChecks()
{
    TestFormatNoCard();
    TestFormatStaleNoCard();
    TestTapOnToast();
    TestFormatConfirm();
    TestFormatWait();
    TestFormatDone();
    TestFormatFailed();
    TestFormatCardGone();
    TestFormatHoldsVoice();
    TestFormatGivesUp();
    TestFormatWaitsForCard();
    TestToastOverSetupGuide();
    TestOutcomeUnderCover();
}

// The footer's tile, the model, the live card, Archive recordings and its news, and the view's teardown.
void RunCardAndArchiveChecks()
{
    TestFooterTile();
    TestModel();
    TestLiveCard();
    TestArchiveFrames();
    TestArchiveWait();
    TestArchiveOutcomes();
    TestArchiveRefusals();
    TestArchiveNews();
    TestViewTeardown();
}

// --- Language (APP_ARCHITECTURE §13) -----------------------------------------------------------------------------------

// Whether a label of `root` or under it says `words`, whole or as part of it; a hidden one and its children are not looked at.
bool Says(lv_obj_t *root, const std::string &words)
{
    if (Hidden(root)) {
        return false;
    }
    if (lv_obj_check_type(root, &lv_label_class) && TextOf(root).find(words) != std::string::npos) {
        return true;
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); ++i) {
        if (Says(Child(root, i), words)) {
            return true;
        }
    }
    return false;
}

// Settings with English chosen and shown, and nothing owed.
void InEnglish()
{
    host_language::refuse = false;
    Ready();
    (void)language::Choose(language::Language::kEnglish);
    language::Show(language::Language::kEnglish);
    (void)router::Rebuild();
    Settle();
    Open();
}

void PageChoosesLanguage(language::Language chosen, web_portal::WriteResult result = web_portal::WriteResult::kDone)
{
    if (result == web_portal::WriteResult::kDone) {
        (void)language::Choose(chosen);  // the page's route keeps it before it tells the write
    }
    PageWrites(web_portal::PageWrite::kLanguage, result);
    Settle();
}

bool InChinese()
{
    return language::Shown() == language::Language::kChinese && TextOf(P().title) == "设置" &&
           TextOf(Child(P().h_language, 0)) == "语言" && TextOf(Child(P().h_network, 0)) == "网络" &&
           TextOf(P().language->value) == "中文";
}

// The five presses from Settings at rest: a press shows the ring, UP reaches the field, OK opens its list, DOWN reaches
// 中文 and OK picks it. Every word changes in one frame, the field keeps the focus and its ring, and the page its place.
void TestLanguageByKeys()
{
    InEnglish();
    PressKey(LV_KEY_ENTER);
    PressKey(LV_KEY_PREV);
    Check(lv_group_get_focused(G()) == P().language->field && Ringed(P().language->field), "UP from Wi-Fi rings the Language field");
    SaveFrame("lang_field_ringed");
    PressKey(LV_KEY_ENTER);
    Check(widgets::SelectSheetOpen() && TextOf(P().title) == "Settings", "OK on the field opens its list over the page");
    SaveFrame("lang_sheet");
    PressKey(LV_KEY_NEXT);
    ResetDirty();
    PressKey(LV_KEY_ENTER);
    Check(language::Chosen() == language::Language::kChinese && InChinese(), "picking 中文 keeps it and shows the screen in Chinese");
    Check(s_frames == 1 && s_full_frames == 0, "in one partial refresh, the list closing with it (" + N(s_frames) + " frames, " + N(s_full_frames) + " full)");
    Check(!widgets::SelectSheetOpen() && lv_group_get_focused(G()) == P().language->field && Ringed(P().language->field) && Offset() == 0, "the focus and its ring are on the field again, the page where it was");
    Check(!widgets::ToastShowing(), "nothing else is said");
    Check(TextOf(P().wifi.state) == "开启" || TextOf(P().wifi.state) == static_cast<const char *>(tr::kCommonOn), "the rows' state words follow");
    Check(Says(P().root, "热点") && Says(P().root, "麦克风") && Says(P().root, "使用引导") && !Says(P().root, "Network"), "and every other word of the page");
    SaveFrame("lang_settings_zh");
    // The list in Chinese: its title and Cancel; the row chosen already changes nothing.
    PressKey(LV_KEY_ENTER);
    Check(widgets::SelectSheetOpen() && Says(lv_screen_active(), "取消"), "the list's Cancel reads 取消");
    SaveFrame("lang_sheet_zh");
    ResetDirty();
    PressKey(LV_KEY_ENTER);
    Check(!widgets::SelectSheetOpen() && InChinese() && s_frames == 1, "OK on the language already chosen closes the list and changes nothing more (" + N(s_frames) + ")");
    // Every screen on the stack was built again: Home's words and date.
    router::PopToRoot();
    Settle();
    Check(Says(lv_screen_active(), "待办") && Says(lv_screen_active(), "星期日"), "Home under Settings reads Chinese, its date too");
    // And back, by touch.
    Open();
    SaveFrame("lang_rest_zh");
    Tap(Coords(P().language->field));
    lv_obj_t *english = lv_group_get_obj_by_index(G(), 0);
    Tap(Coords(english));
    Check(language::Chosen() == language::Language::kEnglish && TextOf(P().title) == "Settings" && !Ringed(P().language->field), "a tap on English puts it back, with no ring");
}

// A choice NVS refuses: the field keeps the language shown and the toast says so, with the error sound.
void TestLanguageRefused()
{
    InEnglish();
    host_language::refuse = true;
    Tap(Coords(P().language->field));
    const int bad = s_error;
    ResetDirty();
    Tap(Coords(lv_group_get_obj_by_index(G(), 1)));
    Check(language::Chosen() == language::Language::kEnglish && TextOf(P().language->value) == "English" && TextOf(P().title) == "Settings", "a refused choice leaves the field and the page in English");
    Check(ToastWords() == "Couldn\xE2\x80\x99t change the language. Try again." && s_error == bad + 1, "and says so, with the error sound (" + ToastWords() + ")");
    SaveFrame("lang_refused");
    host_language::refuse = false;
    Tap(Coords(P().language->field));
    Check(widgets::SelectSheetOpen(), "the field's press opens the list again");
    Tap(Coords(lv_group_get_obj_by_index(G(), 1)));
    Check(InChinese() && !widgets::ToastShowing(), "a choice kept takes the failure's toast away and shows Chinese");
}

// The setup page's choice: drawn at once with the page's cue; a refused one draws nothing; one under a dialog, a wait, a
// toast's outcome or a recording waits for it.
void TestLanguageFromPage()
{
    InEnglish();
    int ok = s_success, bad = s_error;
    ResetDirty();
    PageChoosesLanguage(language::Language::kChinese);
    Check(InChinese() && s_success == ok + 1 && s_frames == 1 && s_full_frames == 0, "the page's choice is shown in one partial refresh, with its cue (" + N(s_frames) + " frames)");
    ResetDirty();
    PageChoosesLanguage(language::Language::kEnglish, web_portal::WriteResult::kFailed);
    Check(InChinese() && s_error == bad + 1 && s_frames == 0, "a refused write of the page's draws nothing");
    InEnglish();
    fs::OpenFormatDialog();
    Settle();
    PageChoosesLanguage(language::Language::kChinese);
    Settle();
    Check(widgets::DialogOpen() && language::Shown() == language::Language::kEnglish && TextOf(P().title) == "Settings", "under a dialog the change waits");
    Click(DialogStop(0));
    Settle();
    Check(!widgets::DialogOpen() && InChinese(), "and is shown once it closes");

    // A format: nothing changes while it runs, nor while its outcome stands, told only once.
    InEnglish();
    StartFormatByTouch();
    PageChoosesLanguage(language::Language::kChinese);
    Check(language::Shown() == language::Language::kEnglish, "during a format the change waits");
    FormatSucceeds();
    Settle();
    Check(ToastWords() == "SD card formatted" && language::Shown() == language::Language::kEnglish, "and while its outcome stands (" + ToastWords() + ")");
    Wait(dt::kMotionToastDwellDelayMs);
    world::DrawFrame();
    Wait(dt::kMotionToastDwellDelayMs);
    Settle();
    Check(!widgets::ToastShowing() && InChinese(), "then the screen is shown in Chinese");

    // A recording: held from its start to its end.
    InEnglish();
    folloup::record::Begin();
    Settle();
    PageChoosesLanguage(language::Language::kChinese);
    Check(language::Shown() == language::Language::kEnglish, "during a recording the change waits");
    world::session.duration_ms = 100;
    world::session.phase = recording_session_service::Phase::kFailed;
    world::session.last_error_code = "recording_too_short";
    folloup::record::End();
    Settle();
    Check(widgets::ToastShowing() && language::Shown() == language::Language::kEnglish, "and while what it came to is told");
    KeyDown();
    Settle();
    Check(InChinese(), "then the screen is shown in Chinese");
}

// Locked: the lock screen's date changes at once, without unlocking, and the screens under it as it is unlocked.
void TestLanguageLocked()
{
    InEnglish();
    folloup::lock_screen::Show();
    Settle();
    Check(folloup::lock_screen::Locked() && Says(lv_screen_active(), "Sunday"), "locked, the date reads English");
    PageChoosesLanguage(language::Language::kChinese);
    Check(folloup::lock_screen::Locked() && Says(lv_screen_active(), "星期日"), "the page's choice changes the lock screen's date and stays locked");
    SaveFrame("lang_locked_zh");
    ResetDirty();
    folloup::lock_screen::Hide(false);
    Settle();
    Check(!folloup::lock_screen::Locked() && InChinese() && s_frames == 1, "unlocked, Settings is drawn in Chinese in the unlock's one frame (" + N(s_frames) + ")");
    InEnglish();
}

// Scan files in Chinese: the button's "停止", the wait and the outcome from the string table, whole.
void TestScanChinese()
{
    InEnglish();
    PageChoosesLanguage(language::Language::kChinese);
    ScanFresh();
    PressScan(true);
    FirstSecondEnds();
    std::string faults = glass_words::Faults();
    Check(Label(P().scan) == static_cast<const char *>(tr::kScanStop) && folloup::ToastSays(tr::kScanWaitUnknown) && faults.empty(),
          "the wait in Chinese, whole: " + ToastWords() + faults);
    world::ScanReads(40, 206);
    PollAfter(5);
    faults = glass_words::Faults();
    Check(ToastWords().find("40/206") != std::string::npos && faults.empty(), "and its count: " + ToastWords() + faults);
    ScanOver(ScanOutcome::kDone, 206, 3);
    faults = glass_words::Faults();
    Check(ToastWords().find("206") != std::string::npos && Label(P().scan) == static_cast<const char *>(tr::kScanButton) && faults.empty(),
          "the outcome in Chinese, whole: " + ToastWords() + faults);
    widgets::ClearToast();
    InEnglish();
}

void RunLanguageChecks()
{
    TestLanguageByKeys();
    TestLanguageRefused();
    TestLanguageFromPage();
    TestLanguageLocked();
    TestScanChinese();
}

void RunChecks()
{
    RunLayoutAndKeyChecks();
    RunLanguageChecks();
    RunControlChecks();
    RunFormatChecks();
    RunCardAndArchiveChecks();
    RunScanChecks();
    TestUnseenCardNews();  // last, so no earlier scene's frame moves
}

// LVGL's memory, the host display and the two input devices bound to one group.
bool StartLvgl()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 128;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("settings test: LVGL took no more memory\n");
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
    lv_indev_set_read_cb(s_keys, ReadKey);
    s_touch = lv_indev_create();
    lv_indev_set_type(s_touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_touch, ReadTouch);
    lv_indev_set_mode(s_touch, LV_INDEV_MODE_EVENT);
    s_bound = lv_group_create();
    lv_group_set_default(s_bound);
    lv_indev_set_group(s_keys, s_bound);
    return true;
}

}  // namespace

int main()
{
    if (!StartLvgl()) {
        return 1;
    }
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
    folloup::archive_news::Install();  // the threshold news, as folloup::Install wires it (TestArchiveNews)
    world::Boot();
    // A live voice that keeps what Settings writes, as live_voice.cpp keeps it in NVS; its listener is asked only by TestFormatHoldsVoice, which
    // says when the phrase is heard.
    static constexpr folloup::LiveVoice kVoice = {[](folloup::VoiceData *) {},
                                                  [](folloup::VoiceSetting which, bool on) {
                                                      ++s_voice_stores;
                                                      if (!s_voice_refuses) {
                                                          const bool mic = which == folloup::VoiceSetting::kMic;
                                                          (mic ? s_voice_stored.mic : s_voice_stored.wake_word) = on;
                                                      }
                                                      return !s_voice_refuses;
                                                  },
                                                  [](bool want) {
                                                      s_listening = want;
                                                      return true;
                                                  },
                                                  [] { return std::exchange(s_heard, false); },
                                                  [] { return static_cast<uint16_t>(0); },
                                                  [] {}};
    folloup::SetLiveVoice(&kVoice);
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
