// What the setup page server's files share (APP_ARCHITECTURE §10): the server's and the DNS's start and stop, and the
// helpers every handler answers through. Inside the component; nothing outside includes it.

#pragma once

#include <cstdint>

#include "esp_err.h"
#include "esp_http_server.h"

namespace web_portal {

// The access point's address as text, set before the server starts and read by its handlers: the page's address in a
// redirect, and the only Host the API answers to.
const char *ApIp();

// The captive DNS on the access point's address (portal_dns.cpp): UDP 53 bound to the access point's interface
// `if_name`, one task, answering every A query with it.
esp_err_t DnsStart(const char *ap_ip, const char *if_name);
void DnsStop();
bool DnsRunning();

// The HTTP server on port 80, bound to the access point's interface `if_name` (portal_server.cpp): the routes, the
// page's files, the probes' redirect, the catch-all.
esp_err_t ServerStart(const char *ap_ip, const char *if_name);
void ServerStop();
bool ServerRunning();

// ---- answers, portal_server.cpp --------------------------------------------------------------------------------

// A JSON answer: the contract's error as {"error":"<code>"} at its status; the state at `status` (200, or 202 for long
// work: a scan, a join). Both are no-store, and send once. Return what the handler should: ESP_OK
// keeps the connection, ESP_FAIL closes it — used after a refusal with a body left unread, which the server would
// otherwise drain.
esp_err_t ReplyError(httpd_req_t *req, const char *code);
esp_err_t ReplyState(httpd_req_t *req, uint16_t status);
// An error sent, then the connection closed: for a refusal before the body is read.
esp_err_t RefuseAndClose(httpd_req_t *req, const char *code);

// Whether the request's Host names the access point.
bool HostIsPortal(httpd_req_t *req);

// Logs the server task's stack left at its lowest, from a handler on that task, when it is lower than any logged
// before: the measure kServerStack is held to (portal_server.cpp).
void NoteServerStack();

// ---- saves, portal_flash.cpp ----------------------------------------------------------------------------------

// Runs `run(arg)` on a task of its own with an internal-RAM stack, and returns once it has: a route's flash write,
// which the server's PSRAM stack must not make (SECRETS §6). False, and nothing run, when no task could be made.
bool RunOnInternalStack(void (*run)(void *arg), void *arg);

// ---- the handlers, portal_api.cpp -----------------------------------------------------------------------------

// Registers every API route of web/portal/contract.json the firmware has so far on `server`.
esp_err_t RegisterApi(httpd_handle_t server);
// The routes RegisterApi registers: the server's table has room for them, the catch-all and the later slice's.
inline constexpr size_t kApiRoutes = 7;

}  // namespace web_portal
