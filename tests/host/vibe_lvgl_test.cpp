// Host test of Vibe check (components/folloup/vibe.cpp) and the Toast it tells its news with, on LVGL's real objects, the real fonts, the real widgets and the
// real router, on the computer with no board: every state the approved draft (vibe_mock8, and mock 6 for the empty panel and the toast) draws — an idea on the
// Sticky's card with its counter, the ring on each foot button, a long idea open for reading, an audio-only idea with Transcribe, the toast at the foot, the empty
// panel — each drawn as the glass draws it, partial and full, to build/host/vibe/*.pgm for the gate-2 sheet beside the approved draft, and what must hold of them:
// the card's box and its one inset all round, the words' nine whole lines of `title` and the 20 px over the foot, the pages they page into and the last page's
// scroll, the walk and the ring, each action and the outcome toast it tells, the audio-only foot's order, the empty panel and the card's absence, the approved toast
// strings' lines and the Toast's life (FOLLOUP_UI_PORT §10).
// Every state is drawn from the live model (FOLLOUP_UI_PORT §6, step 3b): the test sets the card's recordings, the clock, the gauge, Wi-Fi and Gemini in the
// world (tests/host/stand_ins/world.h), boots the live model over them, and the screen draws what the ported logic makes of it; a press goes through the screen to
// the card's stand-in, and a transcription ends through the transcription service's.
// host-sources: @tests/host/stand_ins/live.sources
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
#include "esp_random.h"
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/card.h"
#include "../../components/folloup/footer.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/model.h"
#include "../../components/folloup/record.h"
#include "../../components/folloup/request_button.h"
#include "../../components/folloup/settings.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/vibe.h"
#include "../../components/widgets/include/widgets/toast.h"
#include "language/language.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "stand_ins/glass_words.h"
#include "stand_ins/world.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;
using recording_archive_service::RecordingTag;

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

lv_obj_t *Tile(size_t k) { return widgets::NavFooterTile(P().footer, k); }

void Click(lv_obj_t *obj)
{
    lv_obj_send_event(obj, LV_EVENT_CLICKED, nullptr);
    Settle();
}

// --- The world each state is drawn from ----------------------------------------------------------------------------------------------

// The approved draw's words for the first two ideas; the rest are placeholders of the right length. The first is the draw's long idea in V3, which pages.
constexpr const char *kIdeaReading = "A reading corner by the window, with the old armchair and a lamp on a timer.";
constexpr const char *kIdeaReadingLong =
    "A reading corner by the window, with the old armchair, a lamp on a timer and a shelf for the books we keep meaning to read. Paint the wall behind it a "
    "dark green, hang the print from the market above the shelf, and put a small rug under the chair so the floor stays warm in winter. Ask Sam whether the "
    "spare side table still fits.";
constexpr const char *kIdeaTranscribed = "Pick up the print from the market, and ask Sam whether the spare side table still fits.";

// The six ideas on the card, newest first, with the clock at 10:42 AM on Sunday 29 Nov 2026: Today 4:20 PM and 9:05 AM, Yesterday 6:40 PM (audio only) and
// 11:12 AM, Thu 26 Nov and Wed 25 Nov.
struct IdeaRow {
    const char *id;
    int month, day, hour, minute;
    uint32_t ms;
    const char *words;  // "" audio only
};
constexpr IdeaRow kSix[6] = {
    {"20261129-162000-1d01", 11, 29, 16, 20, 4000, kIdeaReading},
    {"20261129-090500-1d02", 11, 29, 9, 5, 7000, "A shared list for the team offsite, so everyone can add what they want to bring."},
    {"20261128-184000-1d03", 11, 28, 18, 40, 3000, ""},
    {"20261128-111200-1d04", 11, 28, 11, 12, 9000, "Ask the neighbours about a shared herb garden on the roof."},
    {"20261126-083000-1d05", 11, 26, 8, 30, 5000, "A monthly walk with the team, somewhere without screens."},
    {"20261125-141500-1d06", 11, 25, 14, 15, 2000, "Name tags with a small drawing instead of a job title."}};

// The approved bars: B1 10:42 AM, Wi-Fi joined, the Gemini star, 82 %; B2 9:05 AM, Wi-Fi off, 15 %; B5 12:00 PM, joined, the star, 100 %; B6 B1 with no star.
enum class Bar : uint8_t { kB1, kB2, kB5, kB6 };

// What the world holds for a state. The session begins as the screen opens with `begun` ideas on the card; those past `ideas` are deleted on another task
// while it is open, so the counter reads `ideas`, the number left.
struct Scene {
    Bar bar = Bar::kB1;
    bool card = true;
    int ideas = 6;               // the first `ideas` of the six; 0 none
    int shown = 0;               // the one on show, of the six
    int begun = 9;
    bool long_first = false;     // the first is the draw's long idea (V3)
    bool audio_only = false;     // every idea without its transcript
    bool transcribing = false;   // the one on show is being transcribed, and the screen is built again while it runs (V5)
    bool extremes = false;       // 99 ideas, each the widest (V8)
};

constexpr Scene kV1{};
constexpr Scene kV2{.ideas = 1};
constexpr Scene kV3{.long_first = true};
constexpr Scene kV4{.shown = 2};
constexpr Scene kV5{.shown = 2, .transcribing = true};
constexpr Scene kV6{.ideas = 0, .begun = 0};
constexpr Scene kV7{.card = false, .ideas = 0, .begun = 0};
constexpr Scene kV8{.bar = Bar::kB5, .extremes = true};
constexpr Scene kV12{.bar = Bar::kB6, .shown = 2};
constexpr Scene kV13{.bar = Bar::kB2, .shown = 2};
constexpr Scene kV5AllAudio{.shown = 2, .audio_only = true, .transcribing = true};  // V5 with no idea transcribed

recording_archive_service::RecordingEntry IdeaOnCard(int i, const Scene &scene)
{
    const IdeaRow &r = kSix[i];
    const char *words = scene.audio_only ? "" : (i == 0 && scene.long_first ? kIdeaReadingLong : r.words);
    return world::Recording(r.id, RecordingTag::kIdea, world::At(2026, r.month, r.day, r.hour, r.minute), r.ms, words);
}

// An older idea, deleted on another task while the screen is open.
recording_archive_service::RecordingEntry Extra(int k)
{
    char id[24];
    std::snprintf(id, sizeof id, "20261120-10%02d00-e%03d", k, k);
    return world::Recording(id, RecordingTag::kIdea, world::At(2026, 11, 20, 10, k), 3000, "An idea for later");
}

// The card listed again after a change on another task: the archive tells it, the status task lists it, the screen on top draws it.
void Relist()
{
    world::ArchiveChanged();
    world::Poll();
    Settle();
}

