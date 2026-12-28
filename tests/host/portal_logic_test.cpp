// The setup page server's decisions on the host (components/web_portal/portal_logic.h), ported from Byte 90's
// tests/web_portal/test_portal_logic.cpp and trimmed to what FolloUp's server keeps: each refusal's status against
// web/portal/contract.json's own table, which Host may reach the API, a write's refusals in order, a body's type and
// nesting, a query's escapes, a moment in the page's form and the time route's decision, the signal's bars against
// the glass's own (live_rules::SignalBars), the Wi-Fi routes' refusals, a join's step and a failure's name against the
// glass's reading (live_rules::FailureOf), the captive DNS's answer to an A query, an AAAA query and a bad packet, the
// phones' probes (APP_ARCHITECTURE §10), and Start's halves and retry (FOLLOUP_UI_PORT §19, The setup page's server).
// Plain: no ESP-IDF, no LVGL. Run: bash tests/host/run.sh portal_logic

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include "../../components/folloup/live_rules.h"
#include "../../components/web_portal/portal_logic.h"

namespace {

int failures = 0;
int checks = 0;

void Check(bool ok, const char *what)
{
    ++checks;
    if (!ok) {
        ++failures;
        std::printf("FAIL  %s\n", what);
    }
}

// A query for `name` of `type`, as a phone sends it: id 0x1234, recursion desired, one question, no EDNS.
size_t Query(uint8_t *q, const char *name, uint16_t type)
{
    const uint8_t head[] = {0x12, 0x34, 0x01, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    std::memcpy(q, head, sizeof(head));
    size_t at = 12;
    const char *label = name;
    while (*label != '\0') {
        const char *dot = std::strchr(label, '.');
        const size_t n = dot != nullptr ? static_cast<size_t>(dot - label) : std::strlen(label);
        q[at++] = static_cast<uint8_t>(n);
        std::memcpy(q + at, label, n);
        at += n;
        label += n + (dot != nullptr ? 1 : 0);
    }
    q[at++] = 0;
    q[at++] = static_cast<uint8_t>(type >> 8);
    q[at++] = static_cast<uint8_t>(type);
    q[at++] = 0;
    q[at++] = 1;
    return at;
}

// The contract's "errors" object, read from the file as text: {"code": status, ...} between `"errors": {` and `}`.
bool ContractErrors(const char *path, std::string *out)
{
    std::ifstream f(path);
    if (!f) {
        return false;
    }
    std::stringstream all;
    all << f.rdbuf();
    const std::string text = all.str();
    const size_t at = text.find("\"errors\":");
    const size_t open = text.find('{', at);
    const size_t close = text.find('}', open);
    if (at == std::string::npos || open == std::string::npos || close == std::string::npos) {
        return false;
    }
    *out = text.substr(open + 1, close - open - 1);
    return true;
}

// The errors' statuses are the contract's.
void TestErrorStatuses()
{
    using namespace web_portal;
    std::string errors;
    Check(ContractErrors("web/portal/contract.json", &errors), "the contract's errors table is read");
    size_t listed = 0;
    bool all_match = true;
    for (size_t at = errors.find('"'); at != std::string::npos; at = errors.find('"', errors.find(',', at))) {
        const size_t end = errors.find('"', at + 1);
        const size_t colon = errors.find(':', end);
        const std::string code = errors.substr(at + 1, end - at - 1);
        const int status = std::atoi(errors.c_str() + colon + 1);
        all_match = all_match && StatusOf(code.c_str()) == status;
        listed++;
        if (errors.find(',', colon) == std::string::npos) {
            break;
        }
    }
    Check(listed == sizeof(kErrors) / sizeof(kErrors[0]), "the table has every code the contract lists, and no other");
    Check(all_match, "each code's status is the contract's");
    Check(StatusOf("not_a_code") == 500, "a code the contract does not list answers 500");
    Check(std::strcmp(StatusLine(409), "409 Conflict") == 0 && std::strcmp(StatusLine(302), "302 Found") == 0,
          "a status is written as its line");
}

// The Host header.
void TestHost()
{
    using namespace web_portal;
    Check(HostAllowed("192.168.4.1", "192.168.4.1") && HostAllowed("192.168.4.1:80", "192.168.4.1"),
          "the access point's address, with or without port 80, may reach the API");
    Check(!HostAllowed("192.168.4.10", "192.168.4.1") && !HostAllowed("192.168.4.1:8080", "192.168.4.1") &&
              !HostAllowed("evil.example", "192.168.4.1") && !HostAllowed("192.168.4.1.evil.example", "192.168.4.1"),
          "another address, another port, another name, and a name that begins as the address, may not");
    Check(!HostAllowed(nullptr, "192.168.4.1") && !HostAllowed("192.168.4.1", "") && !HostAllowed("", "192.168.4.1"),
          "no Host, no address of our own, or an empty Host, may not");
}

// The content type, a write's refusals in order, and a body's nesting.
void TestWrites()
{
    using namespace web_portal;
    Check(IsJson("application/json") && IsJson("application/json; charset=utf-8") &&
              IsJson("application/json;charset=utf-8"),
          "application/json, alone or with its parameters, is JSON");
    Check(!IsJson("application/jsonX") && !IsJson("application/json-seq") && !IsJson("application/jso") &&
              !IsJson("application/json ") && !IsJson("text/plain") && !IsJson("") && !IsJson(nullptr),
          "a type that only begins as JSON does, another type, an empty one or none, is not");

    const char *ap = "192.168.4.1";
    const char *json = "application/json";
    Check(WriteRefusal("192.168.4.1", ap, 10, 128, false, json) == nullptr &&
              WriteRefusal("192.168.4.1:80", ap, 128, 128, false, json) == nullptr,
          "the access point's Host, a body within the limit (the limit itself too) and JSON: no refusal");
    Check(std::strcmp(WriteRefusal("evil.example", ap, 10, 128, false, json), "not_found") == 0 &&
              std::strcmp(WriteRefusal(nullptr, ap, 10, 128, false, json), "not_found") == 0,
          "another Host, or none, is not_found");
    Check(std::strcmp(WriteRefusal("192.168.4.1", ap, 129, 128, false, json), "too_large") == 0,
          "a body one byte over the limit is too_large");
    Check(std::strcmp(WriteRefusal("192.168.4.1", ap, 10, 128, false, "text/plain"), "not_json") == 0 &&
              std::strcmp(WriteRefusal("192.168.4.1", ap, 10, 128, false, nullptr), "not_json") == 0,
          "a body that is not JSON, or has no type, is not_json");
    Check(std::strcmp(WriteRefusal("evil.example", ap, 9999, 128, false, "text/plain"), "not_found") == 0 &&
              std::strcmp(WriteRefusal("192.168.4.1", ap, 9999, 128, false, "text/plain"), "too_large") == 0,
          "the Host is refused before the size, and the size before the type");
    Check(WriteRefusal("192.168.4.1", ap, 0, 16, true, nullptr) == nullptr &&
              std::strcmp(WriteRefusal("192.168.4.1", ap, 1, 16, true, nullptr), "too_large") == 0 &&
              std::strcmp(WriteRefusal("evil.example", ap, 0, 16, true, nullptr), "not_found") == 0,
          "a DELETE carries no body and needs no type, but still the Host");

    Check(Nesting("{}", 2) == 1 && Nesting("{\"a\":[1,2]}", 11) == 2 && Nesting("", 0) == 0,
          "a flat object nests once, an array in it twice");
    Check(Nesting("{\"password\":\"{{{{{{{[[[\"}", 24) == 1 && Nesting("{\"a\":\"\\\"{{{{{\"}", 15) == 1,
          "brackets inside a string, an escaped quote included, are not nesting");
    Check(Nesting("[[[[[[[[1]]]]]]]]", 17) > kMaxNesting && Nesting("[[[[1]]]]", 9) <= kMaxNesting,
          "a body deeper than kMaxNesting is told, one at it is not");
}

// The query.
void TestQuery()
{
    using namespace web_portal;
    char out[16];
    Check(UrlDecode("Home%20network", out, sizeof(out)) && std::strcmp(out, "Home network") == 0, "%20 is a space");
    Check(UrlDecode("Caf%C3%A9", out, sizeof(out)) && std::strcmp(out, "Caf\xC3\xA9") == 0,
          "a UTF-8 name decodes by byte");
    Check(UrlDecode("a+b", out, sizeof(out)) && std::strcmp(out, "a+b") == 0, "+ is left as it is");
    Check(!UrlDecode("bad%2", out, sizeof(out)) && !UrlDecode("bad%zz", out, sizeof(out)), "a bad escape is refused");
    Check(!UrlDecode("0123456789abcdef", out, sizeof(out)) && UrlDecode("0123456789abcde", out, sizeof(out)),
          "a value that fills the buffer, with no room for its NUL, is refused");
    out[0] = 'x';
    Check(!UrlDecode("", out, 0) && out[0] == 'x', "no room at all: refused, and nothing written");
}

// The signal, pinned to the glass's, and the state's Wi-Fi words.
void TestSignal()
{
    using namespace web_portal;
    bool same = true;
    for (int rssi = -100; rssi <= 0; ++rssi) {
        same = same && Bars(rssi) == folloup::live_rules::SignalBars(rssi);
    }
    Check(same, "the page's bars are the glass's at every reading from -100 to 0 dBm");
    Check(Bars(-50) == 3 && Bars(-51) == 2 && Bars(-60) == 2 && Bars(-61) == 1 && Bars(-70) == 1 && Bars(-71) == 0,
          "-50, -60 and -70 dBm are the steps");
    Check(SignalFor(true, 3, 0) == 3 && SignalFor(true, 3, 1) == 3,
          "the network joined shows the link's own bars, scanned or not");
    Check(SignalFor(true, 0, 2) == 2 && SignalFor(true, 0, 0) == 1,
          "a joined network whose link reads none keeps the scan's bars, else the weakest, never none");
    Check(SignalFor(false, 3, 0) == 0 && SignalFor(false, 3, 2) == 2,
          "a network not joined has the scan's bars or none, whatever the link reads");
    Check(std::strcmp(WifiStateName(true, true), "connected") == 0 &&
              std::strcmp(WifiStateName(false, true), "connecting") == 0 &&
              std::strcmp(WifiStateName(false, false), "idle") == 0,
          "joined, joining or neither, in the contract's words");
}

bool Is(const char *got, const char *want)
{
    return got != nullptr && want != nullptr ? std::strcmp(got, want) == 0 : got == want;
}

// A join's failure: its name, pinned to the glass's reading, and a saved network's rejected.
void TestWifiFailure()
{
    using namespace web_portal;
    using folloup::live_rules::FailureOf;
    using Failure = folloup::ConnectFailure;
    const char *details[] = {"AUTH FAILED", "HANDSHAKE TIMEOUT", "AP NOT FOUND", "CONNECT TIMEOUT", "REASON 99"};
    bool same = true;
    for (const char *detail : details) {
        const Failure glass = FailureOf(detail);
        const char *page = FailureName(detail);
        same = same && (glass == Failure::kPassword) == Is(page, "wrong_password") &&
               (glass == Failure::kNotFound) == Is(page, "not_found");
    }
    Check(same, "a refused password and a network not found read as the glass reads them");
    Check(Is(FailureName(nullptr), "none") && Is(FailureName(""), "none") &&
              Is(FailureName("RECONNECT_EXHAUSTED"), "lost") && Is(FailureName("CONNECT TIMEOUT"), "other") &&
              Is(FailureName("START FAILED"), "other"),
          "none, the saved network lost after its retries, and any other failure, in the contract's words");
    Check(Rejected("home", "AUTH FAILED", "home") && Rejected("home", "HANDSHAKE TIMEOUT", "home"),
          "the saved network's password refused: rejected");
    Check(!Rejected("home", "AUTH FAILED", "cafe") && !Rejected("home", "AP NOT FOUND", "home") &&
              !Rejected("home", "", "") && !Rejected("", "AUTH FAILED", ""),
          "another network's refusal, another failure, none, or nothing saved: not rejected");
}

// Each Wi-Fi route's refusals in order, and the query's `auto` key.
void TestWifiRefusals()
{
    using namespace web_portal;
    Check(Is(ScanRefusal(false, true, true, true), "unavailable") && Is(ScanRefusal(true, true, false, false), "busy") &&
              ScanRefusal(true, false, false, false) == nullptr,
          "a scan: the radio off first, then a join in flight, which the scan would end");
    Check(Is(ScanRefusal(true, false, true, true), "busy") && ScanRefusal(true, false, false, true) == nullptr &&
              ScanRefusal(true, false, true, false) == nullptr,
          "the page's own scan as it opens is busy while the saved network is rejoined; the person's is not");
    Check(HasQueryKey("auto", "auto") && HasQueryKey("auto=1", "auto") && HasQueryKey("a=2&auto", "auto") &&
              HasQueryKey("auto&b=1", "auto"),
          "`auto` with or without a value, anywhere in the query");
    Check(!HasQueryKey("autox=1", "auto") && !HasQueryKey("x=auto", "auto") && !HasQueryKey("", "auto") &&
              !HasQueryKey(nullptr, "auto"),
          "a longer key, the word as a value, or no query: not the key");
    Check(Is(DisconnectRefusal(false, false), "unavailable") && Is(DisconnectRefusal(true, true), "not_found") &&
              DisconnectRefusal(true, false) == nullptr,
          "a disconnect: the radio off, then nothing joined or joining");
    Check(Is(ForgetRefusal(nullptr, "home"), "bad_value") && Is(ForgetRefusal("", "home"), "bad_value") &&
              Is(ForgetRefusal("cafe", "home"), "not_found") && Is(ForgetRefusal("home", ""), "not_found") &&
              ForgetRefusal("home", "home") == nullptr,
          "a forget: no name, then a network not saved, else forgotten");
    Check(KeyAgent("gemini") && !KeyAgent("Gemini") && !KeyAgent("openai") && !KeyAgent(nullptr),
          "Gemini's key alone, by its exact name");
    const std::string long_key(129, 'k');
    Check(Is(KeyRefusal("openai", "key", 128, true), "bad_value") &&
              Is(KeyRefusal(nullptr, "key", 128, true), "bad_value") &&
              Is(KeyRefusal("gemini", nullptr, 128, false), "bad_value") &&
              Is(KeyRefusal("gemini", "", 128, false), "bad_value"),
          "a key: another agent, or none, or an empty one, is bad_value");
    Check(Is(KeyRefusal("gemini", long_key.c_str(), 128, false), "too_long") &&
              Is(KeyRefusal("gemini", "a key", 128, false), "bad_shape") &&
              KeyRefusal("gemini", "AnyKeyText123", 128, true) == nullptr,
          "then text past the limit is too_long, other text no key could be is bad_shape, and a key's text passes");

    Check(JoinFieldsValid("home", false, 0) && JoinFieldsValid("12345678901234567890123456789012", false, 64),
          "a name of up to 32 bytes, and a password of up to 64");
    Check(!JoinFieldsValid(nullptr, false, 0) && !JoinFieldsValid("", false, 0) &&
              !JoinFieldsValid("123456789012345678901234567890123", false, 0) && !JoinFieldsValid("home", true, 0) &&
              !JoinFieldsValid("home", false, 65),
          "no name, an empty one, one too long, a password not a string, or one too long: refused");
}

// The step a join takes, and the floor its password is held to.
void TestJoinStep()
{
    using namespace web_portal;
    Check(FloorOf(true, false) == 8 && FloorOf(true, true) == 5 && FloorOf(false, false) == 5,
          "WPA's 8 for a network seen secured, WEP's 5 for WEP and for a network the scan did not see");
    JoinFacts f;
    f.nearby = true;
    f.floor = kMinPskPassword;
    f.password_len = 8;
    Check(DecideJoin(f).step == JoinStep::kConnect, "a protected network seen, its password sent: joined");
    f.password_len = 7;
    Check(Is(DecideJoin(f).refusal, "bad_value"), "a password under WPA's 8: refused");
    f.password_len = 0;
    Check(Is(DecideJoin(f).refusal, "bad_value"), "a protected network with no password, not saved: refused");
    f.saved = true;
    Check(DecideJoin(f).step == JoinStep::kJoinSaved, "the saved network with no password: its own");
    f.saved = false;
    f.open = true;
    Check(DecideJoin(f).step == JoinStep::kConnectOpen, "an open network with no password: joined");
    f.password_len = 9;
    Check(Is(DecideJoin(f).refusal, "bad_value"), "a password for an open network: refused");
    f = JoinFacts{};
    f.password_len = 9;
    Check(Is(DecideJoin(f).refusal, "bad_value"), "a network neither saved nor seen: refused");
    f.saved = true;
    f.joining = true;
    Check(Is(DecideJoin(f).refusal, "busy"), "a join in flight: busy, before anything of the network");
    f.radio_on = false;
    Check(Is(DecideJoin(f).refusal, "unavailable"), "the radio off: unavailable, first");
}

// A moment in the page's form.
void TestLocal()
{
    using namespace web_portal;
    Local l;
    Check(ParseLocal("2026-12-20T14:32:00", 2020, 2079, &l) && l.year == 2026 && l.month == 12 && l.day == 20 &&
              l.hour == 14 && l.minute == 32 && l.second == 0,
          "a moment is read as the page writes it");
    Check(ParseLocal("2028-02-29T00:00:00", 2020, 2079, &l) && !ParseLocal("2027-02-29T00:00:00", 2020, 2079, &l),
          "29 February is a day in a leap year only");
    Check(!ParseLocal("2019-12-31T23:59:59", 2020, 2079, &l) && !ParseLocal("2080-01-01T00:00:00", 2020, 2079, &l) &&
              ParseLocal("2079-12-31T23:59:59", 2020, 2079, &l) && ParseLocal("2020-01-01T00:00:00", 2020, 2079, &l),
          "the years the Sticky can hold, both ends in");
    Check(!ParseLocal("2026-13-01T00:00:00", 2020, 2079, &l) && !ParseLocal("2026-00-10T00:00:00", 2020, 2079, &l) &&
              !ParseLocal("2026-04-31T00:00:00", 2020, 2079, &l) &&
              !ParseLocal("2026-04-10T24:00:00", 2020, 2079, &l) &&
              !ParseLocal("2026-04-10T10:60:00", 2020, 2079, &l) && !ParseLocal("2026-04-10T10:00:60", 2020, 2079, &l),
          "a month, day, hour, minute or second out of range");
    Check(!ParseLocal("2026-12-20 14:32:00", 2020, 2079, &l) && !ParseLocal("2026-12-20T14:32", 2020, 2079, &l) &&
              !ParseLocal("2026-12-20T14:32:00Z", 2020, 2079, &l) && !ParseLocal("", 2020, 2079, &l) &&
              !ParseLocal(nullptr, 2020, 2079, &l) && !ParseLocal("2026-1a-20T14:32:00", 2020, 2079, &l),
          "a moment of any other form");
}

// PUT /api/time's decision: a zone of the catalogue, a moment in the page's form, or both; anything else bad_value,
// and nothing applied when either is bad.
// The moment's source: phone (Sync time) leaves network time on, hand (Set by hand) or none holds against it; any
// other, or one with no moment, is refused.
void TestTimeSource()
{
    using namespace web_portal;
    const char *const zones[] = {"Japan"};
    const auto decide = [&zones](bool zone_sent, bool local_sent, bool source_sent, const char *source) {
        TimeFields f;
        f.zone_sent = zone_sent;
        f.zone = "Japan";
        f.local_sent = local_sent;
        f.local = "2026-12-20T14:32:07";
        f.source_sent = source_sent;
        f.source = source;
        return DecideTime(f, zones, 1, 2020, 2079);
    };
    TimeDecision d = decide(false, true, true, "phone");
    Check(d.refusal == nullptr && d.set_local && d.from_phone, "source phone: the phone's clock");
    d = decide(true, true, true, "hand");
    Check(d.refusal == nullptr && d.set_local && d.zone == 0 && !d.from_phone, "source hand: set by hand");
    d = decide(false, true, false, nullptr);
    Check(d.refusal == nullptr && !d.from_phone, "no source: set by hand, as an older page sends it");
    Check(Is(decide(false, true, true, "network").refusal, "bad_value") &&
              Is(decide(false, true, true, "Phone").refusal, "bad_value") &&
              Is(decide(false, true, true, nullptr).refusal, "bad_value"),
          "a source not phone or hand, in another case, or not text: bad_value");
    d = decide(true, false, true, "phone");
    Check(Is(d.refusal, "bad_value") && d.zone == -1 && !d.from_phone, "a source with no moment: bad_value");
}

void TestTimeDecision()
{
    using namespace web_portal;
    const char *const zones[] = {"North_America_Eastern", "North_America_Pacific", "Japan"};
    const auto decide = [&zones](bool zone_sent, const char *zone, bool local_sent, const char *local) {
        TimeFields f;
        f.zone_sent = zone_sent;
        f.zone = zone;
        f.local_sent = local_sent;
        f.local = local;
        return DecideTime(f, zones, 3, 2020, 2079);
    };
    TimeDecision d = decide(true, "Japan", false, nullptr);
    Check(d.refusal == nullptr && d.zone == 2 && !d.set_local, "a zone alone: its index, no moment");
    d = decide(false, nullptr, true, "2026-12-20T14:32:07");
    Check(d.refusal == nullptr && d.zone == -1 && d.set_local && d.local.year == 2026 && d.local.second == 7,
          "a moment alone: no zone, the moment read with its seconds");
    d = decide(true, "North_America_Pacific", true, "2079-12-31T23:59:59");
    Check(d.refusal == nullptr && d.zone == 1 && d.set_local && d.local.year == 2079, "both together");
    Check(Is(decide(false, nullptr, false, nullptr).refusal, "bad_value"), "neither: bad_value");
    Check(Is(decide(true, "Mars", false, nullptr).refusal, "bad_value") &&
              Is(decide(true, nullptr, false, nullptr).refusal, "bad_value") &&
              Is(decide(true, "japan", false, nullptr).refusal, "bad_value"),
          "a zone not in the catalogue, not text, or in another case: bad_value");
    Check(Is(decide(false, nullptr, true, "2080-01-01T00:00:00").refusal, "bad_value") &&
              Is(decide(false, nullptr, true, nullptr).refusal, "bad_value") &&
              Is(decide(false, nullptr, true, "2026-02-29T00:00:00").refusal, "bad_value"),
          "a moment past Time's Year roller, not text, or not a day: bad_value");
    d = decide(true, "Japan", true, "2026-12-20");
    Check(Is(d.refusal, "bad_value") && d.zone == -1 && !d.set_local, "a good zone with a bad moment: neither applied");
    TestTimeSource();
}

void TestDns()
{
    using namespace web_portal;
    const uint8_t ip[4] = {192, 168, 4, 1};
    uint8_t q[kDnsMax], a[kDnsMax + 16];
    size_t n = Query(q, "captive.apple.com", 1);
    size_t len = DnsAnswer(q, n, ip, a, sizeof(a));
    Check(len == n + 16 && a[0] == 0x12 && a[1] == 0x34, "an A query is answered, with its own id");
    Check((a[2] & 0x80) != 0 && (a[2] & 0x01) != 0 && a[3] == 0x80 && a[5] == 1 && a[7] == 1,
          "a response with the query's recursion wish, no error, one question and one answer");
    Check(std::memcmp(a + 12, q + 12, n - 12) == 0, "the question comes back as it was asked");
    Check(std::memcmp(a + n, "\xC0\x0C\x00\x01\x00\x01", 6) == 0 && std::memcmp(a + len - 4, ip, 4) == 0,
          "the answer names the question, is an A in IN, and holds the access point's address");
    Check(a[len - 6] == 0 && a[len - 5] == 4, "its data is four bytes");

    n = Query(q, "captive.apple.com", 28);
    len = DnsAnswer(q, n, ip, a, sizeof(a));
    Check(len == n && a[3] == 0x80 && a[7] == 0, "an AAAA query is answered with no address, no error");
    n = Query(q, "example.com", 15);
    len = DnsAnswer(q, n, ip, a, sizeof(a));
    Check(len == n && a[7] == 0, "so is any other type");

    n = Query(q, "a.b", 1);
    q[2] |= 0x80;
    Check(DnsAnswer(q, n, ip, a, sizeof(a)) == 0, "a response is not answered");
    q[2] &= 0x7F;
    q[2] |= 0x08;
    Check(DnsAnswer(q, n, ip, a, sizeof(a)) == 0, "an opcode that is not a query is not answered");
    q[2] &= 0x87;
    Check(DnsAnswer(q, n - 3, ip, a, sizeof(a)) == 0 && DnsAnswer(q, 11, ip, a, sizeof(a)) == 0,
          "a question cut short, or a packet shorter than a header, is not answered");
    Check(DnsAnswer(q, n, ip, a, n + 15) == 0, "no room for the answer: none built");
    q[12] = 0xC0;
    Check(DnsAnswer(q, n, ip, a, sizeof(a)) == 0, "a compressed name in a question is not answered");
    q[12] = 60;
    Check(DnsAnswer(q, n, ip, a, sizeof(a)) == 0, "a label that runs past the packet is not answered");
    q[4] = 0;
    q[5] = 0;
    Check(DnsAnswer(q, n, ip, a, sizeof(a)) == 0, "a packet with no question is not answered");
}

// The probes and the path.
void TestProbesAndPath()
{
    using namespace web_portal;
    Check(IsProbe("/hotspot-detect.html") && IsProbe("/generate_204") && IsProbe("/gen_204") &&
              IsProbe("/connecttest.txt") && IsProbe("/ncsi.txt") && IsProbe("/library/test/success.html") &&
              IsProbe("/success.txt"),
          "iOS's, Android's, Windows' and Firefox's probes are known");
    Check(!IsProbe("/") && !IsProbe("/api/state") && !IsProbe("/index.html") && !IsProbe("/generate_204/x"),
          "the page, the API and a longer path are not probes");
    char path[16];
    Check(PathOf("/api/key?agent=gemini", path, sizeof(path)) && std::strcmp(path, "/api/key") == 0,
          "a path stops at its query");
    Check(PathOf("/#top", path, sizeof(path)) && std::strcmp(path, "/") == 0, "and at its fragment");
    Check(!PathOf("/0123456789abcdef", path, sizeof(path)), "one too long for the buffer is refused");
    path[0] = 'x';
    Check(!PathOf("", path, 0) && path[0] == 'x', "no room at all: refused, and nothing written");
}

// Start's halves as the test drives them: each half up or down, what its next start answers, and every call counted.
struct FakeHalves {
    bool found = true;
    bool dns_up = false;
    bool server_up = false;
    int dns_answer = 0;
    int server_answer = 0;
    int finds = 0;
    int dns_starts = 0;
    int server_starts = 0;
    int tells = 0;
    std::string last_told;

    bool Find()
    {
        ++finds;
        return found;
    }
    bool DnsUp() { return dns_up; }
    bool ServerUp() { return server_up; }
    int DnsStart()
    {
        ++dns_starts;
        dns_up = dns_answer == 0;
        return dns_answer;
    }
    int ServerStart()
    {
        ++server_starts;
        server_up = server_answer == 0;
        return server_answer;
    }
    void Tell(const char *half, int err)
    {
        ++tells;
        last_told = std::string(half) + " " + std::to_string(err);
    }
};

// One Start: idempotent, only the half that failed retried, a failure told once until it changes, the interface's
// absence first, and the retry armed while the page is wanted and a half is down.
void TestStart()
{
    using namespace web_portal;
    constexpr int kNotFound = 0x105;  // ESP_ERR_NOT_FOUND
    constexpr int kNoMem = 0x101;     // ESP_ERR_NO_MEM
    constexpr int kFail = -1;         // ESP_FAIL

    FakeHalves h;
    Told told;
    Check(StartHalves(h, told, kNotFound) == 0 && h.dns_starts == 1 && h.server_starts == 1 && h.tells == 0,
          "both down: both started, the DNS first, nothing told");
    Check(StartHalves(h, told, kNotFound) == 0 && h.finds == 1 && h.dns_starts == 1 && h.server_starts == 1,
          "both up: a second Start does nothing, not even a look for the interface");
    Check(!KeepRetrying(true, h.dns_up, h.server_up), "both up: the retry disarms");

    FakeHalves server_short;
    server_short.server_answer = kNoMem;
    Told told2;
    Check(StartHalves(server_short, told2, kNotFound) == kNoMem && server_short.dns_up && !server_short.server_up &&
              server_short.tells == 1 && server_short.last_told == "the setup page 257",
          "the server short of memory: its error answered and told, the DNS up");
    Check(KeepRetrying(true, server_short.dns_up, server_short.server_up), "a half down: the retry stays armed");
    Check(!KeepRetrying(false, server_short.dns_up, server_short.server_up), "after Stop, never");
    Check(StartHalves(server_short, told2, kNotFound) == kNoMem && server_short.dns_starts == 1 &&
              server_short.server_starts == 2 && server_short.tells == 1,
          "the retry starts only the server again, and the same failure is not told twice");
    server_short.server_answer = kFail;
    Check(StartHalves(server_short, told2, kNotFound) == kFail && server_short.tells == 2,
          "a different failure is told");
    server_short.server_answer = 0;
    Check(StartHalves(server_short, told2, kNotFound) == 0 && server_short.server_up && told2.server == 0 &&
              server_short.dns_starts == 1,
          "it starts at last; the DNS was never started again");
    Check(!KeepRetrying(true, server_short.dns_up, server_short.server_up), "and the retry disarms");

    FakeHalves dns_fails;
    dns_fails.dns_answer = kFail;
    Told told3;
    Check(StartHalves(dns_fails, told3, kNotFound) == kFail && dns_fails.server_up && dns_fails.tells == 1 &&
              dns_fails.last_told == "the captive DNS -1",
          "the DNS failing: its error comes first, the server still started");

    FakeHalves no_ap;
    no_ap.found = false;
    Told told4;
    Check(StartHalves(no_ap, told4, kNotFound) == kNotFound && no_ap.dns_starts == 0 && no_ap.server_starts == 0 &&
              no_ap.tells == 1,
          "no interface yet: neither half tried, told once");
    Check(StartHalves(no_ap, told4, kNotFound) == kNotFound && no_ap.tells == 1, "and not told again at the retry");
    no_ap.found = true;
    Check(StartHalves(no_ap, told4, kNotFound) == 0 && no_ap.dns_up && no_ap.server_up, "found: both start");
}

}  // namespace

int main()
{
    TestErrorStatuses();
    TestHost();
    TestWrites();
    TestQuery();
    TestSignal();
    TestWifiFailure();
    TestWifiRefusals();
    TestJoinStep();
    TestLocal();
    TestTimeDecision();
    TestDns();
    TestProbesAndPath();
    TestStart();
    std::printf("portal_logic: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
