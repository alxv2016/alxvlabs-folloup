// The API's routes (web/portal/contract.json, endpoint by endpoint; APP_ARCHITECTURE §10): the read, GET
// /api/state, Wi-Fi's four writes — scan, join, disconnect and forget — the Gemini key's two, save and delete, the
// time's one and the language's one. Each write checks the Host, the body's size and type (portal_logic.h's
// WriteRefusal), reads its bounded body, checks its nesting, parses it, wipes the text (portal_wipe.h), calls the
// service's own function, and answers the whole new state, or {"error": code} at the contract's status.
//
// They run on the server's one task, whose stack is in PSRAM (portal_server.cpp), which must not write flash. A scan
// and a join answer 202 at once and the page polls the state, the join's radio work starting after the answer; a
// disconnect and a forget are queued to the service's worker, whose stack is internal (SECRETS §6), and waited for at
// most kSettleMs so the answer shows them done. The key's save and delete, the time's zone and clock, and the
// language run on a task of their own with an internal stack (portal_flash.cpp), waited for, so the answer says
// whether NVS and the RTC took them. Every write but a scan tells its outcome through SetWriteHandler once the route
// has decided it, before its answer, or a join started after its 202: the Sticky sounds it (FOLLOUP_UI_PORT §19, The
// setup page's cue), and hears of the time's zone and clock, and of the language (APP_ARCHITECTURE §13), through it.
// The glass follows the services' events, and tells the key's save, delete and refusal from gemini_service's. A
// password or a key is read from the body, handed to its service and wiped; it is never logged, never part of an
// answer, and never in a query. The log lines here name a code only. A bench build adds BenchTimeWrite, the time's work
// with the HTTP hop skipped (CONFIG_WEB_PORTAL_BENCH_WRITE).

#include <atomic>
#include <cstring>
#include <ctime>
#include <string>

#include "cJSON.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "language/language.h"
#include "portal_internal.h"
#include "portal_logic.h"
#include "portal_state.h"
#include "portal_wipe.h"
#include "timezone_service.h"
#include "web_portal.h"
#include "wifi_service.h"

namespace web_portal {
namespace {

constexpr const char *kTag = "web_portal";

// Each write's largest body, contract.json's "max_body": twice the largest valid join, so JSON's escapes fit. A write
// with none in the contract carries only "{}", and a DELETE carries nothing.
constexpr size_t kMaxJoin = 1024;
constexpr size_t kMaxKey = 1024;
constexpr size_t kMaxTime = 256;
constexpr size_t kMaxLanguage = 64;
constexpr size_t kMaxEmpty = 16;
constexpr size_t kLargestBody = 1024;

// The most a disconnect or a forget is waited for: the worker takes either in a few milliseconds, unless a scan's or
// a join's radio work is ahead of it in the queue. The page's next poll shows it either way.
constexpr uint32_t kSettleMs = 500;
constexpr uint32_t kSettleStepMs = 10;

// A route's work: the refusal's code, null for done; `outcome` takes what the Sticky hears beyond done or failed.
using Apply = const char *(*)(cJSON *body, httpd_req_t *req, uint16_t *status, WriteOutcome *outcome);

// Who hears each write's outcome: the feature that answers on the glass (web_portal.h).
std::atomic<WriteHandler> g_write_handler{nullptr};

// The write each route tells, or none: a scan changes nothing the Sticky answers.
struct Told {
    bool tells;
    PageWrite write;
};
constexpr Told kUntold = {false, PageWrite::kJoin};
constexpr Told Tells(PageWrite write) { return {true, write}; }

const char *StringOf(const cJSON *object, const char *key)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, key);
    return cJSON_IsString(item) ? item->valuestring : nullptr;
}

// A query's value, percent-decoded; false when the key is absent, or the value does not fit or is badly escaped.
bool Query(httpd_req_t *req, const char *key, char *out, size_t cap)
{
    char query[160];
    char raw[120];
    if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, key, raw, sizeof(raw)) != ESP_OK) {
        return false;
    }
    return UrlDecode(raw, out, cap);
}

// A header's value into `out`; false when absent or too long for it.
bool Header(httpd_req_t *req, const char *name, char *out, size_t cap)
{
    const size_t n = httpd_req_get_hdr_value_len(req, name);
    return n > 0 && n < cap && httpd_req_get_hdr_value_str(req, name, out, cap) == ESP_OK;
}

