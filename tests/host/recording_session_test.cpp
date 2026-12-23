// Host test of the capture (components/recording_service/capture.cpp) and the recording session
// (components/recording_session_service), slice 3 of the port, on the computer with no board: the microphone service,
// the card's busy flag and the archive's save are stand-ins the test sets, and the capture task runs inline, a read at
// a time, until the test stops it. It checks the capture — Arm takes the microphone once and only when it is free,
// Finish, Cancel and the cap let it go only when the recorder holds it, the first 200 ms after Arm are dropped, a
// fresh start and the pre-roll's last second, the 10 s cap on the capture task — and the session: the press, long
// press and release over it, the clip's check (too short under 500 ms, no speech with fewer than three windows of 240
// samples peaking at 700), the tag saving to the archive or Discard throwing it away, the blocked reasons, a release
// after the cap's clip has landed, and a release while only armed (FOLLOUP_UI_PORT §19; STICKY_HARDWARE_SPECS §4.2).
// Slice 5's paths, over a stand-in transcription service: a save with Gemini ready starts the clip's transcription,
// one with Gemini not ready or a refused start ends "saved without transcription"; BeginArchivedTranscription loads
// the recording from the card and starts it, refuses while one runs, and fails when the audio does not load or the
// service refuses; the transcription's end writes the transcript beside the recording, or keeps the recording without
// one when no transcript came or the card refused it; and a transcription in flight blocks the press.
// host-sources: components/recording_service/capture.cpp components/recording_service/recording_service.cpp
// host-sources: components/recording_session_service/recording_session_service.cpp
// Build and run: bash tests/host/run.sh recording_session

#include <cstdio>
#include <string>
#include <vector>

#include "board_config.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "microphone_service.h"
#include "recording_archive_service.h"
#include "recording_service.h"
#include "recording_session_service.h"
#include "storage_service.h"
#include "transcription_service.h"

namespace rs = recording_service;
namespace session = recording_session_service;
namespace archive = recording_archive_service;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
    }
}

// --- The stand-ins --------------------------------------------------------------------------------------------------

// The microphone: one claim, as microphone_service's; a read serves the signal from its next sample.
bool s_claimed = false;
int s_enables = 0;
int s_disables = 0;
int (*s_signal)(size_t index) = nullptr;
size_t s_served = 0;   // samples served since the last Arm's Enable
int s_reads = 0;       // reads served in this pump
int s_reads_left = 0;  // reads the pump allows before it stops the task
struct StopTask {};
void (*s_on_disable)() = nullptr;  // runs once inside the next Disable: the cap's window before its event

// The capture task, which Init creates, and the event the recorder sent last.
void (*s_capture_task)(void *) = nullptr;
std::string s_task_name;
int s_events = 0;
rs::State s_last_state = rs::State::kIdle;

// The card and the archive.
bool s_write_busy = false;
bool s_save_ok = true;
int s_saves = 0;
archive::RecordingTag s_saved_tag = archive::RecordingTag::kNote;
size_t s_saved_samples = 0;
// Slice 5: a recording read back (`LoadClip`), and a transcript written beside one (`SaveTranscript`).
bool s_load_ok = true;
std::string s_loaded_id;
bool s_transcript_ok = true;
int s_transcript_saves = 0;
std::string s_transcript_id;
std::string s_transcript_words;

// Gemini and the transcription service: whether Gemini is ready, whether a start is taken, and what was handed over.
bool s_gemini_ready = false;  // off until slice 5's tests, so slice 3's saves start no transcription
bool s_begin_ok = true;
bool s_in_flight = false;
int s_begins = 0;
size_t s_begun_samples = 0;

