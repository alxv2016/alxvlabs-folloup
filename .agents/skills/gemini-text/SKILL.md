---
name: gemini-text
description: Teaches how to transcribe a voice clip and summarize text on an ESP32-S3-class board through Gemini's REST API over HTTPS, from scratch, part by part — the key checked with Google by a GET of the model at each network join and a refused key held until a join or a change, generateContent and countTokens with the real request and reply payloads, the Files API's resumable upload of a clip streamed as a WAV from its chunks and the transcript asked of the uploaded file, Google's error bodies with the status word kept as the code and RESOURCE_EXHAUSTED told apart, one request at a time on a task of its own that ends with it, the outcome told with no lock held and landed once on LVGL's task by a sequence and a generation, a summary of a window of transcripts within a token budget (the oldest dropped first, one long entry split at the nearest break and summarized a chunk at a time, the chunks rolled up to a capped depth), the last summary kept on the card with its metadata, the key copied per request and wiped on every path, the host-test stand-ins and cases with payloads to copy, the console words, the walks, the measured figures and the traps — knowledge, rules, ordered steps and short examples in references/text.md (GEMINI_TEXT). It carries no component code; the prompts, the model, the window, the budgets and the file names stay the developer's. Portable — the folder works in any repo. Use when the developer says "transcribe", "transcription", "transcript", "speech to text", "summarize", "summary", "Gemini text", "generateContent", "countTokens", "token budget", "map-reduce", "rollup", "Files API", "resumable upload", "file upload", "Gemini key check", "RESOURCE_EXHAUSTED", or wants a feature to turn a recording into words or many notes into one summary.
metadata:
  scope: portable
---

# gemini-text: transcripts and summaries

The entry point for turning a clip into words and many transcripts into one summary through Gemini's REST API: what
it is, the rules, and the workflow end to end. The reference owns the knowledge and this page indexes it: each rule is
one line citing the § that holds it.

| Reference | Owns |
| --- | --- |
| [`references/text.md`](references/text.md) (`GEMINI_TEXT`) | The shape, the key check, generateContent, countTokens, the resumable upload, the refusals, the services and their tasks, the landing on the UI's task, transcription, summaries and their budget, the key's copies, the defaults, the tests, the unit, the traps |

The project's side — its prompts, its model, its window, its budgets, its file names, its measurements — is in its own
docs. Those win over the reference, and the reference over this page; the code wins over all of them.

**Portable.** This folder is self-contained: every link in it points inside it. Other skills are named in backticks —
`gemini-tts`, `secrets-handling`, `esp-idf-app`, `build-run-test` and others — never linked, so the folder works where
they are absent. It holds knowledge, techniques, ordered steps and short examples beside the rule each shows. It
carries no component: a project builds its own from the reference, with the suggested names of `GEMINI_TEXT §1`.

## When to use

- A feature must turn a recorded clip into words, at a save or on demand.
- A feature must summarize many transcripts, or any long text, within a model's token budget.
- Checking a Gemini key with Google and showing whether Gemini is ready.
- Changing a request, a prompt, a budget, the split or the rollup, the card's copy, or the key's handling.
- Landing a network request's outcome on LVGL's task without a race, a deadlock or a double toast.
- Reviewing a change to any of that.
- Not a spoken line — `gemini-tts`. Not a secret's storage or a leak — `secrets-handling`. Not the firmware's layering
  or LVGL's threading rule in general — `esp-idf-app`. Not flashing or the bench scripts — `build-run-test`.

## Mental model

- **One client, two services** (`GEMINI_TEXT §1`). The client holds the key and makes the requests; a transcription
  service and a summary service each run one request at a time.
- **A request is a task that ends with it** (`GEMINI_TEXT §3.1`). No worker waits between requests.
- **Tell with no lock held, land on the UI's task once** (`GEMINI_TEXT §3.2`, §3.3): copy the event, take the
  display's lock, `lv_async_call`; drop an older event by its sequence, land an outcome by its generation.
