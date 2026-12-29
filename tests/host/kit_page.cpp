// The UI kit page, a host fixture: every widget of DESIGN.md's kit, live, on one page that scrolls by pixel (DESIGN →
// Exceptions), and a screen with the status line under its title. The screen audit opens both by their routes, and the
// ui-designer reads their frames; no firmware builds this file (FOLLOUP_UI_PORT §6). The list view and the text view on
// the page turn pages, as they do everywhere: a swipe over one is that view's, never the page's. A focused widget comes
// into view at once with its ring, by the theme's ui::ShowWhenFocused — never LVGL's animated scroll, which the glass
// would draw frame by frame.
//
// What it shows, each with a disabled sample where the widget can be disabled (route `kit`, host-only):
//   - buttons and rows: buttons, buttons with a glyph, icon buttons, toggle rows, toggle icon rows, checkbox rows,
//     radio button rows, rows, chips and segments;
//   - progress and choice: progress, step and page dots, radio rows, choice cards and sliders;
//   - lists and text: a paged list view and text view, and Wi-Fi network rows;
//   - overlays: the failed-join dialog, the keyboard opened from two buttons, and dropdowns that open the select sheet
//     — one of three options, one of eight whose last option is two lines, and a disabled one;
//   - pickers and pagers: rollers (Count stops, Hour and Minute go round, the footer unchanged while one is open) and a
//     horizontal pager of chips;
//   - status blocks.
// The carousel has its own screen, Welcome, and the section view its Settings. The keyboard and the dialog here are
// samples with no real outcome, so they sound no outcome: Join with too short a password is a disabled action, which
// gets the tick alone, and a destructive action confirmed gets the press's tick.

#include "kit_page.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "design_tokens.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/widgets.h"