int Silence(size_t) { return 0; }
int Ramp(size_t i) { return static_cast<int>(i % 30000); }
int Loud(size_t i) { return (i % 2) == 0 ? 2000 : -2000; }  // every window peaks at 2000: speech to the check
// The V1.0's quiet room: an offset near 1600 with a spread of about 50 (FOLLOUP_UI_PORT §19, The microphone's walk).
int QuietRoom(size_t i) { return 1600 + static_cast<int>(i % 7) * 15 - 45; }
int OffsetHum(size_t i) { return (i % 2) == 0 ? 2290 : 910; }        // 690 either side of 1600: just under the check
int OffsetSpeech(size_t i) { return (i % 2) == 0 ? 3600 : -400; }    // 2000 either side of 1600: speech on the offset
// One sample a window, 240 apart, leaves the offset by 1000 one way only: the window's mean moves by about 4, so
// each window peaks about 996 from it on that side alone. Either side must count.
int UpSpikes(size_t i) { return (i % 240) == 120 ? 2600 : 1600; }
int DownSpikes(size_t i) { return (i % 240) == 120 ? 600 : 1600; }
// 700 exactly either side of the mean: the check's own threshold, which counts.
int OffsetAt700(size_t i) { return (i % 2) == 0 ? 2300 : 900; }
int Offset(size_t) { return 1500; }                          // the board's DC offset, with no speech in it

BaseType_t NoteTask(void (*task)(void *), const char *name, void *)
{
    s_capture_task = task;
    s_task_name = name;
    return pdPASS;
}

// An idle task polls with a delay: the pump ends there, as it does when its reads run out.
void StopAtDelay(TickType_t) { throw StopTask{}; }

// Runs the capture task until it has served `reads` reads of 480 samples, or goes idle.
void Pump(int reads)
{
    s_reads = 0;
    s_reads_left = reads;
    try {
        s_capture_task(nullptr);
    } catch (const StopTask &) {
    }
}

// The recorder's events: counted, and handed to the session once the session's tests begin, as live_model hands them
// on the device. Before that the capture is tested alone, so the session's check never drops a short test clip.
bool s_forward = false;
void OnRecording(const rs::Event &event, void *)
{
    ++s_events;
    s_last_state = event.state;
    if (s_forward) {
        session::HandleRecordingEvent(event);
    }
}

int FirstSample(const rs::RecordedClipPtr &clip)
{
    int first = -1;
    clip->ForEachChunk([&](const int16_t *samples, size_t count) {
        if (first < 0 && count > 0) {
            first = samples[0];
        }
    });
    return first;
}

constexpr size_t kSettle = 16000 * board_config::kMicLevelSettleMs / 1000;  // 3200 samples
constexpr int kRead = 480;

}  // namespace

namespace microphone_service {
esp_err_t Init() { return ESP_OK; }
esp_err_t Enable()
{
    if (s_claimed) {
        return ESP_ERR_INVALID_STATE;
    }
    s_claimed = true;
    ++s_enables;
    s_served = 0;
    return ESP_OK;
}
esp_err_t Disable()
{
    ++s_disables;
    s_claimed = false;
    if (void (*run)() = s_on_disable; run != nullptr) {
        s_on_disable = nullptr;
        run();
    }
    return ESP_OK;
}
esp_err_t ReadSamples(int16_t *dest, size_t sample_count, size_t *samples_read, uint32_t)
{
    if (s_reads_left-- <= 0) {
        throw StopTask{};
    }
    for (size_t i = 0; i < sample_count; ++i) {
        dest[i] = static_cast<int16_t>(s_signal(s_served + i));
    }
    s_served += sample_count;
    *samples_read = sample_count;
    ++s_reads;
    return ESP_OK;
}
uint8_t LastInputLevelPercent() { return 7; }
}  // namespace microphone_service

namespace storage_service {
bool IsWriteBusy() { return s_write_busy; }
}  // namespace storage_service

