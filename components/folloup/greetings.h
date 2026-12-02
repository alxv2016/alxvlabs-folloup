// Home's greetings: a fixed list, written to fit two lines of `headline` beside the star (FOLLOUP_UI_PORT §3). Home picks one at random
// each time it is built or returned to and skips any that measure more than two lines (greeting_rules.h), so a font that changes never
// pushes the rows into the footer. The words are the ux-content-writer's, approved with the Home strings; the apostrophe is the curly one.

#pragma once

#include <cstddef>

namespace folloup {

inline constexpr const char *kGreetings[] = {
    "What’s on your mind?",  // 20 characters, two lines
    "Got an idea?",               // one line
    "What’s the plan?",      // one line
    "Welcome back",               // one line
    "Good to see you",            // one line
    "Pick up where you left off", // two lines
    "Anything to remember?",      // two lines
};
inline constexpr size_t kGreetingCount = sizeof(kGreetings) / sizeof(kGreetings[0]);

}  // namespace folloup