// Settings' Wi-Fi toggle flipped, as a person does, when the radio is not `on` already.
void Radio(bool on)
{
    if ((folloup::Status().wifi != widgets::WifiState::kOff) == on) {
        return;
    }
    router::PushRoute("settings");
    Settle();
    lv_obj_t *toggle = folloup::settings::PartsNow().wifi.toggle;
    if (on) {
        lv_obj_add_state(toggle, LV_STATE_CHECKED);
    } else {
        lv_obj_remove_state(toggle, LV_STATE_CHECKED);
    }
    lv_obj_send_event(toggle, LV_EVENT_VALUE_CHANGED, nullptr);
    Settle();
    router::PopToRoot();
    Settle();
}

// Wi-Fi and Gemini as the bar shows them: joined with the key ready (B1, B5), joined with no key ready (B6), the radio off (B2).
void Link(Bar bar)
{
    const bool radio = bar != Bar::kB2;
    Radio(radio);
    world::wifi.wifi_enabled = radio;
    world::wifi.connected = radio;
    world::wifi.ssid = radio ? "Home" : "";
    world::gemini_ready = bar != Bar::kB6;
    world::WifiEvent(radio ? wifi_service::State::kConnected : wifi_service::State::kDisconnected);
    world::GeminiEvent();
    Settle();
}

// The idea on show's recording, "" with none.
std::string ShownId()
{
    const folloup::IdeasData &deck = folloup::Ideas();
    return deck.shown >= 0 && deck.shown < deck.count ? std::string(deck.items[deck.shown].recording_id) : std::string();
}

// A transcription left running ends, failed, on the screen that asked for it, which tells it: the next screen built opens on no news.
void LandRequest()
{
    if (folloup::RunningTranscription() != folloup::TranscribeOwner::kNone) {
        world::TranscriptionEnds("");
        Settle();
    }
}

// The world for `scene`, booted, with Home on top: the clock, the gauge, the card, Wi-Fi and Gemini. `whole`: every idea on the card; otherwise only the one on
// show, so the session opens on it.
void Prepare(const Scene &scene, bool whole)
{
    LandRequest();
    if (widgets::DialogOpen()) {
        widgets::CloseDialog();
    }
    folloup::sticky::Close();
    router::PopToRoot();
    Settle();
    world::Reset();
    world::clock_valid = true;
    world::now = scene.bar == Bar::kB5 ? world::At(2026, 11, 29, 12, 0) : scene.bar == Bar::kB2 ? world::At(2026, 11, 29, 9, 5) : world::At(2026, 11, 29, 10, 42);
    world::percent = scene.bar == Bar::kB5 ? 100 : scene.bar == Bar::kB2 ? 15 : 82;
    world::mounted = scene.card;
    if (scene.extremes) {
        for (int i = 0; i < 99; ++i) {
            char id[24];
            std::snprintf(id, sizeof id, "20251126-104200-x%03d", i);
            world::listing.push_back(world::Recording(id, RecordingTag::kIdea, world::At(2025, 11, 26, 10, 42), 10000, kIdeaReading));
        }
    } else if (whole) {
        for (int i = 0; i < scene.ideas; ++i) {
            world::listing.push_back(IdeaOnCard(i, scene));
        }
    } else if (scene.ideas > 0) {
        world::listing.push_back(IdeaOnCard(scene.shown, scene));
    }
    world::Boot();
    Link(scene.bar);
}

// Vibe check over `scene`, built afresh through the router: Home under it, the screen on top, no ring. The session opens on the idea on show alone; with a
// request in `scene` it is started there and the screen built again while it runs; then the card's other ideas are listed under the screen, and the ones past
// `ideas` are deleted on another task, so the counter reads `ideas`.
void Open(const Scene &scene)
{
    Prepare(scene, false);
    router::PushRoute("vibe-check");
    Settle();
    if (scene.extremes || scene.ideas == 0) {
        return;
    }
    if (scene.transcribing) {
        Click(P().transcribe);
        router::PopToRoot();
        Settle();
        router::PushRoute("vibe-check");
        Settle();
    }
    world::listing.clear();
    for (int i = 0; i < scene.ideas; ++i) {
        world::listing.push_back(IdeaOnCard(i, scene));
    }
    const int extras = scene.begun - scene.ideas;
    for (int k = 0; k < extras; ++k) {
        world::listing.push_back(Extra(k));
    }
    Relist();
    if (extras > 0) {
        world::listing.resize(static_cast<size_t>(scene.ideas));
        Relist();
    }
}

// The board's random source is a counter on the host (tests/host/stubs/esp_random.h), so the number it gives next is known: the live deck's next pick among
// `size` ideas, newest first, lands on `index`, as a seed would set it. The approved frames after an idea leaves show the idea the draft's deck picked.
void NextPick(uint32_t index, uint32_t size)
{
    while ((esp_random() + 1) % size != index) {
    }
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
    Open(kV1);
    lv_obj_t *plain = widgets::MakePlain(P().card);
    Check(!lv_obj_has_flag(plain, LV_OBJ_FLAG_CLICKABLE) && !lv_obj_has_flag(plain, LV_OBJ_FLAG_SCROLLABLE), "Plain takes no touch and does not scroll");
    lv_obj_delete(plain);
    Check(!lv_obj_has_flag(P().card, LV_OBJ_FLAG_CLICKABLE), "Vibe check's card takes no touch: a catcher is the Sticky's, not its");
}

// The page's blocks and the card's one inset all round, from the approved draft's own rules: the title under the bar, the card `lg` under it down to the footer,
// 20 left, right and bottom, 20 between the words' box and the foot, the corner concentric with the foot's buttons, the edge the light dither at 2 px, no offset.
void TestLayout()
{
    Open(kV1);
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
    Check(Counter() == "6" && !Hidden(p.header.counter), "the counter reads 6, the ideas left: three of the nine were deleted since the session began (" + Counter() + ")");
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
    Open(kV1);
    Check(widgets::TextViewPages(P().words) == 1 && Hidden(P().words.indicator.lane), "a short idea is one page and shows no lane");
    Check(SpareBlank(), "the 20 px under the last whole line are blank");
    Open(kV3);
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
    Open(kV1);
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
    Open(kV4);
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
    Open(kV6);
    p = P();
    const std::vector<lv_obj_t *> empty_walk = Walk(Tile(0));
    Check(Same(empty_walk, {Tile(0), Tile(1), Tile(2), Tile(3), Tile(4)}), "with no idea the walk is the footer's five (" + N(static_cast<int>(empty_walk.size())) + ")");
    Check(lv_group_get_focused(lvgl_display::Group()) != nullptr, "the group holds a focus");
}

// The audio-only foot: Delete at the left, Refresh, a grey Follow up and a black Transcribe last, 12 apart; and the foot turns back when the transcript is in.
void TestAudioFoot()
{
    Open(kV4);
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
    Check(Counter() == "6", "the counter still counts six");
}

