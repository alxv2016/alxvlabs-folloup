// Host test of the keyline (components/ui/keyline.cpp, ui::AddKeyline) on LVGL's real drawing and the kit's real controls, on the
// computer with no board: every word and glyph on the light dither carries a 2 px ring of white round its ink, so no ink pixel has
// dither within 2 px of it, on both refreshes (the dither's code is what the glass shows as its dots); the ink itself is unchanged;
// and a control that is not on the dither — a black pill, a black or white button, a disabled face — draws none (DESIGN → Elevation &
// Depth → Dither: every word and mark on a dither carries the keyline; a disabled control's words take none). The dithers are the light
// one (`band`) and the staggered eighth (`chrome`, the status bar's and the footer tiles' ground): a keyline that missed the chrome would
// drop silently, so the status bar's words and glyphs and a footer tile's glyph are measured on the chrome's own code.
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp
// Build and run: bash tests/host/run.sh keyline

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "design_tokens.h"
#include "internal/marks.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;

namespace {
lv_indev_t *s_keys = nullptr;
lv_group_t *s_bound = nullptr;
uint32_t s_ms = 0;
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
void RequestFull() {}
void PlayCue(Cue) {}
}  // namespace lvgl_display

namespace {

constexpr int kW = 480, kH = 600;
uint8_t s_l8[kW * kH];
int s_failures = 0, s_checks = 0;
constexpr uint8_t kInk = 0x00, kWhite = 0xFF;
constexpr uint8_t kGrey = lvgl_display::kDitherLight;  // the light dither's code in the L8 frame
constexpr uint8_t kChromeCode = lvgl_display::kDitherEighthDiamond;  // the chrome's code: the status bar's and a footer tile's ground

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

void Draw()
{
    for (int i = 0; i < 6; ++i) {
        s_ms += 20;
        lv_timer_handler();
    }
    lv_obj_update_layout(lv_screen_active());
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
}

struct Box {
    int x1, y1, x2, y2;
};

Box Coords(lv_obj_t *o)
{
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    return {a.x1, a.y1, a.x2, a.y2};
}

// Ink pixels in a box, and those with the dither's code within 2 px — the dither a keyline should have cleared.
struct Count {
    int ink = 0, grey_near_ink = 0, white = 0, grey = 0;
};

Count Measure(Box b, uint8_t ground = kGrey)
{
    Count c;
    for (int y = b.y1; y <= b.y2; ++y) {
        for (int x = b.x1; x <= b.x2; ++x) {
            const uint8_t v = s_l8[y * kW + x];
            c.white += v == kWhite;
            c.grey += v == ground;
            if (v != kInk) {
                continue;
            }
            ++c.ink;
            bool near = false;
            for (int dy = -2; dy <= 2 && !near; ++dy) {
                for (int dx = -2; dx <= 2 && !near; ++dx) {
                    const int xx = x + dx, yy = y + dy;
                    near = xx >= 0 && yy >= 0 && xx < kW && yy < kH && s_l8[yy * kW + xx] == ground;
                }
            }
            c.grey_near_ink += near;
        }
    }
    return c;
}

// The pixels of an A1 mark that are set.
int Popcount(const lv_image_dsc_t *mark)
{
    int n = 0;
    for (uint32_t y = 0; y < mark->header.h; ++y) {
        for (uint32_t x = 0; x < mark->header.w; ++x) {
            n += (mark->data[y * mark->header.stride + x / 8] >> (7 - x % 8)) & 1;
        }
    }
    return n;
}

}  // namespace

