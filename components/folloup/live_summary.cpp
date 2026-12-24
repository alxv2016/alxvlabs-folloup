// The live summaries (live_summary.h): the summary service's events land on LVGL's task, where the summaries' words are
// kept for the model to point at and a request's outcome lands through FinishSummary
// (FOLLOUP_UI_PORT §19, slice 5 part 3).

#include "live_summary.h"

#include <memory>
#include <new>
#include <string>

#include "esp_log.h"
#include "gemini_service.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "model.h"
#include "storage_service.h"
#include "summary.h"
#include "summary_service.h"

namespace folloup::live_summary {
namespace {

namespace service = summary_service;

constexpr const char *kTag = "live";

// Under the display's lock: the words the model's SummaryText points at, the sources, and the last outcome landed.
std::string s_notes, s_todos;
bool s_has_notes = false, s_has_todos = false;
int s_notes_sources = -1, s_todos_sources = -1;
uint32_t s_landed_generation = 0;
uint32_t s_landed_sequence = 0;
void (*s_recount)() = nullptr;

// The model's read: the card, Wi-Fi and Gemini as they are now, the summaries as last landed.
void Read(SummaryData *data)
{
    const gemini_service::RuntimeSnapshot runtime = gemini_service::GetSnapshot().runtime;
    data->card = storage_service::GetSnapshot().mounted;
    data->wifi = runtime.network_connected;
    data->gemini = runtime.ready;
    data->notes = {s_has_notes ? s_notes.c_str() : nullptr, s_notes_sources};
    data->todos = {s_has_todos ? s_todos.c_str() : nullptr, s_todos_sources};
}

bool Request(SummaryKind kind)
{
    return service::RequestSummary(kind == SummaryKind::kTodos ? service::SummaryKind::kTodos
                                                               : service::SummaryKind::kNotes);
}

constexpr LiveSummary kLiveSummary = {Read, Request};

// Google's limit is the screens' own sentence, a request that never started its own; anything else is a failure.
SummaryFailure FailureOf(const std::string &code)
{
    if (code == "RESOURCE_EXHAUSTED") {
        return SummaryFailure::kLimit;
    }
    return code == "task_start_failed" ? SummaryFailure::kNotStarted : SummaryFailure::kGeneric;
}

void ShowIfUp()
{
    if (summary::Root() != nullptr && summary::Root() == lv_screen_active()) {
        summary::Apply(Summary(), Status());
    }
}

// On LVGL's task under the display's lock: the summaries' words kept, and an outcome not landed yet landed once. LVGL
// may run two calls queued in one pass newest first, so an event older than one landed is dropped: the newer holds all.
void Land(void *raw)
{
    const std::unique_ptr<service::Event> event(static_cast<service::Event *>(raw));
    if (static_cast<int32_t>(event->sequence - s_landed_sequence) <= 0) {
        return;
    }
    s_landed_sequence = event->sequence;
    const service::Snapshot &snap = event->snapshot;
    // Summary is drawn again only for new words or an outcome: a redraw takes a long summary back to its first page.
    bool changed = snap.notes.available != s_has_notes || snap.todos.available != s_has_todos ||
                   snap.notes.text != s_notes || snap.todos.text != s_todos;
    s_has_notes = snap.notes.available;
    s_notes = snap.notes.text;
    s_has_todos = snap.todos.available;
    s_todos = snap.todos.text;
    const service::RequestSnapshot &request = snap.request;
    const bool ended = !request.in_flight && snap.request_generation != s_landed_generation &&
                       (request.phase == service::RequestPhase::kSucceeded ||
                        request.phase == service::RequestPhase::kFailed);
    if (ended) {
        s_landed_generation = snap.request_generation;
        const bool succeeded = request.phase == service::RequestPhase::kSucceeded;
        ESP_LOGI(kTag, "summary: %s %s%s%s", service::SummaryKindName(request.kind),
                 succeeded ? "summarized" : "failed", succeeded ? "" : ": ", request.error_code.c_str());
        if (request.error_code == "no_summary_source" && s_recount != nullptr) {
            s_recount();  // the count said there were some: the next listing counts again
        }
        changed = FinishSummary(succeeded, FailureOf(request.error_code)) || changed;
    }
    if (changed) {
        ShowIfUp();
    }
}

// On the task that changed the service: handed to LVGL's next pass, as the transcription's end is.
void OnSummary(const service::Event &event, void *)
{
    auto *copy = new (std::nothrow) service::Event(event);
    if (copy == nullptr) {
        ESP_LOGE(kTag, "summary: the news not landed: no memory for it");
        return;
    }
    if (!lvgl_display::Lock()) {
        delete copy;
        ESP_LOGE(kTag, "summary: the news not landed: LVGL's lock refused");
        return;
    }
    if (lv_async_call(Land, copy) != LV_RESULT_OK) {
        delete copy;
        ESP_LOGE(kTag, "summary: the news not landed: LVGL refused the call");
    }
    lvgl_display::Unlock();
}

}  // namespace

void Start(void (*recount)())
{
    s_recount = recount;
    service::SetEventHandler(OnSummary, nullptr);
    (void)service::Init();  // reads the card's summaries; its event lands at LVGL's next pass
    // Under the display's lock, as LVGL's task reads the table. Summary opened before it says no card and no link; the
    // next kReady steps, Gemini's and Wi-Fi's, tell their bars at their start, and LinkChanged draws it again from here.
    if (lvgl_display::Lock()) {
        SetLiveSummary(&kLiveSummary);
        lvgl_display::Unlock();
    }
}

void SetSources(int notes, int todos)
{
    if (notes == s_notes_sources && todos == s_todos_sources) {
        return;
    }
    s_notes_sources = notes;
    s_todos_sources = todos;
    ShowIfUp();
}

void LinkChanged()
{
    ShowIfUp();
}

}  // namespace folloup::live_summary
