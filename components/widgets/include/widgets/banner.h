// The first-capture banner: a one-bit shape in the light dither — a semicircle at the left, `rounded.md` at the right — a white
// disc in it with the task-start glyph, and words in `caption` with the keyline. It says one thing and is no control: no stop,
// no press (DESIGN → Components → The kit).

#pragma once

#include <cstdint>

#include "lvgl.h"

namespace widgets {

// A banner `width` wide and `spacing.banner` high, in its parent's flow. Its edge is a hard edge: no pixel of the shape is anti-aliased, so
// none blends the dither to white, and the disc is a one-bit circle, `spacing.banner-disc` across, `spacing.sm` in from the end. The
// words wrap beside the disc, `spacing.md` from it, and stand centred on the banner's height.
lv_obj_t *MakeBanner(lv_obj_t *parent, int32_t width, const char *words);
void SetBannerWords(lv_obj_t *banner, const char *words);

}  // namespace widgets
