// Host test of the Wi-Fi network row's glyphs on LVGL's real objects, the real fonts and the real widgets, on the computer with no board:
// the four status-bar Wi-Fi glyphs, the three signal glyphs and the padlock are the cut the approved mock 6 drew (icons_specimen1's proposed
// column: the earlier firmware's 44 px Wi-Fi art at the 32 px box, BYTE-90's art at 44 px; never redrawn — DESIGN → Components → Icons), the
// row's signal canvas is the glyphs' own box, the padlock on the 32 px facts line is the 23 x 28 variant the approved network_row_lock_mock1.png
// drew (whole in its line, its ink centre the word "Locked"'s, spacing.sm to the word), and the rows are drawn as the glass draws them to
// build/host/netrow/*.pgm for the gate-2 sheet.
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp
// Build and run: bash tests/host/run.sh network_row

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <string>
#include <vector>

#include "design_tokens.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace dt = design_tokens;

// What the widgets take from lvgl_display, which is not linked: the focus group, and the few calls the keyboard and the sheet make.
namespace {
lv_group_t *s_group = nullptr;
}  // namespace
namespace lvgl_display {
lv_group_t *Group() { return s_group; }
void ClearGroup()
{
    lv_group_set_editing(s_group, false);
    lv_group_remove_all_objs(s_group);
}
// The router binds a screen's or an overlay's group here: the buttons and LVGL's default group follow it, as on the board.
void SetGroup(lv_group_t *group)
{
    if (group == nullptr) {
        return;
    }
    s_group = group;
    for (lv_indev_t *indev = lv_indev_get_next(nullptr); indev != nullptr; indev = lv_indev_get_next(indev)) {
        lv_indev_set_group(indev, group);  // a keypad's only: LVGL ignores it for a pointer
    }
    lv_group_set_default(group);
}
// The router's read hooks, kept so a test can run a key read through the focus rules as LVGL's read would.
void (*s_key_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void (*s_touch_hook)(lv_indev_t *, lv_indev_data_t *) = nullptr;
void SetKeyReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_key_hook = hook; }
void SetTouchReadHook(void (*hook)(lv_indev_t *, lv_indev_data_t *)) { s_touch_hook = hook; }
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void RequestFull() {}
void PlayCue(Cue) {}
}  // namespace lvgl_display

#include "../../components/widgets/src/internal/marks.h"

namespace {

constexpr int kW = 480, kH = 800;
uint8_t s_l8[kW * kH];
int s_failures = 0, s_checks = 0;
uint32_t s_ms = 0;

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

// The frame as the glass draws it: one bit with its dither (partial), and the four greys (full).
void Save(const std::string &name)
{
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    std::vector<uint8_t> partial(kW * kH), full(kW * kH);
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            const uint8_t v = s_l8[y * kW + x];
            partial[y * kW + x] = lvgl_display::OneBitWhite(v, kH - 1 - y, x) ? 255 : 0;
            const uint8_t level = v >> 6;
            full[y * kW + x] = level == 0 ? 0 : level == 1 ? 0x55 : level == 2 ? 0xAA : 0xFF;
        }
    }
    const std::pair<const char *, const std::vector<uint8_t> *> forms[] = {{"partial", &partial}, {"full", &full}};
    for (const auto &form : forms) {
        if (FILE *f = std::fopen(("build/host/netrow/" + name + "_" + form.first + ".pgm").c_str(), "wb")) {
            std::fprintf(f, "P5\n%d %d\n255\n", kW, kH);
            std::fwrite(form.second->data(), 1, form.second->size(), f);
            std::fclose(f);
        }
    }
}

bool Is(const lv_image_dsc_t &mark, uint32_t w, uint32_t h)
{
    return mark.header.w == w && mark.header.h == h;
}

