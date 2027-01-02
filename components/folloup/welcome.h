// Welcome: the earlier firmware's onboarding carousel on the kit, over the model (FOLLOUP_UI_PORT §5, §18). Six cards, each a title, words and an illustration, and on the first the Language field
// under the words (APP_ARCHITECTURE §13); the counter, the dots and Skip; Back, and Next reading Done on the last card. Shown over Home at the first run until it was finished or skipped, and from Settings' Setup guide. It is the one screen that teaches
// the keys, and it has no global footer.

#pragma once

#include <cstddef>
#include <memory>

#include "lvgl.h"
#include "router/screen.h"
#include "widgets/carousel.h"
#include "widgets/dropdown.h"

namespace folloup::welcome {

// The route's factory (`welcome`): the screen, built when it is pushed.
std::unique_ptr<router::Screen> Make();

// Pushes Welcome over Home while the first-run flag is unset (FOLLOUP_UI_PORT §18). Does nothing once it is set. The caller holds the LVGL lock.
void OpenAtFirstRun();

// Home's entered step: at Home's first entry only, which the shell makes inside `router::SetRoot`, before the first refresh, it calls `OpenAtFirstRun`, so the first frame the glass draws
// is Welcome and Home is never drawn first, as the earlier firmware showed onboarding instead of Home. A later entry of Home does nothing.
void OpenAtFirstEntry();

// What the screen holds, for the tests: nullptrs while it is not up.
struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *content = nullptr;  // the column the card and the indicator stand in
    widgets::Carousel carousel{};
    widgets::Dropdown *language = nullptr;  // card 1's Language field, the walk's first stop (language_change.h)
};
Parts PartsNow();
// The screen's root, nullptr while it is not up.
lv_obj_t *Root();

// The accessible name of one of the screen's parts — "Card 2 of 6" for the counter, "Skip", "Back", "Next" or "Done", and an illustration's description — written to `out`; empty for any
// other object. Kept for a tool and never drawn: the device has no screen reader (`welcome_strings2.md`).
const char *AccessibleName(lv_obj_t *part, char *out, size_t size);

}  // namespace folloup::welcome
