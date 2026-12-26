# Gemini Text

How a device turns a voice clip into words, and many transcripts into one summary, through Gemini's REST API over
HTTPS, and how to build each part. The parts are the key and its check with Google, the requests for text and for a
token count, the resumable upload of a clip, the services that run one request at a time, the budget a summary keeps,
and the hand-off of each outcome to the UI's task. For each part it gives the job, the real payloads, the rules and
numbers it keeps, its traps and the host test that proves it. Cited as `GEMINI_TEXT §n`. Part of the
[`gemini-text`](../SKILL.md) skill. The project's own docs win for its values: its prompts, its model, its window, its
budgets and its measurements.

**The shape of it:** a feature hands a clip, or the kind of summary it wants, to a service. The service starts a task
for that one request. The task calls a Gemini client, which copies the key, sends one or more HTTPS requests and
returns a result. The service records the outcome and tells a handler, with no lock held. The handler hands it to the
UI's task, where it lands once.

**Stability:** skills, agents, docs and code comments cite this doc's `§n`. Add material under the next free number
rather than renumbering.

**The examples are illustrative.** Each is a few lines written for the rule beside it, under generic names; none is a
file to copy. The component names — `gemini_service`, `transcription_service`, `summary_service`, and a glue file per
feature such as `live_summary` — are a suggested layout: a project may name its parts otherwise and keep the rules. The
steps are the Procedure in the [`gemini-text`](../SKILL.md) skill. Speaking a line aloud through Gemini is the
`gemini-tts` skill's, on the same key.

**The reference build** is an ESP-IDF 6.1.1 firmware on an ESP32-S3R8 with 8 MB of octal PSRAM, joined over Wi-Fi: a
Seeed reTerminal Sticky V1.0. Its figures are a starting point; a board measures its own.