// Waits, kSettleMs at most, until `done` holds of the service's state.
template <typename Done>
void Settle(Done done)
{
    for (uint32_t waited = 0; waited < kSettleMs && !done(wifi_service::GetUiState()); waited += kSettleStepMs) {
        vTaskDelay(pdMS_TO_TICKS(kSettleStepMs));
    }
}

// The route's outcome told: a refusal is a failure, a 202 a join started, else done.
void Tell(const Told &told, WriteOutcome outcome, const char *refusal, uint16_t status)
{
    const WriteHandler handler = g_write_handler.load();
    if (!told.tells || handler == nullptr) {
        return;
    }
    outcome.write = told.write;
    outcome.result = refusal != nullptr ? WriteResult::kFailed
                     : status == 202    ? WriteResult::kStarted
                                        : WriteResult::kDone;
    handler(outcome);
}

// A write: Host, limit, type — WriteRefusal's order; each refusal before the body is read closes the connection — a
// bounded read, a parse, then `apply`, its outcome told, then the new state. Only `apply`'s outcome is told: a refusal
// before it is no write the page made. A join started is told after its 202 has gone: the handler waits for the
// display's lock, which a refresh holds, and the radio moves 300 ms after the call (JoinStart::kAfterReply). Every
// other outcome is told before the answer, so the glass has it when the page reads the state. The body's text is wiped
// as soon as it is parsed, and the parse after `apply`, on every path (FreeBody).
esp_err_t Write(httpd_req_t *req, size_t max_body, Apply apply, Told told)
{
    char host[48], type[48];
    const bool is_delete = req->method == HTTP_DELETE;
    if (const char *refusal = WriteRefusal(Header(req, "Host", host, sizeof(host)) ? host : nullptr, ApIp(),
                                           req->content_len, max_body, is_delete,
                                           Header(req, "Content-Type", type, sizeof(type)) ? type : nullptr)) {
        return RefuseAndClose(req, refusal);
    }
    char text[kLargestBody + 1];
    size_t got = 0;
    while (got < req->content_len) {
        const int n = httpd_req_recv(req, text + got, req->content_len - got);
        if (n <= 0) {  // a timeout (HTTPD_SOCK_ERR_TIMEOUT) or a closed socket: no more is coming
            Wipe(text, sizeof(text));
            return RefuseAndClose(req, "timeout");
        }
        got += static_cast<size_t>(n);
    }
    // A body nested deeper than any the contract takes is not parsed: its tree's wipe is bounded by that depth.
    cJSON *body = nullptr;
    if (!is_delete) {
        body = got == 0                            ? cJSON_CreateObject()
               : Nesting(text, got) <= kMaxNesting ? cJSON_ParseWithLength(text, got)
                                                   : nullptr;
    }
    Wipe(text, sizeof(text));
    if (!is_delete && !cJSON_IsObject(body)) {
        FreeBody(body);
        return ReplyError(req, "bad_value");  // the body is read: the connection stays
    }
    uint16_t status = 200;
    WriteOutcome outcome;
    const char *refusal = apply(body, req, &status, &outcome);
    FreeBody(body);
    const bool started = refusal == nullptr && status == 202;
    if (!started) {
        Tell(told, outcome, refusal, status);
    }
    esp_err_t sent = ESP_OK;
    if (refusal != nullptr) {
        ESP_LOGI(kTag, "a write refused: %s", refusal);  // the code alone: never the body, never the query
        sent = ReplyError(req, refusal);
    } else {
        sent = ReplyState(req, status);
    }
    if (started) {
        Tell(told, outcome, refusal, status);  // an outcome that landed first is read at the note (NotePageJoin)
    }
    NoteServerStack();  // after the handler and the answer, its deepest
    return sent;
}

// ---- Wi-Fi ----------------------------------------------------------------------------------------------------------

// A scan: the page's own ask as it opens (?auto=1) and the person's are answered alike, save that the page's own is
// busy while the saved network is being rejoined (ScanRefusal). Nothing sounds either way.
const char *ApplyScan(cJSON *, httpd_req_t *req, uint16_t *status, WriteOutcome *)
{
    char query[32];
    const bool automatic = httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK &&
                           HasQueryKey(query, "auto");
    const wifi_service::UiState ui = wifi_service::GetUiState();
    if (const char *refusal = ScanRefusal(ui.wifi_enabled, ui.joining, automatic, ui.reconnecting && !ui.connected)) {
        return refusal;
    }
    if (!wifi_service::StartNetworkScan()) {
        return "unavailable";  // the worker's queue full, or the radio gone off since
    }
    *status = 202;  // the page polls the state until scanning is false
    return nullptr;
}