namespace recording_archive_service {
SaveResult SaveClip(const recording_service::RecordedClip &clip, const SaveOptions &options)
{
    ++s_saves;
    s_saved_tag = options.tag;
    s_saved_samples = clip.sample_count();
    SaveResult result;
    result.success = s_save_ok;
    result.clip_saved = s_save_ok;
    result.metadata_saved = s_save_ok;
    result.recording_id = s_save_ok ? "20261222-101500-ab12" : "";
    result.error_code = s_save_ok ? "" : "clip_write_failed";
    return result;
}
const char *TagName(RecordingTag tag)
{
    return tag == RecordingTag::kTask ? "task" : tag == RecordingTag::kIdea ? "idea" : "note";
}
recording_service::RecordedClipPtr LoadClip(const std::string &recording_id)
{
    s_loaded_id = recording_id;
    if (!s_load_ok) {
        return nullptr;
    }
    recording_service::RecordedClip::ChunkList chunks;
    chunks.emplace_back(8000, static_cast<int16_t>(900));
    return std::make_shared<recording_service::RecordedClip>(16000, 8000, std::move(chunks));
}
SaveResult SaveTranscript(const std::string &recording_id, const std::string &transcript)
{
    ++s_transcript_saves;
    s_transcript_id = recording_id;
    s_transcript_words = transcript;
    SaveResult result;
    result.success = s_transcript_ok;
    result.transcript_saved = s_transcript_ok;
    result.metadata_saved = s_transcript_ok;
    result.transcript_path = s_transcript_ok ? "/sdcard/recordings/" + recording_id + ".txt" : "";
    result.error_code = s_transcript_ok ? "" : "transcript_write_failed";
    result.error_message = s_transcript_ok ? "" : "Failed to write transcript";
    return result;
}
}  // namespace recording_archive_service

namespace gemini_service {
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.settings.configured = true;
    snapshot.runtime.ready = s_gemini_ready;
    return snapshot;
}
}  // namespace gemini_service

namespace transcription_service {
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.initialized = true;
    snapshot.provider_ready = s_gemini_ready;
    snapshot.request_in_flight = s_in_flight;
    snapshot.last_status_message = s_begin_ok ? "" : "Transcription unavailable";
    snapshot.last_error_code = s_begin_ok ? "" : "provider_not_ready";
    snapshot.last_error_message = s_begin_ok ? "" : "Gemini is not ready yet";
    return snapshot;
}
bool RequestInFlight() { return s_in_flight; }
bool BeginTranscription(recording_service::RecordedClipPtr clip)
{
    ++s_begins;
    if (!s_begin_ok || s_in_flight || !clip) {
        return false;
    }
    s_begun_samples = clip->sample_count();
    s_in_flight = true;
    return true;
}
}  // namespace transcription_service

