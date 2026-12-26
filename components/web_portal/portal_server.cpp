// The HTTP server (APP_ARCHITECTURE §10): Byte 90's, one esp_http_server on port 80 while the access point is up,
// bound to its interface alone, matching by wildcard, with the API's routes first (portal_api.cpp) and the catch-all
// last. The catch-all serves the page's embedded files, answers an unknown path under /api/ with a JSON 404, and sends
// every other path — the phones' connectivity probes among them — a redirect to the page with a short body, so the
// phone's sheet opens on it.

#include <atomic>
#include <cstdio>
#include <cstring>

#include "cJSON.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "net/if.h"
#include "portal_internal.h"
#include "portal_logic.h"
#include "portal_state.h"
#include "www_files.h"

namespace web_portal {
namespace {

constexpr const char *kTag = "web_portal";

// The server's own task: its stack is PSRAM while it runs and freed when it stops. Byte 90's 8,192 B, which
// read 1,140 B free at 6,144 B under a heavier handler than any here ([MEAS] in Byte 90's repo); this one holds a
// request's headers and builds the state on the heap. NoteServerStack logs what the walk measures.
constexpr size_t kServerStack = 8192;
// Under LVGL's task (4) and the keys' (5), as the Wi-Fi service's worker (FOLLOUP_UI_PORT §19, The setup page's server).
constexpr unsigned kServerPriority = 3;
// The API's routes and the catch-all, with room for the later slices' three writes: the key's two and the time's.
constexpr size_t kMaxUriHandlers = kApiRoutes + 1 + 3;
// A phone opens two or three sockets at once, and the keep-alives of a closed page go stale: four, and the oldest is
// purged for a fifth (lru_purge_enable), as Byte 90's. lwIP's sockets are sdkconfig.defaults' LWIP_MAX_SOCKETS.
constexpr size_t kMaxOpenSockets = 4;
constexpr int kTimeoutSeconds = 5;

// Set and cleared under web_portal.cpp's mutex, by whichever task starts or stops the server; read by its handlers.
std::atomic<httpd_handle_t> g_server{nullptr};
char g_ap_ip[16] = "";
// The least stack the server's task has had free, as last logged; reset at each start.
std::atomic<unsigned> g_stack_least{~0u};

bool StartsWith(const char *s, const char *prefix)
{
    return std::strncmp(s, prefix, std::strlen(prefix)) == 0;
}

// The page's files by path; "/" is the index.
const WwwFile *FindFile(const char *path)
{
    if (std::strcmp(path, "/") == 0) {
        path = "/index.html";
    }
    for (size_t i = 0; i < kWwwCount; ++i) {
        if (std::strcmp(kWww[i].path, path) == 0) {
            return &kWww[i];
        }
    }
    return nullptr;
}

esp_err_t SendFile(httpd_req_t *req, const WwwFile &file)
{
    httpd_resp_set_type(req, file.type);
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    // A name with a content hash never changes; the index and any fixed name is fetched again, so a firmware update
    // brings its page at the next load.
    httpd_resp_set_hdr(req, "Cache-Control", file.immutable ? "public, max-age=31536000, immutable" : "no-store");
    return httpd_resp_send(req, reinterpret_cast<const char *>(file.start),
                           static_cast<ssize_t>(file.end - file.start));
}

// 302 to the page, with a short body: iOS's and Android's sheets and Windows' check read a probe that is not their
// expected answer as a captive portal.
esp_err_t Redirect(httpd_req_t *req)
{
    char location[40];
    // The page is plain HTTP on the Sticky's own WPA2 access point (FOLLOUP_UI_PORT §19, The access point).
    std::snprintf(location, sizeof(location), "http://%s/", g_ap_ip);
    httpd_resp_set_status(req, StatusLine(302));
    httpd_resp_set_hdr(req, "Location", location);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_type(req, "text/html");
    char body[160];
    std::snprintf(body, sizeof(body), "<!doctype html><title>FolloUp</title><a href=\"%s\">FolloUp setup</a>",
                  location);
    return httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

// Every GET no route took. Last in the table (the server takes the first route that matches).
esp_err_t HandleAny(httpd_req_t *req)
{
    char path[64];
    if (!PathOf(req->uri, path, sizeof(path))) {
        return Redirect(req);
    }
    // An unknown API path is JSON, so the page never parses HTML as JSON.
    if (StartsWith(path, "/api/") || std::strcmp(path, "/api") == 0) {
        return ReplyError(req, "not_found");
    }
    if (IsProbe(path)) {
        return Redirect(req);
    }
    const WwwFile *file = FindFile(path);
    return file != nullptr ? SendFile(req, *file) : Redirect(req);
}

// A request no route matched, or one whose method no route of its path has: JSON under /api/, else the server's own
// page, and the connection closed either way.
esp_err_t HandleNoRoute(httpd_req_t *req, httpd_err_code_t error)
{
    char path[64];
    if (PathOf(req->uri, path, sizeof(path)) && StartsWith(path, "/api/")) {
        ReplyError(req, "not_found");
    } else {
        httpd_resp_send_err(req, error, nullptr);
    }
    return ESP_FAIL;
}

}  // namespace

const char *ApIp()
{
    return g_ap_ip;
}

bool ServerRunning()
{
    return g_server.load() != nullptr;
}

bool HostIsPortal(httpd_req_t *req)
{
    char host[48];
    const size_t n = httpd_req_get_hdr_value_len(req, "Host");
    if (n == 0 || n >= sizeof(host) || httpd_req_get_hdr_value_str(req, "Host", host, sizeof(host)) != ESP_OK) {
        return false;
    }
    return HostAllowed(host, g_ap_ip);
}

esp_err_t ReplyError(httpd_req_t *req, const char *code)
{
    const uint16_t status = StatusOf(code);
    char body[48];
    std::snprintf(body, sizeof(body), "{\"error\":\"%s\"}", code);
    httpd_resp_set_status(req, StatusLine(status));
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, body, HTTPD_RESP_USE_STRLEN);
}

esp_err_t RefuseAndClose(httpd_req_t *req, const char *code)
{
    ReplyError(req, code);
    return ESP_FAIL;
}

esp_err_t ReplyState(httpd_req_t *req, uint16_t status)
{
    cJSON *state = BuildState();
    char *text = state != nullptr ? cJSON_PrintUnformatted(state) : nullptr;
    cJSON_Delete(state);
    if (text == nullptr) {
        return ReplyError(req, "save_failed");
    }
    httpd_resp_set_status(req, StatusLine(status));
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    const esp_err_t sent = httpd_resp_send(req, text, HTTPD_RESP_USE_STRLEN);
    cJSON_free(text);
    return sent;
}

void NoteServerStack()
{
    const unsigned left = static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr));
    if (left < g_stack_least.load()) {
        g_stack_least.store(left);
        ESP_LOGI(kTag, "httpd: %u bytes of its stack never used", left);
    }
}

