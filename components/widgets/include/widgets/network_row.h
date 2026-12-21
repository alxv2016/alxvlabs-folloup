// A Wi-Fi network row: a network's name over its facts, and its signal at the right end. The connected network and the one
// being joined are the chosen inversion; a press on a row is the request to join it (DESIGN → Components → The kit).

#pragma once

#include <cstdint>

#include "lvgl.h"

namespace widgets {

// A network in range is at rest; the one in use is connected (a check before "Connected"); the one being joined shows
// "Connecting…" and no check. A failed join is no row state: the row goes back to rest, and the screen says why (the Wi-Fi screen as the kit's Toast, FOLLOUP_UI_PORT §16).
enum class NetworkState : uint8_t { kRest, kConnected, kConnecting };

// A row `spacing.list-row-height` high, full width, `rounded.lg`, in the focus group with its ring outside it: the name in
// `caption`, up to 21 characters and then three full stops; under it the facts line in `caption` — an open network says
// "Open", a secured one carries the lock before "Locked", the connected one a check before "Connected" and then its lock
// or "Open", the joining one "Connecting…" — and, at the right end, the signal: its glyph alone, centred on the row's height, with no
// word. `signal` is 0 to 3 bars lit; the unlit bars stay in the light dither (the dark dither on an inverted row),
// the lit ones black (white on an inverted row). The caller owns what a click does (LV_EVENT_CLICKED), and puts the row in a
// list view's root when there are more than a page of them.
lv_obj_t *MakeNetworkRow(lv_obj_t *parent, const char *name, bool locked, int signal, NetworkState state);
// A network's facts changed: its lock, its signal or its state. The row keeps its place and its focus.
void SetNetworkRow(lv_obj_t *row, bool locked, int signal, NetworkState state);

// --- The network line: the Wi-Fi screen's one-line row (FOLLOUP_UI_PORT §16) -------------------------------------------------------------
//
// A network as one line `spacing.target` high: its name in `label`, and at the right end its marks with no word
// beside them — the check of the network in use, the padlock of a secured one and the signal. Each is cut at the
// line's 28 px art box (signal 28 × 21, padlock 20 × 26, check 28 × 20), `sm` apart and `md` in from the row's
// edge (DESIGN → Components → Icons; Exceptions → The check and the lock without words). The name takes the room
// the marks leave, less `md`: a plain cut, whole characters and no mark, while the row is not focused. While it is
// ringed, a name that is too long pages in whole words with "…" at the cut, a step every `motion.self-update`,
// one pass and then it stays on its first page (DESIGN → Exceptions → A long network name's pages). Chosen is the
// inversion, in use is the check; they are not the same: the one in use may stand white while another is chosen.
struct NetworkLineSpec {
    const char *name;
    bool locked;
    int signal;  // 0 to 3 bars lit; the unlit ones stay in the light dither (the dark dither on a chosen row)
    bool in_use;
    bool chosen;
};
// A row `width` wide in the focus group, `rounded.lg`, its ring outside it and no pressed look; `on_click` runs on OK or a tap with `user_data`. The caller puts it in a list view's
// root and calls UpdateListView.
lv_obj_t *MakeNetworkLine(lv_obj_t *parent, int32_t width, const NetworkLineSpec &spec, lv_event_cb_t on_click, void *user_data);
// The network's facts changed: its name, marks or chosen look. The row keeps its place and its focus.
void SetNetworkLine(lv_obj_t *row, const NetworkLineSpec &spec);
// A press chose the row: a name that is paging goes back to its first page and starts its pass again. Nothing for a name that fits.
void RestartNetworkLineName(lv_obj_t *row);
// The name label, for a test; the page it shows (0-based) while it is paging, else -1; and how many pages the name takes (1 when it fits).
lv_obj_t *NetworkLineName(lv_obj_t *row);
int NetworkLinePage(lv_obj_t *row);
int NetworkLinePages(lv_obj_t *row);
// How many characters' room the name has: the room in px and how much of the name shows plain, for a test.
int32_t NetworkLineRoom(lv_obj_t *row);

}  // namespace widgets
