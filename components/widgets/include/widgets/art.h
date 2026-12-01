// Art: the pictures the kit shows beside its words — the FolloUp wordmark and the Welcome illustrations of the earlier firmware — at one
// bit, compiled by marks/make_art.py into marks/art.c (DESIGN → Components → Icons). A picture is not a glyph: it has no `spacing.icon`
// box and no word beside it, and it stands in its own place on a screen. Each is drawn in `text-primary`, solid, never a grey, so it is
// black on white at 21 : 1 on both refreshes. The wordmark is a logotype and the illustrations are decorative: neither carries meaning a
// word beside it does not, so neither is a control and neither takes focus.
//
// An illustration has the words of its card erased: the screen that shows it draws them in `caption`, from the compiled fonts. It is the
// width and height the generator scaled it to (IllustrationSize), cut into four strips that stand flush in one object.

#pragma once

#include <cstdint>

#include "lvgl.h"

namespace widgets {

// The FolloUp wordmark: whole is 260 x 93, half is 130 x 47.
enum class Logo : uint8_t { kFollowUp, kFollowUpHalf };

// The Welcome card's illustration, by its card, 1 to 6: the welcome picture, recording by holding OK, the three buttons, sleep and power,
// Gemini's summaries, and the lists.
enum class Illustration : uint8_t { kWelcome, kRecord, kButtons, kPower, kSummaries, kLists };

lv_obj_t *MakeLogo(lv_obj_t *parent, Logo logo);
lv_obj_t *MakeIllustration(lv_obj_t *parent, Illustration illustration);

// The size of each in px.
lv_point_t LogoSize(Logo logo);
lv_point_t IllustrationSize(Illustration illustration);

}  // namespace widgets
