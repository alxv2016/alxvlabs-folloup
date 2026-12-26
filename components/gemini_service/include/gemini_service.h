// The Gemini service: the earlier firmware's gemini_service, ported with its names kept (FOLLOUP_UI_PORT §19, slice 5).
// It keeps the person's Gemini API key in plain NVS, namespace `gemini`, key `api_key` (APP_ARCHITECTURE §8), and
// checks it with Google once Wi-Fi joins: a GET of the model the requests use, the key in the `x-goog-api-key` header.
// Gemini is ready while a key is stored and Google accepted it. The key never leaves the service but in that header:
// it is never logged, never returned, and its copies are wiped (SECRETS §5, §8).
//
// Every call is safe from any task. The handler runs on the task that changed the state — the check's own, Wi-Fi's
// event task, or the caller's — with no lock of the service held: hand any drawing to LVGL's task.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "esp_err.h"

namespace recording_service {
class RecordedClip;  // recording_service.h: only Transcribe takes one, so no includer needs that header
}

namespace gemini_service {

// The longest key taken. A key is judged by Google, never by its shape: printable ASCII with no space is all a key
// must be, and AI Studio's keys are 39 characters or more — BYTE-90 measured one of 53 (SECRETS §4).
constexpr size_t kApiKeyMax = 128;

struct SettingsSnapshot {
    bool configured = false;  // a key is stored
    uint32_t stores = 0;      // keys stored since boot: the one mark of a key stored over a key stored
    std::string model_name;
};

struct RuntimeSnapshot {
    bool initialized = false;
    bool ready = false;  // a key is stored and Google accepted it
    bool network_connected = false;
    bool request_in_flight = false;
    bool auth_checked = false;  // Google answered the last check, or it failed on the way
    bool authenticated = false;
    bool key_refused = false;  // Google answered 400, 401 or 403 for this key since it was stored or Wi-Fi last joined
    int last_http_status = 0;  // 0: no answer (no check yet, or it failed before Google answered)
    std::string last_status_message;
    std::string last_model_display_name;
    std::string last_error_code;
    std::string last_error_message;
};

struct Snapshot {
    SettingsSnapshot settings = {};
    RuntimeSnapshot runtime = {};
};

struct Event {
    Snapshot snapshot = {};
};

using EventHandler = void (*)(const Event &event, void *context);

// What SetApiKey did: stored, refused as no key's text (nothing stored), or not stored because NVS refused the write
// (the key stored before, if any, is kept).
enum class KeyResult { kStored, kRefused, kNotStored };

// Loads the stored key from NVS; a stored value that is no key's text counts as no key. After nvs_flash_init. Once.
esp_err_t Init();
void SetEventHandler(EventHandler handler, void *context);
Snapshot GetSnapshot();

// The earlier firmware's ApplySettingsPatch, from a C string so no copy of the key outlives the call: `api_key` is
// trimmed, checked by IsApiKeyText and written to NVS, and a check with Google starts when Wi-Fi is joined. Writes
// flash: call it from a task with an internal-RAM stack (SECRETS §6). The caller wipes its own copy.
KeyResult SetApiKey(const char *api_key);
// Erases the stored key from NVS and memory; false when NVS refused, and the key is kept.
bool ClearStoredApiKey();
bool HasApiKey();
std::string GetEffectiveModelName();

// Starts a check of the stored key with Google on its own task; false when one is running, no key is stored or
// Wi-Fi is not joined.
bool BeginAuthentication();
// Wi-Fi's connection, from each of its events. A join starts a check when the key is not yet accepted; a key Google
// refused is checked again only at a join or when it changes, so a refused key is not sent at every Wi-Fi event; after
// any other failed answer, an event a minute or more later checks it again.
void SetNetworkState(bool connected);

// Whether `text`, trimmed of the spaces round it, could be a key: 1 to kApiKeyMax characters of printable ASCII with
// no space. Anything else is a paste gone wrong. Never logs it.
bool IsApiKeyText(const char *text);

// What a transcription came to (the old's TranscriptionResult): the transcript, trimmed, or the error — the client's
// (`transport_error` and the like), the step's own (`upload_start_failed`, `file_uri_missing`, `empty_transcript`), or
// Google's status (`RESOURCE_EXHAUSTED` when its limit is reached) — with the last step's HTTP status.
struct TranscriptionResult {
    bool success = false;
    int http_status = 0;
    std::string transcript;
    std::string error_code;
    std::string error_message;
    uint32_t clip_duration_ms = 0;
    size_t wav_bytes = 0;
    uint32_t upload_chunk_count = 0;
    uint64_t upload_elapsed_ms = 0;
    uint64_t total_elapsed_ms = 0;
};

// The old's Transcribe, blocking, on the caller's task: the clip uploaded as a WAV to Google's files by a resumable
// upload, then a generateContent of the model naming the file and asking for a verbatim transcript. The key goes in
// `x-goog-api-key` alone, in a copy wiped on every path. It does not ask whether Gemini is ready: the caller does.
TranscriptionResult Transcribe(const recording_service::RecordedClip &clip);

// What a text generation came to (the old's TextResult): the words of the first candidate, or the error, as
// TranscriptionResult's.
struct TextResult {
    bool success = false;
    int http_status = 0;
    std::string text;
    std::string error_code;
    std::string error_message;
};

// What a token count came to (the old's TokenCountResult).
struct TokenCountResult {
    bool success = false;
    int http_status = 0;
    int total_tokens = 0;
    std::string error_code;
    std::string error_message;
};

// The old's GenerateText and CountTokens, blocking, on the caller's task: a generateContent or a countTokens of the
// model with `prompt` as its one part, generateContent at temperature 0. The key goes in `x-goog-api-key` alone, as
// Transcribe's does. Neither asks whether Gemini is ready, and neither logs the prompt or the answer's words. An empty
// prompt counts as no tokens, and is refused by GenerateText (FOLLOUP_UI_PORT §19, slice 5 part 3).
TextResult GenerateText(const std::string &prompt);
TokenCountResult CountTokens(const std::string &prompt);

}  // namespace gemini_service