esp_err_t ServerStart(const char *ap_ip, const char *if_name)
{
    if (g_server.load() != nullptr) {
        return ESP_OK;
    }
    std::snprintf(g_ap_ip, sizeof(g_ap_ip), "%s", ap_ip);
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = kServerStack;
    config.task_priority = kServerPriority;
    // Its stack in PSRAM: the routes serve the page from flash-mapped rodata and read state from RAM, and none writes
    // NVS. A route that saves must hand the write to a task with an internal stack (APP_ARCHITECTURE §11).
    config.task_caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
    config.max_uri_handlers = kMaxUriHandlers;
    config.max_open_sockets = kMaxOpenSockets;
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.lru_purge_enable = true;
    config.recv_wait_timeout = kTimeoutSeconds;
    config.send_wait_timeout = kTimeoutSeconds;
    // Only the access point's own interface: never the station's, where the home network could reach the page and its
    // Host header would be one a client writes. No interface to bind to is no server.
    ifreq interface = {};
    std::snprintf(interface.ifr_name, sizeof(interface.ifr_name), "%s", if_name);
    config.if_name = &interface;
    httpd_handle_t server = nullptr;
    esp_err_t err = httpd_start(&server, &config);
    if (err != ESP_OK) {
        return err;
    }
    err = RegisterApi(server);
    if (err == ESP_OK) {
        static const httpd_uri_t kCatchAll = {
            .uri = "/*", .method = HTTP_GET, .handler = HandleAny, .user_ctx = nullptr};
        err = httpd_register_uri_handler(server, &kCatchAll);  // last: the first route that matches wins
    }
    if (err == ESP_OK) {
        err = httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, HandleNoRoute);
    }
    if (err == ESP_OK) {
        err = httpd_register_err_handler(server, HTTPD_405_METHOD_NOT_ALLOWED, HandleNoRoute);
    }
    if (err != ESP_OK) {
        httpd_stop(server);
        return err;
    }
    g_stack_least.store(~0u);
    g_server.store(server);
    // The address is the access point's own, the driver's default every board shares, and the internal RAM left once
    // the server's task and sockets hold theirs: the measure the walk reads (APP_ARCHITECTURE §10).
    ESP_LOGI(kTag, "setup page served on the access point, port 80 (internal RAM %u B free, %u B the largest block)",
             static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
             static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
    return ESP_OK;
}

void ServerStop()
{
    const httpd_handle_t server = g_server.load();
    if (server == nullptr) {
        return;
    }
    g_server.store(nullptr);
    httpd_stop(server);
    ESP_LOGI(kTag, "setup page stopped");
}

}  // namespace web_portal