// Refresh: another idea at random from the rest, never the same, the counter unchanged, no toast. With one idea it changes nothing.
void TestRefresh()
{
    Open(kV1);
    std::string last = Words();
    int different = 0, rounds = 12;
    for (int i = 0; i < rounds; ++i) {
        const int before = folloup::Ideas().shown;
        Click(P().refresh);
        different += folloup::Ideas().shown != before && Words() != last;
        last = Words();
    }
    Check(different == rounds, "Refresh shows a different idea every time (" + N(different) + " of " + N(rounds) + ")");
    Check(Counter() == "6" && !widgets::ToastShowing(), "Refresh leaves the counter and tells nothing");
    Open(kV2);
    Check(!Hidden(P().header.counter) && Counter() == "1", "with one idea the counter reads 1 (" + Counter() + ")");
    const std::string only = Words();
    Click(P().refresh);
    Check(Words() == only && folloup::Ideas().count == 1 && Counter() == "1", "Refresh with one idea changes nothing");
    // The ring follows the audio-only foot: Refresh moves a step left with Transcribe in the foot, and keeps its place in the walk.
    Open(kV1);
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
    Open(kV1);
    int ok0 = s_success, bad0 = s_error;
    const std::string was = Words();
    Ring(P().follow_up);
    NextPick(2, 5);  // the draft's deck picks the third of the five left: Yesterday 11:12 AM
    Click(P().follow_up);
    Check(folloup::Ideas().count == 5 && Counter() == "5", "Follow up takes the idea out of the deck: 5 left (" + Counter() + ")");
    Check(Words() != was && ShownId() == kSix[3].id, "another idea stands in its place, picked at random (" + ShownId() + ")");
    bool flagged = false;
    for (const auto &entry : world::listing) {
        flagged = flagged || (entry.recording_id == kSix[0].id && entry.metadata.follow_up && entry.metadata.tag == RecordingTag::kIdea);
    }
    Check(flagged, "the card's recording is flagged a follow-up and keeps its kind, Idea");
    Check(widgets::ToastShowing() && ToastWords() == "Added to follow-ups", "the toast says Added to follow-ups (" + ToastWords() + ")");
    Check(s_success == ok0 + 1 && s_error == bad0, "a done sounds `sound.success` once");
    const Box toast = Coords(widgets::ToastNow().box), card = Coords(P().card);
    Check(toast.y2 + 1 == card.y2 + 1 - kInset && toast.x1 == 16 && toast.W() == 448, "the toast stands in the foot's place: its foot on the card's inner foot (" + N(toast.y2 + 1) + ", the card's " + N(card.y2 + 1 - kInset) + ")");
    Check(lv_obj_get_group(widgets::ToastNow().box) == nullptr, "the toast is no stop");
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
    Open(kV2);
    Ring(P().follow_up);
    Click(P().follow_up);
    Check(folloup::Ideas().count == 0 && !Hidden(P().empty) && Hidden(P().header.date) && Hidden(P().header.counter) && Hidden(P().words.frame),
          "the last idea out leaves the empty panel, no counter and nothing of the idea");
    Check(Hidden(P().delete_button) && Hidden(P().refresh) && Hidden(P().follow_up) && Hidden(P().follow_up_tonal) && Hidden(P().transcribe), "and no foot");
    Check(TextOf(Child(P().empty, 1)) == "No ideas to check", "it says No ideas to check (" + TextOf(Child(P().empty, 1)) + ")");
    Check(ToastWords() == "Added to follow-ups", "the toast stays over the empty panel");
    Check(lv_group_get_focused(lvgl_display::Group()) == Tile(0), "the focus lands on the footer's first tile");
    SaveFrame("v6_empty_toast");
}

// Delete asks first, opens on Cancel; Cancel changes nothing; accepted, the idea goes with the toast.
void TestDelete()
{
    Open(kV1);
    Ring(P().delete_button);
    Click(P().delete_button);
    lv_group_t *g = lvgl_display::Group();
    Check(widgets::DialogOpen(), "Delete asks first");
    Check(lv_group_get_obj_count(g) == 2 && lv_group_get_focused(g) == lv_group_get_obj_by_index(g, 0), "the dialog's stops are Cancel and Delete, and it opens on Cancel");
    SaveFrame("v1_dialog");
    Click(lv_group_get_obj_by_index(g, 0));
    Check(!widgets::DialogOpen() && folloup::Ideas().count == 6 && Counter() == "6", "Cancel closes it and the idea stays");
    Check(lv_group_get_focused(lvgl_display::Group()) == P().delete_button, "focus is back on Delete");
    Click(P().delete_button);
    int ok0 = s_success;
    NextPick(2, 5);  // the draft's deck picks the third of the five left: Yesterday 11:12 AM
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(!widgets::DialogOpen() && folloup::Ideas().count == 5 && Counter() == "5", "Delete takes the idea out of the deck: 5 left (" + Counter() + ")");
    Check(ShownId() == kSix[3].id, "another idea stands in its place, picked at random (" + ShownId() + ")");
    bool on_card = false;
    for (const auto &entry : world::listing) {
        on_card = on_card || entry.recording_id == kSix[0].id;
    }
    Check(!on_card && world::listing.size() == 5, "the recording leaves the card");
    Check(widgets::ToastShowing() && ToastWords() == "Idea deleted" && s_success == ok0 + 1, "the toast says Idea deleted, with the success sound (" + ToastWords() + ")");
    SaveFrame("v1_deleted");
    Check(lv_group_get_focused(lvgl_display::Group()) == P().delete_button, "focus is on Delete still");
    Check(!lv_obj_has_state(P().delete_button, LV_STATE_FOCUS_KEY), "the ring is off Delete while the toast covers it");
    KeyDown();
    Settle();
    Check(!widgets::ToastShowing() && lv_obj_has_state(P().delete_button, LV_STATE_FOCUS_KEY) && folloup::Ideas().count == 5,
          "the next press takes the toast away and shows the ring on Delete, and deletes nothing more");
    // The last one by Delete.
    Open(kV2);
    Click(P().delete_button);
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(!Hidden(P().empty) && ToastWords() == "Idea deleted", "the last idea deleted leaves the empty panel with the toast");
    Check(lv_group_get_focused(lvgl_display::Group()) != nullptr && !Hidden(lv_group_get_focused(lvgl_display::Group())), "focus is on something that shows");
}

// Whether the card holds the recording `id`.
bool OnCard(const std::string &id)
{
    for (const auto &entry : world::listing) {
        if (entry.recording_id == id) {
            return true;
        }
    }
    return false;
}

// Takes off the card, as a delete on another task does, an idea that is not the one on show.
void DeleteElsewhere()
{
    const std::string shown = ShownId();
    for (auto it = world::listing.begin(); it != world::listing.end(); ++it) {
        if (it->recording_id != shown) {
            world::listing.erase(it);
            break;
        }
    }
    Relist();
}

