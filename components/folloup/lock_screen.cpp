#include "lock_screen.h"

#include <atomic>
#include <cstdio>
#include <cstring>

#include "app_hooks.h"
#include "design_tokens.h"
#include "esp_log.h"
#include "lvgl_display.h"
#include "model.h"
#include "record.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/layout.h"
#include "widgets/status_bar.h"

namespace folloup::lock_screen {
namespace dt = design_tokens;

namespace {

constexpr const char *kTag = "folloup_lock";

// `lock-clock`: the hour over the minute in `scale-160-bold`, `text-primary` on `background` (DESIGN → Components → The kit → Lock screen). The figure fonts hold the space, the hyphen,
// the digits and the colon only, which is all a clock says, "--" included.
constexpr dt::TypeRole kClockRole = dt::kTypographyScale160Bold;
constexpr const char *kNotSet = "--";

// What the screen says now: the clock as the model has it (the RTC's, through `Time()`'s clock table), the weekday and the date as Home reads them.
struct Words {
    bool set = false;
    char hour[4] = "";
    char minute[4] = "";
    const char *weekday = "";
    const char *date = "";
};

Words Read()
{
    Words words;
    const TimeData &time = Time();
    const HomeData &home = Home();
    words.set = time.clock_set;
    if (words.set) {
        // Two digits each, the earlier firmware's "%02d": 12-hour, "09" over "05".
        std::snprintf(words.hour, sizeof words.hour, "%02d", time.clock.hour < 1 ? 1 : time.clock.hour > 12 ? 12 : time.clock.hour);
        std::snprintf(words.minute, sizeof words.minute, "%02d", time.clock.minute < 0 ? 0 : time.clock.minute > 59 ? 59 : time.clock.minute);
        if (home.date_set) {
            words.weekday = home.weekday;
            words.date = home.date;
        }
    } else {
        std::snprintf(words.hour, sizeof words.hour, "%s", kNotSet);
        std::snprintf(words.minute, sizeof words.minute, "%s", kNotSet);
    }
    return words;
}

struct Parts {
    lv_obj_t *screen = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *block = nullptr;  // the figures, the weekday and the date, placed by hand and centred on the glass
    lv_obj_t *hour = nullptr, *minute = nullptr, *weekday = nullptr, *date = nullptr;
    // What each label says, so a tick redraws only the words that changed.
    char hour_words[4] = "", minute_words[4] = "", weekday_words[16] = "", date_words[24] = "";
    bool dated = false;
};
Parts s;
router::Overlay s_overlay;
std::atomic<bool> s_locked{false};

// News told while locked, the newest, until the screen it covered is back.
struct Held {
    bool any = false;
    widgets::ToastKind kind = widgets::ToastKind::kDone;
    char words[160] = "";
};
Held s_held;

// Each line is a label as wide as the glass with its words centred in it: LVGL cuts a label's text at its content box, so a glyph whose ink reaches past its advance (the figures'
// "1" and "4", the "M") is drawn whole only with room either side. The label's x then moves the words so their ink, not their advance, is what centres on the glass.
void Widen(lv_obj_t *label)
{
    lv_obj_set_width(label, widgets::kGlassW);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);  // kit-exception: the lock screen's own lines are centred by their ink on the glass, which no kit piece does
}

// The figures stand in their font's own box, 106 px a line, the pair `xs` apart from box to box, as every pair is measured (TYPOGRAPHY §17).
lv_obj_t *MakeFigures(lv_obj_t *parent)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, ui::Bitcount(kClockRole.size_px, kClockRole.weight), 0);
    lv_obj_set_style_text_color(label, ui::Level(dt::kColorTextPrimary), 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
    Widen(label);
    return label;
}

const lv_font_t *FiguresFont()
{
    return ui::Bitcount(kClockRole.size_px, kClockRole.weight);
}

// Puts `words` on `label` when they changed and centres the line on the glass by its ink — not its advance, whose side bearings are not the same either side — at `y` in the block.
void SetLine(lv_obj_t *label, const lv_font_t *font, const char *words, char *kept, size_t capacity, int32_t y)
{
    if (std::strcmp(kept, words) != 0) {
        std::snprintf(kept, capacity, "%s", words);
        lv_label_set_text(label, words);
    }
    const lv_area_t ink = ui::TextInk(font, words);
    const int32_t width = ink.x2 >= ink.x1 ? ink.x2 - ink.x1 + 1 : 0;
    // The words centre by their advance in the glass-wide label; the label moves by the difference between where their ink starts and where it should.
    const int32_t advance = ui::TextWidth(font, words);
    lv_obj_set_pos(label, (widgets::kGlassW - width) / 2 - ink.x1 - (widgets::kGlassW - advance) / 2, y);
}