namespace {

// --- The capture ----------------------------------------------------------------------------------------------------

void TestInit()
{
    Check(rs::Init() == ESP_OK && rs::IsInitialized(), "Init answers OK");
    Check(s_capture_task != nullptr && s_task_name == "record_capture", "Init starts the capture task");
    void (*task)(void *) = s_capture_task;
    Check(rs::Init() == ESP_OK && s_capture_task == task, "a second Init starts nothing more");
    Check(rs::GetUiState().max_recording_ms == 10000, "the cap is 10 s");
    rs::SetEventHandler(OnRecording, nullptr);
}

void TestClaim()
{
    s_signal = Ramp;
    const int enables = s_enables;
    const int disables = s_disables;
    Check(rs::Arm() == ESP_OK && s_claimed && s_enables == enables + 1 && rs::GetUiState().armed, "Arm takes the microphone");
    Check(rs::Arm() == ESP_OK && s_enables == enables + 1, "a second Arm while it holds the microphone does not take it again");
    Check(rs::Cancel() == ESP_OK && !s_claimed && s_disables == disables + 1, "Cancel lets it go");
    Check(rs::Cancel() == ESP_OK && s_disables == disables + 1, "a Cancel with nothing held disables nothing");

    s_claimed = true;  // a listener holds it
    const int events = s_events;
    Check(rs::Arm() == ESP_ERR_INVALID_STATE && !rs::GetUiState().armed && s_events == events,
          "with the microphone held by another, Arm is refused and arms nothing");
    Pump(5);
    Check(s_reads == 0, "and the capture task reads nothing");
    Check(rs::Cancel() == ESP_OK && s_claimed && s_disables == disables + 1,
          "a Cancel then never cuts the listener that holds it");
    s_claimed = false;
}

void TestSettleAndFresh()
{
    s_signal = Ramp;
    const int disables = s_disables;
    Check(rs::Arm() == ESP_OK && rs::Start(rs::StartMode::kFresh) == ESP_OK && rs::GetUiState().recording, "armed and started");
    Pump(10);
    Check(rs::Finish() == ESP_OK && s_disables == disables + 1 && !s_claimed, "Finish lets the microphone go");
    const rs::RecordedClipPtr clip = rs::GetRecordedClip();
    Check(clip != nullptr && clip->sample_count() == 10 * kRead - kSettle,
          "the first 200 ms after Arm are dropped: 4800 read, 1600 kept (" +
              std::to_string(clip != nullptr ? clip->sample_count() : 0) + ")");
    Check(clip != nullptr && FirstSample(clip) == static_cast<int>(kSettle), "the clip starts at the 3201st sample");
    Check(clip != nullptr && clip->sample_rate_hz() == 16000 && clip->duration_ms() == 100, "16 kHz, 100 ms");
    Check(s_last_state == rs::State::kClipReady && rs::GetUiState().stop_reason == rs::StopReason::kFinished,
          "the event says the clip is ready, finished");
    Check(rs::Finish() == ESP_ERR_INVALID_STATE && s_disables == disables + 1, "a second Finish disables nothing");
    rs::DiscardClip();
    Check(rs::GetRecordedClip() == nullptr && s_last_state == rs::State::kIdle, "DiscardClip drops it");
}

void TestPreroll()
{
    s_signal = Ramp;
    Check(rs::Arm() == ESP_OK, "armed");
    Pump(10);  // 1600 samples past the settle, in the pre-roll
    Check(rs::Start(rs::StartMode::kIncludePreroll) == ESP_OK, "started with the pre-roll");
    Pump(2);
    Check(rs::Finish() == ESP_OK, "finished");
    rs::RecordedClipPtr clip = rs::GetRecordedClip();
    Check(clip != nullptr && clip->sample_count() == 1600 + 2 * kRead && FirstSample(clip) == static_cast<int>(kSettle),
          "the pre-roll's samples, then the clip's");

    Check(rs::Arm() == ESP_OK && rs::GetRecordedClip() == nullptr, "a new Arm drops the last clip");
    Pump(60);  // 28800 read, 25600 past the settle: the pre-roll keeps its last 16000
    Check(rs::Start(rs::StartMode::kIncludePreroll) == ESP_OK && rs::Finish() == ESP_OK, "started and finished at once");
    clip = rs::GetRecordedClip();
    Check(clip != nullptr && clip->sample_count() == 16000 && FirstSample(clip) == 60 * kRead - 16000,
          "the pre-roll holds the last second");
    rs::DiscardClip();
}

void TestCap()
{
    s_signal = Loud;
    const int disables = s_disables;
    Check(rs::Arm() == ESP_OK && rs::Start(rs::StartMode::kFresh) == ESP_OK, "armed and started");
    Pump(400);
    const int needed = static_cast<int>((kSettle + 160000 + kRead - 1) / kRead);  // 340 reads
    const rs::RecordedClipPtr clip = rs::GetRecordedClip();
    Check(clip != nullptr && clip->sample_count() == 160000 && clip->duration_ms() == 10000, "the cap ends the clip at 10 s");
    Check(s_reads == needed, "the capture reads no further once the cap ended it (" + std::to_string(s_reads) + ")");
    Check(rs::GetUiState().stop_reason == rs::StopReason::kMaxDuration && s_last_state == rs::State::kClipReady &&
              !s_claimed && s_disables == disables + 1,
          "the cap's clip is ready, its reason the cap, the microphone let go once");
    Check(rs::Finish() == ESP_ERR_INVALID_STATE && s_disables == disables + 1, "a Finish after the cap disables nothing");
    rs::DiscardClip();
}

// --- The session ----------------------------------------------------------------------------------------------------

session::Context kNone = {};

// Holds a recording of `reads` reads of the signal and releases it.
bool Record(int (*signal)(size_t), int reads)
{
    s_signal = signal;
    if (!session::HandlePowerPressDown(kNone) || !session::HandlePowerLongPressStart(kNone)) {
        return false;
    }
    Pump(reads);
    return session::HandlePowerPressUp(kNone);
}

void TestSessionSaves()
{
    s_forward = true;
    Check(session::Init() == ESP_OK && session::GetSnapshot().phase == session::Phase::kIdle, "the session starts idle");
    Check(session::HandlePowerPressDown(kNone) && session::GetSnapshot().phase == session::Phase::kArmed && s_claimed,
          "the press arms the recorder");
    Check(session::HandlePowerLongPressStart(kNone) && session::GetSnapshot().phase == session::Phase::kRecording,
          "the long press starts the clip");
    Pump(static_cast<int>((kSettle + 16000) / kRead));
    Check(session::HandlePowerPressUp(kNone) && !s_claimed, "the release ends it and lets the microphone go");
    session::Snapshot snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kAwaitingTagSelection && snap.has_clip && snap.duration_ms == 1000,
          "a second of speech waits on the tag");
    Check(session::HandlePowerPressDown(kNone) == false && session::GetSnapshot().phase == session::Phase::kAwaitingTagSelection,
          "a press while the tag is awaited does nothing");

