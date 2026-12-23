// The live summaries (FOLLOUP_UI_PORT §19, slice 5 part 3): summary_service behind Summary's screen, on the device only.
// live_model starts it, counts the sources at each listing of the card, and tells it when Wi-Fi or Gemini changes.

#pragma once

namespace folloup::live_summary {

// kReady: hears the service, reads the summaries kept on the card, and sets the model's LiveSummary. `recount` makes
// the card's lists due, so the next listing counts the sources again: after a request found none to summarize.
void Start(void (*recount)());
// The notes and to-dos a listing found to feed each summary (summary_service::CountSources), -1 while unknown; under
// the display's lock, or at kBoardUp before LVGL starts. Summary is shown again when it is on top and either changed.
void SetSources(int notes, int todos);
// Wi-Fi or Gemini came or went, under the display's lock: Summary on top shows its cause, or loses it.
void LinkChanged();

}  // namespace folloup::live_summary
