// Details: one recording, opened from the Open action of Follow-ups, Notes or To-dos — the earlier firmware's Details page on the kit, over the mock model (FOLLOUP_UI_PORT §3, §13).
// The date is the title; under it the header line (what the recording holds, its time and length, the pin of a follow-up, the recording's kind as the tag at its right end); then the
// transcript in a text view that opens for reading, or, for audio only, the empty block; Back, alone or beside Transcribe; and the global footer. A transcription's news — the wait, the
// outcome — comes as the kit's Toast over the foot.

#pragma once

#include <memory>

#include "empty_block.h"
#include "lvgl.h"
#include "mock_model.h"
#include "router/screen.h"
#include "widgets/record_line.h"
#include "widgets/text_view.h"

namespace folloup::details {

// The route's factory (`details`, the recording's id as the param): the screen, built when it is pushed. The recording is the one the deck it was opened from holds (OpenDetails); a
// missing id, or one no deck holds, is refused and nothing on the glass changes.
std::unique_ptr<router::Screen> Make(const char *param);
// Shows `data` and `status` in place — a variant switch, or a transcription's start and its outcome. A transcription's news is told once for each change of
// `data.transcribe.generation`, an outcome only once in all (the model's `told`), and a wait whenever the screen is built while it lasts. Does nothing when the screen is not up.
void Apply(const DetailsData &data, const widgets::DeviceStatus &status);

// What the screen holds, for the tests: nullptrs while it is not up.
struct Parts {
    lv_obj_t *root = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *title = nullptr;
    widgets::RecordLine line{};      // the glyph, the time, the length, the pin and, at the right end, the recording's kind as its tag
    widgets::TextView words{};
    lv_obj_t *empty = nullptr;       // the empty block: the star over "No transcript yet", or over why Transcribe cannot work
    lv_obj_t *empty_words = nullptr;
    lv_obj_t *back = nullptr;        // Back alone, the full width: a recording with its transcript
    lv_obj_t *back_half = nullptr;   // Back beside Transcribe: audio only
    lv_obj_t *transcribe = nullptr;
    lv_obj_t *footer = nullptr;
};
Parts PartsNow();
// The screen's root, nullptr while it is not up.
lv_obj_t *Root();

}  // namespace folloup::details