// What the service knows of `ssid` for DecideJoin.
JoinFacts FactsFor(const char *ssid, size_t password_len)
{
    const wifi_service::UiState ui = wifi_service::GetUiState();
    const wifi_service::ScanSnapshot scan = wifi_service::GetScanSnapshot();
    const wifi_service::ScannedNetwork *nearby = nullptr;
    for (const wifi_service::ScannedNetwork &network : scan.networks) {
        if (network.ssid == ssid) {
            nearby = &network;
            break;
        }
    }
    JoinFacts facts;
    facts.joining = ui.joining;
    facts.radio_on = ui.wifi_enabled;
    facts.saved = !ui.saved_ssid.empty() && ui.saved_ssid == ssid;
    facts.nearby = nearby != nullptr;
    facts.password_len = password_len;
    facts.open = nearby != nullptr && nearby->IsOpen();
    facts.floor = FloorOf(nearby != nullptr, nearby != nullptr && nearby->auth_mode == WIFI_AUTH_WEP);
    return facts;
}

// The step DecideJoin chose, taken: null once the service has queued the join, or the code it was refused with. The
// password's copy is wiped here; the service wipes its own (SECRETS §5). A join turns the radio on, as the glass's
// does: the page reads the radio off first and refuses, so only a switch off in the instant between the two is undone.
// Each starts after the reply (JoinStart::kAfterReply), so the 202 reaches the phone before the station takes the radio.
const char *TakeJoinStep(const JoinDecision &decision, const char *ssid, const char *password)
{
    using wifi_service::JoinStart;
    bool started = false;
    switch (decision.step) {
        case JoinStep::kConnect: {
            std::string secret(password);
            started = wifi_service::ConnectToNetwork(ssid, secret, true, JoinStart::kAfterReply);
            Wipe(secret.data(), secret.size());
            break;
        }
        case JoinStep::kJoinSaved:
            started = wifi_service::ConnectToSavedNetwork(ssid, JoinStart::kAfterReply);
            break;
        case JoinStep::kConnectOpen:
            started = wifi_service::ConnectToNetwork(ssid, std::string(), true, JoinStart::kAfterReply);
            break;
        case JoinStep::kRefuse:
            return decision.refusal;
    }
    return started ? nullptr : "unavailable";
}

// The join begun is told by the service's count for it, so the Sticky hears its own outcome and no other's.
const char *ApplyJoin(cJSON *body, httpd_req_t *, uint16_t *status, WriteOutcome *outcome)
{
    const cJSON *password_item = cJSON_GetObjectItemCaseSensitive(body, "password");
    const char *ssid = StringOf(body, "ssid");
    const char *password = cJSON_IsString(password_item) ? password_item->valuestring : "";
    const size_t password_len = std::strlen(password);
    if (!JoinFieldsValid(ssid, password_item != nullptr && !cJSON_IsString(password_item), password_len)) {
        return "bad_value";
    }
    const char *refusal = TakeJoinStep(DecideJoin(FactsFor(ssid, password_len)), ssid, password);
    if (refusal == nullptr) {
        *status = 202;  // joining: the state's wifi.state and failure say how it ended
        outcome->join_generation = wifi_service::GetUiState().join_generation;
    }
    return refusal;
}

bool Idle(const wifi_service::UiState &ui)
{
    return !ui.connected && !ui.joining && !ui.reconnecting;
}

// Leaves the network in use and keeps it saved, as the glass's Disconnect does: the next boot joins it again. Done
// only once the station has left: still joined, or joining, at the wait's end is busy, and the Sticky sounds an error.
const char *ApplyDisconnect(cJSON *, httpd_req_t *, uint16_t *, WriteOutcome *)
{
    const wifi_service::UiState ui = wifi_service::GetUiState();
    if (const char *refusal = DisconnectRefusal(ui.wifi_enabled, Idle(ui))) {
        return refusal;
    }
    if (!wifi_service::DisconnectFromNetwork(false)) {
        return "unavailable";
    }
    Settle(Idle);
    return Idle(wifi_service::GetUiState()) ? nullptr : "busy";
}

