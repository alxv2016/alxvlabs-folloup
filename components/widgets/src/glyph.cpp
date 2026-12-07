#include "widgets/glyph.h"

#include "design_tokens.h"
#include "internal/marks.h"
#include "ui.h"

namespace widgets::detail {

const lv_image_dsc_t *GlyphImage(Glyph glyph)
{
    switch (glyph) {
    case Glyph::kBack:     return &widgets_mark_glyph_arrow_back;
    case Glyph::kClose:    return &widgets_mark_glyph_close;
    case Glyph::kPlay:     return &widgets_mark_glyph_play;
    case Glyph::kPause:    return &widgets_mark_glyph_pause;
    case Glyph::kStop:     return &widgets_mark_glyph_stop;
    case Glyph::kSoundOn:  return &widgets_mark_glyph_speaker_on;
    case Glyph::kSoundOff: return &widgets_mark_glyph_speaker_off;
    case Glyph::kCheck:    return &widgets_mark_glyph_check;
    case Glyph::kMic:      return &widgets_mark_glyph_mic;
    case Glyph::kRefresh:  return &widgets_mark_glyph_refresh;
    case Glyph::kEyeOpen:     return &widgets_mark_glyph_eye_on;
    case Glyph::kEyeSlashed:  return &widgets_mark_glyph_eye_off;
    case Glyph::kSettings:    return &widgets_mark_glyph_settings;
    case Glyph::kWifi:        return &widgets_mark_glyph_wifi_setup;
    case Glyph::kTime:        return &widgets_mark_glyph_time;
    case Glyph::kSticky:      return &widgets_mark_glyph_sticky;
    case Glyph::kHome:        return &widgets_mark_glyph_home;
    case Glyph::kMicSlashed:  return &widgets_mark_glyph_mic_slashed;
    case Glyph::kTaskStart:   return &widgets_mark_glyph_task_start;
    case Glyph::kStar:        return &widgets_mark_glyph_star;
    case Glyph::kTranscript:  return &widgets_mark_glyph_transcript;
    case Glyph::kAudio:       return &widgets_mark_glyph_audio;
    case Glyph::kPin:         return &widgets_mark_glyph_pin;
    case Glyph::kPinEmpty:    return &widgets_mark_glyph_pin_empty;
    case Glyph::kStarEmpty:   return &widgets_mark_glyph_star_empty;
    case Glyph::kDelete:      return &widgets_mark_glyph_delete;
    case Glyph::kIdeaEmpty:   return &widgets_mark_glyph_idea_empty;
    case Glyph::kTaskEmpty:   return &widgets_mark_glyph_task_empty;
    case Glyph::kSdCard:      return &widgets_mark_glyph_sd_card;
    case Glyph::kCheckS16:    return &widgets_mark_glyph_check_s16;
    case Glyph::kChevronLeft:  return &widgets_mark_glyph_chevron_left;
    case Glyph::kChevronRight: return &widgets_mark_glyph_chevron_right;
    case Glyph::kNone:     break;
    }
    return nullptr;
}

}  // namespace widgets::detail

namespace widgets {

lv_obj_t *MakeGlyphImage(lv_obj_t *parent, Glyph glyph)
{
    lv_obj_t *image = lv_image_create(parent);
    lv_image_set_src(image, detail::GlyphImage(glyph));
    lv_obj_remove_flag(image, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_image_recolor(image, ui::Level(design_tokens::kColorTextPrimary), 0);
    lv_obj_set_style_image_recolor_opa(image, LV_OPA_COVER, 0);
    return image;
}

}  // namespace widgets
