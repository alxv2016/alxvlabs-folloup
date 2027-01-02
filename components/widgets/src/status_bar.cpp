#include "widgets/status_bar.h"

#include <cstdio>

#include "design_tokens.h"
#include "esp_log.h"
#include "internal/base.h"
#include "internal/marks.h"
#include "language/strings.h"

namespace widgets {
namespace dt = design_tokens;

namespace {

// The bar's words are `caption-strong`: the clock and the percentage in bold, as the earlier firmware drew them (DESIGN → Typography).
constexpr ui::Type kWords = ui::Type::kCaptionStrong;

// The bar's children, in the order they are made.
enum Part : uint32_t { kClock, kPercent, kBattery, kWifi, kStar, kPower, kSleep };

lv_obj_t *Words(lv_obj_t *bar)
{
    const ui::Type role = kWords;
    lv_obj_t *label = lv_label_create(bar);
    lv_obj_set_style_text_font(label, ui::Font(role), 0);
    lv_obj_set_style_text_color(label, ui::Level(dt::kColorTextPrimary), 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_width(label, LV_SIZE_CONTENT);
    ui::FitLineBox(label, role);
    ui::AddKeyline(label, bar);
    return label;
}

lv_obj_t *Mark(lv_obj_t *bar)
{
    lv_obj_t *image = lv_image_create(bar);
    lv_obj_set_clickable(image, false);
    lv_obj_set_style_image_recolor(image, ui::Level(dt::kColorTextPrimary), 0);
    lv_obj_set_style_image_recolor_opa(image, LV_OPA_COVER, 0);
    ui::AddKeyline(image, bar);
    return image;
}

const lv_image_dsc_t *BatteryArt(const DeviceStatus &s)
{
    static const lv_image_dsc_t *const kLevels[] = {
        &widgets_mark_glyph_status_battery_1, &widgets_mark_glyph_status_battery_2, &widgets_mark_glyph_status_battery_3,
        &widgets_mark_glyph_status_battery_4, &widgets_mark_glyph_status_battery_5};
    if (s.charging) {
        return &widgets_mark_glyph_status_battery_6;
    }
    const int p = s.battery_percent;
    // The five levels: 10 or under, 30, 50, 75, above. Unknown is negative, so it is under 10 and takes the empty glyph.
    return kLevels[p <= 10 ? 0 : p <= 30 ? 1 : p <= 50 ? 2 : p <= 75 ? 3 : 4];
}

const lv_image_dsc_t *WifiArt(WifiState state)
{
    switch (state) {
    case WifiState::kConnected:    return &widgets_mark_glyph_status_wifi_on;
    case WifiState::kOff:          return &widgets_mark_glyph_status_wifi_off;
    case WifiState::kPhoneSetup:   return &widgets_mark_glyph_status_wifi_phone;
    case WifiState::kNotConnected: break;
    }
    return &widgets_mark_glyph_status_wifi_lost;
}

int32_t Advance(const char *text)
{
    return ui::TextWidth(ui::Font(kWords), text);
}

// What MakeStatusRow leaves in the bar's user data, so SetStatusBar keeps its clock hidden.
const int s_row_marker = 0;
bool IsRow(lv_obj_t *bar)
{
    return lv_obj_get_user_data(bar) == &s_row_marker;
}

// What the lock screen's row was last set to, so the minute's tick, which sets every bar, draws the row again only when a glyph or the percentage changed: the row has no clock, and
// a redraw of unchanged ink would widen the one partial refresh from the figures to the whole glass above them.
struct RowSeen {
    lv_obj_t *bar = nullptr;
    WifiState wifi = WifiState::kNotConnected;
    bool gemini_ready = false, charging = false, powering_off = false, asleep = false;
    int battery_percent = -1;
};
RowSeen s_row_seen;

bool RowUnchanged(lv_obj_t *bar, const DeviceStatus &s)
{
    const RowSeen &seen = s_row_seen;
    return seen.bar == bar && seen.wifi == s.wifi && seen.gemini_ready == s.gemini_ready && seen.charging == s.charging && seen.powering_off == s.powering_off &&
           seen.asleep == s.asleep && seen.battery_percent == s.battery_percent;
}

// Every bar LVGL holds, for SetStatusBars: one a screen, and the router keeps at most four screens with one more for a
// moment while one replaces another (router.h, kMaxDepth), so eight leaves room. A bar past them is never set by
// SetStatusBars, and its screen's own Apply still sets it.
constexpr size_t kMaxBars = 8;
lv_obj_t *s_bars[kMaxBars] = {};

void ForgetBar(lv_event_t *event)
{
    lv_obj_t *bar = lv_event_get_target_obj(event);
    for (lv_obj_t *&slot : s_bars) {
        if (slot == bar) {
            slot = nullptr;
        }
    }
}

void KeepBar(lv_obj_t *bar)
{
    for (lv_obj_t *&slot : s_bars) {
        if (slot == nullptr) {
            slot = bar;
            lv_obj_add_event_cb(bar, ForgetBar, LV_EVENT_DELETE, nullptr);
            return;
        }
    }
    ESP_LOGW("status_bar", "the bars' registry is full (%u): this bar is set only by its own screen",
             static_cast<unsigned>(kMaxBars));
}

}  // namespace

const char *StatusBarClockName(lv_obj_t *bar)
{
    lv_obj_t *clock = lv_obj_get_child(bar, kClock);
    const char *name = static_cast<const char *>(lv_obj_get_user_data(clock));
    return name != nullptr ? name : lv_label_get_text(clock);
}

lv_obj_t *MakeStatusBar(lv_obj_t *parent)
{
    lv_obj_t *bar = detail::Bare(parent);
    lv_obj_set_size(bar, lv_pct(100), dt::kSpacingStatusBar);
    lv_obj_set_style_bg_color(bar, ui::Fill(dt::kColorChrome), 0);  // the device's own surface, the staggered eighth (DESIGN → Colors → Roles)
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    Words(bar);   // kClock
    Words(bar);   // kPercent
    Mark(bar);    // kBattery
    Mark(bar);    // kWifi
    Mark(bar);    // kStar
    Mark(bar);    // kPower
    Mark(bar);    // kSleep
    KeepBar(bar);
    return bar;
}

lv_obj_t *MakeStatusRow(lv_obj_t *parent)
{
    lv_obj_t *bar = MakeStatusBar(parent);
    lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, 0);  // no band: the white of the glass
    lv_obj_set_hidden(lv_obj_get_child(bar, kClock), true);
    lv_obj_set_user_data(bar, const_cast<int *>(&s_row_marker));
    s_row_seen = RowSeen{};  // nothing set yet: the first SetStatusBar draws it
    return bar;
}

void SetStatusBars(const DeviceStatus &status)
{
    for (lv_obj_t *bar : s_bars) {
        if (bar != nullptr) {
            SetStatusBar(bar, status);
        }
    }
}

void SetStatusBar(lv_obj_t *bar, const DeviceStatus &status)
{
    if (IsRow(bar)) {
        if (RowUnchanged(bar, status)) {
            return;  // the same glyphs and percentage: nothing to draw, so a minute's tick leaves the row alone
        }
        s_row_seen = {bar, status.wifi, status.gemini_ready, status.charging, status.powering_off, status.asleep, status.battery_percent};
    }
    const int32_t glass = lv_display_get_horizontal_resolution(lv_obj_get_display(bar));
    const int32_t line = ui::LineBox(kWords);
    const int32_t words_y = (dt::kSpacingStatusBar - line) / 2;

    lv_obj_t *clock = lv_obj_get_child(bar, kClock);
    const bool clock_set = status.clock != nullptr && status.clock[0] != '\0';
    lv_label_set_text(clock, clock_set ? status.clock : static_cast<const char *>(tr::kCommonTimeUnknown));
    // The unset clock's accessible name, for a tool: never drawn, since the device has no screen reader (FOLLOUP_UI_PORT §17).
    lv_obj_set_user_data(clock, clock_set ? nullptr : const_cast<char *>(static_cast<const char *>(tr::kCommonTimeNotSet)));
    lv_obj_set_pos(clock, dt::kSpacingMd, words_y);
    lv_obj_set_hidden(clock, IsRow(bar));  // the lock screen's row has no clock

    char percent[8];
    if (status.battery_percent < 0) {
        std::snprintf(percent, sizeof percent, "--%%");
    } else {
        std::snprintf(percent, sizeof percent, "%d%%", status.battery_percent > 100 ? 100 : status.battery_percent);
    }
    lv_obj_t *words = lv_obj_get_child(bar, kPercent);
    lv_label_set_text(words, percent);
    const int32_t words_w = Advance(percent);
    const int32_t words_x = glass - dt::kSpacingMd - words_w;
    lv_obj_set_pos(words, words_x, words_y);

    // Right to left by ink: each glyph's ink right edge `step-gap` before the last one's left, the percentage's first — its drawn ink,
    // not its advance: a hyphen's first column is 1 px in, and the clipped label draws nothing left of its own box.
    const lv_area_t words_ink = ui::TextInk(ui::Font(kWords), percent);
    int32_t right = words_x + (words_ink.x1 > 0 ? words_ink.x1 : 0) - dt::kSpacingStepGap;
    auto place = [&](Part part, const lv_image_dsc_t *art, bool show) {
        lv_obj_t *mark = lv_obj_get_child(bar, part);
        if (!show) {
            lv_obj_set_hidden(mark, true);
            return;
        }
        lv_obj_set_hidden(mark, false);
        lv_image_set_src(mark, art);
        const int32_t w = static_cast<int32_t>(art->header.w), h = static_cast<int32_t>(art->header.h);
        lv_obj_set_pos(mark, right - w, (dt::kSpacingStatusBar - h) / 2);
        right -= w + dt::kSpacingStepGap;
    };
    place(kBattery, BatteryArt(status), true);
    place(kWifi, WifiArt(status.wifi), true);
    place(kStar, &widgets_mark_glyph_status_star, status.gemini_ready);
    place(kPower, &widgets_mark_glyph_status_power, status.powering_off);
    // The sleep mark takes the power mark's place and never shows with it: power-off wins if both are set.
    place(kSleep, &widgets_mark_glyph_status_sleep, status.asleep && !status.powering_off);
}

}  // namespace widgets