namespace kit_page {
namespace {

namespace dt = design_tokens;
using ui::Type;

// --- The page's frame: its title bar, a content column, Back in the footer ------------------------------------------------

void OnBack(lv_event_t *)
{
    router::Pop();
}

// Starts a screen in the router's root: the glass, its title bar, the status line's band when the screen can get news
// (`news`, DESIGN → Layout → Regions), and a content column, returned.
lv_obj_t *BeginScreen(lv_obj_t *screen, const char *title, bool news = false)
{
    ui::StyleScreen(screen);
    ui::NewTitleBar(screen, title);
    if (news) {
        widgets::MakeStatusLine(screen);
    }
    // a ring reaches 8 px: stops sit 16 apart (DESIGN → Layout → Spacing)
    return widgets::MakeStack(screen, {.side = widgets::SideMargin::kEdge, .top = dt::kSpacingMd, .bottom = dt::kSpacingMd, .gap = dt::kSpacingMd, .fill = true});
}

// The footer: Back last in the focus order, after the screen's own controls, always at the bottom.
lv_obj_t *EndScreen(lv_obj_t *screen)
{
    // Back at `edge`, as the kit's footers stand
    lv_obj_t *footer = widgets::MakeStack(screen, {.row = true, .side = widgets::SideMargin::kEdge});
    lv_obj_set_size(footer, lv_pct(100), dt::kSpacingFooter);
    lv_obj_set_flex_align(footer, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t *back = widgets::MakeButton(footer, "Back", widgets::ButtonVariant::kOutline, 160);
    lv_obj_add_event_cb(back, OnBack, LV_EVENT_CLICKED, nullptr);
    return footer;
}

lv_obj_t *ButtonRow(lv_obj_t *parent)
{
    // neighbours' rings are 8 px each: 16 apart, across and between the wrapped lines
    lv_obj_t *row = widgets::MakeStack(parent, {.row = true, .wrap = true, .gap = dt::kSpacingMd, .rings_out = true});
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    return row;
}

lv_obj_t *HalfButton(lv_obj_t *row, const char *label, bool action, lv_event_cb_t cb, void *data = nullptr)
{
    // 208 wide: a half button holds 10 characters
    const auto variant = action ? widgets::ButtonVariant::kAction : widgets::ButtonVariant::kOutline;
    lv_obj_t *button = widgets::MakeButton(row, label, variant, (dt::kSpacingContent - dt::kSpacingMd) / 2);
    if (cb != nullptr) {
        lv_obj_add_event_cb(button, cb, LV_EVENT_CLICKED, data);
    }
    return button;
}

// A specimen: a column that takes focus for UP and DOWN, ringed, and brought into view at once — LVGL's scroll on focus
// animates, which the glass would draw frame by frame (DESIGN → Exceptions).
void OnSpecimenFocused(lv_event_t *e)
{
    lv_obj_scroll_to_view(lv_event_get_target_obj(e), LV_ANIM_OFF);
}

lv_obj_t *NewSpecimen(lv_obj_t *parent)
{
    lv_obj_t *box = widgets::MakeSpecimenFrame(parent);  // no fill: its corners shape its ring
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);         // a tap takes focus to it, as the keys do
    lv_obj_add_event_cb(box, OnSpecimenFocused, LV_EVENT_FOCUSED, nullptr);
    ui::RingOutside(box);  // outside the box, so the ring never covers the sample
    lv_group_add_obj(lvgl_display::Group(), box);
    return box;
}

// --- The kit -------------------------------------------------------------------------------------------------------------

// A slider's name, a `caption` kept spacing.md above its track (the page's gap) so the ring never touches it, and spacing.xl under
// the track before it (the page's gap and this margin).
lv_obj_t *KitName(lv_obj_t *content, const char *name)
{
    lv_obj_t *label = ui::NewLabel(content, Type::kCaption, name, true);
    widgets::SpaceAbove(label, dt::kSpacingMd);
    return label;
}

// The reason a disabled control is disabled, in words under it.
lv_obj_t *KitReason(lv_obj_t *content, const char *reason)
{
    return ui::NewLabel(content, Type::kCaption, reason, true);
}

// A row of rollers `spacing.sm` apart that divide it between them, and lets the rings out. A focused ring touches the next's and an
// open one overlaps it by 2 px (DESIGN → Exceptions → The rollers side by side).
lv_obj_t *RollerRow(lv_obj_t *parent)
{
    lv_obj_t *row = widgets::MakeStack(parent, {.row = true, .gap = dt::kSpacingSm, .rings_out = true});
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    return row;
}

// A column of controls that sit `gap` apart, spacing.md unless the group steps otherwise, and let their rings out.
lv_obj_t *KitColumn(lv_obj_t *content, int32_t gap = dt::kSpacingMd)
{
    lv_obj_t *column = widgets::MakeStack(content, {.gap = gap, .rings_out = true});
    lv_obj_set_size(column, lv_pct(100), LV_SIZE_CONTENT);
    return column;
}

void OnKitChip(lv_event_t *e)
{
    lv_obj_t *chip = lv_event_get_target_obj(e);
    lv_obj_t *row = lv_obj_get_parent(chip);
    const uint32_t n = lv_obj_get_child_count(row);
    for (uint32_t i = 0; i < n; ++i) {
        lv_obj_t *other = lv_obj_get_child(row, static_cast<int32_t>(i));
        lv_obj_set_state(other, LV_STATE_CHECKED, other == chip);
    }
}

// Step advances the progress bar by ten per cent and the step bar by a step, failing the fourth once, so every state shows.
struct KitProgress {
    widgets::ProgressBar bar;
    widgets::StepBar steps;
    lv_obj_t *dots;
    lv_obj_t *words;
    int tenths;
};
KitProgress s_kit_progress;

void ShowKitProgress()
{
    KitProgress &k = s_kit_progress;
    widgets::SetProgress(k.bar, k.tenths * 10);
    const int step = k.tenths / 2;  // 0 to 5 over the ten presses
    for (int i = 0; i < k.steps.count; ++i) {
        const widgets::StepState state = i < step                     ? widgets::StepState::kDone
                                         : i == step && k.tenths % 2   ? widgets::StepState::kRunning
                                                                       : widgets::StepState::kWaiting;
        widgets::SetStep(k.steps, i, i == 3 && step > 3 ? widgets::StepState::kFailed : state, 500);
    }
    widgets::SetPageDot(k.dots, k.tenths % 5);
    lv_label_set_text_fmt(k.words, "%d%% · step %d of 5%s · page %d of 5", k.tenths * 10, step < 5 ? step + 1 : 5,
                          step > 3 ? " · step 4 failed" : "", k.tenths % 5 + 1);
}

void OnKitStep(lv_event_t *)
{
    s_kit_progress.tenths = (s_kit_progress.tenths + 1) % 11;
    ShowKitProgress();
}

// The paged views' readouts, "Page 2 of 3", in words beside the indicator.
struct KitPaged {
    widgets::ListView list;
    widgets::TextView text;
    lv_obj_t *list_words;
    lv_obj_t *text_words;
};
KitPaged s_kit_paged;

void ShowKitPages(lv_event_t *)
{
    KitPaged &k = s_kit_paged;
    lv_label_set_text_fmt(k.list_words, "Page %d of %d", widgets::ListViewPage(k.list) + 1, widgets::ListViewPages(k.list));
    lv_label_set_text_fmt(k.text_words, "Page %d of %d", widgets::TextViewPage(k.text) + 1, widgets::TextViewPages(k.text));
}

// The kit's keyboard sample, a full-glass overlay over the kit page: what was typed, and the field — the widgets' own text or
// password input fills the keyboard's slot, and the keyboard appends, erases and reads through it. The kit page stays under it,
// so closing the keyboard comes back to the button or field that opened it, and the page's words are set in place.
std::string s_kit_name = "Maple";            // the plain field's text, kept for its next opening; a password is never kept
std::string s_kit_result = "Nothing typed yet.";
// Which keyboard the kit page opened: a name, a password, a number on the pad, or a number limited to digits (the pad's − + . , disabled).
enum class KitKeys : uintptr_t { kName, kPassword, kNumber, kDigits };
bool s_kit_password = false;
bool s_kit_number = false;
std::string s_kit_count = "42";              // the number field's text, kept for its next opening
widgets::TextInput s_kit_input{};            // the field in the keyboard's slot while it is open
lv_obj_t *s_kit_keyboard = nullptr;          // the keyboard's screen while it is open
lv_obj_t *s_kit_result_label = nullptr;      // the kit page's line saying what happened
widgets::TextInput s_kit_named{};            // the kit page's field that shows the kept name

// The field's own button changed the text or its view behind the keyboard's back: the count line reads it again.
void OnKitFieldChanged(lv_event_t *)
{
    widgets::KeyboardTextChanged(s_kit_keyboard);
}

// The keyboard is done, and the kit page is on the glass again: what happened, in words on it.
void KitKeyboardDone(bool accepted, void *)
{
    s_kit_keyboard = nullptr;
    char words[96];
    if (!accepted) {
        std::snprintf(words, sizeof words, "Cancelled; nothing kept.");
    } else if (s_kit_password) {
        std::snprintf(words, sizeof words, "Joined with a password of %u characters.", static_cast<unsigned>(std::strlen(widgets::InputText(s_kit_input))));
    } else if (s_kit_number) {
        s_kit_count = widgets::InputText(s_kit_input);
        std::snprintf(words, sizeof words, "Number is %s.", s_kit_count.c_str());
    } else {
        s_kit_name = widgets::InputText(s_kit_input);
        std::snprintf(words, sizeof words, "Name is %s.", s_kit_name.c_str());
        widgets::SetInputText(s_kit_named, s_kit_name.c_str());
    }
    s_kit_result = words;
    lv_label_set_text(s_kit_result_label, s_kit_result.c_str());
}

// The kit page's OnExit: a keyboard over it was closed with no answer first (a screen change dismisses the overlays), so the
// page forgets it here as well as in KitKeyboardDone.
void LeaveKit(void *)
{
    s_kit_keyboard = nullptr;
}

void OnKitKeyboard(lv_event_t *e)
{
    const KitKeys keys = static_cast<KitKeys>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
    s_kit_password = keys == KitKeys::kPassword;
    s_kit_number = keys == KitKeys::kNumber || keys == KitKeys::kDigits;
    widgets::KeyboardConfig config{};
    config.title = s_kit_number ? "How many" : s_kit_password ? "Join HomeNet" : "Device name";
    config.min_length = s_kit_password ? 8 : 0;
    config.max_length = s_kit_number ? 6 : 63;
    config.action = s_kit_password ? "Join" : "Save";
    config.kind = s_kit_number ? widgets::KeyboardKind::kNumberPad : widgets::KeyboardKind::kText;
    config.digits_only = keys == KitKeys::kDigits;
    config.done = KitKeyboardDone;
    const widgets::Keyboard keyboard = widgets::OpenKeyboard(config);
    if (keyboard.screen == nullptr) {
        return;
    }
    s_kit_keyboard = keyboard.screen;
    // The real field in the keyboard's slot, the keyboard's target; the field is the walk's first stop and its button the second, and the field says when the
    // eye or the cross changed what the keyboard shows.
    s_kit_input = s_kit_password ? widgets::MakePasswordInput(keyboard.field_slot, "Type the password", dt::kSpacingContent, true)
                                 : widgets::MakeTextInput(keyboard.field_slot, "Add a name", dt::kSpacingContent, true);
    if (s_kit_number) {
        widgets::SetInputText(s_kit_input, s_kit_count.c_str());
    } else if (!s_kit_password) {
        widgets::SetInputText(s_kit_input, s_kit_name.c_str());
    }
    lv_obj_add_event_cb(s_kit_input.field, OnKitFieldChanged, LV_EVENT_VALUE_CHANGED, nullptr);
    widgets::SetKeyboardTarget(keyboard, widgets::InputKeyboardTarget(s_kit_input));
    widgets::KeyboardJoinField(keyboard, s_kit_input.field, s_kit_input.button);
}

// The kit's real dialog: a destructive one, so it opens on Cancel; what was answered, in words under its button.
lv_obj_t *s_kit_dialog_label = nullptr;

void KitDialogDone(bool accepted, void *)
{
    lv_label_set_text(s_kit_dialog_label, accepted ? "Deleted." : "Kept.");
}

void OnKitDialog(lv_event_t *)
{
    widgets::DialogConfig config{};
    config.title = "Delete this note?";
    config.message = "It goes from the device and the card.";
    config.action = "Delete";
    config.cancel = "Cancel";
    config.destructive = true;
    config.done = KitDialogDone;
    widgets::OpenDialog(config);
}

// The kit page is built a part at a time, in reading order: each part adds its headings and widgets to `content`, so
// the widgets and their focus stops come in the order the page shows them.
void KitButtons(lv_obj_t *content)
{
    widgets::MakeSectionHeading(content, "Buttons");
    lv_obj_t *stack = KitColumn(content);
    widgets::MakeButton(stack, "Record", widgets::ButtonVariant::kAction, dt::kSpacingButtonWidth);
    widgets::MakeButton(stack, "Later", widgets::ButtonVariant::kTonal, dt::kSpacingButtonWidth);
    widgets::MakeButton(stack, "Skip", widgets::ButtonVariant::kOutline, dt::kSpacingButtonWidth);
    widgets::MakeButton(stack, "Undo", widgets::ButtonVariant::kGhost, dt::kSpacingButtonWidth);
    lv_obj_add_state(widgets::MakeButton(stack, "Delete", widgets::ButtonVariant::kAction, dt::kSpacingButtonWidth),
                     LV_STATE_DISABLED);
    KitReason(content, "Nothing to delete");
    widgets::MakeSectionHeading(content, "Compact buttons");
    lv_obj_t *compact = ButtonRow(content);
    widgets::MakeButton(compact, "Save", widgets::ButtonVariant::kAction);
    widgets::MakeButton(compact, "Later", widgets::ButtonVariant::kTonal);
    widgets::MakeButton(compact, "Skip", widgets::ButtonVariant::kOutline);
    widgets::MakeButton(compact, "Undo", widgets::ButtonVariant::kGhost);

    // A glyph before the words: each in its button's ink, the half button's widest with one 7 characters; disabled, the
    // glyph is `text-disabled` with the words.
    widgets::MakeSectionHeading(content, "Buttons with a glyph");
    lv_obj_t *glyphs = KitColumn(content);
    widgets::MakeButton(glyphs, "Record", widgets::ButtonVariant::kAction, dt::kSpacingButtonWidth, widgets::Glyph::kMic);
    widgets::MakeButton(glyphs, "Play", widgets::ButtonVariant::kTonal, dt::kSpacingButtonWidth, widgets::Glyph::kPlay);
    widgets::MakeButton(glyphs, "Back", widgets::ButtonVariant::kOutline, dt::kSpacingButtonWidth, widgets::Glyph::kBack);
    lv_obj_add_state(widgets::MakeButton(glyphs, "Record", widgets::ButtonVariant::kAction, dt::kSpacingButtonWidth,
                                         widgets::Glyph::kMic),
                     LV_STATE_DISABLED);
    // Between two blocks, the reason is nearer the button it explains: `item` over it, `group` under it.
    widgets::SpaceBelow(KitReason(content, "No card to record to"), dt::kSpacingGroup - dt::kSpacingItem);
    lv_obj_t *glyph_compact = ButtonRow(content);
    widgets::MakeButton(glyph_compact, "Save", widgets::ButtonVariant::kAction, 0, widgets::Glyph::kCheck);
    widgets::MakeButton(glyph_compact, "Retry", widgets::ButtonVariant::kTonal, 0, widgets::Glyph::kRefresh);
    widgets::MakeButton(glyph_compact, "Refresh", widgets::ButtonVariant::kOutline, (dt::kSpacingContent - dt::kSpacingMd) / 2,
                        widgets::Glyph::kRefresh);  // a half button's widest word beside a glyph

    // The icon button (DESIGN → Exceptions): no word on the glass, its action words kept for the host tests
    // alone; the four variants, then all four disabled.
    widgets::MakeSectionHeading(content, "Icon buttons");
    lv_obj_t *icons = ButtonRow(content);
    widgets::MakeIconButton(icons, widgets::IconAction::kPlay, widgets::ButtonVariant::kAction, "Play");
    widgets::MakeIconButton(icons, widgets::IconAction::kPause, widgets::ButtonVariant::kTonal, "Pause");
    widgets::MakeIconButton(icons, widgets::IconAction::kBack, widgets::ButtonVariant::kOutline, "Go back");
    widgets::MakeIconButton(icons, widgets::IconAction::kClose, widgets::ButtonVariant::kGhost, "Close");
    lv_obj_t *icons_off = ButtonRow(content);
    for (widgets::ButtonVariant variant : {widgets::ButtonVariant::kAction, widgets::ButtonVariant::kTonal,
                                           widgets::ButtonVariant::kOutline, widgets::ButtonVariant::kGhost}) {
        lv_obj_add_state(widgets::MakeIconButton(icons_off, widgets::IconAction::kStop, variant, "Stop"),
                         LV_STATE_DISABLED);
    }
    KitReason(content, "Nothing to stop");
}

void KitSettingRows(lv_obj_t *content)
{
    widgets::MakeSectionHeading(content, "Toggle rows");  // ux-exception: the kit page names the component type
    widgets::MakeToggleRow(content, "Wi-Fi", true);
    widgets::MakeToggleRow(content, "Grid", false);
    widgets::MakeToggleRow(content, "Wi-Fi sync", true);
    widgets::SetToggleRowEnabled(widgets::MakeToggleRow(content, "Background", false), false, "Turn Wi-Fi on first");
    widgets::MakeSectionHeading(content, "Toggle icon rows");  // ux-exception: the kit page names the component type
    widgets::MakeToggleIconRow(content, "Sound", true);
    widgets::MakeToggleIconRow(content, "Keys", false);
    widgets::SetToggleIconRowEnabled(widgets::MakeToggleIconRow(content, "Alerts", false), false, "Muted by the system");

    // A checkbox row is one setting among settings, a radio button row one choice of a short list: the toggle's look, the
    // control alone ringed and no state words (DESIGN → Components → The kit).
    widgets::MakeSectionHeading(content, "Checkbox rows");
    widgets::MakeCheckboxRow(content, "Keep recordings", true);
    widgets::MakeCheckboxRow(content, "Send a summary", false);
    widgets::MakeCheckboxRow(content, "Tag it automatically", true);
    widgets::SetCheckboxRowEnabled(widgets::MakeCheckboxRow(content, "Share with the team", false), false, "Sign in first");
    widgets::SetCheckboxRowEnabled(widgets::MakeCheckboxRow(content, "Back up the notes", true), false,
                                   "Turn Wi-Fi on first");
    widgets::MakeSectionHeading(content, "Radio button rows");
    // A group's name stands `group` under its heading and over the group before it (the page's gap and the margin), its rows
    // an `item` apart.
    lv_obj_t *repeat_name = ui::NewLabel(content, Type::kCaption, "Repeat", true);
    widgets::SpaceAbove(repeat_name, dt::kSpacingGroup - dt::kSpacingItem);
    lv_obj_t *repeat = KitColumn(content, dt::kSpacingItem);
    widgets::MakeRadioButtonRow(repeat, "Every day", true);
    widgets::MakeRadioButtonRow(repeat, "Every week", false);
    widgets::MakeRadioButtonRow(repeat, "Never", false);
    lv_obj_t *send_name = ui::NewLabel(content, Type::kCaption, "Send by", true);
    widgets::SpaceAbove(send_name, dt::kSpacingGroup - dt::kSpacingItem);
    lv_obj_t *send = KitColumn(content, dt::kSpacingItem);
    widgets::MakeRadioButtonRow(send, "Email", false);
    widgets::MakeRadioButtonRow(send, "Text message", true);
    widgets::SetRadioButtonRowEnabled(widgets::MakeRadioButtonRow(send, "Push", false), false, "Turn notifications on first");
    widgets::MakeSectionHeading(content, "Rows", widgets::HeadingX::kRowWords);
    lv_obj_t *rows = KitColumn(content);
    widgets::MakeValueRow(rows, "Language", "English (United Kingdom)");
    lv_obj_add_state(widgets::MakeValueRow(rows, "Backup", "Off").root, LV_STATE_DISABLED);
    KitReason(content, "Turn Wi-Fi on first");
    lv_obj_t *serial = widgets::MakeDetailRow(content, "Serial number", "FU-0001-2026").root;
    widgets::SpaceAbove(serial, dt::kSpacingGroup - dt::kSpacingItem);  // a detail row stands `group` under the rows above
}

void KitChoices(lv_obj_t *content)
{
    widgets::MakeSectionHeading(content, "Chips");
    lv_obj_t *chips = ButtonRow(content);
    for (const char *kind : {"All", "Idea", "Note"}) {
        lv_obj_t *chip = widgets::MakeChip(chips, kind);
        lv_obj_add_event_cb(chip, OnKitChip, LV_EVENT_CLICKED, nullptr);
    }
    lv_obj_add_state(widgets::MakeChip(chips, "To-do"), LV_STATE_DISABLED);  // a disabled chip: the dither, no edge
    lv_obj_add_state(lv_obj_get_child(chips, 0), LV_STATE_CHECKED);
    KitReason(content, "No to-dos yet");
    widgets::MakeSectionHeading(content, "Segment");
    static const char *const kKinds[] = {"Ideas", "To-dos", "Notes"};
    widgets::MakeSegment(content, kKinds, 3, 1);  // the page's 16 px gap puts the next track 80 px on
    lv_obj_t *kinds_off = widgets::MakeSegment(content, kKinds, 3, 1);
    widgets::SetSegmentEnabled(kinds_off, false);
    KitReason(content, "Not while recording");

    widgets::MakeSectionHeading(content, "Progress, steps and pages: Step turns each");
    s_kit_progress = {};
    s_kit_progress.bar = widgets::MakeProgressBar(content, dt::kSpacingContent, true);
    s_kit_progress.steps = widgets::MakeStepBar(content, dt::kSpacingContent, 5);
    s_kit_progress.dots = widgets::MakePageDots(content, 5, 0);
    s_kit_progress.words = ui::NewLabel(content, Type::kCaption, "", true);
    // About the bars over it: `item` under them, `group` over Step.
    widgets::SpaceBelow(s_kit_progress.words, dt::kSpacingGroup - dt::kSpacingItem);
    lv_obj_t *step = widgets::MakeButton(content, "Step", widgets::ButtonVariant::kOutline, dt::kSpacingButtonWidth);
    lv_obj_add_event_cb(step, OnKitStep, LV_EVENT_CLICKED, nullptr);
    s_kit_progress.tenths = 4;
    ShowKitProgress();

    widgets::MakeSectionHeading(content, "Radio rows");
    lv_obj_t *sizes = KitColumn(content);
    for (const char *size : {"Small", "Medium", "Large"}) {
        widgets::MakeRadioRow(sizes, size);  // the rows that share a parent are one group: choosing one clears the others
    }
    widgets::SetRadioChosen(lv_obj_get_child(sizes, 1), true);
    lv_obj_add_state(widgets::MakeRadioRow(sizes, "Huge"), LV_STATE_DISABLED);  // disabled: the dither, no edge, its words faint
    KitReason(content, "Too big for this screen");
    widgets::MakeSectionHeading(content, "Choice cards");
    ui::NewLabel(content, Type::kBody, "What is it?");
    lv_obj_t *kinds_cards = KitColumn(content);
    struct Kind {
        const char *name;
        const char *meaning;
    };
    for (const Kind &kind : {Kind{"Idea", "something to think about"}, Kind{"To-do", "something to do"},
                             Kind{"Note", nullptr}}) {
        widgets::MakeChoiceCard(kinds_cards, kind.name, false, kind.meaning);
    }
    widgets::SetChoiceChosen(lv_obj_get_child(kinds_cards, 0), true);
    lv_obj_t *keeps = KitColumn(content);
    lv_obj_t *keep = widgets::MakeChoiceCard(keeps, "Keep the recording after it is transcribed", true);
    widgets::SetChoiceChosen(keep, true);  // a card of any number flips itself
    widgets::MakeChoiceCard(keeps, "Share follow-ups with my phone", true, "Only on your Wi-Fi");
    lv_obj_add_state(widgets::MakeChoiceCard(keeps, "Back up to the card", true, "No card inserted"), LV_STATE_DISABLED);
}

void KitSlidersAndPages(lv_obj_t *content)
{
    widgets::MakeSectionHeading(content, "Sliders");
    KitName(content, "Brightness");
    widgets::MakeRangeSlider(content, 0, 100, 10, 60, "%");
    KitName(content, "Sound");
    widgets::MakeRangeSlider(content, 0, 100, 10, 40, "%");
    KitName(content, "Auto sleep");
    widgets::MakeRangeSlider(content, 0, 60, 5, 30, " min");
    KitName(content, "Volume");
    widgets::MakeRangeSlider(content, 0, 100, 10, 0, "%", "Off");
    KitName(content, "Contrast");
    widgets::MakeRangeSlider(content, 0, 100, 5, 5, "%");
    KitName(content, "Background");
    widgets::SetRangeSliderEnabled(widgets::MakeRangeSlider(content, 0, 100, 10, 40, "%"), false);
    KitReason(content, "Turn the background on first");

    s_kit_paged = {};
    KitPaged &paged = s_kit_paged;
    widgets::MakeSectionHeading(content, "List view", widgets::HeadingX::kRowWords);
    paged.list_words = ui::NewLabel(content, Type::kCaption, "", true);
    paged.list = widgets::MakeListView(content, 4, dt::kSpacingTarget);
    char name[16];
    for (int i = 1; i <= 12; ++i) {
        std::snprintf(name, sizeof name, "Follow-up %d", i);
        widgets::MakeValueRow(paged.list.root, name, i % 3 == 0 ? "Done" : "Open");
    }
    widgets::UpdateListView(paged.list);
    lv_obj_add_event_cb(paged.list.root, ShowKitPages, LV_EVENT_VALUE_CHANGED, nullptr);

    widgets::MakeSectionHeading(content, "Text view");
    paged.text_words = ui::NewLabel(content, Type::kCaption, "", true);
    paged.text = widgets::MakeTextView(
        content, 6,
        "Call Sam about the venue on Thursday. Ask whether the hall holds sixty, and whether the kitchen can stay "  // ux-exception: a paragraph of sentences, each starting with a capital
        "open until ten. Send the deposit once the date is fixed, and copy Priya on the invoice. Book the van for the "
        "Saturday morning, and check the parking permit covers the loading bay. Remind the band to bring their own "
        "leads. Ask Sam for the key, and whether the stage can be set the night before.");
    lv_obj_add_event_cb(paged.text.root, ShowKitPages, LV_EVENT_VALUE_CHANGED, nullptr);
    ShowKitPages(nullptr);
}

void KitNetworksAndMenus(lv_obj_t *content)
{
    // Wi-Fi network rows: the network in use, then the networks in range as a list view three a page.
    widgets::MakeSectionHeading(content, "Wi-Fi network rows", widgets::HeadingX::kRowWords);
    widgets::MakeNetworkRow(content, "HomeNet", true, 3, widgets::NetworkState::kConnected);
    widgets::MakeNetworkRow(content, "Office", true, 2, widgets::NetworkState::kConnecting);
    lv_obj_t *networks_words = ui::NewLabel(content, Type::kCaption, "Networks in range", true);
    widgets::SpaceAbove(networks_words, dt::kSpacingXl);  // nearer the list it names than the rows over it
    const widgets::ListView networks = widgets::MakeListView(content, 3, dt::kSpacingListRowHeight);
    struct Network {
        const char *name;
        bool locked;
        int signal;
    };
    for (const Network &n : {Network{"Guest", false, 3}, Network{"Neighbours 5G", true, 2}, Network{"CafeNet", false, 1},
                             Network{"Pretty Fly for a Wi-Fi (guest, 5 GHz)", true, 1}, Network{"DIRECT-printer", true, 1},
                             Network{"Spare room", true, 0}}) {
        widgets::MakeNetworkRow(networks.root, n.name, n.locked, n.signal, widgets::NetworkState::kRest);
    }
    widgets::UpdateListView(networks);

    // The failed-join dialog, static: the offset in the dark dither falls down and to the right (DESIGN → Elevation & Depth).
    widgets::MakeSectionHeading(content, "Dialog");
    widgets::MakeDialog(content, "Office", "Wrong password. Check it and try again.", "Retry", "Cancel");
    lv_obj_t *dialogs = ButtonRow(content);
    HalfButton(dialogs, "Delete", false, OnKitDialog);
    s_kit_dialog_label = ui::NewLabel(content, Type::kCaption, "Opens a real dialog, on Cancel.", true);

    // Dropdowns: OK opens the select sheet over the lower part of the page. Three options, eight (one a long one, which
    // wraps), and a disabled field with its reason.
    widgets::MakeSectionHeading(content, "Dropdowns", widgets::HeadingX::kRowWords);
    static const char *const kRepeat[] = {"Never", "Every day", "Every week"};
    static const char *const kRemind[] = {"Never", "In an hour", "This afternoon", "This evening", "Tomorrow", "In 2 days",
                                          "Next week", "On the first Monday of next month, in the morning"};
    static const char *const kAlert[] = {"A tick", "A chime"};
    widgets::MakeDropdown(content, "Repeat", kRepeat, 3, 0);
    widgets::MakeDropdown(content, "Remind me", kRemind, 8, 4);
    widgets::SetDropdownEnabled(widgets::MakeDropdown(content, "Alert", kAlert, 2, 0), false, "Turn on repeats first");
}

void KitRollersAndPager(lv_obj_t *content)
{
    // Rollers: Count stops at its ends, Hour and Minute go round; the three share the row, `spacing.sm` apart. The footer stays as it
    // is while one is open.
    widgets::MakeSectionHeading(content, "Rollers");
    lv_obj_t *rollers = RollerRow(content);
    widgets::SpaceAbove(rollers, dt::kSpacingXs);  // a roller's name and its row
    widgets::MakeNumberRoller(rollers, "Count", 1, 12, 1, 1, false, 1);
    widgets::MakeNumberRoller(rollers, "Hour", 0, 23, 1, 2, true, 0);
    widgets::MakeNumberRoller(rollers, "Minute", 0, 59, 1, 2, true, 0);
    ui::NewLabel(content, Type::kCaption, "Count stops at 1 and 12. The hour and minute wrap round.", true);

    // The horizontal pager: whole chips a page, dots and their count under it; UP and DOWN walk, a swipe left or right turns.
    widgets::MakeSectionHeading(content, "Horizontal pager");
    const widgets::HorizontalPager pager = widgets::MakeHorizontalPager(content);
    for (const char *kind : {"All", "Idea", "To-do", "Note", "Follow-up"}) {
        lv_obj_add_event_cb(widgets::MakeChip(pager.root, kind), OnKitChip, LV_EVENT_CLICKED, nullptr);
    }
    lv_obj_add_state(lv_obj_get_child(pager.root, 0), LV_STATE_CHECKED);
    widgets::UpdateHorizontalPager(pager);
}

void KitInputsAndStatus(lv_obj_t *content)
{
    // The text input and the password input in every state: OK on the frame opens the keyboard, and the cross or the eye is the next stop.
    widgets::MakeSectionHeading(content, "Text inputs");
    KitName(content, "Empty");
    widgets::SetInputActivateHandler(widgets::MakeTextInput(content, "Add a name"), OnKitKeyboard, nullptr);
    KitName(content, "With text");
    s_kit_named = widgets::MakeTextInput(content, "Add a name");
    widgets::SetInputText(s_kit_named, s_kit_name.c_str());
    KitName(content, "Disabled");
    widgets::SetInputEnabled(widgets::MakeTextInput(content, "Add a name"), false);
    KitReason(content, "Sign in first");
    KitName(content, "Password, empty");
    widgets::SetInputActivateHandler(widgets::MakePasswordInput(content, "Type the password"), OnKitKeyboard,
                                     reinterpret_cast<void *>(KitKeys::kPassword));
    KitName(content, "Password, hidden");
    widgets::SetInputText(widgets::MakePasswordInput(content, "Type the password"), "homenet42");
    KitName(content, "Password, shown");
    const widgets::TextInput shown = widgets::MakePasswordInput(content, "Type the password");
    widgets::SetInputText(shown, "homenet42");
    widgets::SetInputShown(shown, true);
    KitName(content, "Password, disabled");
    widgets::SetInputEnabled(widgets::MakePasswordInput(content, "Type the password"), false);
    KitReason(content, "Turn Wi-Fi on first");

    // The keyboard, its own screen: a password to join a network, and a plain name kept for the next opening.
    widgets::MakeSectionHeading(content, "Keyboard");
    lv_obj_t *keyboards = ButtonRow(content);
    HalfButton(keyboards, "Password", false, OnKitKeyboard, reinterpret_cast<void *>(KitKeys::kPassword));
    HalfButton(keyboards, "Name", false, OnKitKeyboard, reinterpret_cast<void *>(KitKeys::kName));
    widgets::MakeSectionHeading(content, "Number pad");
    lv_obj_t *pads = ButtonRow(content);
    HalfButton(pads, "Number", false, OnKitKeyboard, reinterpret_cast<void *>(KitKeys::kNumber));
    HalfButton(pads, "Digits", false, OnKitKeyboard, reinterpret_cast<void *>(KitKeys::kDigits));
    s_kit_result_label = ui::NewLabel(content, Type::kCaption, s_kit_result.c_str(), true);

    widgets::MakeSectionHeading(content, "Status blocks", widgets::HeadingX::kRowWords);
    lv_obj_t *statuses = KitColumn(content, dt::kSpacingXl);  // the page's gap between the status specimens
    widgets::MakeStatusBlock(statuses, "Allowed", "Your answer reached the agent.", widgets::StatusMark::kCheck);
    widgets::MakeStatusBlock(statuses, "Timed out", "before an answer came", widgets::StatusMark::kClock);
    widgets::MakeStatusBlock(statuses, "Link lost", "The bridge is not answering.", widgets::StatusMark::kLinkOff);
    widgets::MakeStatusBlock(statuses, "No follow-ups yet", nullptr);
}

// The kit's art: the FolloUp wordmark whole and halved, and the six Welcome illustrations, each a specimen the buttons reach so the page
// brings it into view. On a screen the art is no stop.
void KitArt(lv_obj_t *content)
{
    widgets::MakeSectionHeading(content, "Art");
    auto Specimen = [&](const char *name) {
        lv_obj_t *box = NewSpecimen(content);
        lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        ui::NewLabel(box, Type::kCaption, name, true);
        return box;
    };
    widgets::MakeLogo(Specimen("Wordmark, whole"), widgets::Logo::kFollowUp);
    widgets::MakeLogo(Specimen("Wordmark, halved"), widgets::Logo::kFollowUpHalf);
    static constexpr const char *kNames[] = {"Welcome", "Record", "Buttons", "Sleep and power", "Summaries", "Lists"};
    for (int i = 0; i < 6; ++i) {
        widgets::MakeIllustration(Specimen(kNames[i]), static_cast<widgets::Illustration>(i));
    }
}

// The layout pieces the screens are built from, each a specimen the buttons reach, its name over it as the art's are: the rule in its three looks, the card surface, the empty block.
void KitLayout(lv_obj_t *content)
{
    widgets::MakeSectionHeading(content, "Layout pieces");
    static constexpr struct { const char *name; ui::RuleLook look; int32_t width; } kRules[] = {
        {"Divider", ui::RuleLook::kDivider, -1}, {"Dither", ui::RuleLook::kDither, -1}, {"Ink", ui::RuleLook::kInk, dt::kSpacingLg}};
    for (const auto &rule : kRules) {
        lv_obj_t *box = NewSpecimen(content);
        ui::NewLabel(box, Type::kCaption, rule.name, true);
        lv_obj_t *line = ui::NewRule(box, rule.look);
        if (rule.width > 0) {
            lv_obj_set_width(line, rule.width);
        }
    }
    const int32_t inner = dt::kSpacingContent - 2 * dt::kSpacingSm;
    lv_obj_t *card_box = NewSpecimen(content);
    ui::NewLabel(card_box, Type::kCaption, "Card surface", true);
    lv_obj_t *card_host = widgets::MakePlain(card_box);
    lv_obj_set_size(card_host, inner, 96);
    const widgets::CardSurface card = widgets::MakeCardSurface(card_host, 0, 0, inner, 96);
    lv_obj_set_pos(ui::NewLine(card.inner, Type::kCaption, "Inside the card"), dt::kSpacingCardInset, dt::kSpacingCardInset);
    lv_obj_t *empty_box = NewSpecimen(content);
    ui::NewLabel(empty_box, Type::kCaption, "Empty block", true);
    lv_obj_t *empty_host = widgets::MakePlain(empty_box);
    lv_obj_set_size(empty_host, inner, 160);
    lv_obj_t *block = widgets::MakeEmptyBlock(empty_host, 0, 0, inner, 160, widgets::Glyph::kStarEmpty, Type::kCaption);
    widgets::SetEmptyBlockWords(block, "Nothing to show yet");
}

void CreateKit(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "UI kit");
    lv_obj_set_scrollable(content, true);
    lv_obj_set_scroll_dir(content, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_OFF);
    // touch-exception: on e-ink a throw or a bounce is a run of partial refreshes, an animation DESIGN.md forbids.
    lv_obj_set_scroll_momentum(content, false);  // touch-exception: no throw on the glass
    lv_obj_set_scroll_elastic(content, false);   // touch-exception: no bounce on the glass

