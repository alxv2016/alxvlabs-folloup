#include "internal/hard_shape.h"

#include <cstring>

namespace widgets::detail {
namespace {

// The descriptor and its bits in one block, so one free ends both.
struct Mask {
    lv_image_dsc_t dsc;
    uint8_t bits[1];
};

void FreeMask(lv_event_t *e)
{
    lv_free(lv_event_get_user_data(e));
}

}  // namespace

// The halo an anti-aliased rounded fill leaves where its edge meets a dither is 1 to 2 px of white; a one-bit mask has
// none. The banner's shape and the white disc in it are two such masks (banner.cpp). On the host render, home_lvgl_test
// finds no pixel off the dither between the disc and the words and nothing outside the shape but white, on both
// refreshes; hard_shape_lvgl_test holds the mask itself.
lv_obj_t *MakeHardShape(lv_obj_t *parent, int32_t w, int32_t h, lv_color_t colour, InsideFn inside, const void *ctx)
{
    const int32_t stride = (w + 7) / 8;
    const size_t bytes = static_cast<size_t>(stride) * static_cast<size_t>(h);
    Mask *mask = static_cast<Mask *>(lv_malloc(sizeof(Mask) + bytes));
    if (mask == nullptr) {
        return nullptr;
    }
    std::memset(mask, 0, sizeof(Mask) + bytes);
    for (int32_t j = 0; j < h; ++j) {
        for (int32_t i = 0; i < w; ++i) {
            if (inside(2 * i + 1, 2 * j + 1, ctx)) {
                mask->bits[static_cast<size_t>(j) * static_cast<size_t>(stride) + static_cast<size_t>(i / 8)] |=
                    static_cast<uint8_t>(0x80 >> (i % 8));
            }
        }
    }
    mask->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    mask->dsc.header.cf = LV_COLOR_FORMAT_A1;
    mask->dsc.header.w = static_cast<uint32_t>(w);
    mask->dsc.header.h = static_cast<uint32_t>(h);
    mask->dsc.header.stride = static_cast<uint32_t>(stride);
    mask->dsc.data_size = static_cast<uint32_t>(bytes);
    mask->dsc.data = mask->bits;

    lv_obj_t *image = lv_image_create(parent);
    lv_image_set_src(image, &mask->dsc);
    lv_obj_set_clickable(image, false);
    lv_obj_set_style_image_recolor(image, colour, 0);
    lv_obj_set_style_image_recolor_opa(image, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(image, FreeMask, LV_EVENT_DELETE, mask);
    lv_obj_set_pos(image, 0, 0);
    return image;
}

}  // namespace widgets::detail