// The live deck (FOLLOUP_UI_PORT §19, Vibe check's deck): a session begins as the screen opens; Delete names the idea it asked about even after a listing
// rebuilt the deck's strings under the dialog; a deck that changes is drawn on top, and left stale under an overlay until it closes.
void TestLiveDeck()
{
    constexpr Scene kThree{.ideas = 3, .begun = 3};
    Open(kThree);
    Check(Counter() == "3", "opening Vibe check begins a session over the card's three ideas: 3 (" + Counter() + ")");

    const std::string asked = ShownId();
    Click(P().delete_button);
    world::listing.push_back(IdeaOnCard(3, kThree));  // a listing lands while the dialog is up: another idea, and the ideas' strings built anew
    Relist();
    Check(widgets::DialogOpen() && Counter() == "3" && folloup::Ideas().count == 4,
          "the deck changed under the dialog: four ideas, not drawn (" + Counter() + ")");
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
    Check(!OnCard(asked) && world::listing.size() == 3 && OnCard(kSix[3].id),
          "Delete takes " + asked + ", the idea it asked about, and leaves the rest, the one listed under the dialog among them");
    Check(ToastWords() == "Idea deleted", "the toast says Idea deleted (" + ToastWords() + ")");
    Check(Counter() == "3", "one deleted of the four, the one listed under the dialog among those left: 3 (" + Counter() + ")");

    KeyDown();  // the toast away
    Settle();
    Check(!widgets::ToastShowing(), "the toast is gone");
    DeleteElsewhere();
    Check(Counter() == "2", "on top: drawn at once, 2 (" + Counter() + ")");
    DeleteElsewhere();
    Check(!Hidden(P().header.counter) && Counter() == "1" && folloup::Ideas().count == 1, "one left: the counter reads 1 (" + Counter() + ")");

    Click(P().delete_button);
    world::listing.push_back(IdeaOnCard(4, kThree));
    Relist();
    Check(widgets::DialogOpen() && Counter() == "1", "under the dialog: left stale (" + Counter() + ")");
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 0));
    Check(!widgets::DialogOpen() && Counter() == "2",
          "Cancel closes the dialog and the stale deck shows the new idea counted: 2 (" + Counter() + ")");
    Check(!folloup::vibe::ShowIfStale(), "drawn once: nothing stale after");
}

// What a refused write says: the idea stays and the toast says why, with the error sound. The card refuses the write (V9, V10), or it was taken out after the screen
// opened and before the press (V11).
void TestRefused()
{
    struct Row {
        bool card_out;
        bool delete_it;
        const char *words;
        const char *frame;
    };
    const Row rows[] = {
        {false, true, "Couldn\xE2\x80\x99t delete the idea. Try again.", "v9_delete_refused"},
        {false, false, "Couldn\xE2\x80\x99t add it to follow-ups. Try again.", "v10_follow_refused"},
        {true, true, "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.", "v11_delete_no_card"},
        {true, false, "Couldn\xE2\x80\x99t add it: no SD card. Insert one and try again.", "v11_follow_no_card"},
    };
    for (const Row &row : rows) {
        Open(kV1);
        if (row.card_out) {
            world::mounted = false;
        } else {
            world::write_ok = false;
        }
        const int bad0 = s_error;
        const std::string was = Words();
        if (row.delete_it) {
            Click(P().delete_button);
            Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
        } else {
            Click(P().follow_up);
        }
        Check(folloup::Ideas().count == 6 && Counter() == "6" && Words() == was, std::string(row.frame) + ": the idea stays, 6 left");
        Check(ToastWords() == row.words, std::string(row.frame) + ": the toast says \"" + row.words + "\" (" + ToastWords() + ")");
        Check(s_error == bad0 + 1, std::string(row.frame) + ": the error sounds once");
        Check(world::listing.size() == 6 && OnCard(kSix[0].id) && !world::listing[0].metadata.follow_up, std::string(row.frame) + ": the card is as it was");
        SaveFrame(row.frame);
    }
}

// Transcribe, the request's start: the box says Transcribing… and the wait is the toast, Transcribe is disabled with the wait as its reason, the focus parks on
// Follow up, and a second press does nothing.
void TestTranscribePark()
{
    Open(kV4);
    int ok0 = s_success, bad0 = s_error;
    Ring(P().transcribe);
    Click(P().transcribe);
    Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kStarted, "Transcribe starts the request");
    Check(world::transcription_in_flight && world::transcribing_id == kSix[2].id, "the session transcribes the idea on show, read back from the card");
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
    Check(world::session.phase == recording_session_service::Phase::kTranscribing,
          "the model refuses a second request while one runs, the earlier firmware's guard: the session is never asked again");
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
    Open(kV4);
    int ok0 = s_success;
    Ring(P().transcribe);
    Click(P().transcribe);
    const uint32_t generation = folloup::Ideas().transcribe.generation;
    KeyDown();  // the ring shows on the parked Follow up
    Settle();
    world::TranscriptionEnds("");  // Gemini gave no words
    Settle();
    Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kFailed, "the first transcription ends in failure");
    Check(!lv_obj_has_state(P().transcribe, LV_STATE_DISABLED) && lv_group_get_focused(lvgl_display::Group()) == P().transcribe,
          "when the request ends Transcribe is enabled again and the focus goes back to it from where it waited");
    Check(!lv_obj_has_state(P().transcribe, LV_STATE_FOCUS_KEY) && widgets::DisabledReason(P().transcribe) == nullptr, "no ring under the outcome's toast, and no reason now");
    Click(P().transcribe);  // asks again: the retry the box's No transcript points to
    Check(lv_obj_has_state(P().transcribe, LV_STATE_DISABLED) && folloup::Ideas().transcribe.generation > generation, "a second try starts a request and disables Transcribe again");
    ok0 = s_success;
    // Success: the transcript is in, Transcribe goes and the focus goes to the black Follow up.
    world::TranscriptionEnds(kIdeaTranscribed);
    Settle();
    Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kSucceeded, "the transcription finishes");
    Check(Words().rfind("Pick up the print", 0) == 0, "the transcript is in the box (" + Words() + ")");
    Check(world::listing[2].snippet == kIdeaTranscribed && world::listing[2].metadata.has_transcript, "the session wrote the transcript beside the recording");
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

// LVGL's clock run on by `ms`, its timers with it.
void WaitMs(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 20) {
        s_ms += 20;
        lv_timer_handler();
    }
    lv_obj_update_layout(lv_screen_active());
}

// A finger lands on `obj` and lifts: the two reads the router's touch hook sees, as the shell feeds them.
void TouchOn(lv_obj_t *obj)
{
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    for (const bool down : {true, false}) {
        lv_indev_data_t data{};
        data.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        data.point = {(a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2};
        s_touch_hook(nullptr, &data);
    }
}

// Transcribe pressed by the buttons, the ring on it, a press during the wait or none, and the transcription failed: the error stands over the foot with the focus
// back on Transcribe, no ring, and the ring owed to it.
void FailTranscribeByKeys(const std::string &what, bool press_in_wait)
{
    Open(kV4);
    KeyDown();  // the buttons are the input
    Ring(P().transcribe);
    Click(P().transcribe);
    if (press_in_wait) {
        KeyDown();  // the ring shows on the parked Follow up, over which the wait stands
        Settle();
    }
    world::TranscriptionEnds("");  // Gemini gave no words
    Settle();
    Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again." && lv_group_get_focused(lvgl_display::Group()) == P().transcribe &&
              !lv_obj_has_state(P().transcribe, LV_STATE_FOCUS_KEY) && widgets::ToastHoldsRing(P().transcribe),
          what + "the error stands over the foot, the focus back on Transcribe, with no ring and the ring owed to it");
}

