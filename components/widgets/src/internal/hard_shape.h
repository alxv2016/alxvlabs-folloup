// A one-bit shape drawn as an A1 image, recoloured: its edge is a hard edge, never anti-aliased, so no edge pixel blends the
// dither under or beside it to white — LVGL blends an anti-aliased fill's edge pixel with its neighbour and the glass reads the
// blend as white, a halo (DESIGN → Elevation & Depth → Dither: a shape whose edge meets a dither inside it is drawn so).
// Private to the widgets component.

#pragma once

#include "lvgl.h"

namespace widgets::detail {

// Whether the pixel whose centre is (x, y) lies inside the shape. Both are DOUBLED — a pixel (i, j)'s centre is (2i + 1, 2j + 1) —
// so a circle's test is exact whole-number arithmetic and no pixel depends on a rounding. `ctx` is the shape's own.
using InsideFn = bool (*)(int32_t x, int32_t y, const void *ctx);

// An image `w` x `h` of `colour` where `inside` says so, in `parent`; at (0, 0), not clickable. The mask is the object's own and goes
// when it does.
lv_obj_t *MakeHardShape(lv_obj_t *parent, int32_t w, int32_t h, lv_color_t colour, InsideFn inside, const void *ctx);

}  // namespace widgets::detail
