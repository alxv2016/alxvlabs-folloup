// The glyphs of the buttons: BYTE-90's icon art at one bit on the `spacing.icon` box, compiled into the widgets component
// by marks/make_marks.py (DESIGN → Components → Icons). A glyph has one meaning everywhere, and another glyph needs the
// person's yes and a place in DESIGN first.

#pragma once

#include <cstdint>

#include "lvgl.h"

namespace widgets {

// The glyphs a button may carry beside its words: Record (the microphone), Play, Back (the arrow), Save (the check) and
// Retry (the refresh) — and the others of the set, which only an icon button takes. kNone is no glyph.
enum class Glyph : uint8_t {
    kNone, kBack, kClose, kPlay, kPause, kStop, kSoundOn, kSoundOff, kCheck, kMic, kRefresh, kEyeOpen, kEyeSlashed,
    // The earlier firmware's, for FolloUp's global footer and Home: the footer's five, the slashed mic (recording cannot
    // happen), the banner's icon and the Gemini star. Each has one meaning (DESIGN → Components → Icons).
    kSettings, kWifi, kTime, kSticky, kHome, kMicSlashed, kTaskStart, kStar,
    // A follow-up's, the earlier firmware's: the row's and the Sticky's header line — a recording with a transcript, with audio only, the
    // pin every follow-up carries — the empty pages' pin at a 64 px art box (DESIGN → Exceptions → The empty-state pin), and the 24 px
    // checkbox mark's 16 x 12 check. The Sticky's Previous and Next are the chevrons.
    kTranscript, kAudio, kPin, kPinEmpty, kCheckS16, kChevronLeft, kChevronRight,
    // Summary's empty view's star at a 64 px art box (DESIGN → Exceptions → The empty-state pin): a decorative mark, as the pin is.
    kStarEmpty,
    // Vibe check's: the Delete bin on its foot, and the empty panel's bulb at a 64 px art box (decorative, as the pin and the star are).
    kDelete, kIdeaEmpty,
    // To-dos' empty page's task mark at a 64 px art box (decorative, as the pin, the star and the bulb are).
    kTaskEmpty,
    // Settings' storage status: the SD card at a 40 px art box (26 x 34 of ink), the status's glyph beside the bar. A decorative mark with its words beside it.
    kSdCard
};

// The glyphs an icon button — the one with no word — may be: DESIGN → Exceptions → The icon button's closed set. Sound on
// and off is the toggle icon button's own pair. A glyph outside the set does not convert, so it does not compile. kClear is
// Close's one deleting use, the cross inside a text field that empties it; kEyeOpen and kEyeSlashed are a password field's
// show and hide, each the ACTION a press takes — the open eye while the text is hidden, the slashed eye while it shows.
// Settings, Wi-Fi, Time, Sticky and Home are the global footer's five (the person's decision): the only icon buttons that name a
// destination. Previous and Next, the chevrons, are the Sticky overlay's foot, with its Close, the one cross (30 x 30,
// cut to their weight): they step through its follow-ups, and carry no word. The mic is not here: it is a status
// glyph, so it can never become a button.
// Delete (the bin), Refresh (another idea), Follow up (the check) and Transcribe (the star) are Vibe check's foot, each an action there and never anywhere else.
// One cross: kClose and kClear both draw Glyph::kClose (GlyphOfAction in icon_button.cpp), 30 x 30, which a text
// field's 34 px clear button holds with 2 px each side; the toast's error mark is the warning, never the cross. A
// button's glyph is a child image recoloured to its words' colour (detail::NewMark), and takes `text-disabled` from the
// disabled state the button passes down to it (state trickle).
enum class IconAction : uint8_t { kBack, kClose, kPlay, kPause, kStop, kClear, kEyeOpen, kEyeSlashed, kSettings, kWifi, kTime, kSticky, kHome, kPrev, kNext,
                                  kDelete, kRefresh, kFollowUp, kTranscribe };

// A glyph on its own, as an image in `parent`: solid in `text-primary`, trimmed to its ink, not clickable and no stop — the Gemini star beside
// Home's greeting is one. Its size is the glyph's own ink; the caller places it.
lv_obj_t *MakeGlyphImage(lv_obj_t *parent, Glyph glyph);

}  // namespace widgets
