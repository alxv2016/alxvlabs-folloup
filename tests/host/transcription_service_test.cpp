// Host test of the transcription service (components/transcription_service/transcription_service.cpp), slice 5 part 2
// of the port, on the computer with no board and no network: gemini_service is a stand-in the test sets, and the worker
// task is held until the test runs it. It checks the old's guard and messages — no start while Gemini is not ready
// (`provider_not_ready`, or `not_configured` with no key), for an empty clip, or while one runs (the running request
// kept) — that a start is told at once and runs on a task named `transcription`; that the outcome is told once with
// the transcript, or with Google's error and the transcript cleared, and Google's RESOURCE_EXHAUSTED kept as the code;
// that the clip is let go before the handler hears the outcome; that a task that cannot start ends the request; that
// the handler may read the snapshot, no lock held; and that no line logged holds the transcript's words
// (FOLLOUP_UI_PORT §19).
// host-sources: components/transcription_service/transcription_service.cpp
// host-sources: components/recording_service/recording_service.cpp
// Build and run: bash tests/host/run.sh transcription_service

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "recording_service.h"
#include "transcription_service.h"

namespace ts = transcription_service;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const std::string &what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what.c_str());
        std::fflush(stdout);
    }
}

// gemini_service, as a case sets it.
bool s_gemini_ready = true;
bool s_gemini_configured = true;
gemini_service::TranscriptionResult s_result;
int s_transcribe_calls = 0;
size_t s_transcribed_samples = 0;

// The worker, held until the test runs it.
struct Held {
    void (*task)(void *);
    void *arg;
};
std::vector<Held> s_held;
std::vector<std::string> s_task_names;
bool s_task_refused = false;

// The handler's events, and what it read itself.
std::vector<ts::Snapshot> s_events;
std::vector<bool> s_in_flight_read;
std::weak_ptr<recording_service::RecordedClip> s_clip_seen;
bool s_clip_gone_when_told = false;

std::vector<std::string> s_log;

}  // namespace

namespace gemini_service {
Snapshot GetSnapshot()
{
    Snapshot snapshot;
    snapshot.settings.configured = s_gemini_configured;
    snapshot.runtime.ready = s_gemini_ready;
    return snapshot;
}

TranscriptionResult Transcribe(const recording_service::RecordedClip &clip)
{
    ++s_transcribe_calls;
    s_transcribed_samples = clip.sample_count();
    return s_result;
}
}  // namespace gemini_service

