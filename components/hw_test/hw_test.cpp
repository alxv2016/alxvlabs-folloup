// The hardware test: a list, the route `hw`, with a row for each part of the board, and a screen that exercises it —
// the glass on either controller, touch, the buttons and buzzer, the sensors, the battery and power, the card, the
// microphone. It is the bench build's reference for V1.0 and V2.0 boards (main/bench_features.def), never in a shipped
// image, so the product's design checks do not read it: its fixtures' sizes, its timers, the refresh benchmark's
// animation, the page walk and the pages that scroll by pixel are a bench tool's, drawn from DESIGN.md's components.
// The kit's widget page is a host fixture, tests/host/kit_page.cpp, not a screen here.

#include <algorithm>
#include <array>
#include <atomic>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <memory>

#include "app_hooks.h"
#include "board.h"
#include "clock_rules.h"
#include "design_tokens.h"
#include "devices.h"
#include "sounds.h"
#include "storage_service.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_psram.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace hw_test {
namespace {

namespace dt = design_tokens;
namespace clock_rules = hw_test::clock_rules;
using ui::Type;
constexpr const char *kTag = "hw_test";

// Each test screen is a route on the router's stack: the hardware test's rows push one, Display pushes its sub-screens over itself, and Back
// pops, focus back on the control that opened the screen (APP_ARCHITECTURE §7). Only the top screen runs a timer.
lv_timer_t *s_timer = nullptr;  // the top screen's self-update, if it has one
bool s_bench_running = false;   // a benchmark run is cycling the presets: leaving it puts the default back

// --- Navigation -----------------------------------------------------------------------------------------------

void StopTimer()
{
    if (s_timer != nullptr) {
        lv_timer_delete(s_timer);
        s_timer = nullptr;
    }
}

// Every test screen's OnExit — covered by another or popped: its timer stops, the buttons stop reporting to it, and a benchmark
// cut short leaves the default preset, not the last one it tried.
void LeaveScreen(void * = nullptr)
{
    StopTimer();
    lvgl_display::SetKeyObserver(nullptr);
    if (s_bench_running) {
        s_bench_running = false;
        lvgl_display::SetTuning(lvgl_display::DefaultTuning());
    }
}

// Back, and a sub-screen's Display: the screen under this one, focus on what opened this.
void OnBack(lv_event_t *)
{
    router::Pop();
}

// A button that opens a screen pushes its route, named in the button's user data.
void OnPushRoute(lv_event_t *e)
{
    router::PushRoute(static_cast<const char *>(lv_event_get_user_data(e)));
}

// Starts a test screen in the router's root: the glass, its status bar, the status line's band when the screen can get news
// (`news`, DESIGN → Layout → Regions), and a content column, returned.
lv_obj_t *BeginScreen(lv_obj_t *screen, const char *title, bool news = false)
{
    ui::StyleScreen(screen);
    ui::NewTitleBar(screen, title);
    if (news) {
        widgets::MakeStatusLine(screen);
    }
    lv_obj_t *column = lv_obj_create(screen);
    lv_obj_remove_style_all(column);
    lv_obj_set_width(column, lv_pct(100));
    lv_obj_set_flex_grow(column, 1);
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_hor(column, dt::kSpacingEdge, 0);
    lv_obj_set_style_pad_ver(column, dt::kSpacingMd, 0);
    lv_obj_set_style_pad_row(column, dt::kSpacingMd, 0);  // a ring reaches 8 px: stops sit 16 apart (DESIGN → Layout → Spacing)
    lv_obj_set_scrollable(column, false);
    return column;
}

// The footer: Back last in the focus order, after the screen's own controls, always at the bottom.
lv_obj_t *EndScreen(lv_obj_t *screen)
{
    lv_obj_t *footer = lv_obj_create(screen);
    lv_obj_remove_style_all(footer);
    lv_obj_set_size(footer, lv_pct(100), dt::kSpacingFooter);
    lv_obj_set_style_pad_hor(footer, dt::kSpacingEdge, 0);
    lv_obj_set_flex_flow(footer, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(footer, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scrollable(footer, false);
    lv_obj_t *back = widgets::MakeButton(footer, "Back", widgets::ButtonVariant::kOutline, 160);
    lv_obj_add_event_cb(back, OnBack, LV_EVENT_CLICKED, nullptr);
    return footer;
}

// A test screen as the router takes it: built by `create`, entered by `enter` when it starts something, left by LeaveScreen;
// `covered` when an overlay over it should stop what it does on its own.
std::unique_ptr<router::Screen> TestScreen(router::CreateFn create, router::LifecycleFn enter = nullptr,
                                           router::CoveredFn covered = nullptr)
{
    return router::MakeScreen(create, enter, LeaveScreen, covered);
}

// A self-updating screen's timer stops while an overlay covers it, and on uncover reads at once, then keeps its period
// (DESIGN → Motion → Waits).
void PauseWhileCovered(bool covered, void *)
{
    if (s_timer == nullptr) {
        return;
    }
    if (covered) {
        lv_timer_pause(s_timer);
    } else {
        lv_timer_resume(s_timer);
        lv_timer_ready(s_timer);
    }
}

lv_obj_t *Value(lv_obj_t *parent, const char *text)
{
    return ui::NewLabel(parent, Type::kBody, text);
}

lv_obj_t *ButtonRow(lv_obj_t *parent)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_column(row, dt::kSpacingMd, 0);  // neighbours' rings are 8 px each: 16 apart
    lv_obj_set_style_pad_row(row, dt::kSpacingMd, 0);
    lv_obj_set_scrollable(row, false);
    ui::LetRingOut(row);
    return row;
}

lv_obj_t *HalfButton(lv_obj_t *row, const char *label, bool action, lv_event_cb_t cb, void *data = nullptr)
{
    // 208 wide: a half button holds 10 characters
    const auto variant = action ? widgets::ButtonVariant::kAction : widgets::ButtonVariant::kOutline;
    lv_obj_t *button = widgets::MakeButton(row, label, variant, (dt::kSpacingContent - dt::kSpacingMd) / 2);
    if (cb != nullptr) {
        lv_obj_add_event_cb(button, cb, LV_EVENT_CLICKED, data);
    }
    return button;
}

// A page that holds more than the glass has room for scrolls by pixel under the title bar and above Back, as the type scale does: a
// stop comes into view with its ring whole (ui::ShowWhenFocused), and nothing runs under the footer.
void ScrollsByPixel(lv_obj_t *content)
{
    lv_obj_set_scrollable(content, true);
    lv_obj_set_scroll_dir(content, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_OFF);
    // touch-exception: on e-ink a throw or a bounce is a run of partial refreshes, an animation DESIGN.md forbids;
    // a drag moves the page and stops when it does (DESIGN → Exceptions).
    lv_obj_set_scroll_momentum(content, false);  // touch-exception: no throw on the glass
    lv_obj_set_scroll_elastic(content, false);   // touch-exception: no bounce on the glass
}

// --- The glass ------------------------------------------------------------------------------------------------

lv_obj_t *s_display_stats = nullptr;
bool s_stats_pending = false;

const char *ModeName(lvgl_display::Refresh mode)
{
    switch (mode) {
    case lvgl_display::Refresh::kPartial: return "partial";
    case lvgl_display::Refresh::kFull: return "full";
    case lvgl_display::Refresh::kGray: return "four-grey";
    default: return "none yet";
    }
}

uint32_t s_partial_presses = 0;  // Partial's presses: each changes the stats, so each press is a small update

void FillStats()
{
    const lvgl_display::Stats s = lvgl_display::GetStats();
    char temp[16] = "unread";
    if (s.temperature_c >= 0) {
        std::snprintf(temp, sizeof(temp), "%d °C", s.temperature_c);
    }
    lv_label_set_text_fmt(s_display_stats,
                          "Last: %s, %" PRIu32 " ms\nLatch %" PRIu32 " · send %" PRIu32 " · power %" PRIu32
                          "\nDrive %" PRIu32 " · skipped %" PRIu32 "\nPartials since full: %" PRIu32 " of %d\n"
                          "Waveform temperature: %s\nPartial pressed: %" PRIu32,
                          ModeName(s.last), s.last_ms, s.latch_ms, s.stream_ms, s.power_on_ms, s.drive_ms, s.skipped,
                          s.partials, dt::kRefreshPartialLimit, temp, s_partial_presses);
}

// After a refresh the person asked for, show its time: once, so the stats' own redraw does not ask for another.
void ShowStatsOnce(lv_timer_t *)
{
    if (s_stats_pending && s_display_stats != nullptr) {
        s_stats_pending = false;
        FillStats();
    }
}

void OnFull(lv_event_t *)
{
    s_stats_pending = true;
    lvgl_display::RequestFull();
    lv_obj_invalidate(lv_screen_active());
}

// A small change, as a real update is: the stats count Partial's presses. An unchanged frame is never sent.
void OnPartial(lv_event_t *)
{
    ++s_partial_presses;
    FillStats();
    s_stats_pending = true;
}

lv_obj_t *s_tuning_button = nullptr;

void SetTuningLabel()
{
    lv_label_set_text_fmt(lv_obj_get_child(s_tuning_button, 0), "Speed: %s",  // ux-exception: shows its value
                          lvgl_display::TuningName(lvgl_display::Tuning()));
}

// Cycles the partial-refresh presets of the controller fitted; a full refresh clears what the last one left.
void OnTuning(lv_event_t *)
{
    const int next = (lvgl_display::Tuning() + 1) % lvgl_display::TuningCount();
    if (lvgl_display::SetTuning(next) == ESP_OK) {
        SetTuningLabel();
        lvgl_display::RequestFull();
        s_stats_pending = true;
    }
}

void CreateDisplay(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Display");
    ScrollsByPixel(content);  // the readout is eight lines at 26 px: the controls scroll into view, above Back, not under it
    const lvgl_display::Stats s = lvgl_display::GetStats();
    // The heading and its note are a pair, a headline over body: `pair-md` apart between their font boxes, and the
    // block `group` from the readout under it (DESIGN → Layout → Spacing).
    lv_obj_t *heading = lv_obj_create(content);
    lv_obj_remove_style_all(heading);
    lv_obj_set_size(heading, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(heading, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(heading, dt::kSpacingPairMd, 0);
    lv_obj_set_style_margin_bottom(heading, dt::kSpacingGroup - dt::kSpacingItem, 0);  // `group`, with the page's gap
    lv_obj_set_scrollable(heading, false);
    ui::LetRingOut(heading);  // not clipped: a glyph's left bearing reaches 2 px past its label, as the column lets it
    ui::NewLabel(heading, Type::kHeadline, s.ssd2677 ? "SSD2677 · V2.0" : "SSD1677 · V1.0");
    ui::NewLabel(heading, Type::kBody,
                 s.ssd2677 ? "Matte glass. The ID read answered 0x07."
                           : "Glossy glass. The ID read got no answer.",
                 true);
    // Six lines of caption, eight on the glass once two wrap at 26 px; the note over them is two lines of body, which is why the screen has
    // no ghosting box (the Greys page shows the dither). The page scrolls to hold the controls under them.
    s_display_stats = ui::NewLabel(content, Type::kCaption, "");
    FillStats();

    lv_obj_t *row = ButtonRow(content);
    HalfButton(row, "Full", true, OnFull);  // a half button holds 10 characters of label (STICKY_DESIGN_TOKENS §4)
    HalfButton(row, "Partial", false, OnPartial);
    // Display's sub-screens push over it, and pop back to it with focus on the button that opened them.
    HalfButton(row, "Greys", false, OnPushRoute, const_cast<char *>("hw.display.grays"));
    HalfButton(row, "Type scale", false, OnPushRoute,  // ux-exception: "Type" alone reads as a verb
               const_cast<char *>("hw.display.type-scale"));

    if (lvgl_display::TuningCount() > 1) {
        // Full width, with its state in its words: a half button holds 10 characters and the presets are longer.
        s_tuning_button = widgets::MakeButton(content, "", widgets::ButtonVariant::kOutline, lv_pct(100));
        lv_obj_add_event_cb(s_tuning_button, OnTuning, LV_EVENT_CLICKED, nullptr);
        SetTuningLabel();
    }

    EndScreen(screen);
}

// On top again, after a sub-screen too: the stats read again, and their once-after-a-refresh update runs.
void EnterDisplay(void *)
{
    FillStats();
    s_timer = lv_timer_create(ShowStatsOnce, 1500, nullptr);
}

void CreateGrays(lv_obj_t *screen, lv_group_t *, void *)
{
    // Four bands, black to white, drawn in two bits a pixel. The frame after it is drawn full, one bit.
    lv_obj_t *content = BeginScreen(screen, "Four greys");
    static const char *const kNames[] = {"Level 0 · #000000", "Level 1 · #555555", "Level 2 · #AAAAAA",
                                         "Level 3 · #FFFFFF"};
    for (uint8_t level = 0; level < 4; ++level) {
        lv_obj_t *band = lv_obj_create(content);
        lv_obj_remove_style_all(band);
        lv_obj_set_size(band, lv_pct(100), 108);  // 4 px a band: the note's `group` gap under it fits above the footer
        lv_obj_set_style_bg_color(band, ui::Fill(level), 0);
        lv_obj_set_style_bg_opa(band, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(band, dt::kSpacingStrokeHairline, 0);
        lv_obj_set_style_border_color(band, ui::Level(dt::kColorOutline), 0);
        lv_obj_t *label = lv_label_create(band);
        lv_label_set_text(label, kNames[level]);
        lv_obj_set_style_text_font(label, ui::Font(Type::kLabel), 0);
        lv_obj_set_style_text_color(label, ui::Level(level < 2 ? dt::kColorWhite : dt::kColorBlack), 0);
        lv_obj_center(label);
    }
    // The note is about the bands over it: `item` under the last band, `group` over the button under it.
    lv_obj_t *note =
        ui::NewLabel(content, Type::kCaption, "Bands run black to white.", true);
    lv_obj_set_style_margin_bottom(note, dt::kSpacingGroup - dt::kSpacingItem, 0);
    lv_obj_t *row = ButtonRow(content);
    HalfButton(row, "Display", false, OnBack);
    EndScreen(screen);
}

void EnterGrays(void *)
{
    lvgl_display::RequestGray();
}

// A sample on the type scale page: a column that takes focus for UP and DOWN, ringed, and brought into view at once —
// LVGL's scroll on focus animates, which the glass would draw frame by frame (DESIGN → Exceptions).
void OnSpecimenFocused(lv_event_t *e)
{
    lv_obj_scroll_to_view(lv_event_get_target_obj(e), LV_ANIM_OFF);
}

lv_obj_t *NewSpecimen(lv_obj_t *parent)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_scrollable(box, false);
    lv_obj_set_size(box, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(box, dt::kSpacingSm, 0);
    lv_obj_set_style_pad_row(box, dt::kSpacingXs, 0);
    lv_obj_set_style_radius(box, dt::kRoundedLg, 0);  // no fill: its corners shape its ring
    lv_obj_add_event_cb(box, OnSpecimenFocused, LV_EVENT_FOCUSED, nullptr);
    ui::RingOutside(box);  // outside the box, so the ring never covers the sample
    lv_group_add_obj(lvgl_display::Group(), box);
    return box;
}

// The type scale: every primitive type token — Bitcount Single at one bit — with its values and the roles that use it
// (STICKY_DESIGN_TOKENS §3). The page scrolls; UP and DOWN step through the entries.
void CreateTypeScale(lv_obj_t *screen, lv_group_t *, void *)
{
    struct Primitive {
        const char *name;
        dt::TypeRole tokens;
    };
    static constexpr Primitive kScale[] = {
        {"scale-26-regular", dt::kTypographyScale26Regular},
        {"scale-26-semibold", dt::kTypographyScale26Semibold},
        {"scale-26-bold", dt::kTypographyScale26Bold},
        {"scale-30-regular", dt::kTypographyScale30Regular},
        {"scale-30-semibold", dt::kTypographyScale30Semibold},
        {"scale-30-bold", dt::kTypographyScale30Bold},
        {"scale-40-semibold", dt::kTypographyScale40Semibold},
        {"scale-40-bold", dt::kTypographyScale40Bold},
        {"scale-50-semibold", dt::kTypographyScale50Semibold},
        {"scale-50-bold", dt::kTypographyScale50Bold},
        {"scale-60-semibold", dt::kTypographyScale60Semibold},
        {"scale-60-bold", dt::kTypographyScale60Bold},
        {"scale-70-semibold", dt::kTypographyScale70Semibold},
        {"scale-70-bold", dt::kTypographyScale70Bold},
        {"scale-80-semibold", dt::kTypographyScale80Semibold},
        {"scale-80-bold", dt::kTypographyScale80Bold},
        {"scale-100-semibold", dt::kTypographyScale100Semibold},
        {"scale-100-bold", dt::kTypographyScale100Bold},
        {"scale-120-semibold", dt::kTypographyScale120Semibold},
        {"scale-120-bold", dt::kTypographyScale120Bold},
        {"scale-160-semibold", dt::kTypographyScale160Semibold},
        {"scale-160-bold", dt::kTypographyScale160Bold},
    };
    struct RoleName {
        const char *name;
        dt::TypeRole tokens;
    };
    static constexpr RoleName kRoles[] = {
        {"hero", dt::kTypographyHero},   {"display", dt::kTypographyDisplay}, {"headline", dt::kTypographyHeadline},
        {"body", dt::kTypographyBody},   {"label", dt::kTypographyLabel},     {"title", dt::kTypographyTitle},
        {"caption", dt::kTypographyCaption}, {"caption-strong", dt::kTypographyCaptionStrong},
        {"caption-regular", dt::kTypographyCaptionRegular},
    };
    lv_obj_t *content = BeginScreen(screen, "Type scale");
    lv_obj_set_scrollable(content, true);
    lv_obj_set_scroll_dir(content, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_OFF);
    // touch-exception: on e-ink a throw or a bounce is a run of partial refreshes, an animation DESIGN.md forbids;
    // a drag moves the page and stops when it does (DESIGN → Exceptions).
    lv_obj_set_scroll_momentum(content, false);  // touch-exception: no throw on the glass
    lv_obj_set_scroll_elastic(content, false);   // touch-exception: no bounce on the glass
    ui::NewLabel(content, Type::kCaption, "Bitcount Single, one bit a pixel. 100 px and up holds figures only.", true);
    int16_t last_size = 0;
    for (const Primitive &p : kScale) {
        const lv_font_t *font = ui::Bitcount(p.tokens.size_px, p.tokens.weight);
        if (font == nullptr) {
            continue;
        }
        if (last_size != 0 && p.tokens.size_px != last_size) {
            ui::NewDivider(content);
        }
        last_size = p.tokens.size_px;
        lv_obj_t *entry = NewSpecimen(content);
        lv_obj_t *sample = lv_label_create(entry);
        lv_label_set_text(sample, p.tokens.size_px >= 100 ? "9:41" : "Follow up with Sam");
        lv_obj_set_style_text_font(sample, font, 0);
        lv_obj_set_style_text_line_space(sample, std::max<int32_t>(0, p.tokens.line_px - lv_font_get_line_height(font)), 0);
        lv_obj_set_width(sample, lv_pct(100));
        char roles[48] = "";
        for (const RoleName &r : kRoles) {
            if (r.tokens.size_px == p.tokens.size_px && r.tokens.weight == p.tokens.weight) {
                std::snprintf(roles + std::strlen(roles), sizeof roles - std::strlen(roles), "%s%s",
                              roles[0] != '\0' ? ", " : " · ", r.name);
            }
        }
        char tokens[96];
        std::snprintf(tokens, sizeof tokens, "%s · %d / %d · %d%s", p.name, p.tokens.size_px, p.tokens.line_px,
                      p.tokens.weight, roles);
        ui::NewLabel(entry, Type::kCaption, tokens, true);
    }
    lv_obj_t *row = ButtonRow(content);
    HalfButton(row, "Display", false, OnBack);
    EndScreen(screen);
}

// --- Refresh benchmark: an animation ---------------------------------------------------------------------------

// A bar grows and shrinks across its track as fast as the glass can draw it, one step a frame, for each speed setting
// in turn. The frame period is measured wall to wall — render, pack, send and drive — so it is the animation's real
// rate. Each setting starts from a full refresh; the full refresh after every 20 partials is left out of the times.
constexpr int kAnimFrames = 30;        // partial frames timed per setting
constexpr int kAnimStepPx = 36;        // the bar's step: twelve to cross the track
constexpr int kAnimTrackPx = dt::kSpacingContent - 2 * dt::kSpacingStrokeDefault;  // the bar's travel, inside the track's outline

struct Anim {
    int preset = 0;
    int frames = 0;                    // timed partials so far for this setting
    bool clearing = true;              // the setting's first, full frame is on its way
    int bar = 0;
    int dir = 1;
    uint32_t seen = 0;                 // refreshes counted when the last frame was asked for
    int64_t asked_us = 0;              // when it was asked for
    uint32_t period_ms[kAnimFrames] = {};
    char results[512] = {};
};
Anim s_anim;
lv_obj_t *s_anim_live = nullptr;
lv_obj_t *s_anim_results = nullptr;
lv_obj_t *s_anim_bar = nullptr;
lv_obj_t *s_anim_run = nullptr;

uint32_t RefreshCount()
{
    const lvgl_display::Stats st = lvgl_display::GetStats();
    return st.full_count + st.partial_count + st.gray_count + st.errors + st.skipped;
}

uint32_t Median(uint32_t *v, int n)
{
    if (n <= 0) {
        return 0;
    }
    std::sort(v, v + n);
    return v[n / 2];
}

// The next frame: the bar one step on, bouncing at the track's ends.
void AnimStep()
{
    s_anim.bar += s_anim.dir * kAnimStepPx;
    if (s_anim.bar >= kAnimTrackPx) {
        s_anim.bar = kAnimTrackPx;
        s_anim.dir = -1;
    } else if (s_anim.bar <= 0) {
        s_anim.bar = 0;
        s_anim.dir = 1;
    }
    lv_obj_set_width(s_anim_bar, std::max(s_anim.bar, 1));
    s_anim.seen = RefreshCount();
    s_anim.asked_us = esp_timer_get_time();
}

void AnimStartPreset()
{
    lvgl_display::SetTuning(s_anim.preset);
    s_anim.frames = 0;
    s_anim.clearing = true;
    lv_label_set_text_fmt(s_anim_live, "%s · starting", lvgl_display::TuningName(s_anim.preset));
    lvgl_display::RequestFull();
    AnimStep();
}

void AnimFinishPreset()
{
    const uint32_t period = Median(s_anim.period_ms, s_anim.frames);
    const uint32_t centi_fps = period > 0 ? 100000 / period : 0;
    ESP_LOGI(kTag, "animation %-14s %4" PRIu32 " ms a frame · %" PRIu32 ".%02" PRIu32 " fps",
             lvgl_display::TuningName(s_anim.preset), period, centi_fps / 100, centi_fps % 100);
    const size_t used = std::strlen(s_anim.results);
    std::snprintf(s_anim.results + used, sizeof(s_anim.results) - used,
                  "%s: %" PRIu32 " ms · %" PRIu32 ".%" PRIu32 " fps\n", lvgl_display::TuningName(s_anim.preset), period,
                  centi_fps / 100, (centi_fps % 100) / 10);
}

bool s_anim_continuous = false;  // `anim` on the console: the bar runs on the current preset until `stop`

void AnimTick(lv_timer_t *)
{
    if (RefreshCount() == s_anim.seen) {
        return;  // the frame asked for is not on the glass yet
    }
    const lvgl_display::Stats st = lvgl_display::GetStats();
    const uint32_t period = static_cast<uint32_t>((esp_timer_get_time() - s_anim.asked_us) / 1000);
    if (s_anim.clearing) {
        s_anim.clearing = false;
    } else if (st.last == lvgl_display::Refresh::kPartial) {
        s_anim.period_ms[s_anim.frames++] = period;
        const uint32_t centi_fps = period > 0 ? 100000 / period : 0;
        lv_label_set_text_fmt(s_anim_live, "%s · %" PRIu32 " ms · %" PRIu32 ".%" PRIu32 " fps · frame %d of %d",
                              lvgl_display::TuningName(s_anim.preset), period, centi_fps / 100, (centi_fps % 100) / 10,
                              s_anim.frames, kAnimFrames);
    }
    if (s_anim_continuous) {
        if (s_anim.frames >= kAnimFrames) {
            s_anim.frames = 0;  // the bar runs on; the live line keeps counting a window of frames
        }
        AnimStep();
        return;
    }
    if (s_anim.frames >= kAnimFrames) {
        AnimFinishPreset();
        if (++s_anim.preset < lvgl_display::TuningCount()) {
            AnimStartPreset();
            return;
        }
        StopTimer();
        s_bench_running = false;
        lvgl_display::SetTuning(lvgl_display::DefaultTuning());
        lv_label_set_text(s_anim_live, "Done. Median frame, each setting:");
        lv_label_set_text(s_anim_results, s_anim.results);
        lv_obj_set_hidden(s_anim_run, false);
        lvgl_display::RequestFull();
        return;
    }
    AnimStep();
}

void OnAnimRun(lv_event_t *)
{
    s_anim_continuous = false;
    s_anim = Anim{};
    lv_obj_set_hidden(s_anim_run, true);
    lv_label_set_text(s_anim_results, "");
    StopTimer();
    s_bench_running = true;
    AnimStartPreset();
    s_timer = lv_timer_create(AnimTick, 5, nullptr);
}

void CreateBenchmark(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Refresh benchmark");
    ui::NewLabel(content, Type::kCaption,
                        "A bar grows and shrinks as fast as the glass can draw it, 30 frames for each speed setting.",
                        true);
    s_anim_live = Value(content, "Not run yet");

    // The track: an outline the width of the content; the bar inside it, black, from its left edge.
    lv_obj_t *track = lv_obj_create(content);
    lv_obj_remove_style_all(track);
    lv_obj_set_size(track, dt::kSpacingContent, 96 + 2 * dt::kSpacingStrokeDefault);
    lv_obj_set_style_border_width(track, dt::kSpacingStrokeDefault, 0);
    lv_obj_set_style_border_color(track, ui::Level(dt::kColorOutline), 0);
    lv_obj_set_scrollable(track, false);
    s_anim_bar = lv_obj_create(track);
    lv_obj_remove_style_all(s_anim_bar);
    lv_obj_set_pos(s_anim_bar, 0, 0);
    lv_obj_set_size(s_anim_bar, 1, 96);
    lv_obj_set_style_bg_color(s_anim_bar, ui::Level(dt::kColorSurfaceAction), 0);
    lv_obj_set_style_bg_opa(s_anim_bar, LV_OPA_COVER, 0);

    s_anim_results = Value(content, "");
    lv_obj_t *row = ButtonRow(content);
    s_anim_run = HalfButton(row, "Run", true, OnAnimRun);
    EndScreen(screen);
}

// --- Touch ----------------------------------------------------------------------------------------------------

lv_obj_t *s_touch_label = nullptr;
lv_obj_t *s_touch_dot = nullptr;

void OnTouch(lv_event_t *)
{
    const lvgl_display::TouchPoint t = lvgl_display::LastTouch();
    lv_obj_set_pos(s_touch_dot, t.x - dt::kSpacingLg / 2, t.y - dt::kSpacingLg / 2);
    lv_obj_set_hidden(s_touch_dot, false);
    lv_label_set_text_fmt(s_touch_label, "Raw %d, %d, on screen %d, %d", t.raw_x, t.raw_y, t.x, t.y);
}

void CreateTouch(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Touch");
    if (!lvgl_display::TouchReady()) {
        Value(content, "The touch panel did not answer.");
        EndScreen(screen);
        return;
    }
    s_touch_label = Value(content, "No tap yet");

    // A layer over the whole screen takes the taps; the corner marks show where the edges should register.
    lv_obj_t *pad = lv_obj_create(screen);
    lv_obj_remove_style_all(pad);
    lv_obj_set_floating(pad, true);
    lv_obj_set_size(pad, lv_pct(100), lv_display_get_vertical_resolution(nullptr) - dt::kSpacingFooter);
    lv_obj_set_pos(pad, 0, 0);
    lv_obj_set_clickable(pad, true);
    lv_obj_add_event_cb(pad, OnTouch, LV_EVENT_PRESSED, nullptr);  // touch-exception: the test shows touch-down itself
    constexpr int32_t kMarkRight = dt::kSpacingEdge + dt::kSpacingContent - dt::kSpacing2xl;  // flush with the right margin
    const int32_t marks[][2] = {{dt::kSpacingEdge, 260}, {kMarkRight, 260}, {dt::kSpacingEdge, 640}, {kMarkRight, 640}};
    for (const auto &m : marks) {
        lv_obj_t *mark = lv_obj_create(pad);
        lv_obj_remove_style_all(mark);
        lv_obj_set_size(mark, dt::kSpacing2xl, dt::kSpacing2xl);
        lv_obj_set_pos(mark, m[0], m[1]);
        lv_obj_set_style_border_width(mark, dt::kSpacingStrokeDefault, 0);
        lv_obj_set_style_border_color(mark, ui::Level(dt::kColorOutline), 0);
        lv_obj_set_style_radius(mark, dt::kRoundedFull, 0);
        lv_obj_set_clickable(mark, false);
    }
    s_touch_dot = lv_obj_create(pad);
    lv_obj_remove_style_all(s_touch_dot);
    lv_obj_set_size(s_touch_dot, dt::kSpacingLg, dt::kSpacingLg);
    lv_obj_set_style_radius(s_touch_dot, dt::kRoundedFull, 0);
    lv_obj_set_style_bg_color(s_touch_dot, ui::Level(dt::kColorSurfaceAction), 0);
    lv_obj_set_style_bg_opa(s_touch_dot, LV_OPA_COVER, 0);
    lv_obj_set_hidden(s_touch_dot, true);
    lv_obj_set_clickable(s_touch_dot, false);
    EndScreen(screen);
}

// --- Buttons and buzzer ---------------------------------------------------------------------------------------

lv_obj_t *s_keys_label = nullptr;
uint32_t s_keys_seen = 0;

void OnKey(uint32_t key)
{
    const char *name = key == LV_KEY_PREV ? "UP" : key == LV_KEY_NEXT ? "DOWN" : key == LV_KEY_ENTER ? "OK" : "other";
    ++s_keys_seen;
    lv_label_set_text_fmt(s_keys_label, "Last: %s · %" PRIu32 " presses", name, s_keys_seen);
}

void OnTick(lv_event_t *)
{
    devices::Tick();
}

void OnTone(lv_event_t *)
{
    devices::Tone(1000);
}

// The sound words: each a row, the word and its sound's name as the row's words; OK or a tap plays it, cutting the one
// playing (DESIGN → Accessibility). Four rows a page, the rest a swipe or a step away (DESIGN → Layout → Paging).
constexpr int32_t kSoundRowsPerPage = 4;

void OnSoundRow(lv_event_t *e)
{
    devices::Play(static_cast<const devices::sound::NamedSound *>(lv_event_get_user_data(e))->sound);
}

void CreateButtons(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Buttons and buzzer");
    ui::NewLabel(content, Type::kBody, "Every press ticks.");
    s_keys_label = Value(content, "Last: none");
    s_keys_seen = 0;
    lv_obj_t *row = ButtonRow(content);
    HalfButton(row, "Tick", true, OnTick);
    HalfButton(row, "Tone", false, OnTone);
    if (!devices::Found().buzzer) {
        Value(content, "The buzzer did not start.");
    }
    const widgets::ListView sounds = widgets::MakeListView(content, kSoundRowsPerPage, dt::kSpacingTarget);
    for (const devices::sound::NamedSound &named : devices::sound::kSounds) {
        const widgets::ValueRow r = widgets::MakeValueRow(sounds.root, named.name, named.what);
        lv_obj_add_event_cb(r.root, OnSoundRow, LV_EVENT_CLICKED, const_cast<devices::sound::NamedSound *>(&named));
    }
    widgets::UpdateListView(sounds);
    EndScreen(screen);
}

void EnterButtons(void *)
{
    lvgl_display::SetKeyObserver(OnKey);
}

// --- Sensors --------------------------------------------------------------------------------------------------

lv_obj_t *s_sensors_label = nullptr;

void FillSensors(lv_timer_t * = nullptr)
{
    char ambient[64] = "SHT40: absent";
    devices::Ambient a;
    if (devices::ReadAmbient(&a) == ESP_OK) {
        std::snprintf(ambient, sizeof(ambient), "%.1f °C · %.0f%% RH", a.temperature_c, a.humidity_pct);
    }
    char motion[128] = "IMU: absent";
    devices::Motion m;
    if (devices::ReadMotion(&m) == ESP_OK) {
        std::snprintf(motion, sizeof(motion), "Accel g %.2f %.2f %.2f\nGyro dps %.1f %.1f %.1f", m.accel_g[0],
                      m.accel_g[1], m.accel_g[2], m.gyro_dps[0], m.gyro_dps[1], m.gyro_dps[2]);
    }
    char clock[48] = "RTC: absent";
    std::tm t{};
    if (devices::ReadClock(&t) == ESP_OK) {
        std::strftime(clock, sizeof(clock), "RTC %Y-%m-%d %H:%M:%S", &t);
    }
    lv_label_set_text_fmt(s_sensors_label, "%s\n%s\n%s", ambient, motion, clock);
}

void OnReadSensors(lv_event_t *)
{
    FillSensors();
}

void CreateSensors(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Sensors");
    s_sensors_label = Value(content, "");
    FillSensors();
    ui::NewLabel(content, Type::kCaption, "Reads again every 5 seconds.", true);
    lv_obj_t *row = ButtonRow(content);
    HalfButton(row, "Read", true, OnReadSensors);
    EndScreen(screen);
}

void EnterSensors(void *)
{
    s_timer = lv_timer_create(FillSensors, dt::kSelfUpdateMinMs, nullptr);
}

// --- Clock ------------------------------------------------------------------------------------------------------

// "Now 08:12", read once as the screen opens and again after a set (no ticking, so no repaint runs under an open
// roller), the Hour and Minute rollers — 24-hour until a 12 or 24 hour setting exists — and Set, which writes them to
// the RTC with seconds at 0 and the date as read, then says so on the status line. A roller kept changes only the
// screen's draft, never the RTC.
struct ClockScreen {
    lv_obj_t *now = nullptr;
    widgets::Roller hour{};
    widgets::Roller minute{};
    std::tm date{};       // the date the RTC held when last read, kept for a set that finds the clock unreadable
    bool dated = false;  // false while the RTC has read nothing (never set, or absent): a set starts from 2026-01-01
};
ClockScreen s_clock;

bool ReadRtc(std::tm *out)
{
    return devices::ReadClock(out) == ESP_OK;
}

// "Now 08:12" for the RTC's reading, or "Now not set" when it reads nothing.
void ShowClockNow(const std::tm *reading)
{
    char words[24] = "Now not set";
    if (reading != nullptr) {
        clock_rules::NowWords(words, sizeof words, *reading);
    }
    lv_label_set_text(s_clock.now, words);
}

// Set: the chosen hour and minute, seconds 0, with the date the RTC holds as it is written (read again here, so a set
// after midnight keeps today's). The rollers are never touched: a failed set leaves what the person chose for another
// try.
void OnSetClock(lv_event_t *)
{
    const clock_rules::SetOutcome out = clock_rules::Set(
        ReadRtc, [](const std::tm &when) { return devices::SetClock(when) == ESP_OK; }, s_clock.dated ? &s_clock.date : nullptr,
        widgets::RollerValue(s_clock.hour), widgets::RollerValue(s_clock.minute));
    if (!out.ok) {
        router::Say(router::StatusKind::kError, "Could not set the clock");
        return;
    }
    s_clock.date = out.date;
    s_clock.dated = out.dated;
    ShowClockNow(&out.shown);
    char words[40];
    clock_rules::SetWords(words, sizeof words, out.shown);
    router::Say(router::StatusKind::kSuccess, words);
}

// A row of rollers `spacing.sm` apart that divide it between them, and lets the rings out. A focused ring touches the next's and an
// open one overlaps it by 2 px (DESIGN → Exceptions → The rollers side by side).
lv_obj_t *RollerRow(lv_obj_t *parent)
{
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, dt::kSpacingSm, 0);
    lv_obj_set_scrollable(row, false);
    ui::LetRingOut(row);
    return row;
}

void CreateClock(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Clock", true);
    s_clock = ClockScreen{};
    s_clock.now = ui::NewLabel(content, Type::kLabel, "");
    std::tm t{};
    const bool read = ReadRtc(&t);  // once, as the screen opens
    if (read) {
        s_clock.date = t;
        s_clock.dated = true;
    }
    ShowClockNow(read ? &t : nullptr);
    lv_obj_t *rollers = RollerRow(content);
    lv_obj_set_style_margin_top(rollers, dt::kSpacingMd, 0);
    s_clock.hour = widgets::MakeNumberRoller(rollers, "Hour", 0, 23, 1, 2, true, read ? t.tm_hour : 0);
    s_clock.minute = widgets::MakeNumberRoller(rollers, "Minute", 0, 59, 1, 2, true, read ? t.tm_min : 0);
    lv_obj_t *buttons = ButtonRow(content);
    lv_obj_set_style_margin_top(buttons, dt::kSpacingLg, 0);
    HalfButton(buttons, "Set", true, OnSetClock);
    EndScreen(screen);
}

// --- Welcome ----------------------------------------------------------------------------------------------------

// The carousel as onboarding would use it: four cards, one at a time; a swipe or Back and Next turn them, Skip and Done leave. The words are illustrative; real onboarding copy is the ux-designer's.
constexpr widgets::CarouselCard kWelcomeCards[] = {
    {"Say it, and it is kept", "Hold the AI button and speak. FolloUp writes down what you said."},
    {"What matters stays in view", "The follow-ups you pin stay on the glass, even while FolloUp sleeps."},
    {"Everything is on the card",
     "Your notes are kept on the MicroSD card, so they are yours to take. Lift the card out to copy them to a computer."},
    {"Ready when you are", "Press Done, then hold the AI button and say your first follow-up."},
};

void LeaveWelcome(void *)
{
    router::Pop();
}

void CreateWelcome(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Welcome");
    widgets::MakeCarousel(screen, content, kWelcomeCards, 4, LeaveWelcome, nullptr);
}

// --- Battery and power ----------------------------------------------------------------------------------------

lv_obj_t *s_power_label = nullptr;
lv_obj_t *s_charge_button = nullptr;

void FillPower(lv_timer_t * = nullptr)
{
    char gauge[160] = "Gauge: absent";
    devices::Battery b;
    if (devices::ReadBattery(&b) == ESP_OK) {
        std::snprintf(gauge, sizeof(gauge), "%d%% · %d mV · %d mA\n%d of %d mAh · health %d%%\n%.1f °C · %d cycles",
                      b.percent, b.voltage_mv, b.current_ma, b.remaining_mah, b.full_mah, b.health_pct,
                      b.temperature_c, b.cycles);
    }
    const int vin = board::PowerInputMillivolts();
    lv_label_set_text_fmt(s_power_label, "%s\nUSB %s (%d mV at the pin)\nCharger %s, STAT %s", gauge,
                          board::UsbPresent() ? "in" : "out", vin, board::ChargingEnabled() ? "on" : "off",
                          board::ChargeStatusLow() ? "low, charging" : "high");
}

void OnCharge(lv_event_t *)
{
    board::SetChargingEnabled(!board::ChargingEnabled());
    lv_label_set_text(lv_obj_get_child(s_charge_button, 0),
                      board::ChargingEnabled() ? "Charge off" : "Charge on");
    FillPower();
}

// How the board leaves: deep sleep, power off, or power off with the RTC set to turn it on again.
enum class LeaveBy : uintptr_t { kSleep, kPowerOff, kPowerOffTimed };
constexpr uint8_t kRtcWakeS = 60;  // DESIGN → Exceptions: a hardware-test timer; the Off, 60 s button and the
                                   // Battery page's caption spell it out too, so change all three together

// The screen the board leaves on, in place of every screen above home: its title and how it comes back.
void CreateLeave(lv_obj_t *screen, lv_group_t *, void *user)
{
    const auto how = static_cast<LeaveBy>(reinterpret_cast<uintptr_t>(user));
    const bool power_off = how != LeaveBy::kSleep;
    ui::StyleScreen(screen);
    lv_obj_set_flex_align(screen, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(screen, dt::kSpacingEdge, 0);
    lv_obj_set_style_pad_row(screen, dt::kSpacingPairLg, 0);  // the display over the timed turn-on's fact
    lv_obj_t *title = ui::NewLabel(screen, Type::kDisplay, power_off ? "Off" : "Asleep");
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    // Only the timed turn-on has a fact to state; how a key turns the board on is no screen's to say (DESIGN → Accessibility).
    if (how == LeaveBy::kPowerOffTimed) {
        char timed[32];
        std::snprintf(timed, sizeof timed, "Turns on in %u s.", unsigned{kRtcWakeS});
        lv_obj_t *fact = ui::NewLabel(screen, Type::kBody, timed);
        lv_obj_set_style_text_align(fact, LV_TEXT_ALIGN_CENTER, 0);
    }
}

// The frame left on the glass when the board leaves: drawn in full, then the panel sleeps (DESIGN → Motion).
constexpr uint32_t kSilenceSettleMs = 10;  // many of the buzzer task's 1 ms steps, so its duty 0 is out before sleep

void Leave(LeaveBy how)
{
    // A sound still playing would leave the buzzer's pad high under the hold deep sleep puts on it, the coil drawing all
    // night (STICKY_HARDWARE_SPECS §5.3); this one is cut here and the last press's tick once more below.
    devices::Silence();
    const bool power_off = how != LeaveBy::kSleep;
    // An RTC interrupt left low would power the board straight back on (STICKY_HARDWARE_SPECS §5.3); set it first, so
    // the glass promises only what is set. On USB the board restarts, and the start clears the countdown.
    if (how == LeaveBy::kPowerOffTimed && (board::UsbPresent() || devices::SetRtcWake(kRtcWakeS) != ESP_OK)) {
        how = LeaveBy::kPowerOff;
    }
    if (how != LeaveBy::kPowerOffTimed && devices::ClearRtcWake() != ESP_OK) {
        ESP_LOGE(kTag, "RTC interrupts not cleared: the board may turn on again");
    }
    // The Battery screen's OnExit stops its timer; the screens above home are let go, the board never comes back to them.
    if (router::GoTo(router::MakeScreen(CreateLeave, nullptr, nullptr, nullptr,
                                        reinterpret_cast<void *>(static_cast<uintptr_t>(how)))) != ESP_OK) {
        ESP_LOGE(kTag, "no memory for the leaving screen: the glass keeps the last one");
    }
    lvgl_display::RequestFull();
    lvgl_display::Redraw();
    const bool panel_asleep = lvgl_display::SleepPanel() == ESP_OK;
    if (!panel_asleep) {
        ESP_LOGE(kTag, "the panel did not sleep: its power stays on");
    }
    devices::Silence();  // a press during the full refresh ticked; the buzzer task wakes within a step to stop it
    vTaskDelay(pdMS_TO_TICKS(kSilenceSettleMs));
    if (power_off) {
        board::PowerOff();  // returns only on battery when the rail did not fall
        ESP_LOGW(kTag, "the rail did not fall: deep sleep instead");
        // Only the buttons wake deep sleep, so a countdown left running would mislead the next start. A timed frame
        // already on the glass keeps its "Turns on in 60 s" here: the panel is asleep, and this path needs a fault.
        if (devices::ClearRtcWake() != ESP_OK) {
            ESP_LOGE(kTag, "RTC interrupts not cleared before deep sleep");
        }
    }
    board::EnterDeepSleep(!panel_asleep);
    ESP_LOGW(kTag, "still running after deep sleep");
}

void LeaveSoon(lv_timer_t *timer)
{
    const auto how = static_cast<LeaveBy>(reinterpret_cast<uintptr_t>(lv_timer_get_user_data(timer)));
    lv_timer_delete(timer);
    Leave(how);
}

void OnSleep(lv_event_t *)
{
    // From a timer, not this click: the press has to finish before the board waits for the buttons to be released.
    lv_timer_create(LeaveSoon, 50, reinterpret_cast<void *>(LeaveBy::kSleep));
}

void OnPowerOff(lv_event_t *)
{
    lv_timer_create(LeaveSoon, 50, reinterpret_cast<void *>(LeaveBy::kPowerOff));
}

void OnPowerOffTimed(lv_event_t *)
{
    lv_timer_create(LeaveSoon, 50, reinterpret_cast<void *>(LeaveBy::kPowerOffTimed));
}

void CreatePower(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Battery and power");
    ScrollsByPixel(content);  // the readout and the note are more than the glass holds at 26 px: the note is a stop, so UP and DOWN bring it up
    s_power_label = Value(content, "");
    FillPower();
    lv_obj_t *row = ButtonRow(content);
    const char *charge = board::ChargingEnabled() ? "Charge off" : "Charge on";
    s_charge_button = HalfButton(row, charge, false, OnCharge);  // ux-exception: a state
    HalfButton(row, "Sleep", false, OnSleep);
    HalfButton(row, "Power off", true, OnPowerOff);  // ux-exception: "Off" is unclear
    HalfButton(row, "Off, 60 s", false, OnPowerOffTimed);  // ux-exception: a number with its unit
    lv_obj_t *note = NewSpecimen(content);
    ui::NewLabel(note, Type::kCaption,
                 "On USB, power off restarts the board. On battery it turns off. On battery, "
                 "Off, 60 s turns it on again by itself.",
                 true);
    EndScreen(screen);
}

void EnterPower(void *)
{
    s_timer = lv_timer_create(FillPower, dt::kSelfUpdateMinMs, nullptr);
}

// --- Storage --------------------------------------------------------------------------------------------------

lv_obj_t *s_card_label = nullptr;

// Counts the root's entries, up to 99, as devices::ProbeCard does; from zero on each call, since a failed read is tried
// once more after a remount.
esp_err_t CountRootEntries(const char *mount_point, void *context)
{
    int *entries = static_cast<int *>(context);
    *entries = 0;
    DIR *dir = opendir(mount_point);
    if (dir == nullptr) {
        return ESP_FAIL;
    }
    while (*entries < 99 && readdir(dir) != nullptr) {
        ++*entries;
    }
    closedir(dir);
    return ESP_OK;
}

// The card has one owner: once storage_service is up, every read goes through it, which mounts under its own lock
// if it must; devices::ProbeCard, which mounts and unmounts /sdcard itself, runs only in a build with no service
// (FOLLOUP_UI_PORT §19). The service gives no CID name, so the readout names the card by the label's own word, and its
// capacity is the FAT volume's, a little under the card's own.
esp_err_t ReadCard(devices::Card *card)
{
    if (!storage_service::GetSnapshot().initialized) {
        return devices::ProbeCard(card);
    }
    *card = devices::Card{};
    card->inserted = storage_service::IsCardInserted();
    if (!card->inserted) {
        return ESP_ERR_NOT_FOUND;
    }
    const esp_err_t err = storage_service::RunWithMountedFilesystem(CountRootEntries, &card->entries);
    if (err != ESP_OK) {
        return err;
    }
    storage_service::StorageStats stats;
    if (!storage_service::GetStorageStats(&stats)) {
        return ESP_FAIL;
    }
    card->mounted = true;
    card->capacity_mib = stats.total_bytes / (1024 * 1024);
    std::strncpy(card->name, "MicroSD", sizeof(card->name) - 1);
    return ESP_OK;
}

void OnProbeCard(lv_event_t *)
{
    lv_label_set_text(s_card_label, "Reading the card…");
    lv_refr_now(nullptr);  // on the glass before the mount blocks
    devices::Card card;
    const esp_err_t err = ReadCard(&card);
    // The label keeps the facts, in place; the outcome is news, said in the status line under the title, which sounds
    // success or error as its words are drawn (DESIGN → Accessibility → Every outcome in words). The words start on the outcome.
    if (!card.inserted) {
        lv_label_set_text(s_card_label, "MicroSD: no card");
        router::Say(router::StatusKind::kError, "No card. Insert one to read it.");
    } else if (err != ESP_OK) {
        lv_label_set_text_fmt(s_card_label, "MicroSD: did not mount (%s)", esp_err_to_name(err));
        router::Say(router::StatusKind::kError, "The card did not mount. Check it is FAT32, then try again.");
    } else {
        lv_label_set_text_fmt(s_card_label, "%s · %llu MiB\n%d entries in the root%s", card.name,
                              static_cast<unsigned long long>(card.capacity_mib), card.entries,
                              card.entries >= 99 ? " or more" : "");
        router::Say(router::StatusKind::kSuccess, "Card read.");
    }
}

void CreateStorage(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Storage", true);
    uint32_t flash = 0;
    esp_flash_get_size(nullptr, &flash);
    lv_obj_t *mem = Value(content, "");
    lv_label_set_text_fmt(mem, "Flash %" PRIu32 " MB · PSRAM %u MB\nPSRAM free %u KB",  // ux-exception: units
                          flash / (1024 * 1024),
                          static_cast<unsigned>(esp_psram_get_size() / (1024 * 1024)),
                          static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
    ui::NewDivider(content);
    s_card_label = Value(content, "MicroSD: not read yet");
    // The readout is Read's, under it: `group` under the rule, `item` over the button.
    lv_obj_set_style_margin_top(s_card_label, dt::kSpacingGroup - dt::kSpacingItem, 0);
    lv_obj_t *row = ButtonRow(content);
    HalfButton(row, "Read", true, OnProbeCard);
    ui::NewLabel(content, Type::kCaption, "Mounts, reads and unmounts. It never formats the card.", true);
    EndScreen(screen);
}

// --- Microphone -----------------------------------------------------------------------------------------------

lv_obj_t *s_mic_label = nullptr;
lv_obj_t *s_mic_bar = nullptr;

// Listen records one second, between sound.recording-start and sound.recording-stop (DESIGN → Motion → Sound). The start
// sound plays at the press, cutting its tick, while "Listening…" is drawn; the microphone settles for at least as long as the
// sound has left, dropping what it hears meanwhile, so the recording never holds the buzzer. A recording that fails ends on
// the error sound instead of the stop.
void OnListen(lv_event_t *)
{
    const int64_t started_us = esp_timer_get_time();
    devices::Play(devices::sound::Word::kRecordingStart);
    lv_label_set_text(s_mic_label, "Listening…");
    lv_refr_now(nullptr);  // on the glass before the second of recording blocks
    const uint32_t played_ms = static_cast<uint32_t>((esp_timer_get_time() - started_us) / 1000);
    const uint32_t start_ms = devices::sound::LengthMs(devices::sound::SoundOf(devices::sound::Word::kRecordingStart));
    float rms = 0;
    int peak = 0;
    esp_err_t err = devices::StartListening(start_ms > played_ms ? start_ms - played_ms : 0);
    if (err == ESP_OK) {
        err = devices::ReadLevel(1000, &rms, &peak);
        devices::StopListening();
    }
    if (err != ESP_OK) {
        devices::Play(devices::sound::Word::kError);
        lv_label_set_text_fmt(s_mic_label, "The microphone did not read (%s).",
                              esp_err_to_name(err));
        lv_obj_set_width(s_mic_bar, dt::kSpacingStrokeDefault);  // no level shown that this press did not hear
        return;
    }
    devices::Play(devices::sound::Word::kRecordingStop);
    lv_label_set_text_fmt(s_mic_label, "Level %.0f RMS · peak %d", rms, peak);
    const int32_t width = std::min<int32_t>(dt::kSpacingContent, static_cast<int32_t>(rms * dt::kSpacingContent / 4000));
    lv_obj_set_width(s_mic_bar, std::max<int32_t>(dt::kSpacingStrokeDefault, width));
}

void CreateMicrophone(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Microphone");
    s_mic_label = Value(content, "Not heard yet");
    s_mic_bar = lv_obj_create(content);
    lv_obj_remove_style_all(s_mic_bar);
    lv_obj_set_size(s_mic_bar, dt::kSpacingStrokeDefault, 32);
    lv_obj_set_style_bg_color(s_mic_bar, ui::Level(dt::kColorSurfaceAction), 0);
    lv_obj_set_style_bg_opa(s_mic_bar, LV_OPA_COVER, 0);
    lv_obj_t *row = ButtonRow(content);
    HalfButton(row, "Listen", true, OnListen);
    EndScreen(screen);
}

// --- Reminders ------------------------------------------------------------------------------------------------

// A screen with one task: a choice that applies at once. The rows are one group (they share a parent), so choosing one clears the
// others and says so with one change; the screen stays, the status line says what is set, and there is no Save: choosing another
// is the undo (DESIGN → Components → The kit, Radio row). Nothing is stored — this is a bench screen — so the choice lasts until
// the next boot. The status words are placeholders for the ux-designer.
struct Reminder {
    const char *name;
    const char *said;
};
constexpr Reminder kReminders[] = {
    {"Never", "Reminders are off."},
    {"Every day", "Reminders repeat every day."},
    {"Every week", "Reminders repeat every week."},
    {"Every two weeks, on a Monday", "Reminders repeat every two weeks, on a Monday."},
    {"Every month", "Reminders repeat every month."},
};
size_t s_reminder = 2;  // the row chosen: every week to begin with

void OnReminder(lv_event_t *e)
{
    const Reminder *chosen = static_cast<const Reminder *>(lv_event_get_user_data(e));
    s_reminder = static_cast<size_t>(chosen - kReminders);
    router::Say(router::StatusKind::kSuccess, chosen->said);
}

// A column of controls that sit spacing.md apart and let their rings out.
lv_obj_t *Column(lv_obj_t *content)
{
    lv_obj_t *column = lv_obj_create(content);
    lv_obj_remove_style_all(column);
    lv_obj_set_size(column, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(column, dt::kSpacingMd, 0);
    lv_obj_set_scrollable(column, false);
    ui::LetRingOut(column);
    return column;
}

void CreateReminders(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Reminders", true);
    widgets::MakeSectionHeading(content, "How often?");
    lv_obj_t *rows = Column(content);
    for (const Reminder &reminder : kReminders) {
        lv_obj_t *row = widgets::MakeRadioRow(rows, reminder.name);
        lv_obj_add_event_cb(row, OnReminder, LV_EVENT_VALUE_CHANGED, const_cast<Reminder *>(&reminder));
    }
    widgets::SetRadioChosen(lv_obj_get_child(rows, static_cast<int32_t>(s_reminder)), true);  // sends nothing: the screen opens quietly
    EndScreen(screen);
}

// --- About ----------------------------------------------------------------------------------------------------

// A fact is a name in `caption` over its value in `label` between `spacing.sm` above and below: the detail row's own height when
// each takes one line, six to a page; a longer value takes more room and the page, fewer rows (DESIGN → Layout → Paging).
constexpr int32_t kAboutRowsPerPage = 6;
int32_t AboutRowHeight()
{
    return 2 * dt::kSpacingSm + ui::LineBox(Type::kCaption) + ui::LineBox(Type::kLabel);
}

// The facts the firmware knows about itself and the board, a name over its value, as many pages as they take: no row takes the
// focus, so each page is one stop with the ring round its facts, and "1 of 2" says the page.
void CreateAbout(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "About");
    const esp_app_desc_t *app = esp_app_get_description();
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint8_t mac[6] = {};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    const lvgl_display::Stats stats = lvgl_display::GetStats();
    uint32_t flash = 0;
    esp_flash_get_size(nullptr, &flash);

    const widgets::ListView list =
        widgets::MakeListView(content, kAboutRowsPerPage, AboutRowHeight(), widgets::IndicatorCentre::kView, widgets::PageWords::kUnder);
    char built[40], address[24], flash_size[16], psram_size[16], chip_rev[40];
    std::snprintf(built, sizeof built, "%s %s", app->date, app->time);
    std::snprintf(address, sizeof address, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    std::snprintf(flash_size, sizeof flash_size, "%" PRIu32 " MB", flash / (1024 * 1024));  // ux-exception: units
    std::snprintf(psram_size, sizeof psram_size, "%u MB", static_cast<unsigned>(esp_psram_get_size() / (1024 * 1024)));  // ux-exception: units
    std::snprintf(chip_rev, sizeof chip_rev, "%s, revision %d.%d", CONFIG_IDF_TARGET, chip.revision / 100, chip.revision % 100);
    const struct {
        const char *name;
        const char *value;
    } facts[] = {
        {"Product", app->project_name},
        {"Firmware", app->version},
        {"Built", built},
        {"Board", stats.ssd2677 ? "reTerminal Sticky V2.0" : "reTerminal Sticky V1.0"},
        {"Panel", stats.ssd2677 ? "SSD2677, 480 x 800" : "SSD1677, 480 x 800"},
        {"Chip", chip_rev},
        {"ESP-IDF", app->idf_ver},
        {"Wi-Fi address", address},
        {"Flash", flash_size},
        {"PSRAM", psram_size},
        {"Touch", lvgl_display::TouchReady() ? "Ready" : "Not found"},
        {"Turned 180°", lvgl_display::Turned180() ? "Yes" : "No"},  // ux-exception: the board's own name for it
    };
    for (const auto &fact : facts) {
        widgets::MakeDetailRow(list.root, fact.name, fact.value);
    }
    widgets::UpdateListView(list);  // before the footer: the pages' stops come first in the walk, Back last
    EndScreen(screen);
}

// --- The bench words: what the hardware test adds to the console ----------------------------------------------

// The console is the bench_console feature's (FOLLOUP_UI_PORT §6); these words ride on it through
// app_hooks::OnConsoleWord, so a test can be started and read from a computer (tests/bench/): `bench` opens the refresh
// benchmark and runs it, its results to the log; `anim` runs its bar without end; `pages [n]` walks the hardware test's
// rows; `stop` ends either; `speed [n]` picks the partial refresh's tuning.
void RunBenchmark()
{
    if (lvgl_display::Lock()) {
        if (router::GoToRoute("hw.benchmark") == ESP_OK) {
            OnAnimRun(nullptr);
        }
        lvgl_display::Unlock();
    }
}

// `anim`: the benchmark's bar, moving without end on the preset now in use, for shots and photos of the glass.
void RunAnimation()
{
    if (lvgl_display::Lock()) {
        if (router::GoToRoute("hw.benchmark") != ESP_OK) {
            lvgl_display::Unlock();
            return;
        }
        s_anim = Anim{};
        s_anim.preset = lvgl_display::Tuning();
        s_anim_continuous = true;
        lv_obj_set_hidden(s_anim_run, true);
        AnimStartPreset();
        s_timer = lv_timer_create(AnimTick, 5, nullptr);
        lvgl_display::Unlock();
    }
}

void StopAnimation()
{
    if (lvgl_display::Lock()) {
        StopTimer();
        s_anim_continuous = false;
        lvgl_display::Unlock();
    }
}

void SetSpeed(const char *arg)
{
    const int preset = std::atoi(arg);
    if (lvgl_display::Lock()) {
        const esp_err_t err = lvgl_display::SetTuning(preset);
        lvgl_display::Unlock();
        std::printf("speed %d: %s (%s)\n", preset, lvgl_display::TuningName(lvgl_display::Tuning()),
                    esp_err_to_name(err));
    }
}

void StartPages(const char *arg);  // the page walk, below the hardware test's rows it opens
std::atomic<bool> s_pages_stop{false};
std::atomic<bool> s_pages_running{false};  // one walk at a time

// The words as app_hooks::OnConsoleWord runs them: `arg` is the rest of the line, nullptr when there is none.
void ConsoleBench(const char *)
{
    ESP_LOGI(kTag, "console: running the refresh benchmark");
    RunBenchmark();
}

void ConsoleAnim(const char *) { RunAnimation(); }

void ConsoleStop(const char *)
{
    StopAnimation();
    s_pages_stop = true;
}

void ConsolePages(const char *arg) { StartPages(arg != nullptr ? arg : ""); }

void ConsoleSpeed(const char *arg)
{
    if (arg != nullptr) {
        SetSpeed(arg);
        return;
    }
    for (int i = 0; i < lvgl_display::TuningCount(); ++i) {
        std::printf("speed %d: %s%s\n", i, lvgl_display::TuningName(i), i == lvgl_display::Tuning() ? " (now)" : "");
    }
}

// --- Home -----------------------------------------------------------------------------------------------------

// The test screens as routes, ids `hw.<screen>`, and Display's sub-screens under it: what a home row, Display's buttons and the
// bench console push (router/route.h).
std::unique_ptr<router::Screen> DisplayScreen() { return TestScreen(CreateDisplay, EnterDisplay); }
std::unique_ptr<router::Screen> GraysScreen() { return TestScreen(CreateGrays, EnterGrays); }
std::unique_ptr<router::Screen> TypeScaleScreen() { return TestScreen(CreateTypeScale); }
std::unique_ptr<router::Screen> BenchmarkScreen() { return TestScreen(CreateBenchmark); }
std::unique_ptr<router::Screen> TouchScreen() { return TestScreen(CreateTouch); }
std::unique_ptr<router::Screen> ButtonsScreen() { return TestScreen(CreateButtons, EnterButtons); }
std::unique_ptr<router::Screen> SensorsScreen() { return TestScreen(CreateSensors, EnterSensors, PauseWhileCovered); }
std::unique_ptr<router::Screen> ClockScreenRoute() { return TestScreen(CreateClock); }
std::unique_ptr<router::Screen> WelcomeScreen() { return TestScreen(CreateWelcome); }
std::unique_ptr<router::Screen> PowerScreen() { return TestScreen(CreatePower, EnterPower, PauseWhileCovered); }
std::unique_ptr<router::Screen> StorageScreen() { return TestScreen(CreateStorage); }
std::unique_ptr<router::Screen> MicrophoneScreen() { return TestScreen(CreateMicrophone); }
std::unique_ptr<router::Screen> AboutScreen() { return TestScreen(CreateAbout); }
std::unique_ptr<router::Screen> RemindersScreen() { return TestScreen(CreateReminders); }

struct Entry {
    const char *label;
    const char *supporting;
    const char *route;
};
constexpr Entry kEntries[] = {
    {"Display", "Refresh modes, greys, type", "hw.display"},
    {"Refresh benchmark", "A bar, timed at each speed", "hw.benchmark"},
    {"Touch", "Where a tap lands", "hw.touch"},
    {"Buttons and buzzer", "UP, DOWN, OK and the tick", "hw.buttons"},
    {"Sensors", "Temperature, motion, clock", "hw.sensors"},
    {"Clock", "Read and set the RTC", "hw.clock"},
    {"Welcome", "A first-run carousel", "hw.welcome"},
    {"Battery and power", "Gauge, charger, sleep, power off", "hw.power"},
    {"Storage", "Flash, PSRAM and the card", "hw.storage"},
    {"Microphone", "A second of sound level", "hw.microphone"},
    {"Reminders", "A choice that applies at once", "hw.reminders"},
    {"About", "Firmware and board", "hw.about"},
};

void OnEntry(lv_event_t *e)
{
    router::PushRoute(static_cast<const Entry *>(lv_event_get_user_data(e))->route);
}

// The hardware test's own list, the screen with the route `hw`: one row per part of the board, the content column's width, 116 high to hold a description of two lines,
// 16 apart with no rule between, four to a page under the title bar and above Back; the rest turn with a swipe or when the focus leaves the
// page (DESIGN → Layout → Paging). FolloUp's own Home is the root's content; this list is marked for removal (FOLLOUP_UI_PORT §6).
constexpr int32_t kRowsPerPage = 4;

void CreateHardwareTest(lv_obj_t *screen, lv_group_t *, void *)
{
    // A row holds its name and a description of up to two lines of `caption`, so no description ends in dots.
    const int32_t kEntryRowHeight = 2 * dt::kSpacingSm + ui::LineBox(Type::kLabel) + 2 * ui::LineBox(Type::kCaption);
    lv_obj_t *column = BeginScreen(screen, "Hardware test");
    ui::LetRingOut(column);
    const widgets::ListView list = widgets::MakeListView(column, kRowsPerPage, kEntryRowHeight, widgets::IndicatorCentre::kGlass);
    for (const Entry &entry : kEntries) {
        lv_obj_t *row = widgets::MakeListRow(list.root, entry.label, entry.supporting, OnEntry, const_cast<Entry *>(&entry));
        lv_obj_set_height(row, kEntryRowHeight);
        // The description wraps, a line step of the role's line box, instead of ending in dots.
        lv_obj_t *description = lv_obj_get_child(row, 1);
        lv_label_set_long_mode(description, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_height(description, LV_SIZE_CONTENT);
        lv_obj_set_style_text_line_space(description, ui::LineBox(Type::kCaption) - lv_font_get_line_height(ui::Font(Type::kCaption)), 0);
    }
    widgets::UpdateListView(list);
    EndScreen(screen);
}
std::unique_ptr<router::Screen> HardwareTestScreen() { return TestScreen(CreateHardwareTest); }

constexpr router::Route kRoutes[] = {
    {"hw", router::NoParam<HardwareTestScreen>},
    {"hw.display", router::NoParam<DisplayScreen>},
    {"hw.display.grays", router::NoParam<GraysScreen>},
    {"hw.display.type-scale", router::NoParam<TypeScaleScreen>},
    {"hw.benchmark", router::NoParam<BenchmarkScreen>},
    {"hw.touch", router::NoParam<TouchScreen>},
    {"hw.buttons", router::NoParam<ButtonsScreen>},
    {"hw.sensors", router::NoParam<SensorsScreen>},
    {"hw.clock", router::NoParam<ClockScreenRoute>},
    {"hw.welcome", router::NoParam<WelcomeScreen>},
    {"hw.power", router::NoParam<PowerScreen>},
    {"hw.storage", router::NoParam<StorageScreen>},
    {"hw.microphone", router::NoParam<MicrophoneScreen>},
    {"hw.about", router::NoParam<AboutScreen>},
    {"hw.reminders", router::NoParam<RemindersScreen>},
};

// A kBoardUp step, before anything is drawn: the routes are reachable by the time home is (APP_ARCHITECTURE §3).
void AddRoutes()
{
    if (router::AddRoutes({kRoutes, sizeof(kRoutes) / sizeof(kRoutes[0])}) != ESP_OK) {
        ESP_LOGE(kTag, "the test screens' routes were refused: the hardware test opens nothing");
    }
}

// The page walk: opens each hardware-test route in turn from the root and goes back, a few seconds on each, so a long run of page changes can
// be watched on the glass for ghosting (STICKY_DESIGN_TOKENS §5). The benchmark's row is left out: it animates.
constexpr uint32_t kPageDwellMs = 3000;

void PagesTask(void *arg)
{
    const int count = static_cast<int>(reinterpret_cast<intptr_t>(arg));
    constexpr int kRows = static_cast<int>(sizeof(kEntries) / sizeof(kEntries[0]));
    int row = 0;
    for (int k = 0; k < count && !s_pages_stop; ++k) {
        if (std::strcmp(kEntries[row].route, "hw.benchmark") == 0) {
            row = (row + 1) % kRows;
        }
        ESP_LOGI(kTag, "pages: %d of %d, %s", k + 1, count, kEntries[row].label);
        if (lvgl_display::Lock()) {
            router::PopToRoot();
            router::PushRoute(kEntries[row].route);
            lvgl_display::Unlock();
        }
        vTaskDelay(pdMS_TO_TICKS(kPageDwellMs));
        if (lvgl_display::Lock()) {
            router::PopToRoot();
            lvgl_display::Unlock();
        }
        if (s_pages_stop) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(kPageDwellMs));
        row = (row + 1) % kRows;
    }
    ESP_LOGI(kTag, "pages: done");
    s_pages_running = false;
    vTaskDeleteWithCaps(nullptr);
}

void StartPages(const char *arg)
{
    if (s_pages_running.exchange(true)) {
        ESP_LOGW(kTag, "pages: a walk is running — stop it first");
        return;
    }
    const long n = arg[0] != '\0' ? std::strtol(arg, nullptr, 0) : 40;
    s_pages_stop = false;
    // Its stack in PSRAM: it pushes and pops screens under LVGL's lock and never touches flash (APP_ARCHITECTURE §11).
    if (xTaskCreateWithCaps(PagesTask, "hw_test_pages", 4096,
                            reinterpret_cast<void *>(static_cast<intptr_t>(n > 0 ? n : 40)), 2, nullptr,
                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        s_pages_running = false;
        ESP_LOGE(kTag, "pages: no memory for the walk's task");
    }
}

}  // namespace

// Installed only by the bench build, from main/bench_features.def (APP_ARCHITECTURE §4): its console words reach the
// benchmark and the page walk, and no footer tile reaches this list. The serial console itself is bench_console's.
void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kBoardUp, AddRoutes);
    app_hooks::OnConsoleWord("bench", ConsoleBench);
    app_hooks::OnConsoleWord("anim", ConsoleAnim);
    app_hooks::OnConsoleWord("stop", ConsoleStop);
    app_hooks::OnConsoleWord("pages", ConsolePages);
    app_hooks::OnConsoleWord("speed", ConsoleSpeed);
}

}  // namespace hw_test