// Forgets the saved network named by ?ssid=, on the service's worker, and leaves it when it is the one in use. Still
// saved at the wait's end is save_failed: the service clears the name only once the erase took (ForgetNetwork).
const char *ApplyForgetSaved(cJSON *, httpd_req_t *req, uint16_t *, WriteOutcome *)
{
    char ssid[kSsidMax + 1];
    const bool named = Query(req, "ssid", ssid, sizeof(ssid));
    const std::string saved = wifi_service::GetUiState().saved_ssid;
    if (const char *refusal = ForgetRefusal(named ? ssid : nullptr, saved.c_str())) {
        return refusal;
    }
    if (!wifi_service::ForgetNetwork(ssid)) {
        return "busy";  // the worker's queue is full
    }
    Settle([&ssid](const wifi_service::UiState &ui) {
        return ui.saved_ssid != ssid && !((ui.connected || ui.joining || ui.reconnecting) && ui.ssid == ssid);
    });
    return wifi_service::GetUiState().saved_ssid == ssid ? "save_failed" : nullptr;
}

// ---- The Gemini key -------------------------------------------------------------------------------------------------

struct KeySave {
    const char *key;  // the parsed body's, wiped with it by Write
    gemini_service::KeyResult result;
};

// On the save's own task (RunOnInternalStack): the service trims the key onto this stack and writes it to NVS.
void SaveKey(void *arg)
{
    KeySave *save = static_cast<KeySave *>(arg);
    save->result = gemini_service::SetApiKey(save->key);
}

void ClearKey(void *arg)
{
    *static_cast<bool *>(arg) = gemini_service::ClearStoredApiKey();
}

// Stores the key, write-only: the state says only that one is saved. A wrong key is stored and refused by Google at
// its check, as the glass's star shows; only text no key could be is refused here (KeyRefusal).
const char *ApplyKey(cJSON *body, httpd_req_t *, uint16_t *, WriteOutcome *)
{
    const char *key = StringOf(body, "key");
    if (const char *refusal = KeyRefusal(StringOf(body, "agent"), key, gemini_service::kApiKeyMax,
                                         key != nullptr && gemini_service::IsApiKeyText(key))) {
        return refusal;
    }
    KeySave save = {.key = key, .result = gemini_service::KeyResult::kNotStored};
    if (!RunOnInternalStack(SaveKey, &save)) {
        return "save_failed";
    }
    switch (save.result) {
        case gemini_service::KeyResult::kStored:
            return nullptr;
        case gemini_service::KeyResult::kRefused:
            return "bad_shape";  // KeyRefusal passed it, so not reached: the service's own check, kept in step
        default:
            return "save_failed";  // NVS refused: the key saved before, if any, is kept
    }
}

// Erases the key named by ?agent=gemini. None saved is no refusal: the state shows none either way.
const char *ApplyKeyDelete(cJSON *, httpd_req_t *req, uint16_t *, WriteOutcome *)
{
    char agent[16];
    if (!Query(req, "agent", agent, sizeof(agent)) || !KeyAgent(agent)) {
        return "bad_value";
    }
    bool cleared = false;
    return RunOnInternalStack(ClearKey, &cleared) && cleared ? nullptr : "save_failed";
}

// ---- The time -------------------------------------------------------------------------------------------------------

struct TimeSave {
    int zone;         // the zone's index, -1 when none was sent
    bool set_local;   // `local` becomes the clock
    bool from_phone;  // and it is the phone's clock: network time stays on
    std::tm local;    // a wall time in the zone, the zone sent if any
    bool kept;        // all of it landed
    bool zone_moved;  // the zone applied is another than before, whether or not the rest landed
};

// On the save's own task (RunOnInternalStack), as Time's Save does on the glass (FOLLOUP_UI_PORT §17): the zone first,
// keeping the wall clock (SetZone, an NVS write), then the moment read in it: the phone's clock, which leaves network
// time on and ends an override (SetPhoneDateTime), or a time set by hand, which holds against it (SetManualDateTime).
// Either writes the RTC, then the override in NVS, then the system clock. A zone alone leaves a set clock running. A
// refused clock puts back the zone it moved, so a refusal leaves both as they were.
void SaveTime(void *arg)
{
    TimeSave *save = static_cast<TimeSave *>(arg);
    const int before = timezone_service::ZoneIndex();
    if (save->zone >= 0 && !timezone_service::SetZone(save->zone)) {
        return;  // NVS refused it: nothing changed
    }
    save->zone_moved = save->zone >= 0 && save->zone != before;
    const auto set = save->from_phone ? timezone_service::SetPhoneDateTime : timezone_service::SetManualDateTime;
    if (save->set_local && !set(save->local)) {
        if (save->zone_moved && timezone_service::SetZone(before)) {
            save->zone_moved = false;
        } else if (save->zone_moved) {
            ESP_LOGW(kTag, "the page's time refused, and its zone kept: NVS refused it back");
        }
        return;
    }
    save->kept = true;
}

