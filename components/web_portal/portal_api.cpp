// The API's routes (web/portal/contract.json, endpoint by endpoint; APP_ARCHITECTURE §10): the read, GET /api/state,
// Wi-Fi's four writes — scan, join, disconnect and forget — and the Gemini key's two, save and delete. Each write
// checks the Host, the body's size and type (portal_logic.h's WriteRefusal), reads its bounded body, checks its
// nesting, parses it, wipes the text (portal_wipe.h), calls the service's own function, and answers the whole new
// state, or {"error": code} at the contract's status. The time's write comes with the next slice, through the same
// Write.
//
// They run on the server's one task, whose stack is in PSRAM (portal_server.cpp), which must not write flash. A scan
// and a join answer 202 at once and the page polls the state, the join's radio work starting after the answer; a
// disconnect and a forget are queued to the service's worker, whose stack is internal (SECRETS §6), and waited for at
// most kSettleMs so the answer shows them done. The key's save and delete run on a task of their own with an internal
// stack (portal_flash.cpp), waited for, so the answer says whether NVS took them. Nothing sounds on the glass for Wi-Fi's
// writes (the person's decision, FOLLOUP_UI_PORT §19); the glass follows the services' events, and tells the key's
// save, delete and refusal from gemini_service's. A password or a
// key is read from the body, handed to its service and wiped; it is never logged, never part of an answer, and never
// in a query. The log lines here name a code only.

#include <cstring>
#include <string>

#include "cJSON.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gemini_service.h"
#include "portal_internal.h"
#include "portal_logic.h"
#include "portal_wipe.h"
#include "wifi_service.h"

namespace web_portal {
namespace {

constexpr const char *kTag = "web_portal";

// Each write's largest body, contract.json's "max_body": twice the largest valid join, so JSON's escapes fit. A write
// with none in the contract carries only "{}", and a DELETE carries nothing.
constexpr size_t kMaxJoin = 1024;
constexpr size_t kMaxKey = 1024;
constexpr size_t kMaxEmpty = 16;
constexpr size_t kLargestBody = 1024;

// The most a disconnect or a forget is waited for: the worker takes either in a few milliseconds, unless a scan's or
// a join's radio work is ahead of it in the queue. The page's next poll shows it either way.
constexpr uint32_t kSettleMs = 500;
constexpr uint32_t kSettleStepMs = 10;

using Apply = const char *(*)(cJSON *body, httpd_req_t *req, uint16_t *status);  // the refusal's code, null for done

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

// A write: Host, limit, type — WriteRefusal's order; each refusal before the body is read closes the connection — a
// bounded read, a parse, then `apply`, then the new state. The body's text is wiped as soon as it is parsed, and the
// parse after `apply`, on every path (FreeBody).
esp_err_t Write(httpd_req_t *req, size_t max_body, Apply apply)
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
    const char *refusal = apply(body, req, &status);
    FreeBody(body);
    NoteServerStack();
    if (refusal != nullptr) {
        ESP_LOGI(kTag, "a write refused: %s", refusal);  // the code alone: never the body, never the query
        return ReplyError(req, refusal);
    }
    return ReplyState(req, status);
}

// ---- Wi-Fi ----------------------------------------------------------------------------------------------------------

// A scan: the page's own ask as it opens (?auto=1) and the person's are answered alike, save that the page's own is
// busy while the saved network is being rejoined (ScanRefusal). Nothing sounds either way.
const char *ApplyScan(cJSON *, httpd_req_t *req, uint16_t *status)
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

const char *ApplyJoin(cJSON *body, httpd_req_t *, uint16_t *status)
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
    }
    return refusal;
}

bool Idle(const wifi_service::UiState &ui)
{
    return !ui.connected && !ui.joining && !ui.reconnecting;
}

// Leaves the network in use and keeps it saved, as the glass's Disconnect does: the next boot joins it again.
const char *ApplyDisconnect(cJSON *, httpd_req_t *, uint16_t *)
{
    const wifi_service::UiState ui = wifi_service::GetUiState();
    if (const char *refusal = DisconnectRefusal(ui.wifi_enabled, Idle(ui))) {
        return refusal;
    }
    if (!wifi_service::DisconnectFromNetwork(false)) {
        return "unavailable";
    }
    Settle(Idle);
    return nullptr;
}

// Forgets the saved network named by ?ssid=, on the service's worker, and leaves it when it is the one in use.
const char *ApplyForgetSaved(cJSON *, httpd_req_t *req, uint16_t *)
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
    return nullptr;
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
const char *ApplyKey(cJSON *body, httpd_req_t *, uint16_t *)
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
const char *ApplyKeyDelete(cJSON *, httpd_req_t *req, uint16_t *)
{
    char agent[16];
    if (!Query(req, "agent", agent, sizeof(agent)) || !KeyAgent(agent)) {
        return "bad_value";
    }
    bool cleared = false;
    return RunOnInternalStack(ClearKey, &cleared) && cleared ? nullptr : "save_failed";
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

esp_err_t PostScan(httpd_req_t *req) { return Write(req, kMaxEmpty, ApplyScan); }
esp_err_t PostJoin(httpd_req_t *req) { return Write(req, kMaxJoin, ApplyJoin); }
esp_err_t PostDisconnect(httpd_req_t *req) { return Write(req, kMaxEmpty, ApplyDisconnect); }
esp_err_t DeleteSaved(httpd_req_t *req) { return Write(req, kMaxEmpty, ApplyForgetSaved); }
esp_err_t PutKey(httpd_req_t *req) { return Write(req, kMaxKey, ApplyKey); }
esp_err_t DeleteKey(httpd_req_t *req) { return Write(req, kMaxEmpty, ApplyKeyDelete); }

}  // namespace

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
