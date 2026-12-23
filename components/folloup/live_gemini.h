// The live Gemini (FOLLOUP_UI_PORT §19, slice 5): gemini_service behind the status bar's Gemini star, on the device
// only. live_model starts it and owns the status bar; live_wifi tells the service of each Wi-Fi event.

#pragma once

namespace folloup::live_gemini {

// Starts the service, which loads the stored key and checks it with Google once Wi-Fi joins. `bar` takes the status
// bar's star each time it changes, under the display's lock: shown while Gemini is ready and Wi-Fi joined, the old's
// rule. At kReady, before Wi-Fi starts, so the first join is heard.
void Start(void (*bar)(bool star));
// The bench word `gemini`: the key's state (stored or none, never the key), the check, the last answer and the star;
// `gemini check` checks the key again. With CONFIG_FOLLOUP_BENCH_GEMINI_KEY, `gemini key <key>` stores a key and
// `gemini forget` erases it, answering only "key saved", "key refused" or the like (SECRETS §7, §8).
void Console(const char *arg);

}  // namespace folloup::live_gemini