    const int saves = s_saves;
    Check(session::SubmitTagSelection(1) && s_saves == saves + 1 && s_saved_tag == archive::RecordingTag::kTask &&
              s_saved_samples == 16000,
          "Task saves the clip to the archive as a task");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kComplete && snap.clip_saved && snap.last_saved_recording_id == "20261222-101500-ab12" &&
              !snap.request_in_flight,
          "saved, with the archive's id, and no transcription while Gemini is not ready");
    Check(snap.last_status_message == "Recording saved without transcription", "it says so, as the old's");
    Check(rs::GetRecordedClip() == nullptr, "the clip is dropped once saved");
    Check(!session::SubmitTagSelection(0) && s_saves == saves + 1, "with no clip waiting, a tag saves nothing");

    Check(Record(Loud, 40) && session::SubmitTagSelection(3), "Discard");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kComplete && !snap.clip_saved && s_saves == saves + 1 && rs::GetRecordedClip() == nullptr,
          "Discard throws the clip away and writes nothing");

    s_save_ok = false;
    Check(Record(Loud, 40) && !session::SubmitTagSelection(2) && s_saved_tag == archive::RecordingTag::kIdea,
          "a save the card refuses answers false");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kFailed && !snap.clip_saved && snap.last_error_code == "clip_write_failed",
          "and the session failed, with the archive's error");
    s_save_ok = true;
}