namespace {

// LVGL, the 480 x 800 display, the keys and the kit's ui — as the board starts them.
bool StartLvgl()
{
    lv_init();
    constexpr size_t kPool = 60 * 1024, kPools = 32;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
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
    return ui::Start() == ESP_OK;
}

// Every control the checks look at, on one screen.
struct Kit {
    lv_obj_t *tonal, *tonal_glyph, *icon, *icon_ghost, *chip, *segment, *disabled, *tile, *tile_off, *bar, *action, *outline;
};

Kit BuildKit()
{
    lv_obj_t *screen = ui::NewScreen();
    lv_screen_load(screen);
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_all(screen, dt::kSpacingMd, 0);
    lv_obj_set_style_pad_gap(screen, dt::kSpacingMd, 0);

    using widgets::ButtonVariant;
    Kit k{};
    k.tonal = widgets::MakeButton(screen, "Skip", ButtonVariant::kTonal, 160);
    k.tonal_glyph = widgets::MakeButton(screen, "Back", ButtonVariant::kTonal, 0, widgets::Glyph::kBack);
    k.icon = widgets::MakeIconButton(screen, widgets::IconAction::kHome, ButtonVariant::kTonal, "Home");
    k.icon_ghost = widgets::MakeIconButton(screen, widgets::IconAction::kBack, ButtonVariant::kGhost, "Back");
    k.chip = widgets::MakeChip(screen, "Today");
    static const char *const kLabels[] = {"Day", "Week", "Month"};
    k.segment = widgets::MakeSegment(screen, kLabels, 3, 1);
    lv_obj_set_width(k.segment, 400);
    k.disabled = widgets::MakeButton(screen, "Save", ButtonVariant::kTonal, 160);
    lv_obj_add_state(k.disabled, LV_STATE_DISABLED);
    k.tile = widgets::MakeIconButton(screen, widgets::IconAction::kSettings, ButtonVariant::kChrome, "Settings");
    k.tile_off = widgets::MakeIconButton(screen, widgets::IconAction::kTime, ButtonVariant::kChrome, "Time");
    lv_obj_add_state(k.tile_off, LV_STATE_DISABLED);
    k.bar = widgets::MakeStatusBar(screen);
    widgets::DeviceStatus status;
    status.clock = "10:42 AM";
    status.wifi = widgets::WifiState::kConnected;
    status.gemini_ready = true;
    status.battery_percent = 62;
    widgets::SetStatusBar(k.bar, status);
    k.action = widgets::MakeButton(screen, "Done", ButtonVariant::kAction, 160);
    k.outline = widgets::MakeButton(screen, "Cancel", ButtonVariant::kOutline, 160);
    Draw();
    return k;
}

// The measure inside a control's box, inset by `by`.
Count Inside(lv_obj_t *obj, int by, uint8_t ground = kGrey)
{
    const Box b = Coords(obj);
    return Measure({b.x1 + by, b.y1 + by, b.x2 - by, b.y2 - by}, ground);
}

// On the light dither: ink with no dither within 2 px of it.
void CheckOnDither(const Kit &k)
{
    struct On {
        lv_obj_t *obj;
        const char *name;
    };
    for (const On &o : {On{k.tonal, "a tonal button's words"}, On{k.tonal_glyph, "a tonal button's glyph and words"},
                        On{k.icon, "a tonal icon button's glyph"}, On{k.chip, "a chip's words"}}) {
        const Count c = Inside(o.obj, 3);
        Check(c.ink > 20, std::string(o.name) + ": there is ink to measure");
        Check(c.grey_near_ink == 0, std::string(o.name) + ": no ink pixel has the dither within 2 px (" + std::to_string(c.grey_near_ink) + ")");
        Check(c.white > 0, std::string(o.name) + ": the keyline is there, white among the dither");
    }
}

// The segment: the unchosen items carry it, the chosen pill does not.
void CheckSegment(const Kit &k)
{
    const Count c = Inside(lv_obj_get_child(k.segment, 0), 3);
    Check(c.ink > 10 && c.grey_near_ink == 0, "a segment's unchosen words have no dither within 2 px of their ink");
    const Count pill = Inside(lv_obj_get_child(k.segment, 1), 4);
    Check(pill.grey == 0, "the chosen pill is black with white words: no dither, so no keyline to draw");
}

// On the chrome: the status bar's words and glyphs and a footer tile's glyph carry it too — the staggered eighth, its own code.
void CheckChrome(const Kit &k)
{
    const Box b = Coords(k.bar);
    const Count c = Measure({b.x1, b.y1, b.x2, b.y2}, kChromeCode);
    Check(c.grey > 5000, "the status bar's ground is the chrome's code (" + std::to_string(c.grey) + " pixels)");
    Check(c.ink > 300, "the status bar has ink to measure (" + std::to_string(c.ink) + ")");
    Check(c.grey_near_ink == 0, "the status bar's words and glyphs have no chrome within 2 px of their ink: OnBand takes the chrome ground (" +
                                    std::to_string(c.grey_near_ink) + ")");
    Check(c.white > 0, "the status bar's keyline is there, white among the chrome");
    const Count t = Inside(k.tile, 3, kChromeCode);
    Check(t.ink > 20 && t.grey > 500, "a footer tile's face is the chrome's code, with a glyph on it");
    Check(t.grey_near_ink == 0 && t.white > 0, "a footer tile's glyph carries the keyline on the chrome (" + std::to_string(t.grey_near_ink) + ")");
    const Count d = Inside(k.tile_off, 8);
    Check(d.grey > 500 && d.white == 0, "a disabled footer tile takes the kit's disabled face, the light dither, with no keyline");
}

// The ink is the art's own: the keyline adds white round it and takes none of it away.
void CheckInk(const Kit &k)
{
    const Count c = Inside(k.icon, 3);
    Check(c.ink == Popcount(&widgets_mark_glyph_home), "the home glyph's ink is the mark's own pixels, none lost to the keyline");
}

// Not on the dither: nothing is drawn. A disabled tonal face is all dither, its words sparser, with no white ring.
void CheckNotOnDither(const Kit &k)
{
    Check(Inside(k.disabled, 8).white == 0, "a disabled tonal button's words take no keyline: nothing white inside its face");
    const Count action = Inside(k.action, 8);
    Check(action.grey == 0 && action.ink > 0, "a black button has no dither under its words");
    Check(Inside(k.icon_ghost, 3).grey == 0, "a ghost icon button on white has no dither");
    Check(Inside(k.outline, 8).grey == 0, "an outline button on white has no dither");
}

}  // namespace

int main()
{
    if (!StartLvgl()) {
        return 1;
    }
    const Kit kit = BuildKit();
    CheckOnDither(kit);
    CheckSegment(kit);
    CheckChrome(kit);
    CheckInk(kit);
    CheckNotOnDither(kit);
    std::printf("keyline: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
