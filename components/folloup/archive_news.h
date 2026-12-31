// "Archive older recordings in Settings.", the info toast the screen in view tells once 25 recordings can be archived,
// then at each 25 more (archive_rules.h; APP_ARCHITECTURE §12). The last mark told is kept through restarts.

#pragma once

namespace folloup::archive_news {

// Registers the look at `app_hooks::Phase::kReady` (called from `folloup::Install`).
void Install();

// One look, what the timer runs and what a test calls: tells the news when it is due and nothing is in its way — a
// recording, a transcription, a toast standing, a dialog, a sheet, the Sticky, the keyboard, the lock screen or its
// unlock sound, Settings, Welcome, a format, an Archive or a Scan files, a key or a finger down. Under the LVGL lock.
void Poll();

}  // namespace folloup::archive_news