void TestSessionChecks()
{
    Check(Record(Silence, 40), "a second of silence");
    session::Snapshot snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kFailed && snap.last_error_code == "recording_too_quiet" && rs::GetRecordedClip() == nullptr,
          "no speech: failed, the clip dropped");

    // The capture's offset is not speech: each window's peak is taken from its own mean.
    Check(Record(QuietRoom, 40), "a second of a quiet room on the offset");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kFailed && snap.last_error_code == "recording_too_quiet", "the offset alone is no speech");
    Check(Record(OffsetHum, 40), "a second swinging 690 about the offset");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kFailed && snap.last_error_code == "recording_too_quiet", "690 from the mean is under the check");
    Check(Record(OffsetSpeech, 40) && session::SubmitTagSelection(3), "a second of speech on the offset");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kComplete && snap.last_error_code.empty(), "speech on the offset opens the sheet");
    Check(Record(UpSpikes, 40) && session::SubmitTagSelection(3), "a second of spikes above the offset only");
    Check(session::GetSnapshot().phase == session::Phase::kComplete, "a peak above the mean alone is speech");
    Check(Record(DownSpikes, 40) && session::SubmitTagSelection(3), "a second of spikes below the offset only");
    Check(session::GetSnapshot().phase == session::Phase::kComplete, "a peak below the mean alone is speech");
    Check(Record(OffsetAt700, 40) && session::SubmitTagSelection(3), "a second swinging 700 about the offset");
    Check(session::GetSnapshot().phase == session::Phase::kComplete, "700 from the mean is the threshold, and counts");

    Check(Record(Loud, static_cast<int>((kSettle + 6400) / kRead)), "400 ms of speech");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kFailed && snap.last_error_code == "recording_too_short", "under 500 ms: too short");

    Check(Record(Offset, 40), "a second of the board's DC offset and nothing else");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kFailed && snap.last_error_code == "recording_too_quiet",
          "a steady offset over 700 is no speech: the peak is taken from the window's mean");

    Check(Record(Loud, 0), "a release before any sample");
    Check(session::GetSnapshot().phase == session::Phase::kSaving && !session::GetSnapshot().has_clip && !s_claimed,
          "an empty clip sends no clip: the session stays Saving, the microphone let go");
    Check(session::HandlePowerPressDown(kNone) && session::HandlePowerPressUp(kNone) &&
              session::GetSnapshot().phase == session::Phase::kIdle && !s_claimed,
          "a press and a release while only armed: cancelled, idle");
}

void TestSessionBlocked()
{
    const int enables = s_enables;
    s_write_busy = true;
    Check(!session::HandlePowerPressDown(kNone) && session::GetSnapshot().blocked_reason == session::BlockedReason::kStorageBusy,
          "a card being written blocks the press");
    s_write_busy = false;
    session::Context context;
    context.overlay_visible = true;
    Check(!session::HandlePowerPressDown(context) && session::GetSnapshot().blocked_reason == session::BlockedReason::kOverlayVisible,
          "an overlay blocks it");
    context = {};
    context.transcription_in_flight = true;
    Check(!session::HandlePowerPressDown(context) &&
              session::GetSnapshot().blocked_reason == session::BlockedReason::kTranscriptionInFlight,
          "a transcription running blocks it");
    Check(s_enables == enables && !s_claimed, "a blocked press never takes the microphone");

    s_claimed = true;  // a listener holds it
    Check(!session::HandlePowerPressDown(kNone), "the microphone held by another: the press fails");
    const session::Snapshot snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kFailed && snap.blocked_reason == session::BlockedReason::kRecorderUnavailable &&
              snap.last_error_code == "record_arm_failed",
          "as the recorder unavailable");
    s_claimed = false;
}

// The cap's clip lands on the capture task while OK is still down: the release that follows finds the tag awaited and
// leaves it so.
void TestReleaseAfterCap()
{
    s_signal = Loud;
    Check(session::HandlePowerPressDown(kNone) && session::HandlePowerLongPressStart(kNone), "recording");
    Pump(400);
    Check(session::GetSnapshot().phase == session::Phase::kAwaitingTagSelection, "the cap's clip waits on the tag");
    Check(!session::HandlePowerPressUp(kNone) && session::GetSnapshot().phase == session::Phase::kAwaitingTagSelection &&
              rs::GetRecordedClip() != nullptr,
          "the release after it changes nothing");
    Check(session::SubmitTagSelection(0) && s_saved_tag == archive::RecordingTag::kNote && s_saved_samples == 160000,
          "and Note saves the whole 10 s");
}