- **A clip is a file** (`GEMINI_TEXT §2.4`, §4): start a resumable upload, stream the WAV from the clip's chunks, ask
  `generateContent` of the file.
- **A summary keeps a budget** (`GEMINI_TEXT §5.3`–§5.5): count with Google, drop the oldest, split one long entry,
  roll the chunks up to a capped depth.
- **A failure never loses the last summary** (`GEMINI_TEXT §5.6`, §5.7).
- **The words are the person's** (`GEMINI_TEXT §3.5`): logs hold lengths and counts, never a transcript or a summary.
- **Units**: bytes, ms, tokens; a figure is `[M]` with its date and board, or it is not a figure.

```mermaid
flowchart LR
  feature[a feature] -->|clip or kind| service[transcription or summary service]
  service -->|one task a request| client[gemini_service: key, requests]
  client -->|HTTPS| google[Gemini]
  service -->|event, no lock held| glue[glue: copy, lock, lv_async_call]
  glue --> ui[LVGL's task: land once]
```

## Rules

### Do

1. **Build it only when a feature reads it**, in `GEMINI_TEXT §1`'s order, each part's host test passing before the
   next.
2. **Check the key by a `GET` of the model the requests use** at each network join and each key change; ready is a
   stored key and Google's `2xx` (`GEMINI_TEXT §2.1`).
3. **Hold a refused key (`400`, `401`, `403`) until a join or a key change; try other failures a minute on**
   (`GEMINI_TEXT §2.1`).
4. **Drop a key check's answer whose generation is stale** (`GEMINI_TEXT §2.1`).
5. **Build every body with a JSON writer** (`GEMINI_TEXT §2.2`).
6. **Send `generateContent` at temperature 0** for transcripts and summaries (`GEMINI_TEXT §2.2`, §7).
7. **Join every part of the first candidate, then trim; blank or no candidate is a failure** (`GEMINI_TEXT §2.2`).
8. **Upload a clip by the resumable upload, streamed from its chunks behind a 44-byte WAV header**; match the
   upload header's name without regard to case (`GEMINI_TEXT §2.4`).
9. **Cap every reply body** (`GEMINI_TEXT §2`, §7).
10. **Keep Google's `error.status` as the error code**, and tell `RESOURCE_EXHAUSTED` apart in the UI
    (`GEMINI_TEXT §2.6`, §3.4).
11. **Run one request at a time on a task that ends with it**, refusing in one order (`GEMINI_TEXT §3.1`).
12. **Number each event and tell the handler with no lock held** (`GEMINI_TEXT §3.2`).
13. **Hand an event to LVGL by copy, lock and `lv_async_call`**; drop an older event by its sequence, land an
    outcome once by its generation, and draw again only for a change (`GEMINI_TEXT §3.3`).
14. **Summarize only transcribed recordings; count the audio-only ones as missing** (`GEMINI_TEXT §5.1`).
15. **Count tokens with Google and fall back to bytes ÷ 4** (`GEMINI_TEXT §5.3`).
16. **Drop the oldest entries first; split only one entry still over; cap the rollup's depth** (`GEMINI_TEXT §5.3`,
    §5.4, §5.5).
17. **Keep each kind's last summary on the card with its metadata; replace it only on success** (`GEMINI_TEXT §5.6`,
    §5.7).
18. **Copy the key per request into a fixed buffer and wipe it with `mbedtls_platform_zeroize` on every path**
    (`GEMINI_TEXT §6`).
19. **Hold `HTTP_CLIENT` and `esp-tls` at warning** from the client's start (`GEMINI_TEXT §3.5`).
20. **Log the stack's room never used as each task ends** (`GEMINI_TEXT §3.1`, §9.3).
21. **Write a figure as `[M]` with its date, board and conditions** (`GEMINI_TEXT §9.3`).
22. **Leave the prompts, the model, the window, the budgets and the file names to the developer** (`GEMINI_TEXT §7`).
23. **Flash, erase or walk a unit only with the developer's yes**, and only with a key the person put there.