// The block's four lines at their places, each gap from font box to font box as the pairs are judged (TYPOGRAPHY §17): the hour, `xs` under it the minute, and — with the clock set —
// `2xl` under that the weekday, and the date one line box (the label's 36) under it. The block, the hour's box to the date's line box, is centred on the glass; with the clock not set
// the figures stand alone and are centred in its place.
void Place(const Words &words)
{
    const bool dated = words.set && words.weekday[0] != '\0';
    s.dated = dated;
    const int32_t figure = lv_font_get_line_height(FiguresFont());
    const int32_t line = ui::LineBox(ui::Type::kLabel);
    const int32_t figures_h = 2 * figure + dt::kSpacingXs;
    const int32_t block_h = dated ? figures_h + dt::kSpacing2xl + 2 * line : figures_h;
    lv_obj_set_pos(s.block, 0, (widgets::kGlassH - block_h) / 2);
    lv_obj_set_size(s.block, widgets::kGlassW, block_h);
    SetLine(s.hour, FiguresFont(), words.hour, s.hour_words, sizeof s.hour_words, 0);
    SetLine(s.minute, FiguresFont(), words.minute, s.minute_words, sizeof s.minute_words, figure + dt::kSpacingXs);
    lv_obj_set_hidden(s.weekday, !dated);
    lv_obj_set_hidden(s.date, !dated);
    if (dated) {
        // The label's line box carries room above its font box; the font box is what stands `2xl` under the figures.
        const lv_font_t *font = ui::Font(ui::Type::kLabel);
        const int32_t above = lv_obj_get_style_pad_top(s.weekday, LV_PART_MAIN);
        SetLine(s.weekday, font, words.weekday, s.weekday_words, sizeof s.weekday_words, figures_h + dt::kSpacing2xl - above);
        SetLine(s.date, font, words.date, s.date_words, sizeof s.date_words, figures_h + dt::kSpacing2xl + line - above);
    }
}

void Build(lv_obj_t *screen)
{
    s.bar = widgets::MakeStatusRow(screen);
    s.block = widgets::MakePlaced(screen, 0, 0, widgets::kGlassW, 0, false);
    s.hour = MakeFigures(s.block);
    s.minute = MakeFigures(s.block);
    s.weekday = ui::NewLine(s.block, ui::Type::kLabel, "");
    s.date = ui::NewLine(s.block, ui::Type::kLabel, "");
    Widen(s.weekday);
    Widen(s.date);
    // The earlier firmware's grey: black on the glass, as every product refresh is one bit
    // (STICKY_EPAPER_WAVEFORMS §3.7).
    lv_obj_set_style_text_color(s.date, ui::Level(dt::kColorTextSecondary), 0);
    widgets::SetStatusBar(s.bar, Status());
    s.hour_words[0] = s.minute_words[0] = s.weekday_words[0] = s.date_words[0] = '\0';
    Place(Read());
}

void OnScreenDeleted(lv_event_t *e)
{
    if (lv_event_get_target_obj(e) == s.screen) {
        if (s_locked) {
            s_locked = false;  // deleted some other way than Hide: off the overlay stack first, as the keyboard does
            router::CloseOverlay(&s_overlay);
        }
        s = Parts{};  // the lock screen's objects are gone; a newer lock screen has its own `screen`
    }
}

// How long after the unlock sound starts the held news is told: the sound's own length and a poll's margin, since the buzzer plays the latest request only and the toast's cue
// would cut the unlock short (design_tokens.h, kSoundUnlock).
constexpr uint32_t UnlockSoundMs()
{
    uint32_t ms = 0;
    for (const dt::SoundNote &note : dt::kSoundUnlock) {
        ms += note.ms;
    }
    return ms;
}
// The margin past the sound's end: the notes' sum is the sound's length from the buzzer's first note, which starts a pass of LVGL's task after the press and not with it, and a timer
// runs on a pass of its own, so one due exactly at the sum could fire before the last note ends. 15 ms, a pass's worth, puts the toast's cue after it.
constexpr uint32_t kHeldNewsMarginMs = 15;
constexpr uint32_t kHeldNewsDelayMs = UnlockSoundMs() + kHeldNewsMarginMs;

// The one-shot timer from the unlock sound's start to its end, kHeldNewsDelayMs; nullptr when no unlock sound plays (UnlockSounding).
lv_timer_t *s_sound_wait = nullptr;

