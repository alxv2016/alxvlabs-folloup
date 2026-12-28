// The live Wi-Fi (FOLLOUP_UI_PORT §19, slice 4): wifi_service behind the Wi-Fi screen's WifiData, Settings' Wi-Fi
// toggle and the access point's name and address, through model.h's LiveWifi. live_model starts it and owns the
// status bar.

#pragma once

#include <cstdint>

#include "widgets/status_bar.h"

namespace folloup::live_wifi {

// Starts the service, which joins the saved network or waits with none, and sets LiveWifi. `bar` takes the status
// bar's Wi-Fi glyph each time it changes, under the display's lock, and once from here with the first. `page_join`
// hears the setup page's own join land (true) or fail (false), once, on LVGL's task under the lock (NotePageJoin). At
// kReady.
void Start(void (*bar)(widgets::WifiState state), void (*page_join)(bool joined) = nullptr);
// The setup page started a join, the service's count `generation` (web_portal::WriteOutcome::join_generation): its
// outcome is told to `page_join` once, however long it takes. A later join, a disconnect, a forget or the radio turned
// off ends it untold, and so does every other join: the boot's rejoin and a saved network's drops are never the page's
// (FOLLOUP_UI_PORT §19, The setup page's cue). Under the display's lock, from any task.
void NotePageJoin(uint32_t generation);
// The bench word `wifi`: the radio, the network joined, its address and signal, the saved network's name, the join
// and the scan as the screen has them, and the internal heap left. Reads only, and never a password.
void Console(const char *arg);

}  // namespace folloup::live_wifi
