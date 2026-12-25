// The API's routes (web/portal/contract.json; APP_ARCHITECTURE §10): for now the one read, GET /api/state. The write
// routes come with the later slices — Wi-Fi's scan, join, disconnect and forget, the Gemini key, the time — each
// through the same checks: the Host, the body's size and type (portal_logic.h's WriteRefusal), a bounded read, the
// nesting, the parse, the service's call, and the body wiped (portal_wipe.h) before the whole state is answered.

#include "esp_log.h"
#include "portal_internal.h"

namespace web_portal {
namespace {

constexpr const char *kTag = "web_portal";

esp_err_t GetState(httpd_req_t *req)
{
    if (!HostIsPortal(req)) {
        return RefuseAndClose(req, "not_found");
    }
    const esp_err_t sent = ReplyState(req, 200);
    NoteServerStack();
    return sent;
}

}  // namespace

esp_err_t RegisterApi(httpd_handle_t server)
{
    // One route per contract endpoint, literal, so the table reads against the contract.
    static const httpd_uri_t kRoutes[] = {
        {.uri = "/api/state", .method = HTTP_GET, .handler = GetState, .user_ctx = nullptr},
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