// Sets the zone, the clock, or both, as Time's Save does, the clock from the phone or by hand as `source` says; the
// state answered shows them. The outcome tells the glass
// what moved (SetWriteHandler): its bars, Home's date line and an open Time follow it, with no toast, and the Sticky
// sounds it.
const char *ApplyTime(cJSON *body, httpd_req_t *, uint16_t *, WriteOutcome *outcome)
{
    const cJSON *zone = cJSON_GetObjectItemCaseSensitive(body, "zone");
    const cJSON *local = cJSON_GetObjectItemCaseSensitive(body, "local");
    const cJSON *source = cJSON_GetObjectItemCaseSensitive(body, "source");
    const char *zones[timezone_service::kZoneCount];
    for (int i = 0; i < timezone_service::kZoneCount; ++i) {
        zones[i] = timezone_service::ZoneName(i);
    }
    TimeFields fields;
    fields.zone_sent = zone != nullptr;
    fields.zone = cJSON_IsString(zone) ? zone->valuestring : nullptr;
    fields.local_sent = local != nullptr;
    fields.local = cJSON_IsString(local) ? local->valuestring : nullptr;
    fields.source_sent = source != nullptr;
    fields.source = cJSON_IsString(source) ? source->valuestring : nullptr;
    const TimeDecision decision =
        DecideTime(fields, zones, timezone_service::kZoneCount, kEarliestYear, kLatestYear);
    if (decision.refusal != nullptr) {
        return decision.refusal;
    }
    TimeSave save = {.zone = decision.zone, .set_local = decision.set_local, .from_phone = decision.from_phone,
                     .local = {}, .kept = false, .zone_moved = false};
    save.local.tm_year = decision.local.year - 1900;
    save.local.tm_mon = decision.local.month - 1;
    save.local.tm_mday = decision.local.day;
    save.local.tm_hour = decision.local.hour;
    save.local.tm_min = decision.local.minute;
    save.local.tm_sec = decision.local.second;
    const bool ran = RunOnInternalStack(SaveTime, &save);
    outcome->zone_moved = save.zone_moved;
    outcome->clock_set = save.kept && save.set_local;
    return ran && save.kept ? nullptr : "save_failed";  // NVS or the RTC refused, or no task for the save
}

// ---- The language ---------------------------------------------------------------------------------------------------

struct LanguageSave {
    language::Language language;
    bool kept;
};

// On the save's own task (RunOnInternalStack): Choose writes NVS.
void SaveLanguage(void *arg)
{
    LanguageSave *save = static_cast<LanguageSave *>(arg);
    save->kept = language::Choose(save->language);
}

// Keeps the language the page chose, "en" or "zh_CN" (APP_ARCHITECTURE §13). The feature hears of it as
// PageWrite::kLanguage and draws the glass in it when no recording, sheet, dialog or wait is up.
const char *ApplyLanguage(cJSON *body, httpd_req_t *, uint16_t *, WriteOutcome *)
{
    LanguageSave save = {.language = language::Language::kEnglish, .kept = false};
    if (!language::FromCode(StringOf(body, "language"), &save.language)) {
        return "bad_value";
    }
    return RunOnInternalStack(SaveLanguage, &save) && save.kept ? nullptr : "save_failed";
}

// ---- the routes -----------------------------------------------------------------------------------------------------

esp_err_t GetState(httpd_req_t *req)
{
    if (!HostIsPortal(req)) {
        return RefuseAndClose(req, "not_found");
    }
    const esp_err_t sent = ReplyState(req, 200);
    NoteServerStack();
    return sent;
}