// The cut is the mock's: the sizes icons_specimen1's proposed column gives, each a grid the make_marks.py rule produced (the bitmaps themselves are
// held 0 px against that column on the gate-2 sheet).
void TestCut()
{
    std::printf("the Wi-Fi glyphs are mock 6's cut\n");
    Check(Is(widgets_mark_glyph_status_wifi_off, 32, 27), "status Wi-Fi off is 32 x 27");
    Check(Is(widgets_mark_glyph_status_wifi_on, 32, 22), "status Wi-Fi connected is 32 x 22");
    Check(Is(widgets_mark_glyph_status_wifi_lost, 32, 22), "status Wi-Fi not connected is 32 x 22");
    Check(Is(widgets_mark_glyph_status_wifi_phone, 28, 24), "status Wi-Fi phone setup is 28 x 24");
    Check(Is(widgets_mark_glyph_signal_weak, 42, 32) && Is(widgets_mark_glyph_signal_fair, 42, 32) && Is(widgets_mark_glyph_signal_strong, 42, 32),
          "the three signal glyphs share one 42 x 32 canvas");
    Check(Is(widgets_mark_glyph_lock, 32, 40), "the padlock is 32 x 40, cut at the 44 px box");
    Check(Is(widgets_mark_glyph_lock_small, 23, 28), "the facts line's padlock is 23 x 28, the same art cut at the 31 px box");
}

lv_obj_t *s_column = nullptr;

lv_obj_t *Row(const char *name, bool locked, int signal, widgets::NetworkState state)
{
    return widgets::MakeNetworkRow(s_column, name, locked, signal, state);
}

void TestRows()
{
    std::printf("the network row's signal canvas\n");
    using S = widgets::NetworkState;
    Row("Office", true, 3, S::kRest);
    Row("gypsy jQ", true, 2, S::kRest);
    Row("HomeNet", true, 1, S::kConnected);
    Row("Cafe", false, 0, S::kRest);
    Row("Guest (y,q;p)", true, 3, S::kConnecting);
    lv_obj_update_layout(lv_screen_active());
    for (uint32_t i = 0; i < lv_obj_get_child_count(s_column); ++i) {
        lv_obj_t *row = lv_obj_get_child(s_column, static_cast<int32_t>(i));
        const std::string what = "row " + std::to_string(i);
        Check(lv_obj_get_height(row) == dt::kSpacingListRowHeight, what + ": the row is 80 px, as it was");
        lv_obj_t *canvas = lv_obj_get_child(row, lv_obj_get_child_count(row) - 1);
        Check(lv_obj_get_width(canvas) == 42 && lv_obj_get_height(canvas) == 32, what + ": the signal canvas is the glyphs' own 42 x 32");
        for (uint32_t k = 0; k < lv_obj_get_child_count(canvas); ++k) {
            lv_obj_t *bars = lv_obj_get_child(canvas, static_cast<int32_t>(k));
            Check(lv_obj_get_x(bars) == 0 && lv_obj_get_y(bars) == 0 && lv_obj_get_width(bars) == 42 && lv_obj_get_height(bars) == 32,
                  what + ": the bars stand on the canvas whole, at 0, 0, so the lit ones register over the unlit");
        }
    }
}

// The ink of the frame in `box`: the pixels that differ from the line's own empty colour (its right end, past the words), as the glass shows them.
bool FrameInk(const lv_area_t &box, const lv_area_t &line, lv_area_t *ink)
{
    const int bg = s_l8[line.y1 * kW + line.x2];
    bool any = false;
    for (int y = box.y1; y <= box.y2; ++y) {
        for (int x = box.x1; x <= box.x2; ++x) {
            if (std::abs(static_cast<int>(s_l8[y * kW + x]) - bg) < 100) {
                continue;
            }
            if (!any) {
                *ink = {x, y, x, y};
                any = true;
            }
            ink->x1 = std::min<int32_t>(ink->x1, x);
            ink->y1 = std::min<int32_t>(ink->y1, y);
            ink->x2 = std::max<int32_t>(ink->x2, x);
            ink->y2 = std::max<int32_t>(ink->y2, y);
        }
    }
    return any;
}