### Never

- **Log a key, a header, the upload address, a prompt, a transcript or a summary** — log lengths, counts, statuses
  and codes (`GEMINI_TEXT §3.5`).
- **Transcribe while summarizing** — one failure would sink the run (`GEMINI_TEXT §5.1`).
- **Retry inside a service** — each try spends quota; the feature decides (`GEMINI_TEXT §3.4`).
- **Judge a key by its shape** — Google judges it (`GEMINI_TEXT §6`).
- **Put a key in source, `sdkconfig`, a header or an NVS image**; a coding agent never sends or reads one
  (`GEMINI_TEXT §6`; the `secrets-handling` skill).
- **Take an empty listing from a card that failed to read for no recordings** (`GEMINI_TEXT §5.1`).
- **Call LVGL from a service's task, or tell a handler under the service's lock** (`GEMINI_TEXT §3.2`, §3.3).
- **Copy a whole clip to upload it** (`GEMINI_TEXT §2.4`).
- **Replace a summary on a failure** (`GEMINI_TEXT §5.7`).
- **Quote a figure measured on one board as another's** (`GEMINI_TEXT §9.3`).

## Procedure — build transcription and summaries

1. **Read what is there.** The capture of a clip, the card's storage and its listing of recordings, Wi-Fi, NVS and
   LVGL's lock must exist. ESP-IDF 6 has no `json` component: name `espressif/cjson` in the client's
   `idf_component.yml`.
2. **Ask the developer for what is theirs**: the model, the prompts, the kinds and the window, the budgets, the card's
   file names, the upload's label, and the words for each failure (`GEMINI_TEXT §5.2`, §7). Write none of them for the
   developer. Write the plan and stop for their yes.
3. **Write the client's key store and check** on stand-ins for NVS and the HTTP client (`GEMINI_TEXT §2.1`, §6,
   §8.1); its host test passes first.
4. **Write `GenerateText` and `CountTokens`** with the cases of `GEMINI_TEXT §8.4`.
5. **Write `Transcribe`**: the upload's start, the clip streamed, the request on the file, with the cases of
   `GEMINI_TEXT §8.2`, §8.3.
6. **Write `transcription_service`** (`GEMINI_TEXT §3`, §4): the refusals, the task, the snapshot, the handler.
7. **Write `summary_service`** (`GEMINI_TEXT §5`): the sources, the prompts, the budget, `SplitTextToFit`,
   `GroupToFit`, the rollup, the card's files, with the cases of `GEMINI_TEXT §8.5`.
8. **Write the glue** that lands each event on LVGL's task (`GEMINI_TEXT §3.3`), with the cases of
   `GEMINI_TEXT §8.6`, and map the codes to the developer's words.
9. **Add the console words and the walks** (`GEMINI_TEXT §9.1`, §9.2); run them only with the developer's yes to
   flash, a key the person put on the unit, and the quota they spend said first.
10. **Measure, with the developer's yes**: each request's time, each task's stack low, three times each
    (`GEMINI_TEXT §9.3`).
11. **Write the project's doc** with its choices, its figures `[M]`, its parts and its open items, naming this skill
    for the rest.

## Procedure — change it

1. **Find the part and its rule** in `GEMINI_TEXT`'s contents table.
2. **Write the host test that fails without the change** (`GEMINI_TEXT §8`).
3. **Change the code** until the test passes and the others still do.
4. **Run the checks** below and the project's host tests.
5. **Change the reference in the same change** when a rule, a value or a trap moved, under the next free number,
   never renumbered.
6. **Walk what only a unit shows** with the developer's yes (`GEMINI_TEXT §9`).

## Checks

