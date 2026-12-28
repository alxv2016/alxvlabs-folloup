// Host test of hands-free recording's rules, on the computer with no board and no LVGL (FOLLOUP_UI_PORT §20). When the
// wake word listens (components/folloup/hands_free_rules.h): only with Mic and Wake word on, the panel awake, no
// overlay, no lock, no recording or its sheet, a card in and no format running; any one of those lost stops it, and a save or a
// transcription under way does not (the phrase is refused then with the error sound). How a recording that
// "Hey Sticky" started ends (record_rules::Pause in components/folloup/record_rules.h): the first kIgnoreMs are passed
// over, so the phrase's own loud block is no speech; speech then a quiet kPauseMs ends it, and speech again before
// that resets the count; no speech for kLeadInMs ends it as no speech. Speech is a block's swing about its mean, in raw
// samples, of kSpeechSwing (250) and kSpeechOverFloor (4) times the quietest block's, so a steady room's hum is not
// speech; the floor and the loudest swing are kept for the log a walk tunes from.
// Build and run: bash tests/host/run.sh hands_free_rules

#include <cstdint>
#include <cstdio>

#include "../../components/folloup/hands_free_rules.h"
#include "../../components/folloup/record_rules.h"

using folloup::hands_free_rules::Listen;
using folloup::hands_free_rules::Moment;
using folloup::record_rules::kIgnoreMs;
using folloup::record_rules::kLeadInMs;
using folloup::record_rules::kPauseMs;
using folloup::record_rules::Pause;
using folloup::record_rules::PauseVerdict;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const char *what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what);
    }
}

constexpr int32_t kStep = 100;  // record.cpp reads the swing every 100 ms

// Swings about the block's mean, in raw samples: a quiet room, a voice, the phrase's own loud tail.
constexpr uint16_t kQuiet = 100;
constexpr uint16_t kVoice = 2000;
constexpr uint16_t kPhrase = 3000;

constexpr Moment kReady = {true, true, false, false, false, false, true, false};

// Feeds `swing` for `ms`, a step at a time, and returns the first verdict that is not kGoOn (or kGoOn), and when.
PauseVerdict Feed(Pause &pause, uint16_t swing, int32_t ms, int32_t *at_ms = nullptr)
{
    for (int32_t t = kStep; t <= ms; t += kStep) {
        const PauseVerdict v = pause.Step(swing, kStep);
        if (v != PauseVerdict::kGoOn) {
            if (at_ms != nullptr) {
                *at_ms = t;
            }
            return v;
        }
    }
    return PauseVerdict::kGoOn;
}

void TestListen()
{
    Check(Listen(kReady), "it listens with Mic and Wake word on, awake, nothing open, idle, a card in");
    Moment m = kReady;
    m.mic = false;
    Check(!Listen(m), "Mic off: it never listens");
    m = kReady;
    m.wake_word = false;
    Check(!Listen(m), "Wake word off: it never listens");
    m = kReady;
    m.asleep = true;
    Check(!Listen(m), "asleep: it listens only while awake");
    m = kReady;
    m.overlay = true;
    Check(!Listen(m), "a dialog, sheet or keyboard open: it waits");
    m = kReady;
    m.locked = true;
    Check(!Listen(m), "the lock screen stands: a voice passes no lock");
    m = kReady;
    m.recording = true;
    Check(!Listen(m), "a recording or its sheet: the microphone is Record's");
    m = kReady;
    m.card = false;
    Check(!Listen(m), "no card: nothing could record");
    m = kReady;
    m.formatting = true;
    Check(!Listen(m), "a format runs: nothing responds until its outcome, a voice no more than a press");
}

void TestPhraseIgnored()
{
    Pause pause;
    // The phrase's own block, loud, for the first kIgnoreMs and no more: then silence. Not speech, so a lead-in.
    Check(Feed(pause, kPhrase, kIgnoreMs) == PauseVerdict::kGoOn && !pause.Spoke(), "the first 400 ms are passed over: the phrase is no speech");
    int32_t at = 0;
    Check(Feed(pause, kQuiet, kLeadInMs, &at) == PauseVerdict::kNoSpeech, "silence after the phrase ends it as no speech");
    Check(at + kIgnoreMs == kLeadInMs, "at the 4 s lead-in, counted from the start");
    Check(pause.Floor() == kQuiet && pause.Loudest() == kQuiet, "the log's floor and loudest leave the passed-over phrase out");
}