// The padlock of every "Locked" fact, in the frame as drawn: whole inside the 32 px facts line (not clipped), its ink centre the word's, and
// spacing.sm to the word (network_row_lock_mock1.png: 23 x 28, 2 px above and below, 8 px box to box and 10 ink to ink).
void TestPadlock()
{
    std::printf("the network row's padlock\n");
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
    int locks = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(s_column); ++i) {
        lv_obj_t *facts = lv_obj_get_child(lv_obj_get_child(s_column, static_cast<int32_t>(i)), 1);
        lv_area_t line;
        lv_obj_get_coords(facts, &line);
        for (uint32_t k = 0; k + 1 < lv_obj_get_child_count(facts); ++k) {
            lv_obj_t *lock = lv_obj_get_child(facts, static_cast<int32_t>(k));
            if (!lv_obj_check_type(lock, &lv_image_class) || lv_image_get_src(lock) != &widgets_mark_glyph_lock_small) {
                continue;
            }
            ++locks;
            lv_obj_t *word = lv_obj_get_child(facts, static_cast<int32_t>(k) + 1);
            const std::string what = "row " + std::to_string(i) + "'s padlock";
            Check(lv_obj_check_type(word, &lv_label_class) && std::strcmp(lv_label_get_text(word), "Locked") == 0, what + " is followed by \"Locked\"");
            lv_area_t p, w;
            lv_obj_get_coords(lock, &p);
            lv_obj_get_coords(word, &w);
            Check(lv_obj_get_height(facts) == ui::LineBox(ui::Type::kCaption), what + ": the facts line is still one caption line box, 32 px");
            Check(lv_obj_get_width(lock) == 23 && lv_obj_get_height(lock) == 28, what + " is 23 x 28 on the line");
            Check(p.x1 >= line.x1 && p.x2 <= line.x2 && p.y1 >= line.y1 && p.y2 <= line.y2, what + " is whole inside its facts line");
            Check(p.y1 - line.y1 == 2 && line.y2 - p.y2 == 2, what + ": 2 px clear above and below, not " + std::to_string(p.y1 - line.y1) + " and " +
                                                                  std::to_string(line.y2 - p.y2));
            // Not clipped: the padlock's ink in the frame is its whole box (the bitmap is trimmed to its ink, so every edge has a pixel).
            lv_area_t ink;
            const bool drawn = FrameInk({p.x1, line.y1, p.x2, line.y2}, line, &ink);
            Check(drawn && ink.x1 == p.x1 && ink.x2 == p.x2 && ink.y1 == p.y1 && ink.y2 == p.y2,
                  what + ": its ink in the frame is its whole 23 x 28 box, none clipped at the top or the foot");
            // Its ink centre is the word's, by the half pixel the grid allows: the sums of the first and last ink rows are equal. The word's ink is read
            // from the frame, since its line box adds the line's own leading above the glyphs.
            const lv_area_t word_ink = ui::TextInk(ui::Font(ui::Type::kCaption), "Locked");
            lv_area_t word_frame;
            const bool word_drawn = FrameInk(w, line, &word_frame);
            Check(word_drawn && word_frame.x1 == w.x1 + word_ink.x1, what + ": \"Locked\" is drawn, its first ink column where TextInk says");
            Check(word_drawn && p.y1 + p.y2 == word_frame.y1 + word_frame.y2,
                  what + ": its ink centre (" + std::to_string((p.y1 + p.y2) / 2.0) + ") is \"Locked\"'s (" +
                      std::to_string((word_frame.y1 + word_frame.y2) / 2.0) + ")");
            Check(w.x1 - p.x2 - 1 == dt::kSpacingSm, what + ": " + std::to_string(w.x1 - p.x2 - 1) + " px box to box from the word (spacing.sm, 8)");
            Check(w.x1 + word_ink.x1 - p.x2 - 1 == dt::kSpacingSm + word_ink.x1 && dt::kSpacingSm + word_ink.x1 == 10,
                  what + ": " + std::to_string(w.x1 + word_ink.x1 - p.x2 - 1) + " px ink to ink from the word (10)");
        }
    }
    Check(locks == 3, "three padlocks stand beside \"Locked\" in the test's five rows (rest, rest, connected; the open and the connecting rows have none), found " +
                          std::to_string(locks));
}

}  // namespace

int main()
{
    lv_init();
    lv_tick_set_cb(Ticks);
    lv_display_t *display = lv_display_create(kW, kH);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, s_l8, nullptr, sizeof s_l8, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, Flush);
    lv_display_set_theme(display, nullptr);
    s_group = lv_group_create();
    lv_group_set_default(s_group);
    if (ui::Start() != ESP_OK) {
        std::printf("ui::Start failed\n");
        return 1;
    }
    mkdir("build/host/netrow", 0755);
    lv_obj_t *screen = ui::NewScreen();
    s_column = lv_obj_create(screen);
    lv_obj_remove_style_all(s_column);
    lv_obj_set_size(s_column, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s_column, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s_column, dt::kSpacingEdge, 0);
    lv_obj_set_style_pad_row(s_column, dt::kSpacingMd, 0);
    lv_screen_load(screen);
    TestCut();
    TestRows();
    Settle();
    TestPadlock();
    Save("rows");
    std::printf("network row on LVGL: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
