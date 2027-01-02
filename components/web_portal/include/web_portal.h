// The setup page's server (APP_ARCHITECTURE §10; FOLLOUP_UI_PORT §19, The setup page's server): while the Sticky's
// access point is up, an HTTP server on port 80 bound to the access point's interface alone, serving the page embedded
// from web/portal, GET /api/state and the page's writes, and a captive DNS on the access point's address that answers
// every name with it. Nothing listens while the access point is down.
//
// No task of its own watches the access point: the folloup feature calls Start and Stop from the Wi-Fi service's
// handler task, never LVGL's, as its events tell it the access point is up or down. A half that failed is retried by
// a periodic esp_timer while the page is wanted, since an idle access point tells no event; one mutex holds Start, Stop
// and the retry apart.

#pragma once

#include <cstdint>

#include "esp_err.h"
#include "sdkconfig.h"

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

// The page's writes the Sticky answers (FOLLOUP_UI_PORT §19, The setup page's cue). A scan is never one.
enum class PageWrite : uint8_t { kJoin, kDisconnect, kForget, kKeySave, kKeyDelete, kTime, kLanguage };
enum class WriteResult : uint8_t {
    kDone,     // its outcome has happened: a network left or forgotten, a key stored or erased, a zone, clock or
               // language kept (language::Chosen, which the glass does not show yet)
    kStarted,  // a join answered 202: its outcome comes later, on the Wi-Fi service's events
    kFailed,   // the route refused it (busy, unavailable, bad_value, not_found), or the service did not take it: a
               // forget still saved, or a disconnect still joined, at the half second's end
};
struct WriteOutcome {
    PageWrite write = PageWrite::kJoin;
    WriteResult result = WriteResult::kFailed;
    uint32_t join_generation = 0;  // kJoin, kStarted: wifi_service::UiState::join_generation of the join it began
    bool zone_moved = false;       // kTime: the zone applied is another than before, even when the clock then failed
    bool clock_set = false;        // kTime: the clock took the moment sent, by hand or the phone's
};
// One write's outcome, once it is decided: on the server's task, whose stack is in PSRAM, after the write and before
// the answer, but a join started (kStarted) after its 202 has gone, so a handler waiting on the display's lock never
// holds the reply while the radio moves; hand any drawing or sound to LVGL's task. A request the route never decided is
// not told: a Host that is not the access point's, a body over its limit, not JSON, not read in time or not an object.
// The feature that answers on the glass sets it once at boot, before the access point can come up; null, the default,
// tells nothing. timezone_service tells no change of its own, so this is also how the glass hears of the page's zone
// and clock. A bench build's BenchTimeWrite tells it on its own caller's task instead.
using WriteHandler = void (*)(const WriteOutcome &outcome);
void SetWriteHandler(WriteHandler handler);

#ifdef CONFIG_WEB_PORTAL_BENCH_WRITE
// The bench build's way in to the time's write (FOLLOUP_UI_PORT §19, The setup page's writes on the bench): `body`,
// PUT /api/time's JSON, through the route's own work — its limit, its parse, DecideTime, the save on portal_save, and
// the outcome told to the handler — with only the HTTP hop skipped, so a bench word walks the page's time writes and
// their cue with no phone. It needs no access point: the route's work reads none. Told on the caller's task. Compiled
// only under CONFIG_WEB_PORTAL_BENCH_WRITE, which a feature's bench switch selects; never in a shipped image.
struct BenchAnswer {
    uint16_t status = 0;            // the answer's: 200, or the refusal's (StatusOf)
    const char *refusal = nullptr;  // the contract's code, null for 200
};
BenchAnswer BenchTimeWrite(const char *body);
#endif

}  // namespace web_portal
