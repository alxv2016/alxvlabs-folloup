// When the wake word listens (FOLLOUP_UI_PORT §20): pure, so tests/host checks it on the computer with no board.

#pragma once

namespace folloup::hands_free_rules {

struct Moment {
    bool mic;            // Settings' Mic
    bool wake_word;      // Settings' Wake word
    bool asleep;         // the panel is asleep: nobody is at the glass, and a recording would wait for the wake
    bool overlay;        // a dialog, a sheet, the keyboard or the Sticky is open
    bool locked;         // the lock screen stands: a lock a voice could pass is no lock
    bool recording;      // a recording or its "Save recording as" sheet: the microphone is Record's
    bool card;           // the SD card is in: nothing records without it
    bool formatting;     // a format runs: nothing responds until its outcome, a voice no more than a press (FOLLOUP_UI_PORT §19)
};

// The listener listens while the phrase could be answered at the glass: by a recording, or, while a clip is written
// or a transcription runs, by the error sound a hold gets then (FOLLOUP_UI_PORT §20).
constexpr bool Listen(const Moment &m)
{
    return m.mic && m.wake_word && !m.asleep && !m.overlay && !m.locked && !m.recording && m.card && !m.formatting;
}

}  // namespace folloup::hands_free_rules