- [ ] Every value has a unit and an evidence tag (`[M]`, `[D]`, `[IDF]`, `[API]`, `[T]`, `[?]`) in its doc.
- [ ] Each changed part has a host test that fails without the change and passes with it.
- [ ] The log test reads every line: no key, no upload address, no prompt's, transcript's or summary's words.
- [ ] The key's copy is wiped once per request, on every path, by the spy's count.
- [ ] Every body parses back to itself; a quote, a backslash and a line break survive.
- [ ] A failure keeps the summary before it, in the snapshot and on the card.
- [ ] An event told twice, or out of order, lands once.
- [ ] No key, prompt, window or file name chosen for the developer without their yes.

## Traps

- **A transcript is timestamps, not words** → speech the room drowned → record clear speech near the microphone
  (`GEMINI_TEXT §10`).
- **A long transcript or summary ends empty** → the reply over its cap, cut, does not parse → raise the cap or ask
  for fewer words (`GEMINI_TEXT §10`).
- **Google's limit at the upload reads as a generic failure** → the status word read at `generateContent` only →
  read it at every step (`GEMINI_TEXT §2.6`).
- **A summary is slow before its first request** → each fit test a `countTokens` request → estimate first, count
  near the budget (`GEMINI_TEXT §5.4`).
- **A rollup spends 20 requests and fails** → summaries as long as their sources → compact intermediates; the depth
  cap ends it (`GEMINI_TEXT §5.5`).
- **"Nothing to summarize" though the screen counted some** → the screen's count and the worker's window differ →
  count with the worker's rules; list again after `no_summary_source` (`GEMINI_TEXT §5.1`).
- **Every recording is summarized, however old** → the clock not set → set it first (`GEMINI_TEXT §5.1`).
- **A summary of nothing is cached** → a failed listing read as empty → `storage_read_failed` (`GEMINI_TEXT §5.1`).
- **An outcome toasts twice, or an old summary flashes back** → landed per event, or out of order → land by
  generation, drop by sequence (`GEMINI_TEXT §3.3`).
- **The handler hangs** → told under the service's lock → copy, release, tell (`GEMINI_TEXT §3.2`).
- **A long summary jumps back to its first page** → drawn again at every event → draw only for a change
  (`GEMINI_TEXT §3.3`).
- **The key shows in a log** → `HTTP_CLIENT` at debug → hold it at warning (`GEMINI_TEXT §3.5`).
- **A refused key is sent at every Wi-Fi event** → the check started on each event → hold it until a join or a
  change (`GEMINI_TEXT §2.1`).

Open items — known gaps, not rules:

- **`[?]` This skill read none of Google's pages.** Read the pages of `GEMINI_TEXT §2.7` — generateContent,
  countTokens, the Files API, audio input, rate limits — before relying on a field.
- **`[?]` The replies are the host tests' scripts**, save the key check's `200` (`GEMINI_TEXT §11`).
- **`[?]` A chunked summary has not run on a board**: its time, requests and stack low are unmeasured. One short
  summary was walked on 2026-12-23 (`GEMINI_TEXT §9.3`).
- **`[?]` A kept client with session tickets, and redirects off,** are untried here (`GEMINI_TEXT §11`).

## Sources

| Topic | Where |
| --- | --- |
| The shape, the API, the services, the landing, transcription, summaries, the key, the defaults, the tests, the unit, the traps | [GEMINI_TEXT](references/text.md) — §1–§11 |
| A spoken line through Gemini, a kept TLS session, redirects off, a refusal's full map | The `gemini-tts` skill |
| Secrets, NVS, the console that takes a key, after a leak | The `secrets-handling` skill |
| Tasks, the shared bus, LVGL's lock and threading rule | The `esp-idf-app` skill |
| Host tests, flashing, bench words and walks | The `build-run-test` skill |
| Google's pages | `ai.google.dev/api/generate-content`, `ai.google.dev/api/tokens`, `ai.google.dev/api/files`, `ai.google.dev/gemini-api/docs/audio` — addresses unchecked `[?]` |
| The project's prompts, model, window, budgets, file names and measurements | The project's own docs |