// The error toast over the Transcribe the focus came back to: when it goes, by its 5 s or by a press, the ring is back on Transcribe if the buttons were the input, and
// after a finger none shows (FOLLOUP_UI_PORT §5; DESIGN → Components → The kit → Toast).
void TestTranscribeRingBack()
{
    for (const bool press_in_wait : {false, true}) {
        const std::string in_wait = press_in_wait ? ", a press in the wait" : "";
        FailTranscribeByKeys("by its 5 s" + in_wait + ": ", press_in_wait);
        WaitMs(dt::kMotionToastDwellDelayMs);
        Check(!widgets::ToastShowing() && lv_group_get_focused(lvgl_display::Group()) == P().transcribe && lv_obj_has_state(P().transcribe, LV_STATE_FOCUS_KEY),
              "by its 5 s" + in_wait + ": the error leaves by itself and the ring is back on Transcribe");
        FailTranscribeByKeys("by a press" + in_wait + ": ", press_in_wait);
        KeyDown();
        Settle();
        Check(!widgets::ToastShowing() && lv_group_get_focused(lvgl_display::Group()) == P().transcribe && lv_obj_has_state(P().transcribe, LV_STATE_FOCUS_KEY),
              "by a press" + in_wait + ": the press takes the error and the ring is back on Transcribe");
    }
    // A finger: Transcribe tapped, the failure, the 5 s: no ring anywhere.
    Open(kV4);
    TouchOn(P().transcribe);
    lv_group_focus_obj(P().transcribe);  // a finger's focus, never ringed
    Click(P().transcribe);
    world::TranscriptionEnds("");
    Settle();
    Check(widgets::ToastShowing() && !lv_obj_has_state(P().transcribe, LV_STATE_FOCUS_KEY), "a finger: the error stands, no ring");
    WaitMs(dt::kMotionToastDwellDelayMs);
    lv_obj_t *focused = lv_group_get_focused(lvgl_display::Group());
    Check(!widgets::ToastShowing() && focused == P().transcribe && !lv_obj_has_state(focused, LV_STATE_FOCUS_KEY),
          "a finger: the error leaves at 5 s and no ring comes back");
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
        Open(kV4);
        Click(P().transcribe);
        const int bad1 = s_error;
        world::TranscriptionEnds("", row.limit ? "RESOURCE_EXHAUSTED" : "");
        Settle();
        Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kFailed &&
                  folloup::Ideas().transcribe.failure == (row.limit ? folloup::TranscribeFailure::kLimit : folloup::TranscribeFailure::kGeneric),
              std::string(row.frame) + ": the transcription ends in failure");
        Check(ToastWords() == row.words && s_error == bad1 + 1, std::string(row.frame) + ": the toast says \"" + row.words + "\" (" + ToastWords() + ")");
        Check(Words() == "No transcript" && !Hidden(P().transcribe) && !lv_obj_has_state(P().transcribe, LV_STATE_DISABLED),
              std::string(row.frame) + ": the box says No transcript and Transcribe stays, enabled, to try again");
        Check(lv_group_get_focused(lvgl_display::Group()) == P().transcribe, std::string(row.frame) + ": the focus is back on Transcribe, where it was before the press");
        SaveFrame(row.frame);
    }
    // Built while one runs: the wait is there from the start.
    Open(kV5);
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
        Open(kV5AllAudio);
        Check(folloup::Ideas().count == 6, what + ": six ideas, none with a transcript");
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
        Open(kV5AllAudio);
        Check(folloup::Ideas().count == 6, what + ": six ideas, none with a transcript");
        NextPick(2, 5);  // the draft's deck picks the third of the five left: Yesterday 11:12 AM
        if (by_delete) {
            Click(P().delete_button);
            Click(lv_group_get_obj_by_index(lvgl_display::Group(), 1));
        } else {
            Click(P().follow_up_tonal);
        }
        const std::string want = by_delete ? "Idea deleted" : "Added to follow-ups";
        Check(ToastWords() == want && folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kStarted, what + ": the outcome toast replaces the wait, the request runs on");
        Check(ShownId() == kSix[3].id, what + ": another idea stands in its place, picked at random (" + ShownId() + ")");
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
        world::TranscriptionEnds(kIdeaTranscribed);
        Settle();
        Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kSucceeded, what + ": the transcription finishes");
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
    Open(kV5);
    for (int left = folloup::Ideas().count; left > 0; --left) {
        Click(Hidden(P().follow_up) ? P().follow_up_tonal : P().follow_up);  // the one Follow up the idea on show has
        Check(folloup::Ideas().count == left - 1 && ToastWords() == "Added to follow-ups", "an idea follows up and leaves the deck (" + N(folloup::Ideas().count) + " left)");
    }
    const auto clean = [](const std::string &when) {
        const folloup::vibe::Parts p = P();
        Check(!Hidden(p.empty) && Hidden(p.transcribe) && !lv_obj_has_state(p.transcribe, LV_STATE_DISABLED), when + ": the empty panel shows, Transcribe hidden and not disabled");
        Check(widgets::DisabledReason(p.transcribe) == nullptr, when + ": no reason is linked");
        lv_obj_t *focused = lv_group_get_focused(lvgl_display::Group());
        Check(focused != nullptr && !Hidden(focused), when + ": the focus is on a stop that shows");
    };
    Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kStarted, "the request runs on with no idea left");
    clean("while it runs");
    world::TranscriptionEnds("");
    Settle();
    Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kFailed, "the request ends with its idea gone");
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
        Open(kV5);
        // Wi-Fi drops, or Google refuses the key, while the request runs.
        world::wifi.connected = row.wifi;
        world::gemini_ready = row.gemini;
        if (!row.wifi) {
            world::WifiEvent(wifi_service::State::kDisconnected);
        }
        world::GeminiEvent();
        Settle();
        world::TranscriptionEnds("");
        Settle();
        Check(folloup::Ideas().transcribe.phase == folloup::TranscribePhase::kFailed, "the request ends in failure");
        const folloup::vibe::Parts p = P();
        const std::string who = row.wifi ? "no Gemini" : "no Wi-Fi";
        Check(Words() == "No transcript" && TextOf(p.reason) == row.cause && !Hidden(p.reason), who + ": the box says No transcript and the cause under it (" + Words() + " / " + TextOf(p.reason) + ")");
        Check(lv_obj_has_state(p.transcribe, LV_STATE_DISABLED) && widgets::DisabledReason(p.transcribe) == p.reason, who + ": Transcribe stays disabled, the cause its reason");
        Check(lv_group_get_focused(lvgl_display::Group()) == p.follow_up_tonal, who + ": the focus stays on Follow up, not given back to a disabled Transcribe");
        Check(ToastWords() == "Couldn\xE2\x80\x99t transcribe. Try again.", who + ": the failure's toast shows (" + ToastWords() + ")");
    }
}

