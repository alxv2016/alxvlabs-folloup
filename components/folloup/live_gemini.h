// The live Gemini (FOLLOUP_UI_PORT §19, slice 5): gemini_service behind the status bar's Gemini star, on the device
// only. live_model starts it and owns the status bar; live_wifi tells the service of each Wi-Fi event.

#pragma once

#include "model.h"

namespace folloup::live_gemini {

// Starts the service, which loads the stored key and checks it with Google once Wi-Fi joins. `bar` takes the status
// bar's star each time it changes, under the display's lock: shown while Gemini is ready and Wi-Fi joined, the old's
// rule. `news` is called, under the display's lock on LVGL's task, each time the key's news is raised, so Settings tells it when it is on top (settings::KeyNewsChanged). At kReady, before
// Wi-Fi starts, so the first join is heard.
void Start(void (*bar)(bool star), void (*news)());
// The key's latest news (model.h's KeyNews), under the display's lock: a key stored (a first one, or another over it), a key erased, or a key Google refused with a 400, 401 or 403 — a no-answer,
// a 429 or a 5xx is not news, and Google accepting the key is the star's alone. Raised once for each change, on LVGL's next pass; a key already stored at the boot is no news.
KeyNews News();
// Settings has shown the news, or it was dropped. A saved or a deleted not told by the time `news` returns is dropped (told only on Settings, on top); a refusal is held, untold, until Settings
// is on top. Under the display's lock.
void MarkNewsTold();
// The bench word `gemini`: the key's state (stored or none, never the key), the check, the last answer and the star;
// `gemini check` checks the key again. With CONFIG_FOLLOUP_BENCH_GEMINI_KEY, `gemini key <key>` stores a key and
// `gemini forget` erases it, answering only "key saved", "key refused" or the like (SECRETS §7, §8).
void Console(const char *arg);

}  // namespace folloup::live_gemini