esp_err_t PostScan(httpd_req_t *req) { return Write(req, kMaxEmpty, ApplyScan, kUntold); }
esp_err_t PostJoin(httpd_req_t *req) { return Write(req, kMaxJoin, ApplyJoin, Tells(PageWrite::kJoin)); }
esp_err_t PostDisconnect(httpd_req_t *req)
{
    return Write(req, kMaxEmpty, ApplyDisconnect, Tells(PageWrite::kDisconnect));
}
esp_err_t DeleteSaved(httpd_req_t *req) { return Write(req, kMaxEmpty, ApplyForgetSaved, Tells(PageWrite::kForget)); }
esp_err_t PutKey(httpd_req_t *req) { return Write(req, kMaxKey, ApplyKey, Tells(PageWrite::kKeySave)); }
esp_err_t DeleteKey(httpd_req_t *req) { return Write(req, kMaxEmpty, ApplyKeyDelete, Tells(PageWrite::kKeyDelete)); }
esp_err_t PutTime(httpd_req_t *req) { return Write(req, kMaxTime, ApplyTime, Tells(PageWrite::kTime)); }
esp_err_t PutLanguage(httpd_req_t *req)
{
    return Write(req, kMaxLanguage, ApplyLanguage, Tells(PageWrite::kLanguage));
}

}  // namespace

void SetWriteHandler(WriteHandler handler)
{
    g_write_handler.store(handler);
}

#ifdef CONFIG_WEB_PORTAL_BENCH_WRITE
// PUT /api/time's work after the HTTP hop, as Write does it for the route (FOLLOUP_UI_PORT §19, The setup page's
// writes on the bench): the route's limit, the nesting check, the parse, the text wiped, ApplyTime, the parse freed,
// then the outcome told. A refusal before ApplyTime is no write the page made, and is not told, as the route's is not.
// There is no Host, type or socket to check: the body comes from the bench, not a phone. Host-tested beside the route
// (portal_api_bench_test): every body answered, saved and told as the route answers, saves and tells it.
BenchAnswer BenchTimeWrite(const char *body)
{
    const size_t got = body != nullptr ? std::strlen(body) : 0;
    if (got > kMaxTime) {
        return {StatusOf("too_large"), "too_large"};
    }
    char text[kMaxTime + 1];
    std::memcpy(text, body != nullptr ? body : "", got);
    cJSON *parsed = got == 0                            ? cJSON_CreateObject()
                    : Nesting(text, got) <= kMaxNesting ? cJSON_ParseWithLength(text, got)
                                                        : nullptr;
    Wipe(text, sizeof(text));
    if (!cJSON_IsObject(parsed)) {
        FreeBody(parsed);
        return {StatusOf("bad_value"), "bad_value"};
    }
    uint16_t status = 200;
    WriteOutcome outcome;
    const char *refusal = ApplyTime(parsed, nullptr, &status, &outcome);
    FreeBody(parsed);
    Tell(Tells(PageWrite::kTime), outcome, refusal, status);
    if (refusal != nullptr) {
        ESP_LOGI(kTag, "a bench write refused: %s", refusal);  // the code alone, as the route's
        return {StatusOf(refusal), refusal};
    }
    return {status, nullptr};
}
#endif

esp_err_t RegisterApi(httpd_handle_t server)
{
    // One route per contract endpoint, literal, so the table reads against the contract.
    static const httpd_uri_t kRoutes[] = {
        {.uri = "/api/state", .method = HTTP_GET, .handler = GetState, .user_ctx = nullptr},
        {.uri = "/api/wifi/scan", .method = HTTP_POST, .handler = PostScan, .user_ctx = nullptr},
        {.uri = "/api/wifi/join", .method = HTTP_POST, .handler = PostJoin, .user_ctx = nullptr},
        {.uri = "/api/wifi/disconnect", .method = HTTP_POST, .handler = PostDisconnect, .user_ctx = nullptr},
        {.uri = "/api/wifi/saved", .method = HTTP_DELETE, .handler = DeleteSaved, .user_ctx = nullptr},
        {.uri = "/api/key", .method = HTTP_PUT, .handler = PutKey, .user_ctx = nullptr},
        {.uri = "/api/key", .method = HTTP_DELETE, .handler = DeleteKey, .user_ctx = nullptr},
        {.uri = "/api/time", .method = HTTP_PUT, .handler = PutTime, .user_ctx = nullptr},
        {.uri = "/api/language", .method = HTTP_PUT, .handler = PutLanguage, .user_ctx = nullptr},
    };
    static_assert(sizeof(kRoutes) / sizeof(kRoutes[0]) == kApiRoutes, "kApiRoutes counts the routes");
    for (size_t i = 0; i < sizeof(kRoutes) / sizeof(kRoutes[0]); ++i) {
        const esp_err_t err = httpd_register_uri_handler(server, &kRoutes[i]);
        if (err != ESP_OK) {
            ESP_LOGE(kTag, "route %s not registered: %s", kRoutes[i].uri, esp_err_to_name(err));
            return err;
        }
    }
    return ESP_OK;
}

}  // namespace web_portal
