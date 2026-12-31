// When the Sticky says "Archive older recordings in Settings." (APP_ARCHITECTURE §12): once 25 recordings can be
// archived, then once at each 25 more. Pure, so tests/host checks it on the computer with no board.

#pragma once

namespace folloup::archive_rules {

inline constexpr int kStep = 25;

// The largest mark `count` movable recordings reach: 0, 25, 50…
constexpr int Reached(int count)
{
    return count / kStep * kStep;
}

// The last mark told, for `count` that can move now: lowered only once an archive or a delete brought the count a
// full step under it, so one recording deleted and one saved never tells the news again. The person's "After a full
// 25 drop", 2026-12-30 (FOLLOUP_UI_PORT §5).
constexpr int Lowered(int count, int mark)
{
    return count <= mark - kStep ? Reached(count) : mark;
}

// Whether `count` is 25 or more past the last mark told: the news is told, and Reached(count) kept.
constexpr bool Due(int count, int mark)
{
    return count >= mark + kStep;
}

}  // namespace folloup::archive_rules
