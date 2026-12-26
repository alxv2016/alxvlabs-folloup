// "Hey Sticky" (WAKE_WORD §1): a microWakeWord streaming model, run with TensorFlow Lite Micro on the Sticky's PDM
// microphone at 16 kHz — the micro frontend's 40 features every 10 ms, an inference every few of them, and the phrase
// heard when the mean of the last few probabilities reaches the model's cutoff. The model is the pack's; the stand-in
// has none, and Available() says so.
//
// The listener runs it: the microphone through the detector on a task of its own, asked to start and stop from
// LVGL's task, which owns the trigger (FOLLOUP_UI_PORT §20). Start(), Feed() and Stop() are the detector's own, for
// one owner on one task — the listener, or the bench's trial with the listener held. GetStats(), TakePeak() and
// TakePeakMean() from any task.
#pragma once

#include <cstddef>
#include <cstdint>

namespace wake_word {

struct Stats {
    uint32_t inferences;      // since Start()
    uint32_t heard;           // since Start()
    uint32_t infer_us;        // the inferences' time, in total
    uint32_t infer_worst_us;  // the slowest inference
    uint32_t feature_us;      // the frontend's time, in total
    uint32_t heard_mean_pm;   // the last detection's mean probability, per mille
    uint32_t arena_used;      // bytes of the arena the model took
    uint32_t arena_bytes;     // the arena's size
    uint32_t stride;          // features per inference
};

// The pack's model is built in.
bool Available();
// The phrase the model hears, "" without one.
const char *Phrase();

// Sets the detector up — the frontend, the interpreter, and its working memory, the tensor arena, in PSRAM. False with
// no model or no memory, with nothing kept. `cutoff` 0 is the model's; over 1 hears nothing and scores every window,
// for a trial that weighs any cutoff from the peak means. A detector already running keeps its own.
bool Start(float cutoff = 0.f);
void Stop();
bool Running();

// The microphone at 16 kHz, mono; true when the phrase was heard in this block.
bool Feed(const int16_t *pcm, size_t count);

Stats GetStats();
// The highest probability since the last call, per mille.
uint32_t TakePeak();
// The highest mean of a full window since the last call, per mille: what the cutoff is compared against.
uint32_t TakePeakMean();
// The last detection's window of probabilities as text, per mille, oldest first ("812,904,…"), or "-" with none.
void HeardWindowText(char *out, size_t cap);

// THE LISTENER. Asks it to listen: it takes the microphone through microphone_service, drops the power-up's first
// kMicLevelSettleMs, and runs the detector until StopListening() or the phrase; while another owner holds the
// microphone or memory is short it tries again each second while asked. False with no model or no memory for its task;
// asked while held, it says yes and listens once the hold ends. Idempotent; from LVGL's task alone, since the task is
// made on first use.
bool StartListening();
// Asks it to stop: the microphone is let go within about a 20 ms block and microphone_service's Disable. A phrase heard
// after this is dropped. Any task.
void StopListening();
// Pauses the listener for a bench trial of the detector: it lets the microphone go (MicHeld() says when) and listens
// again on Hold(false) if it is still asked to; StartListening() and StopListening() during the hold set what it does
// then. Any task.
void Hold(bool held);
// The detector runs on the open microphone.
bool Listening();
// The listener holds the microphone, or is taking or letting it go: an owner that wants it waits until this is false.
bool MicHeld();
// True once for each time the phrase was heard. The listener has stopped by then and let the microphone go, so a
// recording finds it free; it listens again only when asked.
bool TakeHeard();

}  // namespace wake_word
