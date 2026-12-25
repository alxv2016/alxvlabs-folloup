// The setup page's server (APP_ARCHITECTURE §10; FOLLOUP_UI_PORT §19, The setup page's server): while the Sticky's
// access point is up, an HTTP server on port 80 bound to the access point's interface alone, serving the page embedded
// from web/portal and GET /api/state, and a captive DNS on the access point's address that answers every name with it.
// Nothing listens while the access point is down.
//
// No task of its own watches the access point: the folloup feature calls Start and Stop from the Wi-Fi service's
// handler task, never LVGL's, as its events tell it the access point is up or down. A half that failed is retried by
// a periodic esp_timer while the page is wanted, since an idle access point tells no event; one mutex holds Start, Stop
// and the retry apart.

#pragma once

#include "esp_err.h"

namespace web_portal {

// Starts the captive DNS and the server on the access point's address, each half that is not yet up; ESP_OK when both
// run. Called again while both run, it does nothing. A half that failed — the access point's interface not made yet,
// internal RAM short — is tried again by the retry timer until both run or Stop, and the log tells a failure once until
// it changes. Call it once the access point is up (wifi_service::UiState::access_point_up).
esp_err_t Start();
// Stops the retry and both halves, if up: the server first, then the DNS. Nothing when neither runs.
void Stop();
// Whether the server runs.
bool Running();

}  // namespace web_portal