// Gemini's readiness changing while Vibe check is on top draws it again with no other news: Transcribe and its reason follow the link.
void TestGeminiChangeRedraws()
{
    Open(kV4);
    Check(!lv_obj_has_state(P().transcribe, LV_STATE_DISABLED), "with Gemini ready, Transcribe is enabled");
    world::gemini_ready = false;
    world::GeminiEvent();
    Settle();
    Check(lv_obj_has_state(P().transcribe, LV_STATE_DISABLED) && widgets::DisabledReason(P().transcribe) == P().reason && !Hidden(P().reason),
          "Gemini gone: Transcribe is disabled and the cause shows, with no other redraw (" + TextOf(P().reason) + ")");
    world::gemini_ready = true;
    world::GeminiEvent();
    Settle();
    Check(!lv_obj_has_state(P().transcribe, LV_STATE_DISABLED) && widgets::DisabledReason(P().transcribe) == nullptr, "Gemini back: Transcribe is enabled again");
}

// Transcribe with no Gemini or no Wi-Fi: it stays in place, disabled, and the box says why under "No transcript", the words linked as its reason.
void TestNoTranscribe()
{
    const struct {
        Scene scene;
        const char *cause;
        const char *frame;
    } rows[] = {{kV12, "To transcribe it, add Gemini\xE2\x80\x99s key on the FolloUp setup page.", "v12_no_gemini"},
                {kV13, "To transcribe it, connect to Wi-Fi.", "v13_no_wifi"}};
    for (const auto &row : rows) {
        Open(row.scene);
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
        SaveFrame(row.frame);
        Click(p.transcribe);  // a press that reaches it anyway
        Check(!world::transcription_in_flight && world::session.phase == recording_session_service::Phase::kIdle,
              std::string(row.frame) + ": the model refuses to start a transcription: the session is never asked");
        const std::vector<lv_obj_t *> walk = Walk(p.words.root);
        Check(Same(walk, {p.words.root, p.delete_button, p.refresh, p.follow_up_tonal, Tile(0), Tile(1), Tile(2), Tile(3), Tile(4)}),
              std::string(row.frame) + ": the walk skips the disabled Transcribe (" + N(static_cast<int>(walk.size())) + " stops)");
    }
    // A transcript idea has no cause line: Transcribe is not in its foot.
    Open(kV12);
    for (int i = 0; i < 20 && Hidden(P().follow_up); ++i) {
        Click(P().refresh);
    }
    Check(Hidden(P().transcribe) && Hidden(P().reason) && Words().find("To transcribe it") == std::string::npos, "an idea with its transcript shows no cause line and no Transcribe");
    Check(widgets::DisabledReason(P().transcribe) == nullptr, "and no reason is linked");
}

// --- Another owner's transcription (FOLLOUP_UI_PORT §10) -----------------------------------------------------------

// The line's words are Details' (FOLLOUP_UI_PORT §5), broken before "it’s done." on Vibe check.
constexpr const char *kBusyLine = "Another recording is being transcribed. Try again when\nit\xE2\x80\x99s done.";
constexpr const char *kNoteId = "20261129-083000-2a01";

// The card holds a note beside the idea, and Details' own Transcribe runs for `id`: another owner's request than Vibe
// check's.
void BusyElsewhere(const Scene &scene, const char *id)
{
    Prepare(scene, false);
    world::listing.push_back(world::Recording(kNoteId, RecordingTag::kNote, world::At(2026, 11, 29, 8, 30), 5000, ""));
    Relist();
    Check(folloup::OpenDetails(id) && folloup::StartDetailsTranscription(),
          std::string("Details' own Transcribe starts for ") + id);
    Settle();
}

// Vibe check entered over the card as it is, as Open() leaves it: the session on the one idea listed, then the others
// listed under the screen.
void Enter(const Scene &scene)
{
    router::PushRoute("vibe-check");
    Settle();
    const std::vector<recording_archive_service::RecordingEntry> card = world::listing;
    world::listing.clear();
    for (int i = 0; i < scene.ideas; ++i) {
        world::listing.push_back(IdeaOnCard(i, scene));
    }
    for (const auto &entry : card) {
        if (entry.metadata.recording_id == kNoteId) {
            world::listing.push_back(entry);
        }
    }
    const size_t kept = world::listing.size();
    for (int k = 0; k < scene.begun - scene.ideas; ++k) {
        world::listing.push_back(Extra(k));
    }
    Relist();
    world::listing.resize(kept);
    Relist();
}

// Another recording is transcribing: Transcribe is disabled, the line under "No transcript" says why and is its linked
// reason, the focus opens on Follow up, and no toast or sound is added. When that request ends, with Vibe check on top
// and its own list unchanged, the line goes and Transcribe is back; no focus is given back.
void TestOtherBusy()
{
    BusyElsewhere(kV4, kNoteId);
    const int ok0 = s_success, bad0 = s_error;
    Enter(kV4);
    const folloup::vibe::Parts p = P();
    Check(folloup::Ideas().other_busy && folloup::Ideas().transcribe.phase != folloup::TranscribePhase::kStarted,
          "another owner's request runs, not Vibe check's own");
    Check(Words() == "No transcript" && !Hidden(p.reason) && TextOf(p.reason) == kBusyLine,
          "busy elsewhere: the box says No transcript and the line under it (" + Words() + " / " + TextOf(p.reason) +
              ")");
    Check(!Hidden(p.transcribe) && lv_obj_has_state(p.transcribe, LV_STATE_DISABLED) &&
              widgets::DisabledReason(p.transcribe) == p.reason,
          "busy elsewhere: Transcribe is disabled, the line its linked reason");
    Check(lv_group_get_focused(lvgl_display::Group()) == p.follow_up_tonal &&
              !lv_obj_has_state(p.follow_up_tonal, LV_STATE_FOCUS_KEY),
          "busy elsewhere: the screen opens on Follow up with no ring");
    Check(!widgets::ToastShowing() && s_success == ok0 && s_error == bad0,
          "busy elsewhere: no toast and no sound of Vibe check's own");
    Check(Coords(p.reason).y1 - Coords(p.words.label).y2 - 1 == 20 &&
              Coords(p.reason).W() == Coords(p.words.label).W(),
          "busy elsewhere: the cause's place and width");
    Check(Coords(p.reason).H() == 4 * ui::LineBox(ui::Type::kBody),
          "busy elsewhere: the line takes four lines of `body` (" + N(Coords(p.reason).H()) + " px)");
    SaveFrame("v14_other_busy");
    Check(Same(Walk(p.words.root), {p.words.root, p.delete_button, p.refresh, p.follow_up_tonal, Tile(0), Tile(1),
                                    Tile(2), Tile(3), Tile(4)}),
          "busy elsewhere: the walk skips the disabled Transcribe");
    Ring(p.follow_up_tonal);
    SaveFrame("v14_other_busy_ring");
    Click(p.transcribe);  // a press that reaches it anyway
    Check(folloup::RunningTranscription() == folloup::TranscribeOwner::kDetails && !widgets::ToastShowing() &&
              Words() == "No transcript",
          "busy elsewhere: a press starts nothing");
    world::TranscriptionEnds("A note's words.");
    Settle();
    Check(!folloup::Ideas().other_busy && Hidden(p.reason) && !lv_obj_has_state(p.transcribe, LV_STATE_DISABLED) &&
              widgets::DisabledReason(p.transcribe) == nullptr,
          "the other request ends with Vibe check on top: the line goes and Transcribe is enabled again");
    Check(lv_group_get_focused(lvgl_display::Group()) == p.follow_up_tonal &&
              lv_obj_has_state(p.follow_up_tonal, LV_STATE_FOCUS_KEY),
          "the focus and its ring stay on Follow up: nothing is given back");
    Check(!widgets::ToastShowing() && s_success == ok0 && s_error == bad0,
          "the other request's end adds no toast and no sound");
    UnringAll();
    SaveFrame("v14_ended");
}

