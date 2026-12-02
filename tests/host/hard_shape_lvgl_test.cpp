// Host test of the hard shape (components/widgets/src/internal/hard_shape.h) and of the banner that is built from two of them, on LVGL's real objects
// with no board: a shape is an A1 image of the size asked, not clickable, recoloured, whose pixels are those the `inside` test says and whose mask
// goes when the object does; an allocation that fails gives nullptr and no object; and a banner whose shape cannot be allocated is still built,
// without that shape and its keyline, with no crash (LVGL's pool here is its 64 KB default, so a mask over that fails).
// host-sources: components/ui/ui.cpp components/ui/line_box.cpp components/ui/keyline.cpp components/ui/fonts/bitcount/*.c components/widgets/marks/*.c components/widgets/src/*.cpp components/widgets/src/internal/*.cpp components/router/router.cpp components/router/overlays.cpp components/router/focus.cpp components/router/touch.cpp components/router/routes.cpp components/router/screen.cpp components/router/status.cpp
// Build and run: bash tests/host/run.sh hard_shape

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

#include "../../components/widgets/src/internal/hard_shape.h"

namespace {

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

void Flush(lv_display_t *display, const lv_area_t *, uint8_t *) { lv_display_flush_ready(display); }
uint32_t Ticks() { return 0; }

// A disc of radius 6 px at the centre of a 16 px box, in the doubled coordinates MakeHardShape gives.
bool Disc(int32_t x, int32_t y, const void *)
{
    const int32_t dx = x - 16, dy = y - 16;
    return dx * dx + dy * dy <= 12 * 12;
}

bool Bit(const lv_image_dsc_t *dsc, int32_t i, int32_t j)
{
    return (dsc->data[static_cast<size_t>(j) * dsc->header.stride + static_cast<size_t>(i / 8)] >> (7 - i % 8)) & 1;
}

uint32_t FreeBytes()
{
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    return m.free_size;
}

void TestShape(lv_obj_t *screen)
{
    std::printf("a hard shape\n");
    const uint32_t free_before = FreeBytes();
    lv_obj_t *shape = widgets::detail::MakeHardShape(screen, 16, 16, lv_color_black(), Disc, nullptr);
    Check(shape != nullptr, "a small shape is made");
    if (shape == nullptr) {
        return;
    }
    const auto *dsc = static_cast<const lv_image_dsc_t *>(lv_image_get_src(shape));
    Check(dsc != nullptr && dsc->header.w == 16 && dsc->header.h == 16 && dsc->header.cf == LV_COLOR_FORMAT_A1, "an A1 image, 16 x 16");
    Check(!lv_obj_has_flag(shape, LV_OBJ_FLAG_CLICKABLE), "not clickable");
    int wrong = 0, ink = 0;
    for (int32_t j = 0; dsc != nullptr && j < 16; ++j) {
        for (int32_t i = 0; i < 16; ++i) {
            const bool want = Disc(2 * i + 1, 2 * j + 1, nullptr);
            ink += want;
            wrong += Bit(dsc, i, j) != want;
        }
    }
    Check(wrong == 0 && ink > 100, "every pixel is the one the inside test says (" + std::to_string(ink) + " of 256 inked)");
    lv_obj_delete(shape);
    Check(FreeBytes() == free_before, "the mask goes when the object does: the heap is as it was");
}

void TestNull(lv_obj_t *screen)
{
    std::printf("a mask that cannot be allocated\n");
    const uint32_t children = lv_obj_get_child_count(screen);
    lv_obj_t *none = widgets::detail::MakeHardShape(screen, 8000, 100, lv_color_black(), Disc, nullptr);
    Check(none == nullptr, "a shape whose mask is over LVGL's pool is nullptr");
    Check(lv_obj_get_child_count(screen) == children, "and leaves no object behind");
}

void TestBanner(lv_obj_t *screen)
{
    std::printf("the banner\n");
    lv_obj_t *whole = widgets::MakeBanner(screen, 432, "No card");
    Check(whole != nullptr && lv_obj_get_child_count(whole) == 4, "a banner is a shape, a disc, the glyph and its words");
    lv_obj_delete(whole);
    // A banner wider than a mask the pool can hold: its shape is nullptr, and it is built without it.
    lv_obj_t *wide = widgets::MakeBanner(screen, 8000, "No card");
    Check(wide != nullptr, "a banner whose shape cannot be allocated is still built");
    Check(wide != nullptr && lv_obj_get_child_count(wide) == 3, "without the shape: the disc, the glyph and its words");
    if (wide != nullptr) {
        lv_obj_update_layout(wide);
        lv_obj_delete(wide);
    }
}

}  // namespace

int main()
{
    lv_init();
    lv_tick_set_cb(Ticks);
    lv_display_t *display = lv_display_create(480, 800);
    static uint8_t buffer[480 * 800];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, buffer, nullptr, sizeof buffer, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, Flush);
    lv_display_set_theme(display, nullptr);
    s_group = lv_group_create();
    lv_group_set_default(s_group);
    if (ui::Start() != ESP_OK) {
        std::printf("ui::Start failed\n");
        return 1;
    }
    lv_obj_t *screen = ui::NewScreen();
    lv_screen_load(screen);
    TestShape(screen);
    TestNull(screen);
    TestBanner(screen);
    std::printf("hard shape on LVGL: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