namespace {

BaseType_t HoldTask(void (*task)(void *), const char *name, void *arg)
{
    s_task_names.push_back(name);
    if (s_task_refused) {
        return pdFAIL;
    }
    s_held.push_back({task, arg});
    return pdPASS;
}

void RunHeld()
{
    if (!s_held.empty()) {
        const Held held = s_held.front();
        s_held.erase(s_held.begin());
        held.task(held.arg);
    }
}

void OnEvent(const ts::Event &event, void *)
{
    s_events.push_back(event.snapshot);
    s_in_flight_read.push_back(ts::RequestInFlight());  // would deadlock were the lock held
    if (!event.snapshot.request_in_flight && !event.snapshot.last_status_message.empty()) {
        s_clip_gone_when_told = s_clip_seen.expired();
    }
}

void Logged(const char *tag, const char *line)
{
    s_log.push_back(std::string(tag) + ": " + line);
}

recording_service::RecordedClipPtr Clip(size_t samples)
{
    recording_service::RecordedClip::ChunkList chunks;
    if (samples > 0) {
        chunks.emplace_back(samples, static_cast<int16_t>(100));
    }
    return std::make_shared<recording_service::RecordedClip>(16000, samples, std::move(chunks));
}

void Reset()
{
    s_events.clear();
    s_in_flight_read.clear();
    s_task_names.clear();
    s_transcribe_calls = 0;
    s_gemini_ready = true;
    s_gemini_configured = true;
    s_task_refused = false;
}

void TestRefusals()
{
    Reset();
    s_gemini_ready = false;
    Check(!ts::BeginTranscription(Clip(1600)), "no start while Gemini is not ready");
    ts::Snapshot s = ts::GetSnapshot();
    Check(!s.request_in_flight && s.last_error_code == "provider_not_ready" &&
              s.last_status_message == "Transcription unavailable" && s.last_error_message == "Gemini is not ready yet",
          "a key not yet accepted says Gemini is not ready, as the old's");
    Check(s_events.size() == 1 && s_task_names.empty(), "the refusal is told once and no task starts");

    Reset();
    s_gemini_ready = false;
    s_gemini_configured = false;
    Check(!ts::BeginTranscription(Clip(1600)), "no start with no key");
    Check(ts::GetSnapshot().last_error_code == "not_configured", "no key says so");

    Reset();
    Check(!ts::BeginTranscription(Clip(0)), "no start for an empty clip");
    Check(ts::GetSnapshot().last_error_code == "empty_audio", "an empty clip says so");
    Check(!ts::BeginTranscription(nullptr), "no start for no clip");
    Check(s_task_names.empty() && s_transcribe_calls == 0, "nothing ran");
}

void TestRun(bool succeeds)
{
    Reset();
    s_result = {};
    if (succeeds) {
        s_result.success = true;
        s_result.http_status = 200;
        s_result.transcript = "Call the dentist on Friday";
    } else {
        s_result.http_status = 429;
        s_result.error_code = "RESOURCE_EXHAUSTED";
        s_result.error_message = "You exceeded your current quota.";
    }
    {
        recording_service::RecordedClipPtr clip = Clip(16000);
        s_clip_seen = clip;
        Check(ts::BeginTranscription(std::move(clip)), "a ready Gemini starts the transcription");
    }
    ts::Snapshot s = ts::GetSnapshot();
    Check(s.request_in_flight && s.last_status_message == "Transcribing recording", "the start is in flight");
    Check(ts::RequestInFlight(), "the cheap read says in flight too");
    Check(s_events.size() == 1 && s_events[0].request_in_flight, "the start is told at once");
    Check(s_task_names.size() == 1 && s_task_names[0] == "transcription", "it runs on a task named transcription");

    Check(!ts::BeginTranscription(Clip(1600)), "a second start is refused while one runs");
    s = ts::GetSnapshot();
    Check(s.request_in_flight && s.last_error_code == "request_in_flight" && s_task_names.size() == 1,
          "the running request stays in flight, and only the refusal is told");

    s_events.clear();
    s_clip_gone_when_told = false;
    RunHeld();
    Check(s_transcribe_calls == 1 && s_transcribed_samples == 16000, "the worker transcribes the clip it was given");
    Check(s_events.size() == 1 && !s_events[0].request_in_flight, "the outcome is told once");
    Check(!s_in_flight_read.empty() && !s_in_flight_read.back(), "the handler reads the snapshot, no lock held");
    Check(s_clip_gone_when_told, "the clip is let go before the outcome is told");
    s = ts::GetSnapshot();
    if (succeeds) {
        Check(s.last_transcript == "Call the dentist on Friday" && s.last_status_message == "Transcript ready" &&
                  s.last_error_code.empty() && s.last_http_status == 200,
              "a transcript is kept with its status");
    } else {
        Check(s.last_transcript.empty() && s.last_status_message == "Transcription failed" &&
                  s.last_error_code == "RESOURCE_EXHAUSTED" && s.last_http_status == 429,
              "Google's limit keeps its status as the code, the transcript cleared");
    }
    Check(ts::BeginTranscription(Clip(1600)), "another can start once it ended");
    s_result = {};
    RunHeld();
}

void TestTaskRefused()
{
    Reset();
    s_task_refused = true;
    Check(!ts::BeginTranscription(Clip(1600)), "a task that cannot start is a refusal");
    const ts::Snapshot s = ts::GetSnapshot();
    Check(!s.request_in_flight && s.last_error_code == "task_start_failed", "the request ends and says why");
    Check(s_events.size() == 2 && s_events[0].request_in_flight && !s_events[1].request_in_flight,
          "the start and its end are both told");
}

void TestLogHoldsNoWords()
{
    bool clean = true;
    for (const std::string &line : s_log) {
        clean = clean && line.find("dentist") == std::string::npos;
    }
    Check(clean, "no line logged holds the transcript's words");
    bool length_logged = false;
    for (const std::string &line : s_log) {
        length_logged = length_logged || line.find("transcript ready: 26 characters") != std::string::npos;
    }
    Check(length_logged, "the transcript's length is logged");
}

}  // namespace

int main()
{
    host_stub::g_task_create = HoldTask;
    host_stub::g_log_hook = Logged;
    ts::SetEventHandler(OnEvent, nullptr);
    Check(ts::Init() == ESP_OK && ts::GetSnapshot().initialized, "the service starts");
    TestRefusals();
    TestRun(true);
    TestRun(false);
    TestTaskRefused();
    TestLogHoldsNoWords();
    std::printf("transcription service: %d checks, %d failed\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