// Wi-Fi, then Gemini, then the other recording: a missing cause outranks the busy line.
void TestOtherBusyCauses()
{
    const struct {
        Scene scene;
        const char *cause;
        const char *frame;
    } rows[] = {
        {kV12, "To transcribe it, add Gemini\xE2\x80\x99s key on the FolloUp setup page.", "v14_busy_no_gemini"},
        {kV13, "To transcribe it, connect to Wi-Fi.", "v14_busy_no_wifi"}};
    for (const auto &row : rows) {
        Scene ready = row.scene;
        ready.bar = Bar::kB1;
        BusyElsewhere(ready, kNoteId);
        Link(row.scene.bar);
        Enter(row.scene);
        const folloup::vibe::Parts p = P();
        Check(folloup::Ideas().other_busy && TextOf(p.reason) == row.cause && !Hidden(p.reason) &&
                  widgets::DisabledReason(p.transcribe) == p.reason,
              std::string(row.frame) + ": the cause stands, not the busy line (" + TextOf(p.reason) + ")");
        SaveFrame(row.frame);
    }
}

// The idea on show is the one another owner transcribes: its box says "Transcribing…", which is Transcribe's reason,
// with no line under it and no toast.
void TestSameIdeaElsewhere()
{
    BusyElsewhere(kV4, kSix[2].id);
    Enter(kV4);
    const folloup::vibe::Parts p = P();
    Check(Words() == "Transcribing\xE2\x80\xA6" && Hidden(p.reason),
          "the same idea elsewhere: the box says Transcribing\xE2\x80\xA6 and no line (" + Words() + ")");
    Check(!Hidden(p.transcribe) && lv_obj_has_state(p.transcribe, LV_STATE_DISABLED) &&
              widgets::DisabledReason(p.transcribe) == p.words.label,
          "the same idea elsewhere: Transcribe is disabled, the box's word its linked reason");
    Check(!widgets::ToastShowing() && lv_group_get_focused(lvgl_display::Group()) == p.follow_up_tonal,
          "the same idea elsewhere: no toast, and the focus on Follow up");
    SaveFrame("v15_same_busy");
}

// A save over Vibe check starts its transcription, Notes' request: the screen is drawn in the save's own frame, before
// any listing changes its deck, and the focus leaves Transcribe for Follow up with its ring and is not given back when
// that request ends.
void TestSaveStartsElsewhere()
{
    Prepare(kV4, false);
    world::listing.push_back(world::Recording(kNoteId, RecordingTag::kNote, world::At(2026, 11, 29, 8, 30), 5000, ""));
    world::tag_writes_card = true;
    world::tag_transcribes = true;
    Enter(kV4);
    KeyDown();  // the buttons are the input
    Ring(P().transcribe);
    folloup::record::Begin();
    Settle();
    s_ms += 2840;
    world::session.duration_ms = 3000;
    world::session.last_error_code = "";
    world::session.phase = recording_session_service::Phase::kAwaitingTagSelection;
    folloup::record::End();
    Settle();
    Check(widgets::SelectSheetOpen(), "the save sheet opens over Vibe check");
    Click(lv_group_get_obj_by_index(lvgl_display::Group(), 2));  // Idea
    world::DrawFrame();  // "Saving…" is on the glass: the write runs
    Settle();
    const folloup::vibe::Parts p = P();
    Check(folloup::RunningTranscription() == folloup::TranscribeOwner::kNotes,
          "the saved idea's transcription runs, Notes' request");
    Check(!Hidden(p.reason) && TextOf(p.reason) == kBusyLine && lv_obj_has_state(p.transcribe, LV_STATE_DISABLED) &&
              widgets::DisabledReason(p.transcribe) == p.reason,
          "the save starts it with Vibe check on top: the line shows and Transcribe is disabled, before any listing");
    Check(lv_group_get_focused(lvgl_display::Group()) == p.follow_up_tonal,
          "the focus leaves Transcribe for Follow up");
    Check(widgets::ToastShowing() && ToastWords() == "Transcribing\xE2\x80\xA6",
          "the save's own wait stands over the foot (" + ToastWords() + ")");
    Check(!lv_obj_has_state(p.follow_up_tonal, LV_STATE_FOCUS_KEY) && widgets::ToastHoldsRing(p.follow_up_tonal),
          "no ring shows over the wait: the toast holds Follow up's");
    world::Poll();  // the listing brings the saved idea into the deck
    Settle();
    SaveFrame("v16_saved_busy");
    world::TranscriptionEnds("A note's words.");
    Settle();
    Check(Hidden(p.reason) && !lv_obj_has_state(p.transcribe, LV_STATE_DISABLED) && ToastWords() == "Transcript saved",
          "it ends: the line goes and Transcribe is back under the save's outcome toast (" + ToastWords() + ")");
    Check(lv_group_get_focused(lvgl_display::Group()) == p.follow_up_tonal, "the focus stays on Follow up");
}

// Another owner's request ending draws Vibe check again, and a person reading a long idea stays on their page.
void TestOtherEndKeepsPage()
{
    Scene scene = kV1;
    scene.long_first = true;
    BusyElsewhere(scene, kNoteId);
    Enter(scene);
    Read(1);
    Check(widgets::TextViewPage(P().words) == 1, "the long idea is open on its second page");
    world::TranscriptionEnds("A note's words.");
    Settle();
    Check(!folloup::Ideas().other_busy && widgets::TextViewPage(P().words) == 1,
          "the other request ends: the page stays (" + N(widgets::TextViewPage(P().words)) + ")");
    CloseReading();
}