    KitButtons(content);
    KitSettingRows(content);
    KitChoices(content);
    KitSlidersAndPages(content);
    KitNetworksAndMenus(content);
    KitRollersAndPager(content);
    KitInputsAndStatus(content);
    KitArt(content);
    KitLayout(content);

    // Display went back to the screen under the page when the hardware test held it; kept, so the page's last view stays the
    // one the audit has measured since.
    lv_obj_t *row = ButtonRow(content);
    HalfButton(row, "Display", false, OnBack);
    EndScreen(screen);
}

std::unique_ptr<router::Screen> KitScreen()
{
    return router::MakeScreen(CreateKit, nullptr, LeaveKit);
}

// --- The status line: a screen whose title has news under it, as router::Say writes it ------------------------------------

void CreateStatus(lv_obj_t *screen, lv_group_t *, void *)
{
    lv_obj_t *content = BeginScreen(screen, "Storage", true);
    ui::NewLabel(content, Type::kBody, "Card: none");
    EndScreen(screen);
}

std::unique_ptr<router::Screen> StatusScreen()
{
    return router::MakeScreen(CreateStatus);
}

constexpr router::Route kRoutes[] = {{"kit", router::NoParam<KitScreen>}, {"kit.status", router::NoParam<StatusScreen>}};

}  // namespace

esp_err_t AddRoutes()
{
    return router::AddRoutes({kRoutes, sizeof(kRoutes) / sizeof(kRoutes[0])});
}

}  // namespace kit_page
