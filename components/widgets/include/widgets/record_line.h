// The record line: one line of a follow-up's header — a glyph for what the recording holds, its time, a dot, its length, the pin every
// follow-up carries and a tag for its kind — on a follow-up's row in the timeline and over the words on the Sticky (DESIGN → Components →
// Timeline, Sticky). It is `spacing.xl` high on `caption`'s line, and it is no control: no stop, no press.

#pragma once

#include <cstdint>

#include "lvgl.h"

namespace widgets {

// The two looks the approved drafts give the line: the follow-up row's, whose line has no room to spare — the pin by its ink, `spacing.xs`
// before the tag, and the tag's words' half pixel on the left — and the Sticky card's wider line, the pin in a 32 px box of its own before the
// tag and the half pixel on the right.
enum class RecordLineLook : uint8_t { kRow, kCard };

struct RecordLineItem {
    bool audio_only;        // the audio glyph; false: the transcript glyph
    const char *time;       // "9:15 AM"; the caller formats it
    const char *duration;   // "8 s"
    const char *tag;        // "To-do", "Idea", "Note"; nullptr for none
    bool pinned;            // the pin before the tag
};

struct RecordLine {
    lv_obj_t *root;      // `width` wide, `spacing.xl` high; the caller places it
    lv_obj_t *glyph;
    lv_obj_t *time;
    lv_obj_t *dot;
    lv_obj_t *duration;
    lv_obj_t *pin;
    lv_obj_t *tag;
    int32_t width;
    RecordLineLook look;
};

// The line's parts in `root`, the glyph in a 32 px box at its left, the tag flush with its right edge. `SetRecordLine` fills it and
// places every part again, so a line that changes words changes in place. The glyph and the pin stand centred by their body on the
// digits' ink, and the dot on the same line.
RecordLine MakeRecordLine(lv_obj_t *parent, int32_t width, RecordLineLook look);
void SetRecordLine(const RecordLine &line, const RecordLineItem &item);
// The doubled y of the digits' ink centre in a line's own coordinates, so a mark beside the line (the timeline's checkbox) can stand on
// the same line: `(centre2 - height) / 2` is the top of a box that is `height` high.
int32_t RecordLineDigitsCentre2();

}  // namespace widgets