// The empty panel and the card's absence: the full panel, the bulb over its line, centred; no foot.
void TestEmpty()
{
    const struct {
        Scene scene;
        const char *words;
        const char *frame;
        bool slashed;
    } rows[] = {{kV6, "No ideas to check", "v6_empty", false}, {kV7, "No SD card", "v7_no_card", true}};
    for (const auto &row : rows) {
        Open(row.scene);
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

// The extremes: 99 ideas, the widest date, time and length.
void TestExtremes()
{
    Open(kV8);
    const Box card = Coords(P().card), counter = Coords(P().header.counter), date = Coords(P().header.date), line = Coords(P().header.line.root);
    Check(Counter() == "99" && counter.x2 <= card.x2 - kInset + 1, "the counter reads 99 and stays in the card (" + Counter() + ")");
    Check(counter.x1 > date.x2 + 16, "the widest day, Wed 26 Nov 2025, leaves the counter 16 px clear (" + N(counter.x1 - date.x2 - 1) + ")");
    Check(TextOf(P().header.line.time) == "10:42 AM" && TextOf(P().header.line.duration) == "10 s", "the widest line reads 10:42 AM and 10 s");
    Check(Coords(P().header.line.duration).x2 < Coords(P().header.line.tag).x1, "the length leaves the tag clear (" + N(Coords(P().header.line.tag).x1 - Coords(P().header.line.duration).x2 - 1) + ")");
    Check(line.W() == 408, "the line is the card's inner width");
    Click(P().refresh);
    Check(folloup::Ideas().count == 99, "Refresh with 99 changes nothing in the count");
    SaveFrame("v8_extremes");
}

// Home's third row opens the route, and the footer's Home pops back.
void TestRoute()
{
    Prepare(kV1, true);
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
    Open(kV1);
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
        Check(ui::TextWidth(ui::Type::kCaptionStrong, d) + 16 + ui::TextWidth(ui::Type::kCaption, "9999") <= 408, std::string("the day \"") + d + "\" and a four-digit counter share the 408 px line");
    }
    Check(ui::TextWidth(ui::Type::kCaption, "No ideas to check") <= 408, "the empty line fits the panel on one line (" + N(ui::TextWidth(ui::Type::kCaption, "No ideas to check")) + " px)");
    Check(ui::TextWidth(ui::Type::kLabel, "Delete this idea?") <= 384, "the dialog's title fits its 384 px on one line (" + N(ui::TextWidth(ui::Type::kLabel, "Delete this idea?")) + " px)");
    Check(ui::TextWidth(ui::Type::kBody, "Transcribing\xE2\x80\xA6") <= 392, "\"Transcribing\xE2\x80\xA6\" fits the words' box on one line in `body`");
    Check(ui::TextWidth(ui::Type::kBody, "No transcript") <= 392, "\"No transcript\" fits the words' box on one line in `body`");
}

// The remaining frames the draft draws: the ring on each foot button, the idea at rest.
void SaveRest()
{
    Open(kV1);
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
    Open(kV2);
    SaveFrame("v2_one");
    Open(kV3);
    Read(0);
    SaveFrame("v3_read1");
    CloseReading();
    Open(kV4);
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
    Open(kV4);
    SaveFrame("v4_rest");
}

// Vibe check in Chinese (APP_ARCHITECTURE §13): every state's words whole and no line starting with punctuation, and a
// long idea whose words hold an added line break left on the page being read when the screen is drawn again.
void TestChinese()
{
    language::Show(language::Language::kChinese);
    router::Rebuild();
    const auto whole = [](const char *what, const char *frame) {
        const std::string faults = glass_words::Faults();
        Check(faults.empty(), std::string(what) + " is whole in Chinese" + faults);
        SaveFrame(frame);
    };
    Open({.bar = Bar::kB6, .shown = 2, .audio_only = true});
    whole("an idea with no words and no Gemini key", "zh_needs_key");
    Open({.bar = Bar::kB2, .shown = 2, .audio_only = true});
    whole("an idea with no words and no Wi-Fi", "zh_needs_wifi");
    Open(kV6);
    whole("Vibe check with no ideas", "zh_empty");
    Open(kV7);
    whole("Vibe check with no card", "zh_nocard");
    Open(kV1);
    whole("an idea", "zh_rest");
    Click(P().delete_button);
    whole("the Delete dialog", "zh_dialog");
    widgets::CloseDialog();
    Settle();

    // Twelve characters a line in `title`, so the first "。" would start a line: a break is added before it.
    Open(kV2);
    std::string long_idea;
    for (int i = 0; i < 20; ++i) {
        long_idea += "大家把想带的东西写进清单。";
    }
    router::PopToRoot();
    Settle();
    world::listing = {world::Recording(kSix[0].id, RecordingTag::kIdea, world::At(2026, kSix[0].month, kSix[0].day, kSix[0].hour, kSix[0].minute), kSix[0].ms, long_idea.c_str())};
    Relist();
    router::PushRoute("vibe-check");
    Settle();
    Check(widgets::TextViewPages(P().words) >= 2 && Words() != long_idea && std::string(widgets::TextViewWords(P().words)) == long_idea,
          "a long Chinese idea pages, and its label holds an added break (" + Words() + ")");
    whole("a long idea", "zh_long");
    Read(1);
    const int page = widgets::TextViewPage(P().words);
    folloup::vibe::Apply(folloup::Ideas(), folloup::Status());
    Settle();
    Check(page == 1 && widgets::TextViewPage(P().words) == page,
          "a redraw leaves a Chinese idea on the page being read (" + N(page) + ", " + N(widgets::TextViewPage(P().words)) + " of " + N(widgets::TextViewPages(P().words)) + ")");
    language::Show(language::Language::kEnglish);
    router::Rebuild();
    Settle();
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
    TestTranscribeRingBack();
    TestTranscribeOutcome();
    TestReasonAfterToast();
    TestWaitAgain();
    TestEmptyWhileBusy();
    TestBlockedEnding();
    TestGeminiChangeRedraws();
    TestNoTranscribe();
    TestOtherBusy();
    TestOtherBusyCauses();
    TestSameIdeaElsewhere();
    TestSaveStartsElsewhere();
    TestOtherEndKeepsPage();
    TestEmpty();
    TestExtremes();
    TestRoute();
    TestWordsFit();
    TestLiveDeck();
    SaveRest();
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
    world::Reset();
    world::Boot();  // the live model installs its boot steps before the shell seals the hooks, as on the device
    folloup::record::Install();  // for the save that starts a transcription while Vibe check is on top
    app_hooks::Seal();
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK) {
        std::printf("vibe test: home did not build\n");
        return 1;
    }
    static const router::Route kRoutes[] = {{"vibe-check", router::NoParam<folloup::vibe::Make>},
                                            {"settings", router::NoParam<folloup::settings::Make>}};
    router::AddRoutes({kRoutes, 2});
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