// The release inside the cap's window: the capture task has taken the clip and is letting the microphone go, and its
// event has not landed. The release moves Recording to Saving and Finish is refused; the cap's event then moves Saving
// on with the clip kept, which the live model waits for (FOLLOUP_UI_PORT §19, Record's hold and save).
bool s_release_returned = false;
session::Phase s_phase_after_release = session::Phase::kIdle;
bool s_finish_refused = false;
void ReleaseInsideCap()
{
    s_release_returned = session::HandlePowerPressUp(kNone);
    s_phase_after_release = session::GetSnapshot().phase;
    s_finish_refused = rs::Finish() == ESP_ERR_INVALID_STATE;
}

void TestReleaseInsideCap()
{
    s_signal = Loud;
    const int disables = s_disables;
    Check(session::HandlePowerPressDown(kNone) && session::HandlePowerLongPressStart(kNone), "recording again");
    s_on_disable = ReleaseInsideCap;
    Pump(400);
    Check(s_release_returned && s_phase_after_release == session::Phase::kSaving && s_finish_refused,
          "a release in the cap's window moves to Saving, and Finish is refused: the cap has the clip");
    const session::Snapshot snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kAwaitingTagSelection && snap.has_clip && rs::GetRecordedClip() != nullptr,
          "the cap's event then lands the clip, awaiting its tag");
    Check(s_disables == disables + 1 && !s_claimed, "the microphone let go once");
    Check(session::SubmitTagSelection(3) && session::HandlePowerPressDown(kNone),
          "a Discard frees the session for the next press");
    (void)session::HandlePowerPressUp(kNone);
}

// --- The transcription (slice 5) ------------------------------------------------------------------------------------

// The transcription service's end, as its worker tells it: a transcript, or none with Google's error.
void EndTranscription(const char *transcript, const char *error_code = "")
{
    s_in_flight = false;
    transcription_service::Event event;
    event.snapshot.initialized = true;
    event.snapshot.request_in_flight = false;
    event.snapshot.last_transcript = transcript;
    event.snapshot.last_error_code = error_code;
    event.snapshot.last_error_message = *error_code != '\0' ? "Google said no" : "";
    session::HandleTranscriptionEvent(event);
}

void TestSaveTranscribes()
{
    s_gemini_ready = true;
    const int begins = s_begins;
    Check(Record(Loud, 40) && session::SubmitTagSelection(0), "a note saved with Gemini ready");
    session::Snapshot snap = session::GetSnapshot();
    Check(s_begins == begins + 1 && s_begun_samples == 40 * kRead - kSettle, "the saved clip is handed to the transcription");
    Check(snap.phase == session::Phase::kTranscribing && snap.request_in_flight &&
              snap.last_status_message == "Transcribing recording" && rs::GetRecordedClip() == nullptr,
          "the session is Transcribing, the recorder's copy let go");
    Check(!session::HandlePowerPressDown(kNone) && session::GetSnapshot().phase == session::Phase::kTranscribing,
          "a press while it is transcribed does nothing");

    const int saves = s_transcript_saves;
    EndTranscription("Buy milk and eggs.");
    snap = session::GetSnapshot();
    Check(s_transcript_saves == saves + 1 && s_transcript_id == "20261222-101500-ab12" &&
              s_transcript_words == "Buy milk and eggs.",
          "its end writes the transcript beside the saved recording");
    Check(snap.phase == session::Phase::kComplete && snap.transcript_saved && !snap.request_in_flight &&
              snap.last_status_message == "Transcript saved to SD" && snap.last_transcript == "Buy milk and eggs.",
          "Complete, the transcript saved");

    // Google's no: the recording stays, with no transcript, and the error kept.
    Check(Record(Loud, 40) && session::SubmitTagSelection(1), "a task saved with Gemini ready");
    EndTranscription("", "RESOURCE_EXHAUSTED");
    snap = session::GetSnapshot();
    Check(s_transcript_saves == saves + 1 && snap.phase == session::Phase::kComplete && !snap.transcript_saved &&
              snap.last_status_message == "Recording saved without transcription" &&
              snap.last_error_code == "RESOURCE_EXHAUSTED",
          "no transcript: saved without one, Google's code kept");

    // The card refuses the transcript.
    s_transcript_ok = false;
    Check(Record(Loud, 40) && session::SubmitTagSelection(2), "an idea saved with Gemini ready");
    EndTranscription("A shed for the bikes.");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kComplete && !snap.transcript_saved &&
              snap.last_status_message == "Recording saved without transcription",
          "a transcript the card refused: saved without one");
    s_transcript_ok = true;

    // A start the service refuses.
    s_begin_ok = false;
    Check(Record(Loud, 40) && session::SubmitTagSelection(0), "a note saved, its transcription refused");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kComplete && !snap.request_in_flight &&
              snap.last_status_message == "Recording saved without transcription" && rs::GetRecordedClip() == nullptr,
          "a refused start: saved without transcription, the clip let go");
    s_begin_ok = true;
}

