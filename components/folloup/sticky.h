// The Sticky: an overlay over the screen on top, opened by the footer's Sticky tile — a floating card with the follow-ups one at a time, the
// day over a counter, the record line, the words and, in its foot, Close, Previous and Next. It reads the model's `Sticky()`, the card's on the device, and
// nothing else (FOLLOUP_UI_PORT §3, §8; DESIGN → Components → Sticky).

#pragma once

#include "lvgl.h"
#include "mock_model.h"
#include "widgets/icon_button.h"
#include "widgets/record_line.h"
#include "widgets/text_view.h"

namespace folloup::sticky {

// Opens the card over the active screen, on the first follow-up, for `data` (Sticky() when none is given). Its own focus group while it is
// open; Close gives the buttons back to the footer's Sticky tile. One card at a time; nothing when one is up.
void Open();
void Open(const StickyData &data);
void Close();
bool IsOpen();
// Previous (-1) or Next (+1), wrapping: what the two buttons do. Nothing with fewer than two follow-ups.
void Step(int dir);
// The follow-up on show, 0-based; -1 with none.
int Index();

// What the card holds, for the tests; every pointer is nullptr while it is not open, and the parts a state has not (the buttons with one
// follow-up, the words on the empty page) stay nullptr.
struct Parts {
    lv_obj_t *card;
    lv_obj_t *date;
    lv_obj_t *counter;
    widgets::RecordLine line;
    widgets::TextView words;
    lv_obj_t *empty;
    lv_obj_t *close;
    lv_obj_t *previous;
    lv_obj_t *next;
};
Parts PartsOpen();

}  // namespace folloup::sticky
