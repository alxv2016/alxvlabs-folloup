#include "widgets/banner.h"

#include "design_tokens.h"
#include "internal/base.h"
#include "internal/hard_shape.h"
#include "internal/marks.h"
#include "widgets/wrap.h"

namespace widgets {
namespace dt = design_tokens;

namespace {

// The banner's children, in the order they are made.
enum Part : uint32_t { kShape, kDisc, kIcon, kWords };

struct ShapeCtx {
    int32_t w, h;
};

// The semicircle at the left (`rounded.full` on the height) and `rounded.md` corners at the right, in doubled coordinates.
bool InsideBanner(int32_t x, int32_t y, const void *ctx)
{
    const ShapeCtx &s = *static_cast<const ShapeCtx *>(ctx);
    const int32_t r = s.h / 2, rr = dt::kRoundedMd;
    if (x < 2 * r) {
        return (x - 2 * r) * (x - 2 * r) + (y - 2 * r) * (y - 2 * r) <= 4 * r * r;
    }
    if (x > 2 * (s.w - rr)) {
        const int32_t dx = x - 2 * (s.w - rr);
        const int32_t dy = y < 2 * rr ? 2 * rr - y : (y > 2 * (s.h - rr) ? y - 2 * (s.h - rr) : 0);
        return dx * dx + dy * dy <= 4 * rr * rr;
    }
    return true;
}

bool InsideDisc(int32_t x, int32_t y, const void *ctx)
{
    const int32_t d = *static_cast<const int32_t *>(ctx);  // the diameter
    return (x - d) * (x - d) + (y - d) * (y - d) <= d * d;
}

constexpr int32_t WordsX()
{
    return dt::kSpacingSm + dt::kSpacingBannerDisc + dt::kSpacingMd;  // after the disc, `md` clear of it
}

}  // namespace

void SetBannerWords(lv_obj_t *banner, const char *words)
{
    lv_obj_t *label = lv_obj_get_child(banner, kWords);
    SetWrappedWords(label, words);
    ui::FitLineBox(label, ui::Type::kCaption);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, WordsX(), 0);
}

lv_obj_t *MakeBanner(lv_obj_t *parent, int32_t width, const char *words)
{
    const int32_t kDisc = dt::kSpacingBannerDisc;
    const ShapeCtx shape_ctx = {width, dt::kSpacingBanner};  // read while the masks are made, then not again
    lv_obj_t *banner = detail::Bare(parent);
    lv_obj_set_size(banner, width, dt::kSpacingBanner);
    // A shape is null when its mask cannot be allocated: the banner then goes without that part, and without the keyline round its words that
    // the shape carries, and draws the rest.
    lv_obj_t *shape = detail::MakeHardShape(banner, width, dt::kSpacingBanner, ui::Fill(dt::kColorBand), InsideBanner, &shape_ctx);
    lv_obj_t *disc = detail::MakeHardShape(banner, kDisc, kDisc, ui::Level(dt::kColorBackground), InsideDisc, &kDisc);
    const int32_t disc_x = dt::kSpacingSm, disc_y = (dt::kSpacingBanner - kDisc) / 2;
    if (disc != nullptr) {
        lv_obj_set_pos(disc, disc_x, disc_y);
    }
    lv_obj_t *icon = lv_image_create(banner);  // the glyph on the white disc: no keyline on white
    lv_image_set_src(icon, &widgets_mark_glyph_task_start);
    lv_obj_set_clickable(icon, false);
    lv_obj_set_style_image_recolor(icon, ui::Level(dt::kColorTextPrimary), 0);
    lv_obj_set_style_image_recolor_opa(icon, LV_OPA_COVER, 0);
    lv_obj_set_pos(icon, disc_x + (kDisc - static_cast<int32_t>(widgets_mark_glyph_task_start.header.w)) / 2,
                   disc_y + (kDisc - static_cast<int32_t>(widgets_mark_glyph_task_start.header.h)) / 2);
    // The words, wrapped beside the disc, `md` from it and `sm` short of the end; the line step is the font's own, as the old's.
    const int32_t words_x = WordsX();
    lv_obj_t *label = lv_label_create(banner);
    lv_label_set_text(label, words);
    lv_obj_set_style_text_font(label, ui::Font(ui::Type::kCaption), 0);
    lv_obj_set_style_text_color(label, ui::Level(dt::kColorTextPrimary), 0);
    lv_obj_set_style_text_line_space(label, 0, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(label, width - dt::kSpacingSm - words_x);
    SetWrappedWords(label, words);
    ui::FitLineBox(label, ui::Type::kCaption);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, words_x, 0);
    if (shape != nullptr) {
        ui::AddKeyline(label, shape);  // words on the banner's light dither: the keyline
    }
    return banner;
}

}  // namespace widgets
