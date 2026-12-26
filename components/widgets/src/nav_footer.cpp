#include "widgets/nav_footer.h"

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/marks.h"
#include "router/router.h"
#include "widgets/icon_button.h"

namespace widgets {
namespace dt = design_tokens;

namespace {

// The footer's children: the mic's box, then the five tiles.
enum Part : uint32_t { kMic, kFirstTile };

}  // namespace

lv_obj_t *MakeNavFooter(lv_obj_t *parent, const NavItem (&items)[kNavItems], int here)
{
    lv_obj_t *footer = detail::Bare(parent);
    lv_obj_set_size(footer, lv_pct(100), dt::kSpacingFooter);
    ui::LetRingOut(footer);  // a ring reaches the glass's edge side to side

    // The mic: a status glyph in a target-sized box at the left margin; no focus, no press, no hit.
    lv_obj_t *mic = detail::Bare(footer);
    lv_obj_set_size(mic, dt::kSpacingTarget, dt::kSpacingTarget);
    lv_obj_set_style_radius(mic, dt::kRoundedLg, 0);
    lv_obj_set_pos(mic, dt::kSpacingMd, (dt::kSpacingFooter - dt::kSpacingTarget) / 2);
    lv_obj_t *glyph = lv_image_create(mic);
    lv_obj_set_clickable(glyph, false);
    lv_obj_set_style_image_recolor_opa(glyph, LV_OPA_COVER, 0);

    const int32_t glass = lv_display_get_horizontal_resolution(lv_obj_get_display(parent));
    const int32_t first = glass - dt::kSpacingMd - static_cast<int32_t>(kNavItems) * dt::kSpacingTarget -
                          static_cast<int32_t>(kNavItems - 1) * dt::kSpacingSm;
    for (size_t i = 0; i < kNavItems; ++i) {
        lv_obj_t *tile = MakeIconButton(footer, items[i].action, ButtonVariant::kChrome, items[i].words);
        lv_obj_set_pos(tile, first + static_cast<int32_t>(i) * (dt::kSpacingTarget + dt::kSpacingSm),
                       (dt::kSpacingFooter - dt::kSpacingTarget) / 2);
        if (static_cast<int>(i) != here && items[i].on_click != nullptr) {
            lv_obj_add_event_cb(tile, items[i].on_click, LV_EVENT_CLICKED, items[i].user);
        } else {
            router::NoPressedLook(tile);  // the screen the person is on, or a tile with no screen yet: the tick alone (DESIGN → Components → States → Pressed)
        }
    }
    SetNavFooterMic(footer, MicState::kReady);
    return footer;
}

void SetNavFooterMic(lv_obj_t *footer, MicState state)
{
    lv_obj_t *mic = lv_obj_get_child(footer, kMic);
    lv_obj_t *glyph = lv_obj_get_child(mic, 0);
    const bool slashed = state == MicState::kUnavailable || state == MicState::kMuted;
    const lv_image_dsc_t *art = slashed ? &widgets_mark_glyph_mic_slashed : &widgets_mark_glyph_mic;
    lv_image_set_src(glyph, art);
    const bool recording = state == MicState::kRecording;
    // Recording is the kit's 64 px icon-button tile, `rounded.lg` and `surface-chosen`, with the microphone knocked out of it, in the mic's own place; ready and
    // unavailable are black on the white glass. It stays a status: no focus, no press, no ring (DESIGN → Components → The kit → Global footer).
    lv_obj_set_style_bg_color(mic, ui::Level(dt::kColorSurfaceChosen), 0);
    lv_obj_set_style_bg_opa(mic, recording ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_image_recolor(glyph, ui::Level(recording ? dt::kColorTextOnFill : dt::kColorTextPrimary), 0);
    lv_obj_set_pos(glyph, (dt::kSpacingTarget - static_cast<int32_t>(art->header.w)) / 2,
                   (dt::kSpacingTarget - static_cast<int32_t>(art->header.h)) / 2);
    // The mic's accessible name, for a tool: never drawn, since the device has no screen reader and words on the glass do not stand in for one.
    lv_obj_set_user_data(mic, const_cast<char *>(MicName(state)));
}

const char *MicName(MicState state)
{
    switch (state) {
    case MicState::kRecording: return "Recording";
    case MicState::kUnavailable: return "Can\xE2\x80\x99t record: no SD card";
    case MicState::kMuted: return "Can\xE2\x80\x99t record: mic is off";
    case MicState::kReady: break;
    }
    return "Ready to record";
}

const char *NavFooterMicName(lv_obj_t *footer)
{
    return static_cast<const char *>(lv_obj_get_user_data(lv_obj_get_child(footer, kMic)));
}


lv_obj_t *NavFooterTile(lv_obj_t *footer, size_t index)
{
    return index < kNavItems ? lv_obj_get_child(footer, static_cast<int32_t>(kFirstTile + index)) : nullptr;
}

}  // namespace widgets
