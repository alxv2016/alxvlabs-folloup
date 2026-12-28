// What the setup page's server decides, with no ESP-IDF, so the host compiles it as it is (tests/host/portal_logic_test):
// a refusal's HTTP status, which Host may reach the API, a write's refusals before its body is read and its nesting, a
// query's percent-decoding, a moment in the page's form, the signal's bars, the Wi-Fi routes' refusals and a join's
// step, the key's refusal, the time's decision, a failure's name, the captive DNS's answer, the phones' probes, and
// which half Start tries and whether its retry stays armed. Ported from Byte 90's portal_logic.h with what FolloUp's
// page has no use for left out (APP_ARCHITECTURE §10).
//
// Each value here is web/portal/contract.json's: the errors' statuses are its "errors" table. A change to one starts in
// the contract.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace web_portal {

// ---- The contract's errors and their statuses ----------------------------------------------------------------------

struct ErrorStatus {
    const char *code;
    uint16_t status;
};
inline constexpr ErrorStatus kErrors[] = {
    {"bad_value", 400}, {"bad_shape", 400}, {"not_found", 404},   {"unavailable", 409}, {"too_long", 413},
    {"too_large", 413}, {"save_failed", 500}, {"busy", 503},      {"not_json", 415},    {"timeout", 408},
};

// The HTTP status of an error's code; 500 for a code the contract does not list.
inline uint16_t StatusOf(const char *code)
{
    for (const ErrorStatus &e : kErrors) {
        if (std::strcmp(e.code, code) == 0) {
            return e.status;
        }
    }
    return 500;
}

// httpd_resp_set_status() takes the whole status line.
inline const char *StatusLine(uint16_t status)
{
    switch (status) {
        case 200: return "200 OK";
        case 202: return "202 Accepted";
        case 302: return "302 Found";
        case 400: return "400 Bad Request";
        case 404: return "404 Not Found";
        case 408: return "408 Request Timeout";
        case 409: return "409 Conflict";
        case 413: return "413 Content Too Large";
        case 415: return "415 Unsupported Media Type";
        case 503: return "503 Service Unavailable";
        default: return "500 Internal Server Error";
    }
}

// ---- The Host that may reach the API -------------------------------------------------------------------------------

// The access point's own address, with or without port 80. The captive DNS answers every name with the Sticky, so a
// page from another site still open in a tab would reach the API under its own name; this refuses that name.
inline bool HostAllowed(const char *host, const char *ap_ip)
{
    if (host == nullptr || ap_ip == nullptr || ap_ip[0] == '\0') {
        return false;
    }
    const size_t n = std::strlen(ap_ip);
    if (std::strncmp(host, ap_ip, n) != 0) {
        return false;
    }
    return host[n] == '\0' || std::strcmp(host + n, ":80") == 0;
}

// ---- A write's refusals, in order ----------------------------------------------------------------------------------
// The checks every write route makes first (portal_api.cpp's Write).

// `content_type` is a JSON body's: "application/json", alone or followed by `;` and its parameters. A longer word that
// only begins so — "application/jsonX" — is another type. Null, no header, is not JSON.
inline bool IsJson(const char *content_type)
{
    static const char kJson[] = "application/json";
    constexpr size_t kLen = sizeof(kJson) - 1;
    if (content_type == nullptr || std::strncmp(content_type, kJson, kLen) != 0) {
        return false;
    }
    return content_type[kLen] == '\0' || content_type[kLen] == ';';
}

// The first refusal of a write before its body is read, null for none: a Host that is not the access point's
// (`not_found`, as if the route were not there), a body over the write's limit (`too_large`; a DELETE carries none, so
// its limit is nothing), then a type that is not JSON (`not_json`; a DELETE has no type to check).
inline const char *WriteRefusal(const char *host, const char *ap_ip, size_t content_len, size_t max_body,
                                bool is_delete, const char *content_type)
{
    if (!HostAllowed(host, ap_ip)) {
        return "not_found";
    }
    if (content_len > (is_delete ? 0 : max_body)) {
        return "too_large";
    }
    if (!is_delete && !IsJson(content_type)) {
        return "not_json";
    }
    return nullptr;
}

