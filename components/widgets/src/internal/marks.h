// The 1-bit marks make_marks.py compiles from the agent deck's and BYTE-90's art (widgets.h says what each is; DESIGN →
// Components → The kit, Icons). Private to widgets.

#pragma once

#include "lvgl.h"
#include "widgets/glyph.h"

extern "C" {
extern const lv_image_dsc_t widgets_mark_check;            // a checkbox card's check, 26 x 18
extern const lv_image_dsc_t widgets_mark_status_check;     // the status block's marks, 57 x 41, 73 x 73, 73 x 68
extern const lv_image_dsc_t widgets_mark_status_clock;
extern const lv_image_dsc_t widgets_mark_status_link_off;
// The glyphs, at the art box `spacing.icon` (44 px), each cut at one stroke weight, 4 px (make_marks.py); the ink size is each one's own.
extern const lv_image_dsc_t widgets_mark_glyph_arrow_back;  // 31 x 30
extern const lv_image_dsc_t widgets_mark_glyph_close;       // 30 x 30, the one cross, cut to the chevrons' weight
extern const lv_image_dsc_t widgets_mark_glyph_play;        // 21 x 26
extern const lv_image_dsc_t widgets_mark_glyph_pause;       // 26 x 30
extern const lv_image_dsc_t widgets_mark_glyph_stop;        // 24 x 24
extern const lv_image_dsc_t widgets_mark_glyph_speaker_on;  // 36 x 32
extern const lv_image_dsc_t widgets_mark_glyph_speaker_off; // 38 x 38
extern const lv_image_dsc_t widgets_mark_glyph_check;       // 30 x 22: the checkbox's check, and Save's
extern const lv_image_dsc_t widgets_mark_glyph_mic;         // 28 x 37
extern const lv_image_dsc_t widgets_mark_glyph_refresh;     // 32 x 30
// The Wi-Fi network row's and the dropdown's glyphs; the three signal glyphs are cut on one box so they register.
extern const lv_image_dsc_t widgets_mark_glyph_signal_weak;    // 42 x 32, the three signal glyphs share one canvas
extern const lv_image_dsc_t widgets_mark_glyph_signal_fair;    // 42 x 32
extern const lv_image_dsc_t widgets_mark_glyph_signal_strong;  // 42 x 32, also the unlit bars under the lit ones
extern const lv_image_dsc_t widgets_mark_glyph_lock;           // 32 x 40, cut at the 44 px box like every glyph
extern const lv_image_dsc_t widgets_mark_glyph_lock_small;     // 23 x 28, the same art at the 31 px box: the network row's, whole in its 32 px facts line
extern const lv_image_dsc_t widgets_mark_glyph_fact_check;     // 30 x 22
extern const lv_image_dsc_t widgets_mark_glyph_chevron;        // 18 x 34
// A password field's eyes, one shared crop so the pair registers: open (show) and slashed (hide).
extern const lv_image_dsc_t widgets_mark_glyph_eye_on;         // 34 x 30, cut at the 36 px art box (the person's D, not a token): whole in the 34 px button
extern const lv_image_dsc_t widgets_mark_glyph_eye_off;        // 34 x 30
// The earlier firmware's art (make_marks.py's third source), 1:1 from its 44 px art, trimmed to ink: the footer's five, the slashed mic,
// the banner's icon and the star (the earlier firmware's own 36 px pixels).
extern const lv_image_dsc_t widgets_mark_glyph_settings;       // 38 x 38
extern const lv_image_dsc_t widgets_mark_glyph_wifi_setup;     // 44 x 32
extern const lv_image_dsc_t widgets_mark_glyph_time;           // 38 x 38
extern const lv_image_dsc_t widgets_mark_glyph_sticky;         // 34 x 34
extern const lv_image_dsc_t widgets_mark_glyph_home;           // 30 x 34
extern const lv_image_dsc_t widgets_mark_glyph_mic_slashed;    // 37 x 39
extern const lv_image_dsc_t widgets_mark_glyph_task_start;     // 40 x 34
extern const lv_image_dsc_t widgets_mark_glyph_star;           // 32 x 32
extern const lv_image_dsc_t widgets_mark_glyph_chevron_left;   // 19 x 32, the Sticky's Previous, half coverage
extern const lv_image_dsc_t widgets_mark_glyph_chevron_right;  // 19 x 32, the Sticky's Next
extern const lv_image_dsc_t widgets_mark_glyph_delete;         // 30 x 34, Vibe check's Delete: the bin
// A follow-up's, cut at the 32 px art box so they stand whole on the 32 px header line, the empty pages' pin at a 64 px box, and the 24 px
// checkbox's check, BYTE-90's box-averaged to 16 x 12.
extern const lv_image_dsc_t widgets_mark_glyph_transcript;     // 28 x 27
extern const lv_image_dsc_t widgets_mark_glyph_audio;          // 26 x 18
extern const lv_image_dsc_t widgets_mark_glyph_pin;            // 21 x 28
extern const lv_image_dsc_t widgets_mark_glyph_pin_empty;      // 42 x 56
extern const lv_image_dsc_t widgets_mark_glyph_star_empty;     // 56 x 56, Summary's empty view's star at the 64 px art box
extern const lv_image_dsc_t widgets_mark_glyph_idea_empty;     // 38 x 56, Vibe check's empty panel's bulb at the 64 px art box
extern const lv_image_dsc_t widgets_mark_glyph_task_empty;     // 59 x 50, To-dos' empty page's task mark at the 64 px art box
extern const lv_image_dsc_t widgets_mark_glyph_sd_card;        // 26 x 34, Settings' storage status: the SD card at the 40 px art box
extern const lv_image_dsc_t widgets_mark_glyph_check_s16;      // 16 x 12
// The status bar's set: the star at the 32 px art box (`spacing.status-glyph`), the six batteries 1:1 from the 44 px art on one shared
// set of rows (each trimmed to its own columns, so the bar places it by its ink), and the four Wi-Fi states cut from the 44 px art at the 32 px box.
extern const lv_image_dsc_t widgets_mark_glyph_status_star;         // 28 x 28
extern const lv_image_dsc_t widgets_mark_glyph_status_battery_1;    // 42 x 22, empty
extern const lv_image_dsc_t widgets_mark_glyph_status_battery_2;
extern const lv_image_dsc_t widgets_mark_glyph_status_battery_3;
extern const lv_image_dsc_t widgets_mark_glyph_status_battery_4;
extern const lv_image_dsc_t widgets_mark_glyph_status_battery_5;    // full
extern const lv_image_dsc_t widgets_mark_glyph_status_battery_6;    // 41 x 22, charging
extern const lv_image_dsc_t widgets_mark_glyph_status_wifi_off;     // 32 x 27
extern const lv_image_dsc_t widgets_mark_glyph_status_wifi_on;      // 32 x 22
extern const lv_image_dsc_t widgets_mark_glyph_status_wifi_lost;    // 32 x 22
extern const lv_image_dsc_t widgets_mark_glyph_status_wifi_phone;   // 28 x 24
extern const lv_image_dsc_t widgets_mark_glyph_status_power;         // 24 x 26, shown once power-off's Ok is chosen, left of the star's place
extern const lv_image_dsc_t widgets_mark_glyph_status_sleep;         // 24 x 24, the leaf, cut at its own 34 px art box (SLEEP): shown while auto-sleep has the panel asleep, in the power mark's place
// The one-line network row's glyphs (the Wi-Fi screen's, FOLLOUP_UI_PORT §16), cut at their own 28 px art box:
// the three signals on one canvas, the padlock and the check.
extern const lv_image_dsc_t widgets_mark_glyph_row_signal_weak;     // 28 x 21
extern const lv_image_dsc_t widgets_mark_glyph_row_signal_fair;     // 28 x 21
extern const lv_image_dsc_t widgets_mark_glyph_row_signal_strong;   // 28 x 21, also the unlit bars under the lit ones
extern const lv_image_dsc_t widgets_mark_glyph_row_lock;            // 20 x 26
extern const lv_image_dsc_t widgets_mark_glyph_row_check;           // 28 x 20
// The toast's three marks, the person's own art cut by name from marks/source/ (make_marks.py item 10), in the toast's 32 px slot:
// a wait and an info outcome, a success, an error.
extern const lv_image_dsc_t widgets_mark_glyph_toast_info;          // 28 x 28
extern const lv_image_dsc_t widgets_mark_glyph_toast_done;          // 28 x 28
extern const lv_image_dsc_t widgets_mark_glyph_toast_warning;       // 28 x 25
}

namespace widgets::detail {
// The image a glyph is, or nullptr for Glyph::kNone.
const lv_image_dsc_t *GlyphImage(Glyph glyph);
}  // namespace widgets::detail