// The newest news held while locked, told now — unless the Sticky was locked again meanwhile, which keeps it held.
void TellHeldNews()
{
    if (s_locked || !s_held.any) {
        return;
    }
    s_held.any = false;
    record::TellHeld(s_held.kind, s_held.words);
}

// The one-shot timer's call, on LVGL's task: the unlock sound has played, so news waiting for it is told. LVGL deletes the timer after this, its one run.
void AfterUnlockSound(lv_timer_t *)
{
    s_sound_wait = nullptr;
    TellHeldNews();
}

// The wait for the unlock sound, started as it plays; false with no memory for the timer, and news is then told at once.
bool StartSoundWait()
{
    if (s_sound_wait != nullptr) {
        lv_timer_delete(s_sound_wait);
    }
    s_sound_wait = lv_timer_create(AfterUnlockSound, kHeldNewsDelayMs, nullptr);
    if (s_sound_wait != nullptr) {
        lv_timer_set_repeat_count(s_sound_wait, 1);
    }
    return s_sound_wait != nullptr;
}

// What the router's dismissal closes it with — a screen that replaces the glass (Push, GoTo, Pop, PopToRoot) — answering nothing and sounding nothing.
void Dismiss(void *) { Hide(false); }

void RunToggle(void *) { Toggle(); }

void Hook() { lvgl_display::SetOkDoublePressHandlers(DoublePressLive, OnDoublePress); }

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kReady, Hook);
}

bool Locked()
{
    return s_locked;
}

bool DoublePressLive()
{
    // The lock screen stands alone, or nothing does: a dialog, a sheet, the keyboard or the Sticky over the screen takes OK as a press (OK is the keyboard's key, the dialog's answer).
    return router::OverlayCount() == (s_locked ? 1u : 0u);
}

void OnDoublePress() { lv_async_call(RunToggle, nullptr); }

void Toggle()
{
    if (s_locked) {
        Hide(true);
    } else {
        Show();
    }
}

void Show()
{
    if (s_locked) {
        return;
    }
    if (router::OverlayOpen()) {
        ESP_LOGI(kTag, "lock ignored: an overlay is open");
        return;
    }
    lv_obj_t *screen = ui::NewScreen();
    s_overlay = router::Overlay{};
    s_overlay.screen = screen;
    s_overlay.dismiss = Dismiss;
    if (router::OpenOverlay(&s_overlay) == nullptr) {
        lv_obj_delete(screen);
        ESP_LOGW(kTag, "lock refused: no overlay to open");
        return;
    }
    s = Parts{};
    s.screen = screen;
    lv_obj_add_event_cb(screen, OnScreenDeleted, LV_EVENT_DELETE, nullptr);
    Build(screen);
    s_locked = true;
    lvgl_display::RequestFull();  // the earlier firmware locked with a full refresh
    lvgl_display::PlayCue(lvgl_display::Cue::kLock);
    ESP_LOGI(kTag, "locked");
}

void Hide(bool sound)
{
    if (!s_locked) {
        return;
    }
    if (sound && router::OverlayCount() != 1) {
        return;  // a dialog stands over the lock screen: OK is its answer
    }
    s_locked = false;
    lv_obj_t *screen = s.screen;
    // News waits for the unlock sound, the toast's cue would replace it: the wait starts before the screen it covered is back, so that screen's own
    // news waits from its first redraw (UnlockSounding). With no sound, or no memory for the timer, news is told at once: it is not lost.
    const bool waits = sound && StartSoundWait();
    router::CloseOverlay(&s_overlay);  // the screen it covered is back, drawn full, its ring as it was
    if (screen != nullptr) {
        lv_obj_delete_async(screen);
    }
    if (sound) {
        lvgl_display::PlayCue(lvgl_display::Cue::kUnlock);
    }
    ESP_LOGI(kTag, "unlocked");
    if (!waits) {
        TellHeldNews();
    }
}

void Apply()
{
    if (!s_locked || s.screen == nullptr) {
        return;
    }
    Place(Read());  // the row is the bars' own: the minute's tick has set it with every bar already
}

bool Covers(const lv_obj_t *screen)
{
    return s_locked && screen != nullptr && screen == s.screen;
}

void HoldNews(widgets::ToastKind kind, const char *words)
{
    s_held.any = true;
    s_held.kind = kind;
    std::snprintf(s_held.words, sizeof s_held.words, "%s", words != nullptr ? words : "");
}

bool UnlockSounding()
{
    return s_sound_wait != nullptr;
}

}  // namespace folloup::lock_screen
