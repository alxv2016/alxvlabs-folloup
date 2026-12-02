#include "home.h"

#include <cstdio>
#include <cstring>

#include "design_tokens.h"
#include "esp_random.h"
#include "footer.h"
#include "greeting_rules.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace folloup::home {
namespace dt = design_tokens;

namespace {

// The rows, in the old firmware's order, each the route it opens once that screen is built (FOLLOUP_UI_PORT §2).
struct RowDef {
    const char *title;
    const char *route;
};
constexpr RowDef kRows[] = {{"Follow-ups", "followups"}, {"Summaries", "summary"}, {"Vibe check", "vibe-check"},
                            {"Notes", "notes"},          {"To-dos", "todos"}};
constexpr size_t kRowCount = sizeof(kRows) / sizeof(kRows[0]);

struct Parts {
    lv_obj_t *bar = nullptr;
    lv_obj_t *weekday = nullptr, *rule = nullptr, *date = nullptr, *date_unset = nullptr;
    lv_obj_t *greeting_box = nullptr, *greeting = nullptr, *star = nullptr;
    lv_obj_t *middle = nullptr;
    lv_obj_t *tracker = nullptr, *tracker_label = nullptr, *tracker_count = nullptr;
    widgets::ProgressBar progress{};
    lv_obj_t *banner = nullptr;
    lv_obj_t *rows[kRowCount] = {};
    lv_obj_t *footer = nullptr;
};
Parts s;

// A plain container: no style, no scrolling, no touch.
lv_obj_t *Plain(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_clickable(obj, false);
    return obj;
}

// One line in `role`, its box the role's line box, as wide as its words.
lv_obj_t *Words(lv_obj_t *parent, ui::Type role, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, ui::Font(role), 0);
    lv_obj_set_style_text_color(label, ui::Level(dt::kColorTextPrimary), 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_width(label, LV_SIZE_CONTENT);
    ui::FitLineBox(label, role);
    return label;
}

int32_t Advance(ui::Type role, const char *text)
{
    lv_point_t size;
    lv_text_get_size(&size, text, ui::Font(role), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

int32_t ContentWidth(lv_obj_t *obj)
{
    return lv_display_get_horizontal_resolution(lv_obj_get_display(obj)) - 2 * dt::kSpacingMd;
}

const lv_image_dsc_t &StarArt()
{
    return *static_cast<const lv_image_dsc_t *>(lv_image_get_src(s.star));
}

// The greeting wraps in the content's width less the star and the gap before it, so the star always stands after the last line.
int32_t GreetingWidth()
{
    return ContentWidth(s.greeting) - dt::kSpacingSm - static_cast<int32_t>(StarArt().header.w);
}

int32_t GreetingLineSpace()
{
    const int32_t spare = ui::LineBox(ui::Type::kHeadline) - lv_font_get_line_height(ui::Font(ui::Type::kHeadline));
    return spare > 0 ? spare : 0;
}

bool FitsTwoLines(const char *text)
{
    return Lines(ui::Font(ui::Type::kHeadline), GreetingLineSpace(), text, GreetingWidth()) <= kMaxGreetingLines;
}

void OpenRow(lv_event_t *e)
{
    const char *route = static_cast<const char *>(lv_event_get_user_data(e));
    // A row opens its screen once that screen is built; until then it is a stop that ticks and opens nothing.
    if (router::FindRoute(route) != nullptr) {
        router::GoToRoute(route);
    }
}

void SetDate(const HomeData &data)
{
    if (!data.date_set) {
        lv_obj_set_hidden(s.weekday, true);
        lv_obj_set_hidden(s.rule, true);
        lv_obj_set_hidden(s.date, true);
        lv_obj_set_hidden(s.date_unset, false);
        return;
    }
    lv_obj_set_hidden(s.date_unset, true);
    for (lv_obj_t *part : {s.weekday, s.rule, s.date}) {
        lv_obj_set_hidden(part, false);
    }
    // "Sunday — Nov 29, 2026", the old form: the weekday, a 24 px rule for the dash, the date, `sm` between them.
    lv_label_set_text(s.weekday, data.weekday);
    lv_label_set_text(s.date, data.date);
    const int32_t line = ui::LineBox(ui::Type::kCaption);
    const int32_t rule_x = Advance(ui::Type::kCaption, data.weekday) + dt::kSpacingSm;
    lv_obj_set_pos(s.rule, rule_x, (line - dt::kSpacingStrokeHairline) / 2);
    lv_obj_set_pos(s.date, rule_x + dt::kSpacingLg + dt::kSpacingSm, 0);
}

void SetTracker(const HomeData &data)
{
    char count[32];
    if (data.todos_total > 0) {
        std::snprintf(count, sizeof count, "%d of %d done", data.todos_done, data.todos_total);
    } else {
        std::snprintf(count, sizeof count, "No to-dos yet");
    }
    lv_label_set_text(s.tracker_count, count);
    lv_obj_align(s.tracker_count, LV_ALIGN_TOP_RIGHT, 0, dt::kSpacingProgress + dt::kSpacingXs);
    widgets::SetProgress(s.progress, data.todos_total > 0 ? data.todos_done * 100 / data.todos_total : 0);
}

}  // namespace

void SetGreeting(size_t index)
{
    const char *text = kGreetings[index < kGreetingCount ? index : 0];
    const ui::Type role = ui::Type::kHeadline;
    lv_label_set_text(s.greeting, text);
    lv_obj_set_width(s.greeting, GreetingWidth());
    lv_obj_update_layout(s.greeting);
    // The star: `sm` after the last line's last letter, centred on the cap height of that line (TextInk of a capital), never on
    // the line box.
    uint32_t letters = 0, last_letter = 0;
    const char *tail = text;
    for (const char *p = text; *p != '\0'; ++p) {
        if ((static_cast<uint8_t>(*p) & 0xC0) != 0x80) {
            last_letter = letters++;
            tail = p;
        }
    }
    lv_point_t at = {0, 0};
    lv_label_get_letter_pos(s.greeting, last_letter, &at);
    uint32_t cp = static_cast<uint8_t>(*tail);  // the last letter, decoded from UTF-8, for its advance
    if (cp >= 0xE0) {
        cp = ((cp & 0x0F) << 12) | ((static_cast<uint8_t>(tail[1]) & 0x3F) << 6) | (static_cast<uint8_t>(tail[2]) & 0x3F);
    } else if (cp >= 0xC0) {
        cp = ((cp & 0x1F) << 6) | (static_cast<uint8_t>(tail[1]) & 0x3F);
    }
    const lv_font_t *font = ui::Font(role);
    const int32_t line_box = ui::LineBox(role);
    const int32_t lines = Lines(font, GreetingLineSpace(), text, GreetingWidth());
    const lv_area_t cap = ui::TextInk(font, "H");
    const int32_t pad_top = lv_obj_get_style_pad_top(s.greeting, LV_PART_MAIN);
    const int32_t line_top = (lines - 1) * line_box;
    const int32_t star_h = static_cast<int32_t>(StarArt().header.h);
    lv_obj_refresh_self_size(s.greeting_box);  // one line or two: the blocks under it move
    lv_obj_set_pos(s.star, at.x + lv_font_get_glyph_width(font, cp, 0) + dt::kSpacingSm,
                   line_top + pad_top + (cap.y1 + cap.y2 + 1) / 2 - star_h / 2);
}

void Apply(const HomeData &data, const widgets::DeviceStatus &status)
{
    widgets::SetStatusBar(s.bar, status);
    SetDate(data);
    SetTracker(data);
    const bool banner = data.banner != Banner::kNone;
    if (banner) {
        widgets::SetBannerWords(s.banner, data.banner == Banner::kNoCard ? "No SD card"
                                                                         : "A fresh page, waiting for your ideas");
        lv_obj_set_hidden(s.banner, false);
        lv_obj_set_hidden(s.tracker, true);
    } else {
        lv_obj_set_hidden(s.banner, true);
        lv_obj_set_hidden(s.tracker, false);
    }
    lv_obj_refresh_self_size(s.middle);  // LVGL does not measure a container again when a child hides or shows
    widgets::SetMenuRowCount(s.rows[0], data.followups);
    widgets::SetMenuRowCount(s.rows[3], data.notes);
    widgets::SetMenuRowCount(s.rows[4], data.todos);
    // The mic says what is true: with no card recording cannot happen.
    SetFooterMic(s.footer, data.banner == Banner::kNoCard ? widgets::MicState::kUnavailable : widgets::MicState::kReady);
    if (data.greeting >= 0) {
        SetGreeting(static_cast<size_t>(data.greeting));
    }
}

void Build(lv_obj_t *root)
{
    s = Parts{};
    const int32_t w = ContentWidth(root);

    s.bar = widgets::MakeStatusBar(root);

    // The content: one column `spacing.md` in from the glass's sides and `spacing.xl` under the bar, every block on the old firmware's
    // own distances — 4 under the date, 48 over the tracker, and the rows' first `sm` and half a step gap under it.
    lv_obj_t *content = Plain(root);
    lv_obj_set_width(content, lv_pct(100));
    lv_obj_set_flex_grow(content, 1);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_hor(content, dt::kSpacingMd, 0);  // token-exception: 16, not `edge` (DESIGN → Exceptions → The port's side margin)
    lv_obj_set_style_pad_top(content, dt::kSpacingXl, 0);

    // The date line: one row, the weekday and the date with a rule between, or the words that say it is not set.
    lv_obj_t *date_row = Plain(content);
    lv_obj_set_size(date_row, lv_pct(100), ui::LineBox(ui::Type::kCaption));
    s.weekday = Words(date_row, ui::Type::kCaption, "");
    s.rule = Plain(date_row);
    lv_obj_set_size(s.rule, dt::kSpacingLg, dt::kSpacingStrokeHairline);
    lv_obj_set_style_bg_color(s.rule, ui::Level(dt::kColorTextPrimary), 0);
    lv_obj_set_style_bg_opa(s.rule, LV_OPA_COVER, 0);
    s.date = Words(date_row, ui::Type::kCaption, "");
    s.date_unset = Words(date_row, ui::Type::kCaption, "Date not set");

    // The greeting in `headline`, wrapped short of the star; one line or two.
    s.greeting_box = Plain(content);
    lv_obj_set_size(s.greeting_box, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_margin_top(s.greeting_box, dt::kSpacingXs, 0);
    s.greeting = ui::NewLabel(s.greeting_box, ui::Type::kHeadline, "");
    ui::FitLineBox(s.greeting, ui::Type::kHeadline);
    s.star = widgets::MakeGlyphImage(s.greeting_box, widgets::Glyph::kStar);

    // The tracker, or the banner in its place.
    s.middle = Plain(content);
    lv_obj_set_size(s.middle, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_margin_top(s.middle, dt::kSpacing2xl, 0);
    s.tracker = Plain(s.middle);
    lv_obj_set_size(s.tracker, lv_pct(100), dt::kSpacingProgress + dt::kSpacingXs + ui::LineBox(ui::Type::kCaption));
    s.progress = widgets::MakeProgressBar(s.tracker, w);
    s.tracker_label = Words(s.tracker, ui::Type::kCaption, "To-dos");
    lv_obj_set_pos(s.tracker_label, 0, dt::kSpacingProgress + dt::kSpacingXs);
    s.tracker_count = Words(s.tracker, ui::Type::kCaption, "");
    s.banner = widgets::MakeBanner(s.middle, w, "");

    // The five rows.
    lv_obj_t *list = widgets::MakeMenuList(content);
    lv_obj_set_style_margin_top(list, dt::kSpacingMd, 0);
    for (size_t i = 0; i < kRowCount; ++i) {
        s.rows[i] = widgets::AddMenuRow(list, kRows[i].title, OpenRow, const_cast<char *>(kRows[i].route));
    }

    // Home's own Home tile is not a tick: pressed on Home it clears the glass with a full refresh (the footer's OnHome). That frame is the
    // answer, so the tile of the screen the person is on, this one too, draws no pressed look (DESIGN → Components → States → Pressed).
    s.footer = MakeFooter(root, Here::kNone);
    router::NoPressedLook(widgets::NavFooterTile(s.footer, static_cast<size_t>(Here::kHome)));

    SetGreeting(0);
    Apply(Home(), Status());
}

void Enter()
{
    const HomeData &data = Home();
    if (data.greeting < 0) {
        SetGreeting(PickGreeting(esp_random(), FitsTwoLines));
    }
}

lv_obj_t *Footer() { return s.footer; }
lv_obj_t *Row(size_t index) { return index < kRowCount ? s.rows[index] : nullptr; }
lv_obj_t *Greeting() { return s.greeting; }

}  // namespace folloup::home
