// The card's two pieces of news, each an info toast the screen in view tells (APP_ARCHITECTURE §12):
// "Recordings on the card. / Scan files in Settings.", once for a card that holds recordings the Sticky has never
// listed (unseen_card.h); and "Archive older recordings in Settings.", once 25 recordings can be archived, then at each
// 25 more (archive_rules.h), the last mark told kept through restarts. With both due the unseen card's comes first.

#pragma once

namespace folloup::archive_news {

// Registers the look at `app_hooks::Phase::kReady` (called from `folloup::Install`).
void Install();

// One look, what the timer runs and what a test calls: tells the news that is due when nothing is in its way — a
// recording, a transcription, a toast standing, a dialog, a sheet, the Sticky, the keyboard, the lock screen or its
// unlock sound, Settings, Welcome, a format, an Archive or a Scan files, a key or a finger down. Under the LVGL lock.
void Poll();

}  // namespace folloup::archive_news
