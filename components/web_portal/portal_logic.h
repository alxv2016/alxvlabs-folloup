// What the setup page's server decides, with no ESP-IDF, so the host compiles it as it is (tests/host/portal_logic_test):
// a refusal's HTTP status, which Host may reach the API, a write's refusals before its body is read and its nesting, a
// query's percent-decoding, a moment in the page's form, the signal's bars, the captive DNS's answer, the phones'
// probes, and which half Start tries and whether its retry stays armed. Ported from Byte 90's portal_logic.h with what FolloUp's page has no use for left out (APP_ARCHITECTURE §10).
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
// No route writes yet: the write routes come with the later slices (FOLLOUP_UI_PORT §19, The setup page's server), and
// these are the checks each of them makes first.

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
// moment, which the time route reads (a later slice) and the state writes.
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