void TestArchivedTranscription()
{
    s_gemini_ready = true;
    // The service's request in flight blocks a press, whatever the caller's Context says: Vibe check's, say.
    s_in_flight = true;
    Check(!session::HandlePowerPressDown(kNone) &&
              session::GetSnapshot().blocked_reason == session::BlockedReason::kTranscriptionInFlight,
          "the service's request in flight blocks the press");
    s_in_flight = false;

    Check(!session::BeginArchivedTranscription(""), "no id, no transcription");
    const int begins = s_begins;
    Check(session::BeginArchivedTranscription("20261201-080000-cd34") && s_loaded_id == "20261201-080000-cd34" &&
              s_begins == begins + 1 && s_begun_samples == 8000,
          "a recording on the card is read back and handed to the transcription");
    session::Snapshot snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kTranscribing && snap.clip_saved && snap.request_in_flight,
          "Transcribing, the recording already saved");
    s_loaded_id.clear();
    Check(!session::BeginArchivedTranscription("20261201-090000-ef56") && s_loaded_id.empty() && s_begins == begins + 1,
          "while one runs, another is refused before its audio is read");
    Check(!session::HandlePowerPressDown(kNone) && session::GetSnapshot().phase == session::Phase::kTranscribing,
          "a press while it is transcribed does nothing");
    EndTranscription("Call the dentist on Friday.");
    snap = session::GetSnapshot();
    Check(s_transcript_id == "20261201-080000-cd34" && s_transcript_words == "Call the dentist on Friday." &&
              snap.phase == session::Phase::kComplete && snap.transcript_saved,
          "its end writes the transcript beside the archived recording");

    s_load_ok = false;
    Check(!session::BeginArchivedTranscription("20261201-100000-gh78"), "audio that does not load");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kFailed && snap.last_error_code == "clip_load_failed" &&
              snap.last_status_message == "Couldn't load recording audio",
          "fails as the old's: Couldn't load recording audio");
    s_load_ok = true;

    s_begin_ok = false;
    Check(!session::BeginArchivedTranscription("20261201-110000-ij90"), "a start the service refuses");
    snap = session::GetSnapshot();
    Check(snap.phase == session::Phase::kFailed && snap.last_error_code == "provider_not_ready" &&
              snap.last_status_message == "Transcription unavailable" && !snap.request_in_flight,
          "fails with the service's refusal");
    s_begin_ok = true;

    // An event while nothing is transcribed changes nothing.
    const int saves = s_transcript_saves;
    EndTranscription("Stray words.");
    Check(s_transcript_saves == saves && session::GetSnapshot().phase == session::Phase::kFailed,
          "an end with no transcription running writes nothing");
}

}  // namespace

int main()
{
    host_stub::g_task_create = NoteTask;
    host_stub::g_task_delay = StopAtDelay;
    TestInit();
    TestClaim();
    TestSettleAndFresh();
    TestPreroll();
    TestCap();
    TestSessionSaves();
    TestSessionChecks();
    TestSessionBlocked();
    TestReleaseAfterCap();
    TestReleaseInsideCap();
    TestSaveTranscribes();
    TestArchivedTranscription();
    std::printf("recording session test: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
