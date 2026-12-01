#include "widgets/art.h"

#include <cstddef>

#include "design_tokens.h"
#include "internal/base.h"

extern "C" {
extern const lv_image_dsc_t *const widgets_art_welcome[6][4];
extern const lv_image_dsc_t *const widgets_art_logo_followup;
extern const lv_image_dsc_t *const widgets_art_logo_followup_half;
}

namespace widgets {
namespace dt = design_tokens;

namespace {
constexpr int kStrips = 4;

const lv_image_dsc_t *LogoOf(Logo logo)
{
    return logo == Logo::kFollowUp ? widgets_art_logo_followup : widgets_art_logo_followup_half;
}

// A picture of one bit: solid `text-primary` wherever a bit is set, and the page where it is not.
lv_obj_t *MakePicture(lv_obj_t *parent, const lv_image_dsc_t *art)
{
    lv_obj_t *image = lv_image_create(parent);
    lv_image_set_src(image, art);
    lv_obj_set_clickable(image, false);
    lv_obj_set_style_image_recolor(image, ui::Level(dt::kColorTextPrimary), 0);
    lv_obj_set_style_image_recolor_opa(image, LV_OPA_COVER, 0);
    return image;
}
}  // namespace

lv_obj_t *MakeLogo(lv_obj_t *parent, Logo logo)
{
    return MakePicture(parent, LogoOf(logo));
}

lv_point_t LogoSize(Logo logo)
{
    const lv_image_dsc_t *art = LogoOf(logo);
    return {static_cast<int32_t>(art->header.w), static_cast<int32_t>(art->header.h)};
}

lv_point_t IllustrationSize(Illustration illustration)
{
    const lv_image_dsc_t *const *strips = widgets_art_welcome[static_cast<size_t>(illustration)];
    int32_t height = 0;
    for (int s = 0; s < kStrips; ++s) {
        height += static_cast<int32_t>(strips[s]->header.h);
    }
    return {static_cast<int32_t>(strips[0]->header.w), height};
}

lv_obj_t *MakeIllustration(lv_obj_t *parent, Illustration illustration)
{
    const lv_point_t size = IllustrationSize(illustration);
    lv_obj_t *box = detail::Bare(parent);
    lv_obj_set_size(box, size.x, size.y);
    int32_t y = 0;
    for (int s = 0; s < kStrips; ++s) {
        const lv_image_dsc_t *strip = widgets_art_welcome[static_cast<size_t>(illustration)][s];
        lv_obj_set_pos(MakePicture(box, strip), 0, y);
        y += static_cast<int32_t>(strip->header.h);
    }
    return box;
}

}  // namespace widgets