void TestSpeechThenPause()
{
    Pause pause;
    Check(pause.Floor() == 0 && pause.Loudest() == 0, "before any reading the floor and loudest are 0");
    Feed(pause, kQuiet, kIgnoreMs);
    Check(Feed(pause, kQuiet, 500) == PauseVerdict::kGoOn, "a quiet start goes on");
    Check(Feed(pause, kVoice, 2000) == PauseVerdict::kGoOn && pause.Spoke(), "speech goes on, and is heard");
    int32_t at = 0;
    Check(Feed(pause, kQuiet, 5000, &at) == PauseVerdict::kPaused, "a quiet after speech ends it");
    Check(at == kPauseMs, "after 1.5 s of quiet");
    Check(pause.Floor() == kQuiet && pause.Loudest() == kVoice, "the log's floor is the room and its loudest the voice");
}

void TestSpeechResetsPause()
{
    Pause pause;
    Feed(pause, kQuiet, kIgnoreMs + kStep);
    Feed(pause, kVoice, 1000);
    Check(Feed(pause, kQuiet, kPauseMs - kStep) == PauseVerdict::kGoOn, "a quiet just under 1.5 s goes on");
    Feed(pause, kVoice, kStep);
    int32_t at = 0;
    Check(Feed(pause, kQuiet, 5000, &at) == PauseVerdict::kPaused && at == kPauseMs, "speech again resets the count: a whole 1.5 s more");
}

void TestNoLeadInAfterSpeech()
{
    Pause pause;
    Feed(pause, kQuiet, kIgnoreMs + kStep);
    Feed(pause, kVoice, kStep);
    // Long speech runs past the lead-in: it is never "no speech" once speech was heard.
    Check(Feed(pause, kVoice, kLeadInMs * 2) == PauseVerdict::kGoOn, "speech past 4 s goes on: the lead-in counts only before speech");
}

void TestRoomHum()
{
    Pause pause;
    Feed(pause, kPhrase, kIgnoreMs);
    // A steady hum swinging 900, over the bar of 250: the floor learns it, so it is no speech.
    Check(Feed(pause, 900, kLeadInMs) == PauseVerdict::kNoSpeech && !pause.Spoke(), "a steady hum over 250 is not speech: the lead-in ends it");
    Pause loud;
    Feed(loud, kPhrase, kIgnoreMs);
    Feed(loud, 900, 300);
    Check(Feed(loud, 3599, kStep) == PauseVerdict::kGoOn && !loud.Spoke(), "under four times the hum is not speech");
    Check(Feed(loud, 3600, kStep) == PauseVerdict::kGoOn && loud.Spoke(), "four times the hum is");
}

// The floor is the quietest block after the phrase: a swing steady from the first block counted is the room, not
// speech, however loud — speech is told by rising over the quiet between words.
void TestSteadyFirstBlock()
{
    Pause pause;
    Feed(pause, kPhrase, kIgnoreMs);
    Check(Feed(pause, kVoice, kLeadInMs) == PauseVerdict::kNoSpeech, "a swing steady from the first counted block is the room: no speech");
}

// In a silent room 250 is the bar, whatever four times the floor is; in the V1.0's room, swinging about 50, four times it is.
void TestSpeechFloor()
{
    Pause pause;
    Feed(pause, 0, kIgnoreMs);
    Feed(pause, 0, 200);
    Feed(pause, 249, 200);
    Check(!pause.Spoke(), "on a silent room, a swing of 249 is not speech: speech swings 250 at least");
    Feed(pause, 250, kStep);
    Check(pause.Spoke(), "250 is");
    Pause room;
    Feed(room, kPhrase, kIgnoreMs);
    Feed(room, 70, 200);
    Check(Feed(room, 279, kStep) == PauseVerdict::kGoOn && !room.Spoke(), "on a room swinging 70, 279 is not speech");
    Check(Feed(room, 280, kStep) == PauseVerdict::kGoOn && room.Spoke(), "280, four times it, is");
}

}  // namespace

int main()
{
    TestListen();
    TestPhraseIgnored();
    TestSpeechThenPause();
    TestSpeechResetsPause();
    TestNoLeadInAfterSpeech();
    TestRoomHum();
    TestSteadyFirstBlock();
    TestSpeechFloor();
    std::printf("hands-free rules test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