| Tag | Meaning |
| --- | --- |
| `[IDF]` | From ESP-IDF 6.1.1 or a managed component, as the reference build configures or calls it |
| `[API]` | From Google's Gemini API, as the reference build's code encodes it; Google's pages not re-read for this skill `[?]` |
| `[T]` | A reply as the reference build's host tests script it, shaped after Google's answer; not captured from Google |
| `[M]` | Measured on the reference board, with the date and the conditions beside it |
| `[D]` | Derived from cited values, not measured |
| `[?]` | Unverified; listed in §11 |

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [The shape](#1-the-shape) | The parts, what each depends on, the order to build them |
| 2 | [The API](#2-the-api) | The key check, generateContent, countTokens, the resumable upload, the transcript request, the refusals, each with its payload |
| 3 | [The services and their tasks](#3-the-services-and-their-tasks) | One request at a time, the task that ends with it, the snapshot and its generation, the handler with no lock, the hand-off to the UI's task, the end codes, the log |
| 4 | [Transcription](#4-transcription) | When a clip is transcribed, the WAV streamed from its chunks, the prompt, the transcript and where it is kept |
| 5 | [Summaries](#5-summaries) | The sources and the window, the prompts, the token budget, splitting and grouping, the rollup, the card's copy, the failures |
| 6 | [The key and its copies](#6-the-key-and-its-copies) | Where the key lives, each copy and its wipe, the log levels, what the client keeps |
| 7 | [Defaults and how to choose them](#7-defaults-and-how-to-choose-them) | Every setting with the reference build's value, its reason and what changes it |
| 8 | [Host tests](#8-host-tests) | The stand-ins, and the cases with payloads to copy for the client, the transcription, the summary service and the landing |
| 9 | [On the unit](#9-on-the-unit) | The console words, the walks, the measurements |
| 10 | [Traps](#10-traps) | Symptom, cause, fix |
| 11 | [Unknowns](#11-unknowns) | `[?]` items and what would settle each |

---

## 1. The shape

**Three parts carry the work: a Gemini client that holds the key and makes the requests, a transcription service and
a summary service, each running one request at a time on a task of its own.** Glue per feature lands each outcome on
the UI's task.

```mermaid
flowchart LR
  feature[a feature] -->|BeginTranscription| ts[transcription_service]
  feature -->|RequestSummary| ss[summary_service]
  ts -->|Transcribe| gc[gemini_service]
  ss -->|CountTokens, GenerateText| gc
  ss -->|list, read, write| card[the card]
  gc -->|HTTPS, x-goog-api-key| google[generativelanguage.googleapis.com]
  ts -.->|event, no lock held| glue[glue: copy, lock, async call]
  ss -.->|event, no lock held| glue
  glue --> ui[the UI's task]
```

| Part | Holds | Called by |
| --- | --- | --- |
| `gemini_service` | The key in NVS, the check with Google (§2.1), `Transcribe`, `GenerateText`, `CountTokens` (§2), the key's copies (§6) | The two services, and the glue for readiness |
| `transcription_service` | One transcription at a time on a `transcription` task, its snapshot and handler (§3, §4) | A save while Gemini is ready; a Transcribe action |
| `summary_service` | One summary at a time on a `summary` task, the window, the budget, the card's copy (§3, §5) | A Summarize action |
| The recordings' archive | Each recording's kind, date, done flag and transcript, listed from the card | `summary_service` |
| The glue, such as `live_summary` | The handler that copies an event and hands it to the UI's task (§3.3) | The services |

- **The client knows no screen and no service.** It takes a clip or a prompt, blocks on the caller's task and returns
  a result struct: success, the HTTP status, the text or the count, an error code and an error message.
- **The client does not ask whether Gemini is ready.** Each caller does, so one rule decides and a test can call the
  client directly.
- **Gemini is ready while a key is stored and Google accepted it at the last check** (§2.1). A UI that shows readiness
  adds the network: the reference build's status mark shows while Gemini is ready and Wi-Fi is joined.
- **The services know no UI.** Each tells one handler, on its own task, with no lock held (§3.2).
- **A summary never transcribes.** It reads the transcripts already on the card (§5.1).

**Build it in this order,** each with its host test passing before the next:

1. The client's key store and check (§2.1, §6), on stand-ins for NVS and the HTTP client (§8.1).
2. `GenerateText` and `CountTokens` (§2.2, §2.3).
3. `Transcribe`: the upload's start, the clip streamed, the request on the file (§2.4, §2.5, §4).
4. `transcription_service`: the task, the refusals, the snapshot, the handler (§3).
5. `summary_service`: the sources, the prompts, the budget, the split and the rollup, the card (§5).
6. The glue to the UI's task, then the console words and the walks (§3.3, §9).

---

## 2. The API

**Every call is HTTPS to `generativelanguage.googleapis.com`, version `v1beta`, with the key in the
`x-goog-api-key` header and JSON in both directions; the upload's second request alone carries no key.** Each request
below is the body the reference build's code writes, checked by its host tests; each reply is the shape its tests
script `[T]`, unless marked `[M]`.

| Job | Requests, in order | Timeout |
| --- | --- | --- |
| Check the key | `GET /v1beta/models/<model>` (§2.1) | 15,000 ms |
| Write text | `POST /v1beta/models/<model>:generateContent` (§2.2) | 60,000 ms |
| Count a prompt | `POST /v1beta/models/<model>:countTokens` (§2.3) | 60,000 ms |
| Transcribe a clip | `POST /upload/v1beta/files` to start (§2.4); `POST <upload address>` with the WAV (§2.4); `generateContent` naming the file (§2.5) | 30,000 ms, 30,000 ms, 60,000 ms |

- **One client per request in the reference build**, made with `esp_http_client_init`, ESP-IDF's certificate bundle
  (`crt_bundle_attach = esp_crt_bundle_attach`) and the timeout above, and freed by `esp_http_client_cleanup` `[IDF]`.
  Each request is a full TLS handshake, since session tickets are off in its configuration `[IDF]`.
- **The model is one constant**, `models/gemini-2.5-flash-lite` in the reference build; every request names it, so the
  key check proves the model the work uses is reachable.
- **The reply body is read into a capped string**: 4,096 B for the key check, 32,768 B for the rest. A longer body is
  cut, does not parse, and the request ends as an empty answer (§10).

### 2.1 The key check

**A `GET` of the model the requests use, with the key in its header, is the whole check: `2xx` means ready.** It runs
on a task of its own at each network join and when the key changes.

```text
GET /v1beta/models/gemini-2.5-flash-lite HTTP/1.1
Host: generativelanguage.googleapis.com
x-goog-api-key: <api key>
Accept: application/json
User-Agent: <the developer's product name>
```

The reply to a good key, whole `[T]`; the reference board's walk saw `200` with this display name `[M]` 2026-12-22, V1.0:

```json
{"name":"models/gemini-2.5-flash-lite","displayName":"Gemini 2.5 Flash-Lite"}
```

A wrong key's reply, whole `[T]`:

```json
{"error":{"code":400,"message":"API key not valid. Please pass a valid API key.","status":"INVALID_ARGUMENT"}}
```

| Answer | Ready | Checked again |
| --- | --- | --- |
| `2xx` | Yes; keep `displayName` for a status line | At the next network join, or when the key changes |
| `400`, `401`, `403`: the key itself | No | Only at the next join or when the key changes, never at every network event |
| `408`, `429`, `5xx`, or no answer | No | At the first network event 60 s or more later, or at a join |

- **Send a refused key again only when something changed.** A network stack fires many events while joined (scans,
  address renewals); a check at each would spend the key's quota on an answer already known.
- **Drop an answer for a key since changed.** Count each check with a generation; a check whose generation is stale
  when it ends changes nothing.
- **Run the check on its own task that ends with it.** The reference build's `gemini_auth`: 8,192 B of stack,
  priority 2, under the UI's task; 4,420 to 4,500 B of it never used, at boot and on the console's check word `[M]`
  2026-12-22, V1.0. Google accepted a stored key 0.9 s after the check began, after a reset `[M]` 2026-12-22, V1.0.

### 2.2 generateContent with text

**A summary is one `generateContent` of the model with the prompt as the one part of the one content, at temperature
0.**

```text
POST /v1beta/models/gemini-2.5-flash-lite:generateContent HTTP/1.1
Host: generativelanguage.googleapis.com
x-goog-api-key: <api key>
Content-Type: application/json
Accept: application/json
```

The body, as a JSON writer prints it, on one line; the text is the whole prompt (§5.2):

```json
{"contents":[{"parts":[{"text":"Summarize the notes.\n\nTranscript:\nMeet Priya at the harbour."}]}],"generationConfig":{"temperature":0}}
```

| Field | Meaning | Required by Gemini or the reference build's choice |
| --- | --- | --- |
| `contents[0].parts[0].text` | The prompt: instructions and sources in one string | Required: at least one content with one part `[API]` |
| `contents[0].role` | Not sent | Optional for a single turn `[API]` |
| `generationConfig.temperature` | `0` | The reference build's choice: the same sources give the same summary, and a summary repeats no invention |

The reply, whole `[T]`. Join the `text` of every part of the first candidate:

```json
{"candidates":[{"content":{"parts":[{"text":"  Buy milk"},{"text":" and eggs.\n"}],"role":"model"}}]}
```

- **Join every part's `text`, then trim.** An answer may come in several parts; the first alone can be a fragment.
  The client returns the joined text untrimmed and the caller trims it.
- **No candidate, or only blank text, is a failure, not an empty summary.** A blocked prompt answers `200` with
  `promptFeedback` and no `candidates` `[T]`: `{"promptFeedback":{"blockReason":"OTHER"}}`. The client ends it
  `empty_response`; a blank answer ends the summary `summary_failed`.
- **Refuse an empty prompt before the request** (`empty_prompt`): no request is spent on it.
- **Build the body with a JSON writer**, never a format string: a transcript holds quotes, backslashes and line breaks
  that must reach Gemini as themselves. The reference build uses cJSON from the component registry, since ESP-IDF 6
  has no `json` component `[IDF]`.

### 2.3 countTokens

**`countTokens` measures a prompt with the model's own tokenizer; the body is the same `contents` with no generation
settings.**

```text
POST /v1beta/models/gemini-2.5-flash-lite:countTokens HTTP/1.1
```

The headers are §2.2's. The body:

```json
{"contents":[{"parts":[{"text":"Summarize the notes.\n\nTranscript:\nMeet Priya at the harbour."}]}]}
```

The reply, whole `[T]`. Read `totalTokens` only:

```json
{"totalTokens":1234,"promptTokensDetails":[{"modality":"TEXT","tokenCount":1234}]}
```

- **A count that fails is not a failed summary.** The caller falls back to an estimate of four characters a token,
  at least 1 (§5.3), and goes on.
- **An empty prompt is 0 tokens**, answered with no request.
- **A reply with no number is a failure** (`empty_response`), and the caller estimates.
- **Every count is a full request**: a handshake, the whole prompt sent, a reply read. A summary that tests many fits
  makes many (§5.4, §10).

### 2.4 The resumable upload

**A clip reaches Gemini as a file: a first `POST` names its size and type and gets an upload address back in a
header; a second `POST` to that address streams the WAV and finalizes it.** The second request carries no key: the
address is the upload's session.

The start, with its body:

```text
POST /upload/v1beta/files HTTP/1.1
Host: generativelanguage.googleapis.com
x-goog-api-key: <api key>
X-Goog-Upload-Protocol: resumable
X-Goog-Upload-Command: start
X-Goog-Upload-Header-Content-Length: 20044
X-Goog-Upload-Header-Content-Type: audio/wav
Content-Type: application/json

{"file":{"display_name":"VOICE_NOTE"}}
```

`display_name` is the developer's label. The answer that matters is a header `[T]`:

```text
HTTP/1.1 200 OK
X-Goog-Upload-URL: https://upload.example/session-1
```

- **Match the header's name without regard to case.** The reference build's event handler compares
  `x-goog-upload-url` with `strcasecmp` while the answer may capitalise it.
- **A `2xx` with no upload address is a failure** (`upload_start_failed`).

The upload, streamed from the clip's chunks:

```text
POST <the upload address> HTTP/1.1
Content-Length: 20044
Accept: application/json
X-Goog-Upload-Offset: 0
X-Goog-Upload-Command: upload, finalize

<the 44-byte WAV header, then every sample, 16-bit little-endian>
```

| Offset | Bytes | Value |
| --- | --- | --- |
| 0 | 4 | `RIFF` |
| 4 | 4 | 36 + the data's bytes |
| 8 | 4 | `WAVE` |
| 12 | 4 | `fmt` and a space |
| 16 | 4 | 16, the format chunk's size |
| 20 | 2 | 1, PCM |
| 22 | 2 | 1, mono |
| 24 | 4 | The sample rate, 16,000 Hz in the reference build |
| 28 | 4 | The byte rate: the rate × 2 |
| 32 | 2 | 2, the block's bytes |
| 34 | 2 | 16, bits a sample |
| 36 | 4 | `data` |
| 40 | 4 | The data's bytes: samples × 2 |

The reply describes the file `[T]`; read `file.uri`:

```json
{"file":{"name":"files/abc123","uri":"https://generativelanguage.googleapis.com/v1beta/files/abc123","mimeType":"audio/wav"}}
```

- **Open the request with the whole length, then write the header and each chunk in turn**
  (`esp_http_client_open` with the length, `esp_http_client_write`, then `esp_http_client_fetch_headers` and
  `esp_http_client_read`) `[IDF]`. The clip is never copied whole: a 10 s clip at 16 kHz is 320,044 B `[D]`.
- **A write that takes fewer bytes than asked ends the upload** (`transport_error`).
- **Read the reply until `esp_http_client_read` returns 0**, the body whole; a negative return is a transport
  failure.
- **No `file.uri` in the reply is a failure** (`file_uri_missing`); no third request is made.
- **Google keeps an uploaded file 48 hours** `[?]`, by the reference build's own comment, Google's page unread; the
  reference build never deletes it.

### 2.5 generateContent on the uploaded file

**The transcript is one `generateContent` whose one content holds two parts: the prompt, then the file by its URI.**
The headers are §2.2's.

```json
{"contents":[{"parts":[{"text":"Generate a verbatim transcript of the speech in this audio. Respond with transcript text only. Do not add commentary or formatting."},{"fileData":{"mimeType":"audio/wav","fileUri":"https://generativelanguage.googleapis.com/v1beta/files/abc123"}}]}],"generationConfig":{"temperature":0}}
```

| Field | Meaning | Required by Gemini or the reference build's choice |
| --- | --- | --- |
| `parts[0].text` | The instruction | The developer's words (§4) |
| `parts[1].fileData.mimeType` | `audio/wav` | The type the upload named |
| `parts[1].fileData.fileUri` | The URI from §2.4's reply | Required to reach the file `[API]` |
| `generationConfig.temperature` | `0` | The reference build's choice: a transcript invents nothing |

The reply is §2.2's; the joined, trimmed text is the transcript. Blank text or no candidate ends `empty_transcript`.

### 2.6 The refusals

**A refusal is a status other than `2xx` with Google's error body; keep its `error.status` word as the error code, so
the UI can tell the quota from everything else.**

The quota's answer, whole `[T]`:

```json
{"error":{"code":429,"message":"You exceeded your current quota.","status":"RESOURCE_EXHAUSTED"}}
```

| What happened | Error code kept | HTTP status kept |
| --- | --- | --- |
| Google answered with an error body | Its `error.status`, such as `RESOURCE_EXHAUSTED`, `INVALID_ARGUMENT`, `UNAVAILABLE` | The status |
| Google answered with no JSON, or none with `status` | `http_error`, with the body's start as the message | The status |
| No connection, no DNS, a TLS failure, a drop | `transport_error`, with ESP-IDF's error name as the message | 0 |
| The HTTP client could not be made | `http_client_init_failed` | 0 |
| A step of the client's own failed | Its own code, such as `upload_start_failed` or `file_uri_missing` | The step's status |

- **The UI maps one word apart: `RESOURCE_EXHAUSTED` is Google's limit**, told in its own sentence, since a person
  can act on it by waiting. Every other code reads as a generic failure.
- **The reference build reads Google's status at the `generateContent` step only.** A refused upload start or
  finalize keeps its step's own code, so a limit there reads as a generic failure (§10).
- **Cut Google's message for the log and the snapshot**: the reference build keeps its first 96 characters. The
  message is Google's, never the person's words, but it is untrusted text (§3.5).
- **Parse an error body that is an array too.** Google's Interactions API wraps its error in an array, as the
  `gemini-tts` skill measured; whether these endpoints ever do is unseen `[?]`. A parser that looks for `error` at the
  top finds nothing in an array.

### 2.7 Google's pages

**The fields above come from the reference build's code and tests; read Google's pages again before relying on a
field.** This skill read none of them `[?]`.

| Page | What to compare |
| --- | --- |
| `ai.google.dev/api/generate-content` | `contents`, `parts`, `generationConfig`, `candidates`, `promptFeedback` |
| `ai.google.dev/api/tokens` | `countTokens`' body and `totalTokens` |
| `ai.google.dev/api/files` | The resumable upload's headers, the file's description, how long a file is kept |
| `ai.google.dev/gemini-api/docs/audio` | Audio as input: the types taken, the limits, inline data against a file |
| `ai.google.dev/gemini-api/docs/rate-limits` | Requests a minute and a day, and whether a count spends them |

The addresses are unchecked for this skill `[?]`; find each page from Google's API reference if one has moved.

---

## 3. The services and their tasks

**Each service runs one request at a time, on a task it starts for that request and that ends with it, and tells one
handler of each change with no lock held.** The handler's caller is never the UI's task, so the glue hands each
outcome over (§3.3).

### 3.1 One request at a time, on a task that ends with it

**A start is refused while one runs; an accepted one starts a task, and the task ends when the outcome is told.** No
worker waits between requests, so no stack is held while the feature is idle.

- **Refuse in one order, the first that holds.** The transcription service refuses one already running, then Gemini
  not ready, then an empty clip; each refusal sets the snapshot's code and message, is told, and returns false.
- **Or refuse with nothing changed, and judge the rest on the task.** The summary service refuses no kind, a call
  before `Init` and one already running with no event. Its task checks readiness first (`gemini_not_ready`), before it
  lists the card, and ends the request with that code.
- **Set "in flight" before the task starts**, under the lock. A task that cannot start clears it, records its own
  code (`task_start_failed`) and tells the handler: the feature learns the request never ran.
- **Give the task what it needs, and nothing it shares.** The transcription task owns the clip, by a shared pointer
  moved into a context made with `new (std::nothrow)`; the summary task needs only its kind, passed as the task's
  argument. A context that cannot be made is `task_context_alloc_failed`.
- **Let the clip go before the handler hears the end.** Its memory returns before any UI work begins.
- **Log the stack's room never used as each task ends** (`uxTaskGetStackHighWaterMark`), so the walk reads it (§9).
- **The reference build's tasks**: `transcription` and `summary`, 8,192 B of stack each, in PSRAM by
  `xTaskCreateWithCaps(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)`, each ending with `vTaskDeleteWithCaps(nullptr)`;
  neither touches flash, for the key is a RAM copy `[IDF]`. Priority 2, under the UI's task and the input watcher. The transcription task left 3,868 B unused
  `[M]` 2026-12-22, V1.0; the summary task left 3,556 B unused on a one-request summary `[M]` 2026-12-23, V1.0.

### 3.2 The snapshot, the generation and the handler

**The service keeps one snapshot under its lock, raises a generation count at each start and each outcome, and tells
the handler a copy of the snapshot after the lock is released.**

```cpp
// Sketch: tell the handler with no lock held, so it may read the service.
void Notify() {
    EventHandler handler; void *context; Event event;
    { std::lock_guard<std::mutex> lock(s_mutex);
      handler = s_handler; context = s_context; event.snapshot = s_snapshot; }
    if (handler != nullptr) handler(event, context);
}
```

| Field | Holds |
| --- | --- |
| `in_flight` | A request runs |
| `kind` | Which summary, for a service with more than one |
| `phase` | `idle`, `started`, `succeeded`, `failed` |
| `status_message` | A short line for a bench log, never shown as the UI's words |
| `error_code`, `error_message` | §2.6's code and Google's message, cut |
| The result | The transcript, or each kind's summary with its metadata (§5.6) |
| `request_generation` | Up one at each start and each outcome |
| The event's `sequence` | Beside the snapshot, up one at each event told, from 1, set under the lock as the copy is taken |

- **Number every event under the lock**, so the order of the numbers is the order of the snapshots, whichever task
  tells first.
- **Tell with no lock held.** A handler that reads the service, as a glue file does, would deadlock under it. The
  host test's handler calls `GetSnapshot()` to prove it (§8.5).
- **The handler runs on the task that changed the state**: the caller's for a start or a refusal, the request's own
  for the outcome. It must not draw.
- **A cheap read for every key press** is worth a call of its own only where a key path asks it often: the
  transcription service's `RequestInFlight()` returns the flag alone, with no copy of the transcript.

### 3.3 Landing on the UI's task

**The handler copies the event, takes the display's lock, asks LVGL to run a landing function on its next pass, and
releases the lock; the landing function owns the copy.**

```cpp
// Sketch: on the service's task.
void OnSummary(const service::Event &event, void *) {
    auto *copy = new (std::nothrow) service::Event(event);
    if (copy == nullptr) { log("not landed: no memory"); return; }
    if (!display::Lock()) { delete copy; log("not landed: lock refused"); return; }
    if (lv_async_call(Land, copy) != LV_RESULT_OK) { delete copy; log("not landed: LVGL refused"); }
    display::Unlock();
}
// On LVGL's task, under the display's lock: Land takes the copy into a unique_ptr and frees it on every path.
```

- **Take the lock around `lv_async_call`.** It is an LVGL call like any other, and LVGL's threading rule holds: off
  LVGL's task, no LVGL call without the display's lock.
- **Drop an event older than one landed, by its `sequence`.** LVGL may run two calls queued before one pass newest
  first, as the reference build's glue records; the newer event holds the whole state, so the older one adds nothing.
  Compare by signed difference, `(int32_t)(event.sequence - landed) <= 0`, so the count may wrap.
- **Land an outcome once, by its generation.** The landing function keeps the last generation it landed, and lands an
  outcome only when the phase is `succeeded` or `failed`, nothing is in flight, and the generation differs.
- **Drop an end nobody waits on.** A refusal's end, which the start already answered, and an end that lands after
  another request began are both dropped on the UI's task.
- **Draw again only for changed words or an outcome**, since a redraw of a long summary returns to its first page.
- **Hand over only what must land.** The transcription glue hands over ends only and drops starts; the summary glue
  hands over every change, since a start and a card read both change what the screen shows.
- **For state where only the latest matters, read it at the pass.** The key check's glue asks LVGL for one pass and
  reads the client's snapshot then, so many events make one pass and an older event never wins.
- **A handover that fails leaves the request shown as running until the next boot**, and the log says why. Keep the
  three failure lines distinct.

### 3.4 Why a request ended

**Every end has one code, so the log, the console and the UI read the same word.**

| Code | Service | When |
| --- | --- | --- |
| `request_in_flight` | transcription | A second start while one runs; the running one's state stays |
| `not_configured`, `provider_not_ready` | transcription | No key; a key Google has not accepted |
| `gemini_not_ready`, `gemini_not_configured` | summary | Not ready; no key |
| `empty_audio` | transcription | An empty clip |
| `task_context_alloc_failed` | transcription | The request's context had no memory; it never ran |
| `task_start_failed` | both | The request's task never started |
| `upload_start_failed`, `upload_finalize_failed`, `file_uri_missing`, `empty_transcript` | transcription | §2.4, §2.5 |
| `storage_read_failed`, `no_summary_source` | summary | The card did not list; nothing transcribed in the window (§5.1) |
| `summary_failed`, `empty_response` | summary | A blank answer; no candidate (§2.2) |
| `summary_chunk_split_failed`, `summary_chunk_failed`, `summary_rollup_split_failed`, `summary_rollup_too_large`, `summary_empty` | summary | §5.4, §5.5 |
| `summary_save_failed` | summary | The card refused the summary (§5.6) |
| Google's status word, `http_error`, `transport_error`, `http_client_init_failed` | both | §2.6 |

- **Never retry inside a service.** Each try spends quota; the feature, or the person, decides.
- **The UI maps codes to its own approved words** in its glue: `RESOURCE_EXHAUSTED` to the limit's sentence,
  `task_start_failed` to "the request never started" for a summary, and the rest to a generic failure.

### 3.5 What the log holds

**Log lengths, counts, statuses and codes; never a key, an upload address, a prompt, a transcript or a summary.** The
words are the person's, and a serial log leaves the device.

| Line | Holds |
| --- | --- |
| A transcription's end | Characters of transcript, the HTTP status, the WAV's bytes, the clip's ms, the upload's ms, the total ms |
| A summary's sources | Recordings in the window, those transcribed, those audio only |
| A summary's path | One request and its tokens, or chunked and the tokens over the budget |
| A summary's end | Characters of summary, chunked or not; or the code and Google's message, cut |
| A task's end | Its stack's bytes never used |

- **Hold `HTTP_CLIENT` and `esp-tls` at warning** at the client's start (`esp_log_level_set`): at debug the HTTP
  client prints request headers, the key's among them `[IDF]`.
- **Google's message is logged cut to 96 characters** in the reference build. The stricter choice logs only the code
  and the status, as the `gemini-tts` skill does.

---

## 4. Transcription

**A clip becomes words by three requests — the upload's start, the WAV streamed, and `generateContent` on the file —
on the transcription task; the caller writes the transcript beside the recording.**

```mermaid
sequenceDiagram
  participant S as transcription task
  participant G as Gemini
  S->>G: POST /upload/v1beta/files, key, size and type
  G-->>S: 200, X-Goog-Upload-URL
  S->>G: POST upload address, WAV header and chunks, no key
  G-->>S: 200, file.uri
  S->>G: POST :generateContent, prompt and fileData, key
  G-->>S: 200, candidates
```

- **Two moments start one**: a recording saved while Gemini is ready, handed over at once, and a Transcribe action on
  a recording kept audio only, its WAV read back from the card first. Read back a 4.8 s clip in 111 ms `[M]`
  2026-12-22, V1.0.
- **Stream the clip, never copy it.** The client writes the 44-byte header from the clip's rate and sample count, then
  each chunk as the capture kept it (§2.4).
- **Ask for the words alone.** The reference build's prompt: "Generate a verbatim transcript of the speech in this
  audio. Respond with transcript text only. Do not add commentary or formatting." The words are the developer's;
  keep "only" and "no formatting", since the transcript is shown and summarized as plain text.
- **Trim the transcript, and treat blank as a failure** (`empty_transcript`). A recording with no transcript stays
  audio only and can be transcribed again.
- **The service returns the words; the caller keeps them.** The reference build's recording session writes the
  transcript beside the recording on the card on the UI's task, then every list takes the words in place.
- **Mark "transcribing" in the UI's own lists, never on the card.** A listing taken while the request runs marks the
  row again, so the mark cannot be lost.
- **A saved transcript lists the card again**, so a summary's source count includes it (§5.1).
- **The result carries timings**: the clip's ms, the WAV's bytes, the upload's ms and the total ms, for the log line
  of §3.5.

---

## 5. Summaries

**A summary is Gemini's words about the transcripts of one kind of recording in a window of days, sent in one request
when the prompt fits the budget, else split and merged, and kept on the card with its metadata.**

### 5.1 Sources and the window

**The sources are the recordings of the kind saved in the window, oldest first, each with its transcript; a
recording with no transcript is counted and left out.**

- **The kind is the developer's.** The reference build sorts recordings as Note, Idea and Task: a Task feeds the
  to-dos' summary, a Note or an Idea the notes'.
- **The window is 3 days**, 259,200 s, back from the clock's time. A recording's time is its creation time, or the
  file's modified time when it has none; one with no time at all is in the window.
- **A clock under a week past 1970 takes every recording.** The device has no time yet, and a window from 1970 would
  take none; under 604,800 s the cutoff is 0.
- **Sort oldest first with a stable sort**, so the prompt reads as the days ran and equal times keep their listing
  order.
- **Count every source in the window, and those with and without a transcript.** The counts go into the metadata
  (§5.6) and the log (§3.5).
- **Never transcribe while summarizing.** One request a recording is slow, and a single `503` or timeout would sink
  the whole run; recordings are transcribed when saved or on demand (§4).
- **A card that does not list is not an empty card.** An empty list after a read failure ends `storage_read_failed`,
  so no summary of nothing is cached.
- **No transcribed source ends `no_summary_source` with no request**; the UI's count lists the card again then.
- **Count the sources for the UI with the worker's own rules** (`CountSources`: the kind, the window, a non-blank
  transcript), so the screen's "nothing to summarize" agrees with the worker.

### 5.2 The prompts

**A prompt is the kind's instruction, the entries, then one closing ask; the words are the developer's.** The
reference build has a final and an intermediate instruction for each kind.

```text
<instruction for the kind, final or intermediate>

Source entries:

Entry 1:
Date: 2026-12-21
Transcript:
Call the bank.

Entry 2 (part 1/4):
Date: 2026-12-22
Completed: No
Transcript:
<words>

Now write the final summary for the Notes. Put the summary only in the response.
```

| Prompt | Instruction | Ends with |
| --- | --- | --- |
| One request | The final instruction | "Now write the final summary for the `<Notes or Todos>`. Put the summary only in the response." |
| A chunk | The intermediate instruction, then "This is chunk i of n." when there are several | "Now write only the compact intermediate summary for this chunk." |
| A merge level | The intermediate instruction, "Chunk summaries to merge:", each as "Chunk summary i:" | "Now write only one compact merged intermediate summary." |
| The final rollup | The final instruction, "Intermediate summaries:", each as "Intermediate summary i:" | "Now write the final summary only in the response." |

- **`Date:` is the recording's local date, written when known.** `Completed: Yes` or `No` is written for a to-do.
- **A part of a long entry is named "part i/n"**, so the model knows it holds a piece.
- **The final instruction sets the tone; the intermediate one keeps facts.** The reference build asks the final
  notes' summary for themes, decisions, follow-ups, open questions and ideas "in an encouraging and optimistic tone",
  in short paragraphs. The intermediate asks for "a compact intermediate summary" that is "factual, plain text, and
  easy to merge later". Every instruction ends "Avoid markdown tables".
- **Ask for plain text.** The summary is shown on a small screen as it comes; markdown marks would show as characters.

### 5.3 The budget and the count

**Count the whole prompt with Google; over 120,000 tokens, drop the oldest entry and count again; if one entry alone
is still over, take the chunked path.**

| Budget | Value | Guards |
| --- | --- | --- |
| Input | 120,000 tokens | A prompt sent in one request |
| Chunk | 60,000 tokens | One chunk's prompt, one entry's part, and one merge batch |
| Rollup | 120,000 tokens | The final rollup's prompt |
| Rollup depth | 4 levels | Merge levels before giving up |
| Smallest text to split | 1,024 characters | A piece shorter than this is never cut (§5.4) |

- **Count with `countTokens`; estimate when it fails**: the prompt's bytes ÷ 4, at least 1. A summary goes on with
  the estimate rather than failing on a count.
- **Drop the oldest first and mark the summary `truncated`.** The newest days matter most; the metadata says the
  summary did not see everything.
- **The chunked path takes the one entry left.** Dropping stops at one entry; if that prompt is still over, the entry
  is split (§5.4), and the summary is marked `truncated` and `chunked`.
- **120,000 tokens is about 480,000 characters at four a token** `[D]`. The prompt and its JSON body are each that
  size, so they live in PSRAM: the reference build lets `malloc` take PSRAM first for any block of 512 B or more
  (`CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=512`; ESP-IDF's default is 16,384) `[IDF]`.

### 5.4 Splitting and grouping to fit

**Two small functions do all the fitting: one cuts a text in two until each piece fits, the other groups items in
order while the group fits.** Both take the fit test as a function, so one loop serves entries and summaries alike.

```mermaid
flowchart LR
  entry[one entry over the budget] -->|SplitTextToFit| parts[parts that fit a chunk]
  parts -->|GroupToFit| chunks[chunks of 60,000 tokens]
  chunks -->|one generateContent each| partials[chunk summaries]
  partials -->|fits 120,000| final[final rollup]
  partials -.->|over| merge[merge a level, up to 4] -.-> partials
```

`SplitTextToFit(text, fits, out)` keeps a queue of pieces. A piece that fits is kept; one that does not is cut at
`FindSplitOffset` and both halves, trimmed, go back to the front in order.

- **Cut at the nearest break after the middle, else before it.** The breaks are tried in this order: a blank line,
  a line break, then a full stop, a semicolon and a comma, each followed by a space. With none, cut at the middle.
- **Refuse to cut a piece under 1,024 characters**, or one whose cut leaves a side empty. The split then fails
  (`summary_chunk_split_failed` for an entry, `summary_rollup_split_failed` for a summary) rather than loop.

`GroupToFit(items, fits)` takes items in order into the group being built. It starts a fresh group when adding the
next would not fit. A group always takes its first item, so no item is lost.

- **Prepare each entry before grouping.** An entry that does not fit a chunk alone is split into parts, each a copy
  of the entry with its text replaced and its "part i/n".
- **Check every chunk fits after grouping.** A chunk that does not ends `summary_chunk_failed`.
- **Every fit test is a `countTokens` request** in the reference build: each trial of a group, each piece of a split.
  A long entry makes many counts before the first summary request `[D]`; how many on a real card is unmeasured `[?]`.

### 5.5 The rollup

**The chunks' summaries are merged into one: at once when their final prompt fits 120,000 tokens, else a level at a
time, four levels at most.**

- **A level splits each summary to fit a batch, groups them into batches of 60,000 tokens, and merges each batch** with
  one `generateContent`. The merged summaries are the next level's input.
- **Give up after four merge levels** with `summary_rollup_too_large`. When every summary is as long as its source, a
  run makes 4 chunk requests and 16 merge requests before it stops, in the reference build's test `[T]`.
- **No summaries to merge ends `summary_empty`.**
- **The final rollup asks for the final words**, with the kind's final instruction (§5.2).

### 5.6 The card's copy

**Each kind's last summary is kept on the card as two files, its text and its metadata, read at start and again when
a card goes in or comes out.**

| File | Holds |
| --- | --- |
| `summaries/notes_latest.txt`, `summaries/todos_latest.txt` | The summary's text, as Gemini wrote it, trimmed |
| `summaries/notes_latest.json`, `summaries/todos_latest.json` | `kind`, `generated_unix_seconds`, `source_item_count`, `transcript_item_count`, `missing_transcript_item_count`, `truncated`, `chunked`, `window_days` |

The names are the reference build's; the folder and files are the developer's. The metadata, as written:

```json
{"kind":"notes","generated_unix_seconds":1766000000,"source_item_count":4,"transcript_item_count":3,"missing_transcript_item_count":1,"truncated":false,"chunked":true,"window_days":3}
```

- **Write both files with the shared bus held**, through the storage layer's call that mounts the card if needed and
  runs a function on it. Keep that function short, and never take LVGL's lock inside it: the display may share the
  bus. Make the folder first; an existing one is no error.
- **A failed save fails the request** (`summary_save_failed`), and the summary before it stays in the snapshot and on
  the card.
- **A missing or empty text file is no summary**; a missing or broken metadata file leaves the defaults.
- **A card format drops both summaries** from the snapshot and tells the handler; a card put in or taken out reads
  them again.
- **Keep the names stable.** A card another build wrote reads as it is when the names and keys match.

### 5.7 When a summary fails

**A failure changes the request's state and nothing else: the summary before it stays.** The snapshot's kind keeps its
last text and metadata; only a success replaces them.

- **The UI keeps showing the last summary** with the failure told as a message, so a person never loses one to a
  quota or a dropped network.
- **Each failure's code is §3.4's**, and the log line holds the code and Google's message, cut (§3.5).

---

## 6. The key and its copies

**The key lives in NVS and in one fixed buffer in the client; each request copies it into a buffer on its own stack
and wipes that copy on every path.** The HTTP client keeps a copy of the header that no caller can wipe.

| Copy | Where | Lives | Wiped |
| --- | --- | --- | --- |
| NVS | Namespace `gemini`, key `api_key` in the reference build | Until forgotten | Erased by `nvs_erase_key` |
| The client's store | A static `char[129]` | The firmware's life | By `mbedtls_platform_zeroize` when forgotten |
| A request's copy | A `char[129]` on the calling task's stack | One call of `Transcribe`, `GenerateText` or `CountTokens` | By `mbedtls_platform_zeroize`, on every path |
| The check's copy | In the check task's context, from `new` | One check | By `mbedtls_platform_zeroize` before `delete` |
| The HTTP client's header | The client's own allocation | Until `esp_http_client_cleanup` | Freed, not wiped `[IDF]` |

- **Never judge a key by its shape.** Take any 1 to 128 characters of printable ASCII with no space, trimmed; Google
  says whether it is a key. A working key measured 53 characters in the `gemini-tts` skill's build.
- **Refuse text no key could be before it is stored**, and store nothing.
- **Copy under the lock, use and wipe outside it.** `CopyApiKey` copies the store into the caller's buffer under the
  state's lock and returns whether the store holds a key; the call wipes its copy before it returns, on every path.
- **Write NVS outside the state's lock**, under a lock of its own, so a status read never waits on a flash erase.
  Swap the key into the store only once the write returned.
- **Call the key's write from a task with an internal-RAM stack**: a flash write from a PSRAM stack is unsafe `[IDF]`.
- **The upload's address is a session**, not a key, but it lets anyone write to the upload: never log it.
- **The key goes on the device at run time**, by the person: a setup page, or a bench word behind its own off-by-default
  switch. Never in source, `sdkconfig`, a header or an NVS image. A coding agent never sends or reads it; the
  `secrets-handling` skill holds the rest.
- **A kept client would keep the last request's head, the key among it, in its write buffer** `[IDF]`, as the
  `gemini-tts` skill describes; a client made per request frees it at cleanup, unwiped.

---

## 7. Defaults and how to choose them

**Every setting the requests send or rely on, with the reference build's value, its reason and what to weigh to
choose otherwise.** The prompts, the model, the window, the budgets and the file names are the developer's.

| Setting | The reference build's default | Why | What changes it |
| --- | --- | --- | --- |
| Model | `models/gemini-2.5-flash-lite`, one constant | Fast and cheap for short notes; the key check names it too | A heavier model for long sources, measured against the wait |
| Temperature | 0 for every `generateContent` | A transcript and a summary invent nothing | A livelier summary, at the cost of repeatability |
| Transcript prompt | §4's verbatim instruction | Plain words only | The product's language or a speaker's labels |
| Summary prompts | §5.2's final and intermediate instructions | A tone for reading back; facts for merging | The product's voice |
| Window | 3 days | Recent enough to act on | A longer window spends more tokens and counts |
| Input and rollup budget | 120,000 tokens | Well under the model's input limit `[?]`, leaving room for the instruction | The model's limit; a smaller one for a faster answer |
| Chunk budget | 60,000 tokens | Half the input budget, so merged chunks fit a rollup | Smaller chunks mean more requests |
| Rollup depth | 4 levels | Bounds the requests a run can make | Fewer for a strict quota |
| Smallest text to split | 1,024 characters | A cut below this is too small to be worth a request | — |
| Token estimate | Bytes ÷ 4, at least 1 | Close for English text when Google does not answer | — |
| Timeouts | 15,000 ms check; 30,000 ms each upload request; 60,000 ms text, count and transcript | Text generation can be slow | A shorter one fails a slow network sooner |
| Reply cap | 4,096 B check; 32,768 B the rest | A wrong server cannot fill the heap | A longer summary needs more (§10) |
| Task | 8,192 B stack, internal RAM, priority 2, one per request | One TLS session and a JSON parse; under the UI's task | Read the stack's low on the unit first (§9.3) |
| Check retry | A refused key at the next join; other failures 60 s on | No quota spent on a known answer | — |
| Client | One per request, the certificate bundle, session tickets off | Simple; nothing kept between requests | A kept client with tickets on saves a handshake per request, as the `gemini-tts` skill does `[?]` |
| Upload label | `display_name` of the developer's choosing | Seen in Google's file list | — |
| Card files | `summaries/<kind>_latest.txt` and `.json` | Readable by another build of the same product | — |
| Retries | None | The feature decides; each try spends quota | — |

---

## 8. Host tests

**Every rule above has a host test that compiles the real source against stand-ins and scripts Google's answers.**
Each test is one `.cpp`, a check a case, a count printed and a non-zero exit on any failure.

### 8.1 The stand-ins

**Replace the ESP-IDF calls the source makes, and record what it asked.**

| Stand-in | Does |
| --- | --- |
| `nvs_open`, `nvs_get_str`, `nvs_set_str`, `nvs_erase_key`, `nvs_commit` | A map of `namespace/key` to value |
| `esp_http_client_init` | Records a request (URL, method, whether the bundle is attached, handler) and returns its index as the handle |
| `esp_http_client_set_header`, `esp_http_client_set_post_field` | Record each header and the body |
| `esp_http_client_perform` | Sends the scripted reply through `HTTP_EVENT_ON_HEADER` and `HTTP_EVENT_ON_DATA`, the body in two pieces as TLS hands them |
| `esp_http_client_open`, `esp_http_client_write`, `esp_http_client_read` | Record the length and the bytes written; serve the scripted body; a script can cut a write short |
| `esp_http_client_get_status_code` | The scripted status for the request, picked by its URL's ending |
| `mbedtls_platform_zeroize` | A spy that counts each wipe of a buffer holding the test's key |
| The log | A hook that keeps every line, read at the end for the key and the words |
| `xTaskCreate` | A hook that holds the task, so the test runs it when it chooses, or refuses it |
| The card | A temporary folder from `mkdtemp`, removed at the end |
| `countTokens` | 50 tokens for each `j` in a prompt; no real instruction holds a `j`, so a case reaches a budget on purpose |

- **Make up the test's key, of 53 characters in no fixed form**: no real key is ever in a repo.
- **Pick the reply by the URL's ending**: `:countTokens`, `:generateContent`, the upload's start address, else the
  upload.

### 8.2 The client's requests

**Assert each request's address, method, headers and body, parsed back from JSON.**

| Case | Given | Then |
| --- | --- | --- |
| Three requests | A clip of 10,000 samples at 16 kHz | Exactly three: the start, the upload, the transcript; the result's WAV is 20,044 B and the clip 625 ms |
| The start | The same | `POST` to the upload address over TLS; the key in `x-goog-api-key`; `resumable`, `start`, `20044`, `audio/wav`; the metadata body |
| The upload | The same | To the address Google named; no key header; `upload, finalize`, offset `0`; open length and `Content-Length` 20,044 |
| The WAV | The bytes written | `RIFF`, `WAVE`, `fmt`, `data` at their offsets; PCM, mono, 16,000 Hz, 32,000 B/s, block 2, 16 bits, data 20,000; the samples in order across chunks |
| The transcript request | The third | The model's `:generateContent`; the key; JSON; the prompt; `"fileData":{"mimeType":"audio/wav","fileUri":"…"}`; `"generationConfig":{"temperature":0}` |
| Joined and trimmed | Parts `"  Buy milk"` and `" and eggs.\n"` | `Buy milk and eggs.` |
| One wipe | Any run | The key's copy wiped once |

### 8.3 Transcription's failures

| Case | Given | Then |
| --- | --- | --- |
| No key | The key forgotten | `not_configured`; no request; `GenerateText` and `CountTokens` likewise |
| Empty clip | 0 samples | `empty_audio`; no request; the copy still wiped |
| Start refused | `403` with `PERMISSION_DENIED` | `upload_start_failed`, status 403, one request, the copy wiped |
| No address | `200` and no upload header | `upload_start_failed`, one request |
| No answer at the start | A transport error | `transport_error`, status 0 |
| Upload cannot open | `esp_http_client_open` fails | `transport_error`, two requests |
| A write cut short | The second write takes half | `transport_error`, "Failed streaming Gemini audio upload" |
| Upload refused | `500`, body `backend error` | `upload_finalize_failed`, status 500, the body as the message |
| No URI | `{"file":{"name":"files/abc123"}}` | `file_uri_missing`, two requests |
| The limit | §2.6's 429 body at the transcript | `RESOURCE_EXHAUSTED`, status 429, Google's message kept |
| Blank | `{"candidates":[{"content":{"parts":[{"text":"   "}]}}]}` | `empty_transcript`, status 200 |
| Blocked | `{"promptFeedback":{"blockReason":"OTHER"}}` | `empty_transcript` |
| Too long | A candidate of 40,000 characters | Cut at 32 KB, does not parse: `empty_transcript` |
| The log | Every line of the run | Neither the key's first 12 characters nor the upload address |

### 8.4 Text and count

| Case | Given | Then |
| --- | --- | --- |
| The words | A prompt holding a line break and a name | One `:generateContent` request; the prompt is the one part, parsed back exactly; `temperature` 0; the text joined, untrimmed |
| The count | The same prompt | One `:countTokens` request; the prompt sent; no `generationConfig`; `totalTokens` read |
| Two wipes | One of each | The key's copy wiped twice |
| The limit | 429 `RESOURCE_EXHAUSTED` | Kept as the code |
| No candidate | `{"candidates":[]}` | `empty_response` |
| No answer | A transport error | `transport_error`, status 0 |
| Empty prompt | `""` | `GenerateText`: `empty_prompt`, no request; `CountTokens`: 0 tokens, success, no request |
| Count refused | 503 `UNAVAILABLE`; `{}` | `UNAVAILABLE`; `empty_response` |
| The log | Every line | No word of the prompt or the answer |

### 8.5 The summary service

**Hold the task, run it when the case says, and assert the snapshot, the prompts asked and the card's files.** The
listing has a note and an idea in the window, a note 5 days old, a note with no transcript and a done to-do.

| Case | Given | Then |
| --- | --- | --- |
| Before start | No `Init` | Refused; no task |
| At start | The card holds the notes' text and metadata | Both read; no to-dos' summary; told once; a second `Init` reads nothing |
| No kind | `kNone` | Refused; nothing told |
| No task | Task creation refused | False; `task_start_failed`; the generation up two; both changes told |
| Notes | The listing | A task named `summary`; in flight, generation up one, told at once with no lock held; a second request refused |
| The prompt | The notes' run | Opens with the final instruction; the note then the idea, oldest first, dated, trimmed; nothing old, no to-do, no `Completed:`; ends with the closing ask |
| The outcome | The same | Succeeded; the summary trimmed; 3 in the window, 2 transcribed, 1 audio only; not truncated, not chunked; both files on the card |
| To-dos | The listing | The to-dos' instruction; `Completed: Yes`; no notes; `todos_latest.txt`; the notes' summary untouched |
| The limit | `RESOURCE_EXHAUSTED` | Failed; the code kept; the summary before it kept |
| Nothing transcribed | One note whose transcript is spaces | `no_summary_source`; no request |
| Not ready | Gemini not ready | `gemini_not_ready`; the card not listed; no request |
| No key | Gemini ready, no key held | `gemini_not_configured`; the card not listed; no request |
| Card unreadable | The listing fails | `storage_read_failed`; no request |
| Blank answer | `"   "` | `summary_failed`; the summary before it kept |
| Card refuses | The save fails | `summary_save_failed`; the summary before it kept |
| Too long | Three entries of 50,000 tokens | The oldest dropped; one request; `truncated`, not `chunked`; all 3 counted |
| Chunked | One entry of 150,000 tokens in sentences | 4 chunk requests, "This is chunk 1 of 4.", "Entry 1 (part 1/4):", then one final rollup; `chunked` and `truncated` |
| No break | One entry of 3,000 `j`s with no break | Cut at the middle: 4 parts, 5 requests |
| Never fits | Every summary as long as its source | `summary_rollup_too_large` after 4 + 16 requests |
| Count refused | `countTokens` fails | The estimate used; one summary request; succeeded |
| Card out and back | The card fails, then returns | No summaries, told; then both read again |
| Format | After a format | Both dropped; told |
| Source count | The listing at the clock's time; clock 0; empty | Notes 2, to-dos 1; every recording with the clock unset (3); 0 |
| The log | Every line | No transcript's or summary's words |

### 8.6 The landing

**Compile the glue with a stand-in service and a stand-in `lv_async_call` that the test runs as LVGL's pass, and
assert each outcome lands once.**

| Case | Given | Then |
| --- | --- | --- |
| The card's read | An idle event with the notes' text | The text reaches the screen; no outcome lands |
| Out of order | An event numbered below one landed | Dropped, its words with it |
| The start | A started event with the same words | No outcome; nothing drawn, so a reader keeps their page |
| The outcome | A succeeded event, generation up one | Landed once; the summary's words shown; drawn once |
| Told again | The same outcome's event again | Nothing lands again |
| A later request | The last outcome told again after another request began | The running request does not end |
| The limit | A failed event with `RESOURCE_EXHAUSTED` | The limit's failure; the summaries stay |
| Nothing to summarize | `no_summary_source` | A generic failure; the card listed again |
| Never started | The service refuses at once; or tells `task_start_failed` | The "never started" failure either way |
| Not ready | No Wi-Fi, Gemini not ready | The request asks the service nothing |

---

## 9. On the unit

**What only a live link shows is walked on the unit with the developer's yes to flash, and with a key the person put
there.** A passing host test says the parts are right; the unit says the network, the card and the UI work together.

### 9.1 Console words

**A state word and a check word cover the key; the reference build drives transcription and summaries through its
screens and keys.**

| Word | Does | Answer |
| --- | --- | --- |
| `gemini` | Reports the client's state | Key stored or not (never the key), the network, the check, Google's last status, the model's display name, the error, readiness |
| `gemini check` | Checks the key again at once | Started or not; the result shows in the next `gemini` |
| A bench build's seed word, such as `seed <n>` | Saves n short recordings of each kind, every other one with a transcript | How many it saved |

- **A word that takes a key is a bench build's alone**, behind a switch that is off by default, and a release refuses a
  build with it on. A coding agent never sends it, never reads it back, and never runs the person's key script.
- **A summary word**, such as `summary notes` and `summary state`, would let a script walk a summary without keys; the
  reference build has none `[?]`.

### 9.2 The walks

**Each walk spends requests of the key's quota; say how many before it runs.**

| Walk | Steps in brief | Passes when |
| --- | --- | --- |
| The key | Flash, join Wi-Fi, read `gemini` | `ready=1`, Google's `200`, the model's display name; the stack line of `gemini_auth` |
| Transcribe at save | Hold to record a clear sentence, save it | The end line: characters, `http 200`, the WAV's bytes, the timings; the words in the list; kept after a reset |
| Transcribe on demand | Transcribe an audio-only recording | Its clip read back, the same end line, the words shown |
| Summarize notes | Seed recordings, list them, press Summarize | The sources line, "one request" with its tokens, "summarized", the stack line; `notes_latest.txt` on the card |
| Summarize to-dos | The same for to-dos | `Completed:` reaches the prompt; `todos_latest.txt` |
| Nothing to summarize | A card with no transcripts in the window | `no_summary_source` with no request |
| No link | Turn Wi-Fi off | Summarize and Transcribe refused before any request, with the reason shown |

- **Speak clearly into the microphone.** A computer's voice drowned by the room gave timestamps, not words (§10).
- **Read the log lines, not the screen alone**: the counts and timings are there (§3.5).

### 9.3 Measurements

**Figures from the reference board, a reTerminal Sticky V1.0, joined over Wi-Fi, on USB.**

| Step | Result |
| --- | --- |
| Key check, after a reset | Google's `200` 0.9 s after the check began; bench and shipping builds `[M]` 2026-12-22 |
| `gemini_auth`'s stack | 4,420 to 4,500 B of 8,192 B never used, at boot and on `gemini check` `[M]` 2026-12-22 |
| Transcribe at save, a 5.8 s note | The three requests 6.0 s, the upload 2.0 s of it; the transcript landed 6.3 s after the save `[M]` 2026-12-22 |
| Transcribe on demand, a 4.8 s clip | Read back from the card in 111 ms; landed in 8.6 s `[M]` 2026-12-22 |
| `transcription`'s stack | 3,868 B of 8,192 B never used, so a request peaks near 4.3 KB `[M]` 2026-12-22 |
| The WAV of a 5.8 s clip | About 185,644 B at 16 kHz `[D]` |
| Summarize, 2 transcripts in the window | One request of 172 tokens; 397 characters landed 2.4 s after the press `[M]` 2026-12-23, V1.0 |
| `summary`'s stack, one request | 3,556 B of 8,192 B never used `[M]` 2026-12-23, V1.0 |
| Summarize, a chunked summary | Not walked on a board `[?]` |

- **Measure the chunked path before relying on its defaults**: the time to the outcome, the count of requests, the
  summary task's stack low and internal RAM's low while it runs, three times each `[?]`. One short summary is
  measured above.
- **Do the figures yourself.** A board with another clock, PSRAM or link has its own.
- **What the unit alone judges** is handed to the person: whether a transcript reads right, and whether a summary
  helps.

---

## 10. Traps

**Symptom, cause, fix.**

| Symptom | Cause | Fix |
| --- | --- | --- |
| A transcript is timestamps, not words | Speech the room drowned: a computer's voice across the bench `[M]` 2026-12-22, V1.0 | Record clear speech close to the microphone; walk with a real voice |
| A long transcript or summary ends `empty_transcript` or `empty_response` | The reply over the 32 KB cap: cut, it does not parse | Raise the cap for that request, or ask for fewer words |
| Google's limit at the upload reads as a generic failure | The status word read only at the `generateContent` step (§2.6) | Read `error.status` at every step |
| A summary takes many seconds before its first request | Each fit test a `countTokens` request, each a full handshake (§5.4) | Estimate locally first and count with Google only near a budget `[D]` |
| Every request costs a full TLS handshake | A client per request, session tickets off | A kept client with tickets on, as the `gemini-tts` skill builds `[?]` |
| A rollup never fits and spends 20 requests | Summaries as long as their sources | The depth cap ends it `summary_rollup_too_large`; ask for compact intermediates |
| "Nothing to summarize" though the screen counted some | The worker's window and the screen's count differ, or the clock moved | Count with the worker's rules; list the card again after `no_summary_source` |
| A summary of nothing is cached | A card that failed to list read as empty | End `storage_read_failed` on a listing error |
| Every recording is summarized, however old | The clock not set: under a week past 1970 | Set the clock first, from the RTC or the network |
| A refused key is sent at every Wi-Fi event | The check started on each event | Hold a refused key until a join or a key change (§2.1) |
| A stale key check sets "ready" | An answer for a key since changed | Drop an answer whose generation is stale |
| An outcome is told twice, or an old one shows | Landed per event, not per generation | Land once per `request_generation` (§3.3) |
| The handler hangs | It reads the service while the service holds its lock | Copy the snapshot, release, then tell (§3.2) |
| A crash or a torn frame at an outcome | LVGL called from the service's task | Copy, lock, `lv_async_call` (§3.3) |
| The key in a log | `HTTP_CLIENT` or `esp-tls` at debug | Hold both at warning at the client's start (§3.5) |
| A transcript or a summary in a log | Its words logged for debugging | Log lengths and counts only; the host test reads every line |
| The upload start answers but the upload fails at once | The address header matched by exact case | Compare `x-goog-upload-url` without regard to case |
| A quote in a transcript breaks a request | The body pasted into a format string | Build it with a JSON writer (§2.2) |
| The previous summary vanishes after a failure | The failure wrote over the snapshot's text | Replace a kind's summary only on success (§5.7) |
| Quota runs out fast | A retry loop, or a summary per screen open | No retry in a service; summarize on the person's press |

---

## 11. Unknowns

**Items not yet settled; each says what would settle it.**

| Item | Status | What would settle it |
| --- | --- | --- |
| `[?]` Google's pages (generateContent, countTokens, the Files API, audio input, rate limits) not read for this skill | Open | Read §2.7's pages and compare each field and payload |
| `[?]` The replies are the host tests' scripts, not captured answers, save the key check's `200` | Open | Capture each reply once from a computer with a test key, the key removed |
| `[?]` Whether these endpoints ever wrap an error body in an array | Open | A refused request from a computer, its body read whole |
| `[?]` Whether `countTokens` spends the same quota as `generateContent` | Open | Google's rate-limit page; the dashboard after a counted run |
| `[?]` A chunked summary on a board: time, requests, stack low, internal RAM low | Open: one short summary walked, 2026-12-23 | §9.2's walks with a long entry, three times, the log lines read |
| `[?]` How many `countTokens` requests a chunked summary makes on a real card | Open | Count the requests a seeded long entry makes |
| `[?]` What a kept client with session tickets saves per request here | Open | Time the connection before and after, as the `gemini-tts` skill measures |
| `[?]` The client's redirect handling with the key's header | Open: the reference build keeps `esp_http_client`'s default | Turn redirects off, as the `gemini-tts` skill does, or read the default in ESP-IDF's source |
| `[?]` The model's input limit against the 120,000-token budget | Open | Google's model page |
| `[?]` Whether a limit answers at the upload's start or finalize | Open | Read the status of each step on a spent day |
| `[?]` Whether a summary word on the console is worth its code | Open | Write one if a walk of summaries is repeated |
