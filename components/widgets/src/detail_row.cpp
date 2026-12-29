#include "widgets/detail_row.h"

#include "design_tokens.h"
#include "internal/base.h"

namespace widgets {
namespace dt = design_tokens;

// The deck's detail row is a 16 px name over an 18 px value, padded 6, 55 high, as its source reads; × 1.416 that is 78
// (widgets.h gives the rule). FolloUp's is 84 for a line each: `sm` 8 + a `caption` line box 32 + a `label` line box 36
// + `sm` 8 (tests/host/row_centring_lvgl_test.cpp measures it). The height is no DESIGN.md token of its own, by the
// person's choice (2026-12-28): it is that sum, and lives here. Each wraps on its line boxes (ui::FitLineBox), so a row
// of a name lines and b value lines is 8 + 32 a + 36 b + 8.
DetailRow MakeDetailRow(lv_obj_t *parent, const char *name, const char *value)
{
    DetailRow row{};
    row.root = detail::Bare(parent);
    lv_obj_set_size(row.root, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row.root, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_hor(row.root, dt::kSpacingMd, 0);
    lv_obj_set_style_pad_ver(row.root, dt::kSpacingSm, 0);
    lv_obj_set_style_pad_row(row.root, 0, 0);  // the two lines meet: 8 + 32 + 36 + 8 = 84 for a line each
    // Both wrap and are never cut: a detail row is never focused, so no press is left to show the rest (DESIGN → Components).
    row.label = detail::Words(row.root, ui::Type::kCaption, name, true);
    row.value = detail::Words(row.root, ui::Type::kLabel, value, false);
    return row;
}

void SetDetailRow(const DetailRow &row, const char *value)
{
    lv_label_set_text(row.value, value);
}

}  // namespace widgets
