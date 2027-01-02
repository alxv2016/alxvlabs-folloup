// Home's greetings: a fixed list, written to fit two lines of `headline` beside the star (FOLLOUP_UI_PORT §3). Home picks one at random
// each time it is built or returned to and skips any that measure more than two lines (greeting_rules.h), so a font that changes never
// pushes the rows into the footer. The words are the ux-content-writer's, approved with the Home strings; each language's are in
// components/language/strings.json.

#pragma once

#include <cstddef>

#include "language/strings.h"

namespace folloup {

inline constexpr const language::Text *kGreetings[] = {
    &tr::kGreetingMind,         // two lines in English
    &tr::kGreetingIdea,         // one line
    &tr::kGreetingPlan,         // one line
    &tr::kGreetingWelcomeBack,  // one line
    &tr::kGreetingGoodToSee,    // one line
    &tr::kGreetingPickUp,       // two lines in English
    &tr::kGreetingRemember,     // two lines in English
};
inline constexpr size_t kGreetingCount = sizeof(kGreetings) / sizeof(kGreetings[0]);

}  // namespace folloup