// How deeply a body nests its objects and arrays, read from the text, brackets inside a string not counted. A bound
// on it bounds the walk that wipes the parsed tree (a secret's text must not outlive its write), and every body the
// contract takes is one flat object.
inline constexpr int kMaxNesting = 4;
inline int Nesting(const char *text, size_t n)
{
    int depth = 0, deepest = 0;
    bool in_string = false;
    for (size_t i = 0; i < n; ++i) {
        const char c = text[i];
        if (in_string) {
            if (c == '\\' && i + 1 < n) {
                ++i;
            } else if (c == '"') {
                in_string = false;
            }
        } else if (c == '"') {
            in_string = true;
        } else if (c == '{' || c == '[') {
            deepest = ++depth > deepest ? depth : deepest;
        } else if ((c == '}' || c == ']') && depth > 0) {
            --depth;
        }
    }
    return deepest;
}

// ---- The query ---------------------------------------------------------------------------------------------------

inline int HexValue(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

// A query value's %XX escapes decoded into `out` (`cap` includes the NUL); false for a bad escape or for no room. `+`
// is left as it is: the page encodes with encodeURIComponent, which writes %20.
inline bool UrlDecode(const char *in, char *out, size_t cap)
{
    if (cap == 0) {
        return false;  // no room even for the NUL
    }
    size_t n = 0;
    for (; *in != '\0'; ++in) {
        char c = *in;
        if (c == '%') {
            const int hi = in[1] != '\0' ? HexValue(in[1]) : -1;
            const int lo = hi >= 0 ? HexValue(in[2]) : -1;
            if (hi < 0 || lo < 0) {
                return false;
            }
            c = static_cast<char>(hi * 16 + lo);
            in += 2;
        }
        if (n + 1 >= cap) {
            return false;
        }
        out[n++] = c;
    }
    out[n] = '\0';
    return true;
}

// ---- Wi-Fi -------------------------------------------------------------------------------------------------------

// The page's signal for a reading, 0 none to 3 strong: the glass's own thresholds, -50, -60 and -70 dBm
// (live_rules::SignalBars, which a feature owns and this restates; tests/host/portal_logic_test holds the two together).
constexpr int Bars(int rssi_dbm)
{
    return rssi_dbm >= -50 ? 3 : rssi_dbm >= -60 ? 2 : rssi_dbm >= -70 ? 1 : 0;
}

// The bars a network shows in the state. The network joined is read from the link itself (`link_bars`), so it has its
// bars whether or not a scan has run, and a joined network is in range by being joined: the scan's bars when the link
// reads none, and the weakest bar if there are none. Any other network has the last scan's (`scanned_bars`, 0 when it
// did not find it or none has run). in_range is bars above 0.
constexpr int SignalFor(bool joined, int link_bars, int scanned_bars)
{
    return !joined ? scanned_bars : link_bars > 0 ? link_bars : scanned_bars > 0 ? scanned_bars : 1;
}

// The state's wifi.state from the service's: joined, a join or a rejoin under way, or neither.
constexpr const char *WifiStateName(bool connected, bool joining)
{
    return connected ? "connected" : joining ? "connecting" : "idle";
}

// The state's wifi.failure from the service's UiState::failure, a disconnect's words: a refused password (or a
// handshake that timed out, which a wrong one ends in, as the glass reads it: live_rules::FailureOf), a network not
// found, the network in use lost once its retries ran out, any other failure, or none.
inline const char *FailureName(const char *detail)
{
    if (detail == nullptr || detail[0] == '\0') {
        return "none";
    }
    if (std::strcmp(detail, "AUTH FAILED") == 0 || std::strcmp(detail, "HANDSHAKE TIMEOUT") == 0) {
        return "wrong_password";
    }
    if (std::strcmp(detail, "AP NOT FOUND") == 0) {
        return "not_found";
    }
    return std::strcmp(detail, "RECONNECT_EXHAUSTED") == 0 ? "lost" : "other";
}

// A saved network's rejected: the last join failed on its password, and that join named it.
inline bool Rejected(const char *saved_ssid, const char *failure, const char *failure_ssid)
{
    return saved_ssid != nullptr && failure_ssid != nullptr && saved_ssid[0] != '\0' &&
           std::strcmp(saved_ssid, failure_ssid) == 0 && std::strcmp(FailureName(failure), "wrong_password") == 0;
}

// POST /api/wifi/scan's refusal: the radio off is unavailable; a join the person started is busy, since the scan
// would end it (wifi_service::StartNetworkScan); so is the page's own ask as it opens (`automatic`, ?auto=1) while the
// saved network is being rejoined, since a scan stands that retrying down and nobody asked for it; else null, and the
// scan starts or the one running answers.
constexpr const char *ScanRefusal(bool radio_on, bool joining, bool automatic, bool reconnecting)
{
    return !radio_on ? "unavailable" : joining || (automatic && reconnecting) ? "busy" : nullptr;
}

// Whether a query string (without its "?") holds `key`, with or without a value: "auto", "auto=1", "a=2&auto".
inline bool HasQueryKey(const char *query, const char *key)
{
    if (query == nullptr || key == nullptr || key[0] == '\0') {
        return false;
    }
    const size_t n = std::strlen(key);
    for (const char *at = query; *at != '\0';) {
        if (std::strncmp(at, key, n) == 0 && (at[n] == '\0' || at[n] == '=' || at[n] == '&')) {
            return true;
        }
        const char *amp = std::strchr(at, '&');
        if (amp == nullptr) {
            break;
        }
        at = amp + 1;
    }
    return false;
}

// The radio's limits, wifi_service's: a name of 1 to 32 bytes, a password of at most 64; and the shortest password a
// network's security takes, WEP's 5 and WPA's 8 (the 802.11 passphrase).
inline constexpr size_t kSsidMax = 32;
inline constexpr size_t kPasswordMax = 64;
inline constexpr size_t kMinWepPassword = 5;
inline constexpr size_t kMinPskPassword = 8;

// The floor a join's password is held to: WPA's for a network the scan saw secured by anything but WEP; WEP's, the
// shortest any security takes, for WEP and for a network the scan did not see (a saved one out of range), so no
// password it could take is refused.
constexpr size_t FloorOf(bool seen, bool wep)
{
    return seen && !wep ? kMinPskPassword : kMinWepPassword;
}

// A join's fields before the service is asked: a name, one the radio can hold, and a password that is a string and
// within its length. `password_is_bad_type` is a "password" member that is not a string.
inline bool JoinFieldsValid(const char *ssid, bool password_is_bad_type, size_t password_len)
{
    return ssid != nullptr && ssid[0] != '\0' && std::strlen(ssid) <= kSsidMax && !password_is_bad_type &&
           password_len <= kPasswordMax;
}

// What the service says of the network a join names, and of the password sent.
struct JoinFacts {
    bool joining = false;   // a join the person started is in flight
    bool radio_on = true;   // the Wi-Fi switch
    bool saved = false;     // the Sticky holds this network
    bool nearby = false;    // the last scan saw it
    size_t password_len = 0;
    bool open = false;      // its security is none
    size_t floor = 0;       // the shortest password its security takes
};
enum class JoinStep : uint8_t {
    kRefuse,
    kConnect,      // the password sent, to a network that takes one
    kJoinSaved,    // no password, the network the Sticky holds
    kConnectOpen,  // no password, a network that needs none
};
struct JoinDecision {
    const char *refusal = nullptr;  // the contract's code, for kRefuse
    JoinStep step = JoinStep::kRefuse;
};

// Byte 90's order, with the radio first: off is unavailable; a join in flight is busy; a network neither saved nor
// seen is bad_value; a password sent is the join asked for, refused when the network is open or the password is under
// its floor; none sent joins the saved network, else an open one, and a protected one wants its password.
constexpr JoinDecision DecideJoin(const JoinFacts &f)
{
    if (!f.radio_on) {
        return {"unavailable", JoinStep::kRefuse};
    }
    if (f.joining) {
        return {"busy", JoinStep::kRefuse};
    }
    if (!f.saved && !f.nearby) {
        return {"bad_value", JoinStep::kRefuse};
    }
    if (f.password_len > 0) {
        return f.open || f.password_len < f.floor ? JoinDecision{"bad_value", JoinStep::kRefuse}
                                                  : JoinDecision{nullptr, JoinStep::kConnect};
    }
    if (f.saved) {
        return {nullptr, JoinStep::kJoinSaved};
    }
    return f.open ? JoinDecision{nullptr, JoinStep::kConnectOpen} : JoinDecision{"bad_value", JoinStep::kRefuse};
}

// POST /api/wifi/disconnect's refusal: the radio off is unavailable; nothing joined, being joined or retried is
// not_found; else null, and the station leaves the network, keeping it saved.
constexpr const char *DisconnectRefusal(bool radio_on, bool idle)
{
    return !radio_on ? "unavailable" : idle ? "not_found" : nullptr;
}

// DELETE /api/wifi/saved's refusal for `ssid`, the query's, decoded: none or empty is bad_value; a network the Sticky
// does not hold is not_found (FolloUp keeps one, `saved_ssid`); else null, and it is forgotten.
inline const char *ForgetRefusal(const char *ssid, const char *saved_ssid)
{
    if (ssid == nullptr || ssid[0] == '\0') {
        return "bad_value";
    }
    return saved_ssid == nullptr || std::strcmp(ssid, saved_ssid) != 0 ? "not_found" : nullptr;
}

// ---- The Gemini key ----------------------------------------------------------------------------------------------

// An agent the API keeps a key for: Gemini's alone, the page's one row.
inline bool KeyAgent(const char *agent)
{
    return agent != nullptr && std::strcmp(agent, "gemini") == 0;
}

// PUT /api/key's refusal before the service sees the key, null for none: another agent, or no key or an empty one, is
// bad_value; then a key that is not a key's text (`is_key_text`, gemini_service::IsApiKeyText's answer, which trims)
// is too_long when its text runs past `key_max`, else bad_shape. The key is judged by Google once stored, never by its
// shape (SECRETS §4): printable ASCII with no space, kApiKeyMax at most, is all this refuses.
inline const char *KeyRefusal(const char *agent, const char *key, size_t key_max, bool is_key_text)
{
    if (!KeyAgent(agent) || key == nullptr || key[0] == '\0') {
        return "bad_value";
    }
    if (is_key_text) {
        return nullptr;
    }
    return std::strlen(key) > key_max ? "too_long" : "bad_shape";
}

// The state's agents.checks.gemini, Google's answer to the key saved, from gemini_service's snapshot; one value, in
// this order: none with no key; checking while a request is in flight; accepted once Google accepted it; refused once
// it answered 400, 401 or 403; else unchecked — Wi-Fi not joined, a check about to start, or no answer about the key
// (no reply, 408, 429, 5xx), which the service asks again. The page shows the row's word and its toasts from it.
inline const char *KeyCheck(bool configured, bool in_flight, bool authenticated, bool key_refused)
{
    if (!configured) {
        return "none";
    }
    if (in_flight) {
        return "checking";
    }
    if (authenticated) {
        return "accepted";
    }
    return key_refused ? "refused" : "unchecked";
}

// ---- Time --------------------------------------------------------------------------------------------------------

inline bool Leap(int y)
{
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}
inline int DaysIn(int y, int m)
{
    static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && Leap(y) ? 29 : kDays[m - 1];
}

struct Local {
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
};

// "YYYY-MM-DDTHH:MM:SS", exactly, a date that exists, a year from `earliest` to `latest`: the page's own form of a
// moment, which the time route reads (DecideTime) and the state writes.
inline bool ParseLocal(const char *s, int earliest, int latest, Local *out)
{
    if (s == nullptr || std::strlen(s) != 19) {
        return false;
    }
    static const char kForm[] = "dddd-dd-ddTdd:dd:dd";
    for (int i = 0; i < 19; ++i) {
        const bool digit = s[i] >= '0' && s[i] <= '9';
        if (kForm[i] == 'd' ? !digit : s[i] != kForm[i]) {
            return false;
        }
    }
    auto two = [&](int at) { return (s[at] - '0') * 10 + (s[at + 1] - '0'); };
    Local l;
    l.year = two(0) * 100 + two(2);
    l.month = two(5);
    l.day = two(8);
    l.hour = two(11);
    l.minute = two(14);
    l.second = two(17);
    if (l.year < earliest || l.year > latest || l.month < 1 || l.month > 12 || l.day < 1 ||
        l.day > DaysIn(l.year, l.month) || l.hour > 23 || l.minute > 59 || l.second > 59) {
        return false;
    }
    *out = l;
    return true;
}

// PUT /api/time's body as read: whether each member was sent, of any type, and its text, null when it is no string.
struct TimeFields {
    bool zone_sent = false;
    const char *zone = nullptr;
    bool local_sent = false;
    const char *local = nullptr;
    bool source_sent = false;
    const char *source = nullptr;
};

// What PUT /api/time asks of the clock, or its refusal.
struct TimeDecision {
    const char *refusal = nullptr;  // bad_value, or null
    int zone = -1;                  // the zone's index in the catalogue, -1 when none was sent
    bool set_local = false;         // a moment was sent: `local` becomes the clock
    // `local` is the phone's clock (source "phone", Sync time): network time stays on. Else it is set by hand (source
    // "hand" or none, Set by hand), which holds against network time until Sync on the Sticky.
    bool from_phone = false;
    Local local;
};

// The source PUT /api/time names: "phone" or "hand". False for any other, or for one that is no string.
inline bool ReadTimeSource(const char *source, bool *from_phone)
{
    const bool phone = source != nullptr && std::strcmp(source, "phone") == 0;
    *from_phone = phone;
    return phone || (source != nullptr && std::strcmp(source, "hand") == 0);
}

// PUT /api/time's decision, before anything is applied: neither member sent is bad_value; so is a zone that is not
// one of `zones` (the state's names, timezone_service's catalogue in its order), a moment not in ParseLocal's form
// within `earliest` to `latest`, Time's Year roller, or a source that is not "phone" or "hand" or comes with no
// moment. Any other member is left alone, as the page's mock leaves it.
inline TimeDecision DecideTime(const TimeFields &f, const char *const *zones, int zone_count, int earliest, int latest)
{
    TimeDecision d;
    if ((!f.zone_sent && !f.local_sent) ||
        (f.source_sent && (!f.local_sent || !ReadTimeSource(f.source, &d.from_phone)))) {
        d.refusal = "bad_value";
        return d;
    }
    if (f.zone_sent) {
        for (int i = 0; f.zone != nullptr && i < zone_count; ++i) {
            if (zones[i] != nullptr && std::strcmp(f.zone, zones[i]) == 0) {
                d.zone = i;
                break;
            }
        }
        if (d.zone < 0) {
            d.refusal = "bad_value";
            d.from_phone = false;
            return d;
        }
    }
    if (f.local_sent) {
        d.set_local = ParseLocal(f.local, earliest, latest, &d.local);
        if (!d.set_local) {
            d.refusal = "bad_value";
            d.zone = -1;
            d.from_phone = false;
        }
    }
    return d;
}

// ---- The captive DNS ---------------------------------------------------------------------------------------------

inline constexpr size_t kDnsMax = 512;  // a plain query's most: RFC 1035's UDP limit, with no EDNS

// The answer to one query, built in `out` (`cap` at least the query's length and 16): every A question answered with
// `ip` (four bytes, in network order), every other type — AAAA among them — answered with no address, so a phone does
// not wait on IPv6. Returns the answer's length, 0 for what is not one plain query: a response, another opcode, a
// question that runs past the packet, or a name with a compressed label. Only the first question is answered.
inline size_t DnsAnswer(const uint8_t *q, size_t n, const uint8_t ip[4], uint8_t *out, size_t cap)
{
    if (n < 12 || n > kDnsMax || cap < n + 16) {
        return 0;
    }
    const uint16_t flags = static_cast<uint16_t>(q[2] << 8 | q[3]);
    const uint16_t questions = static_cast<uint16_t>(q[4] << 8 | q[5]);
    if ((flags & 0x8000) != 0 || ((flags >> 11) & 0xF) != 0 || questions < 1) {
        return 0;
    }
    size_t at = 12;
    while (at < n && q[at] != 0) {
        if ((q[at] & 0xC0) != 0 || at + 1 + q[at] >= n) {
            return 0;
        }
        at += 1 + q[at];
    }
    if (at >= n || at + 5 > n) {  // the root label, then type and class
        return 0;
    }
    const size_t end = at + 5;
    const uint16_t type = static_cast<uint16_t>(q[at + 1] << 8 | q[at + 2]);
    const uint16_t klass = static_cast<uint16_t>(q[at + 3] << 8 | q[at + 4]);
    const bool answer = type == 1 && klass == 1;

    std::memcpy(out, q, end);  // the id, and the question as it was asked
    // A response, authoritative, with the query's recursion wish.
    out[2] = static_cast<uint8_t>(0x80 | 0x04 | (q[2] & 0x01));
    out[3] = 0x80;  // recursion available, no error
    out[4] = 0;
    out[5] = 1;  // one question
    out[6] = 0;
    out[7] = answer ? 1 : 0;
    out[8] = out[9] = out[10] = out[11] = 0;
    size_t len = end;
    if (answer) {
        static const uint8_t kHead[] = {0xC0, 0x0C, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0A, 0x00, 0x04};
        std::memcpy(out + len, kHead, sizeof(kHead));  // the name by pointer to the question, A, IN, 10 s, 4 bytes
        len += sizeof(kHead);
        std::memcpy(out + len, ip, 4);
        len += 4;
    }
    return len;
}

// ---- The phones' probes ------------------------------------------------------------------------------------------

// The paths each system fetches to learn whether it is online; the catch-all redirects every other unknown path the
// same way, so these are only the ones known by name.
inline bool IsProbe(const char *path)
{
    static const char *const kProbes[] = {"/hotspot-detect.html", "/generate_204", "/gen_204", "/connecttest.txt",
                                          "/ncsi.txt", "/library/test/success.html", "/success.txt"};
    for (const char *p : kProbes) {
        if (std::strcmp(path, p) == 0) {
            return true;
        }
    }
    return false;
}

// The path of a request's URI: up to its query or fragment, copied into `out`; false when it does not fit.
inline bool PathOf(const char *uri, char *out, size_t cap)
{
    if (cap == 0) {
        return false;  // no room even for the NUL
    }
    size_t n = 0;
    for (; uri[n] != '\0' && uri[n] != '?' && uri[n] != '#'; ++n) {
        if (n + 1 >= cap) {
            return false;
        }
        out[n] = uri[n];
    }
    out[n] = '\0';
    return true;
}

// ---- Start and its retry -----------------------------------------------------------------------------------------

// The last failure each half logged, so one that repeats at every retry is told once until it changes; 0 is none.
struct Told {
    int dns = 0;
    int server = 0;
};

// A half's result noted: logged through `halves.Tell` only when it is a failure other than the last one.
template <typename Halves>
void Note(Halves &halves, const char *half, int err, int *last)
{
    if (err != 0 && err != *last) {
        halves.Tell(half, err);
    }
    *last = err;
}

// One Start, the same on the Wi-Fi service's task and the retry timer's (FOLLOUP_UI_PORT §19, The setup page's
// server): nothing when both halves run; else, once the access point's interface is found, each half that is down
// started, the DNS first, and a half already up left alone. Answers 0 when both run, else the first failure: the
// interface not found (`not_found`), the DNS's, the server's. `Halves` gives bool Find(), bool DnsUp(), bool ServerUp(),
// int DnsStart(), int ServerStart() and void Tell(const char *half, int err); Find keeps what the two starts need.
template <typename Halves>
int StartHalves(Halves &halves, Told &told, int not_found)
{
    if (halves.DnsUp() && halves.ServerUp()) {
        return 0;
    }
    if (!halves.Find()) {
        Note(halves, "the setup page", not_found, &told.server);
        return not_found;
    }
    const int dns = halves.DnsUp() ? 0 : halves.DnsStart();
    Note(halves, "the captive DNS", dns, &told.dns);
    const int server = halves.ServerUp() ? 0 : halves.ServerStart();
    Note(halves, "the setup page", server, &told.server);
    return dns != 0 ? dns : server;
}

// Whether the retry timer stays armed: while the page is wanted and a half is down.
constexpr bool KeepRetrying(bool wanted, bool dns_up, bool server_up)
{
    return wanted && !(dns_up && server_up);
}

}  // namespace web_portal
