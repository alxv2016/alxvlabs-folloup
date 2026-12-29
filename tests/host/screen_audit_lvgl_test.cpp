// The screen audit: FolloUp's screens — Home and every route folloup.cpp registers — its overlays (the Sticky, Record, the power-off
// dialog), the status line, the UI kit page (a view per glass-full as it scrolls) and the kit's overlays, built by the firmware's
// own code (components/folloup, on the live model) and the kit's host fixture (tests/host/kit_page.cpp) on LVGL's real renderer with the
// real Bitcount fonts and widgets, 480 x 800, each pixel read as the glass reads it (`OneBitWhite`). It walks each view's object
// tree and measures what a reviewer otherwise judges by eye — the ui-designer judge's measured proxies (plan: a proxy outside
// its range caps its quality dimension):
//   hierarchy    distinct type sizes on a view (at most 3, TYPOGRAPHY §17.1); each text pair's size ratio (1.0–1.5: the
//                smallest step of the 26 px scale, 30/26 ≈ 1.15, keeps to the 1.0–1.17 of TYPOGRAPHY §17.1, but the next,
//                40/30 ≈ 1.33, is a heading over body, which TYPOGRAPHY §17.2 takes to 1.43, and a pixel font steps
//                coarsely, TYPOGRAPHY §17.3) and weight order (the secondary never heavier, and at most 400 lighter: body 400 under label 700), and
//                that the pair differs by size or weight at all (both TYPOGRAPHY §17.1)
//   spacing      a pair's gap between the two texts' own font boxes (the font's height, no leading, less the cell only "p" and "q" use
//                under the baseline) in the range its larger text's size allows (LAYOUT §7.1); the pair's ink gap never more than the ink gap round its group (internal
//                ≤ external, LAYOUT §7.1), ink being the first and last inked rows of a text, or of the words a group holds
//                (of its drawn pixels when it holds none); a lone label between two blocks sits nearer one of them (the
//                nearer gap at most 0.8 of the other — 25 % apart, LAYOUT §7.3; the status bar is no block beside a title, the title being
//                the first line of the content, and a paged list's extent is its row boxes); padding, margins and gaps off DESIGN.md's
//                spacing tokens (one-offs, LAYOUT §7.5), a list view's last-page filler read out of its band's padding, and a button
//                anchored `xl` over the footer's tiles taking the page's room above it, which is no step
//   balance      distinct left edges of start-aligned words on a view (at most 3, a judgement: the margin, one inset, one nested),
//                a word its view clips — a box cut by a parent's edge, as a scrolled page's by its window — is no edge, for what shows
//                of it begins wherever the cut falls; a view with a sheet or dialog open is measured on that top layer, the screen under
//                it by its own view; words cut off by the box that holds them, at a side or under its bottom edge (none)
//   consistency  across views: a type size and weight that is no DESIGN.md role; the same pair of roles spaced the same on every
//                view, by font box (within spacing.xs); Back in one place on every screen
//   state        every focusable shows a ring when focused; no ring cut off — its outline box, focused and open for editing,
//                inside the glass and what each ancestor lets its children draw (its box, or with LV_OBJ_FLAG_OVERFLOW_VISIBLE
//                its box grown by its ext_draw_size), per side, in px; one ring drawn at once (BYTE-90 ui_probe's RingClip and
//                RingCount); every disabled control says why in words — inside it, just under
//                it, or in the words it names as its reason (widgets::LinkDisabledReason) (DESIGN → Components); a control a view's
//                top cuts is judged in the view before it, and one the bottom edge clips is judged where its own words are in view
//   medium the share of the glass a ring move changes, at most kScanMaxChanged's 15 % (STICKY_EPAPER_WAVEFORMS §3.4)
// It writes .cache/harness/proxies/ui-designer.json, a PNG of each view to build/host/audit/ and of each ringed stop to
// build/host/audit/rings/ (screen__stop_name.png, for cmp after a refactor); on the host render no stop on any screen
// or overlay reads a ring cut or a second ring. For the ux-designer judge it walks the routes the controls push from
// Home, pressing each control in turn, and writes the screens opened and the presses to reach each (at most 3 deep) to
// .cache/harness/proxies/ux-designer.json. Every metric names the screens it measured ("screens"), so the wrapper,
// .agents/skills/ui-designer/scripts/screen_audit.py, keeps for a review only the screens the change touched; the
// program itself always measures the whole product ("scope": "product"). Before the screens it measures a fixture — two
// cards, a label over a caption at two known font-box gaps, a ring a box cuts 8 px at the bottom, a disabled button
// whose reason stands 500 px above it, linked and not, a word a window cuts, which is no left edge, the frames gate's
// own failures, and each exemption of the spacing and edge measures — and stops if a font box, an ink gap, a ring, a
// reason, an edge, the gate or an exemption reads wrong. Its measures report and never fail: it exits non-zero when it
// cannot run, when the fixture misreads, or when the frames gate does — every view's PNG hashed and held against
// tests/host/approved_frames.sha, the frames the person approved; a UI layer that drifts moves a pixel and stops here
// (DESIGN → Components → The kit is the one source). The wrapper builds it alone. Every FolloUp view is drawn from the
// live model (FOLLOUP_UI_PORT §6, step 3b) over the services' stand-ins (tests/host/stand_ins/world.h): each screen's
// state is set up in the world — the card's recordings, the clock, the gauge, Wi-Fi, Gemini, the summaries — and the
// live model booted over it, so the frames are what the ported logic draws.
// host-sources: @tests/host/stand_ins/live.sources tests/host/kit_page.cpp
// Build and run: bash tests/host/run.sh screen_audit

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <set>
#include <string>
#include <dirent.h>
#include <sys/stat.h>
#include <vector>

#include "app_hooks.h"
#include "design_tokens.h"
#include "esp_err.h"
#include "kit_page.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "router/router.h"
#include "ui.h"
#include "widgets/toast.h"
#include "widgets/widgets.h"
#include "src/core/lv_obj_draw_private.h"  // lv_obj_get_ext_draw_size: how far a container lets its children draw

// FolloUp, as main's feature list installs it, with the screens it opens by route and the overlays it opens over them.
#include "../../components/app_shell/screen_home.h"
#include "../../components/folloup/auto_sleep.h"
#include "../../components/folloup/details.h"
#include "../../components/folloup/followups.h"
#include "../../components/folloup/home.h"
#include "../../components/folloup/lock_screen.h"
#include "../../components/folloup/model.h"  // the model's data types and accessors the screens read
#include "../../components/folloup/network_details.h"
#include "../../components/folloup/notes.h"
#include "../../components/folloup/power_off.h"
#include "../../components/folloup/record.h"
#include "../../components/folloup/settings.h"
#include "../../components/folloup/sticky.h"
#include "../../components/folloup/summary.h"
#include "../../components/folloup/time_page.h"
#include "../../components/folloup/todos.h"
#include "../../components/folloup/vibe.h"
#include "../../components/folloup/welcome.h"
#include "../../components/folloup/wifi.h"
#include "stand_ins/world.h"

namespace dt = design_tokens;

// --- lvgl_display, as the board's display task answers -------------------------------------------------------------------------

namespace {
lv_group_t *s_group = nullptr;
lv_indev_t *s_keys = nullptr;
}  // namespace

namespace lvgl_display {
lv_group_t *Group() { return s_group; }
void ClearGroup()
{
    lv_group_set_editing(s_group, false);
    lv_group_remove_all_objs(s_group);
}
void SetGroup(lv_group_t *group)
{
    if (group == nullptr) {
        return;
    }
    s_group = group;
    lv_indev_set_group(s_keys, group);
    lv_group_set_default(group);
}
// Lock, Unlock, AfterNextFrame, HoldInput, SleepPanel, SetOkHoldHandlers, SetUpOkChordHandler, SetOkDoublePressHandlers, SetPressGate and HoldGlass are
// the world's (tests/host/stand_ins/world.cpp), which keeps what the live model and the screens' hooks hand them.
void RequestFull() {}
void SetPartialCounting(PartialCounting) {}
void NoteTyping() {}
void SetKeyReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void SetTouchReadHook(void (*)(lv_indev_t *, lv_indev_data_t *)) {}
void PlayCue(Cue) {}
}  // namespace lvgl_display

namespace {

// --- The frame: LVGL draws into one L8 buffer the size of the glass, and each drawn area is read as the glass reads it ----------

constexpr int kW = 480, kH = 800;
uint8_t s_l8[kW * kH];
std::vector<uint8_t> s_glass(kW * kH, 1);  // 1 white, 0 black

void Flush(lv_display_t *display, const lv_area_t *a, uint8_t *)
{
    for (int y = std::max<int>(0, a->y1); y <= std::min<int>(kH - 1, a->y2); ++y) {
        for (int x = std::max<int>(0, a->x1); x <= std::min<int>(kW - 1, a->x2); ++x) {
            // The glass's own pixel for the dither: its column is 799 - y, its row x (display.cpp's ToNative).
            s_glass[y * kW + x] = lvgl_display::OneBitWhite(s_l8[y * kW + x], kH - 1 - y, x) ? 1 : 0;
        }
    }
    lv_display_flush_ready(display);
}

uint32_t s_ms = 0;
uint32_t Ticks() { return s_ms; }

void Settle()
{
    for (int i = 0; i < 6; ++i) {
        s_ms += 20;
        lv_timer_handler();
    }
    lv_obj_update_layout(lv_screen_active());
}

// Draws the active screen and the top layer in full, and returns the glass.
std::vector<uint8_t> Render()
{
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    lv_refr_now(nullptr);
    return s_glass;
}

// Draws what changed since the last draw, and returns the glass.
std::vector<uint8_t> RenderChanged()
{
    lv_refr_now(nullptr);
    return s_glass;
}

// --- PNG: one bit a pixel, deflate's stored blocks — no library ----------------------------------------------------------

uint32_t Crc(const uint8_t *p, size_t n, uint32_t crc = 0xFFFFFFFFu)
{
    for (size_t i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return crc;
}

void Be32(std::vector<uint8_t> &v, uint32_t x)
{
    v.push_back(static_cast<uint8_t>(x >> 24)); v.push_back(static_cast<uint8_t>(x >> 16));
    v.push_back(static_cast<uint8_t>(x >> 8)); v.push_back(static_cast<uint8_t>(x));
}

void Chunk(std::vector<uint8_t> &out, const char *type, const std::vector<uint8_t> &data)
{
    Be32(out, static_cast<uint32_t>(data.size()));
    std::vector<uint8_t> body(type, type + 4);
    body.insert(body.end(), data.begin(), data.end());
    out.insert(out.end(), body.begin(), body.end());
    Be32(out, ~Crc(body.data(), body.size()));
}

// SHA-256 of `data`, as hex: the frames gate's hash, the same `shasum -a 256` prints of the PNG file.
std::string Sha256Hex(const std::vector<uint8_t> &data)
{
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
        0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
        0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
        0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
        0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
        0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::vector<uint8_t> m = data;
    m.push_back(0x80);
    while (m.size() % 64 != 56) m.push_back(0);
    const uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    for (int i = 7; i >= 0; --i) m.push_back(static_cast<uint8_t>(bits >> (8 * i)));
    auto rotr = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
    for (size_t at = 0; at < m.size(); at += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = static_cast<uint32_t>(m[at + 4 * i]) << 24 | static_cast<uint32_t>(m[at + 4 * i + 1]) << 16 |
                   static_cast<uint32_t>(m[at + 4 * i + 2]) << 8 | static_cast<uint32_t>(m[at + 4 * i + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t v[8];
        for (int i = 0; i < 8; ++i) v[i] = h[i];
        for (int i = 0; i < 64; ++i) {
            const uint32_t s1 = rotr(v[4], 6) ^ rotr(v[4], 11) ^ rotr(v[4], 25);
            const uint32_t ch = (v[4] & v[5]) ^ (~v[4] & v[6]);
            const uint32_t t1 = v[7] + s1 + ch + k[i] + w[i];
            const uint32_t s0 = rotr(v[0], 2) ^ rotr(v[0], 13) ^ rotr(v[0], 22);
            const uint32_t maj = (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]);
            const uint32_t t2 = s0 + maj;
            v[7] = v[6]; v[6] = v[5]; v[5] = v[4]; v[4] = v[3] + t1; v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; ++i) h[i] += v[i];
    }
    char hex[65];
    for (int i = 0; i < 8; ++i) std::snprintf(hex + 8 * i, 9, "%08x", h[i]);
    return hex;
}

// Writes the glass as a one-bit PNG and returns the file's SHA-256: the frames gate's hash of the view.
std::string SavePng(const std::string &path, const std::vector<uint8_t> &glass)
{
    std::vector<uint8_t> raw;
    for (int y = 0; y < kH; ++y) {
        raw.push_back(0);  // no filter
        for (int x = 0; x < kW; x += 8) {
            uint8_t byte = 0;
            for (int b = 0; b < 8; ++b) {
                byte = static_cast<uint8_t>(byte | (glass[y * kW + x + b] << (7 - b)));
            }
            raw.push_back(byte);
        }
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (size_t at = 0; at < raw.size(); at += 65535) {
        const size_t n = std::min<size_t>(65535, raw.size() - at);
        z.push_back(at + n == raw.size() ? 1 : 0);
        z.push_back(static_cast<uint8_t>(n)); z.push_back(static_cast<uint8_t>(n >> 8));
        z.push_back(static_cast<uint8_t>(~n)); z.push_back(static_cast<uint8_t>(~n >> 8));
        z.insert(z.end(), raw.begin() + static_cast<long>(at), raw.begin() + static_cast<long>(at + n));
    }
    for (uint8_t c : raw) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    Be32(z, (b << 16) | a);
    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::vector<uint8_t> ihdr;
    Be32(ihdr, kW); Be32(ihdr, kH);
    ihdr.insert(ihdr.end(), {1, 0, 0, 0, 0});  // one bit, greyscale
    Chunk(png, "IHDR", ihdr);
    Chunk(png, "IDAT", z);
    Chunk(png, "IEND", {});
    if (FILE *f = std::fopen(path.c_str(), "wb")) {
        std::fwrite(png.data(), 1, png.size(), f);
        std::fclose(f);
    }
    return Sha256Hex(png);
}

// --- Boxes and what the glass shows of an object ------------------------------------------------------------------------

struct Box {
    int x1 = 0, y1 = 0, x2 = -1, y2 = -1;
    bool Empty() const { return x2 < x1 || y2 < y1; }
    int W() const { return x2 - x1 + 1; }
};

Box Coords(lv_obj_t *o)
{
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    return {a.x1, a.y1, a.x2, a.y2};
}

Box Meet(Box a, Box b)
{
    return {std::max(a.x1, b.x1), std::max(a.y1, b.y1), std::min(a.x2, b.x2), std::min(a.y2, b.y2)};
}

Box Join(Box a, Box b)
{
    if (a.Empty()) return b;
    if (b.Empty()) return a;
    return {std::min(a.x1, b.x1), std::min(a.y1, b.y1), std::max(a.x2, b.x2), std::max(a.y2, b.y2)};
}

bool OverlapX(Box a, Box b) { return std::min(a.x2, b.x2) >= std::max(a.x1, b.x1); }

bool Hidden(lv_obj_t *o)
{
    for (; o != nullptr; o = lv_obj_get_parent(o)) {
        if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) {
            return true;
        }
    }
    return false;
}

// The part of an object on the glass: its box, cut by every ancestor that clips its children.
Box OnGlass(lv_obj_t *o)
{
    Box b = Meet(Coords(o), {0, 0, kW - 1, kH - 1});
    for (lv_obj_t *p = lv_obj_get_parent(o); p != nullptr && !b.Empty(); p = lv_obj_get_parent(p)) {
        if (!lv_obj_has_flag(p, LV_OBJ_FLAG_OVERFLOW_VISIBLE)) {
            b = Meet(b, Coords(p));
        }
    }
    return b;
}

// The box round the pixels inside `area` where `a` and `b` differ (b empty: round a's black pixels).
Box InkBox(const std::vector<uint8_t> &a, const std::vector<uint8_t> *b, Box area)
{
    Box k{9999, 9999, -1, -1};
    for (int y = area.y1; y <= area.y2; ++y) {
        for (int x = area.x1; x <= area.x2; ++x) {
            const int i = y * kW + x;
            if (b != nullptr ? a[i] != (*b)[i] : a[i] == 0) {
                k.x1 = std::min(k.x1, x); k.y1 = std::min(k.y1, y);
                k.x2 = std::max(k.x2, x); k.y2 = std::max(k.y2, y);
            }
        }
    }
    return k.x2 < 0 ? Box{} : k;
}

int Changed(const std::vector<uint8_t> &a, const std::vector<uint8_t> &b)
{
    int n = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        n += a[i] != b[i];
    }
    return n;
}

// --- Type: which size and weight a label's font is, and its DESIGN.md role -----------------------------------------------

struct Face {
    int size = 0, weight = 0;
};
std::map<const lv_font_t *, Face> s_faces;

void MapFaces()
{
    for (int size : {26, 30, 40, 50, 60, 70, 80, 100, 120, 160}) {
        for (int weight : {400, 600, 700}) {
            if (const lv_font_t *f = ui::Bitcount(static_cast<int16_t>(size), static_cast<int16_t>(weight))) {
                s_faces[f] = {size, weight};
            }
        }
    }
}

std::string RoleOf(Face f)
{
    struct R { int size, weight; const char *name; };
    // The roles as the token header sets them, so a role moved to another face follows.
    static const R kRoles[] = {{dt::kTypographyHero.size_px, dt::kTypographyHero.weight, "hero"},
                               {dt::kTypographyDisplay.size_px, dt::kTypographyDisplay.weight, "display"},
                               {dt::kTypographyHeadline.size_px, dt::kTypographyHeadline.weight, "headline"},
                               {dt::kTypographyBody.size_px, dt::kTypographyBody.weight, "body"},
                               {dt::kTypographyLabel.size_px, dt::kTypographyLabel.weight, "label"},
                               {dt::kTypographyTitle.size_px, dt::kTypographyTitle.weight, "title"},
                               {dt::kTypographyCaption.size_px, dt::kTypographyCaption.weight, "caption"},
                               {dt::kTypographyCaptionStrong.size_px, dt::kTypographyCaptionStrong.weight, "caption-strong"},
                               {dt::kTypographyCaptionRegular.size_px, dt::kTypographyCaptionRegular.weight, "caption-regular"},
                               // `lock-clock` (DESIGN → Components → The kit → Lock screen): the one use of scale-160-bold, the lock screen's figures.
                               {dt::kTypographyScale160Bold.size_px, dt::kTypographyScale160Bold.weight, "lock-clock"}};
    for (const R &r : kRoles) {
        if (r.size == f.size && r.weight == f.weight) {
            return r.name;
        }
    }
    return "scale-" + std::to_string(f.size) + "-" + std::to_string(f.weight);
}

bool IsRole(Face f) { return RoleOf(f).rfind("scale-", 0) != 0; }

// --- A view's objects, as measured ------------------------------------------------------------------------------------------

struct Node {
    lv_obj_t *obj = nullptr;
    bool text = false;   // a label in a Bitcount face, with words
    Face face;
    std::string words;
    Box glass;           // on the glass
    Box ink;             // a text's ink; anything else, its black pixels
    Box font;            // a text's font box: its lines at the font's own height, no leading
    Box held;            // the ink of every text in it, itself included
};

struct Metric {
    std::string dimension, name;
    double value = 0, lo = 0, hi = 0;
    bool ok = true;
    std::string where;
    std::set<std::string> screens;  // the screens it measured: a review keeps only those its change touched
};

std::vector<Metric> s_metrics;
std::string s_screen;  // the screen being measured: a view's name without its page, " p2"

// A view's screen: "kit p3" is the kit's.
std::string ScreenOf(const std::string &view)
{
    const size_t at = view.rfind(" p");
    const bool page = at != std::string::npos && at + 2 < view.size() &&
                      std::all_of(view.begin() + static_cast<long>(at + 2), view.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
    return page ? view.substr(0, at) : view;
}

std::string Short(const std::string &s)
{
    std::string t = s.substr(0, s.find('\n'));
    return t.size() > 28 ? t.substr(0, 26) + "…" : t;
}

void Add(const std::string &dimension, const std::string &name, double value, double lo, double hi, const std::string &where,
         const std::set<std::string> &screens = {})
{
    Metric m;
    m.dimension = dimension; m.name = name; m.value = value; m.lo = lo; m.hi = hi;
    m.ok = value >= lo - 1e-9 && value <= hi + 1e-9;
    m.where = where;
    m.screens = screens.empty() && !s_screen.empty() ? std::set<std::string>{s_screen} : screens;
    s_metrics.push_back(m);
}

struct View {
    std::string name;
    std::vector<uint8_t> frame, bare;  // the glass, and the glass with every text's ink taken away
    std::map<lv_obj_t *, Node> nodes;
    std::vector<lv_obj_t *> order;     // depth first
};

bool IsText(lv_obj_t *o, Face *face)
{
    if (!lv_obj_check_type(o, &lv_label_class)) {
        return false;
    }
    const auto it = s_faces.find(lv_obj_get_style_text_font(o, LV_PART_MAIN));
    const char *t = lv_label_get_text(o);
    if (it == s_faces.end() || t == nullptr) {
        return false;
    }
    bool words = false;
    for (const char *c = t; *c != '\0'; ++c) {
        words = words || (static_cast<unsigned char>(*c) > ' ');
    }
    *face = it->second;
    return words;
}

void Collect(lv_obj_t *o, std::vector<lv_obj_t *> &out)
{
    out.push_back(o);
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); ++i) {
        Collect(lv_obj_get_child(o, static_cast<int32_t>(i)), out);
    }
}

std::vector<lv_obj_t *> AllObjects()
{
    std::vector<lv_obj_t *> all;
    Collect(lv_screen_active(), all);
    Collect(lv_layer_top(), all);
    return all;
}

// A label's font box: its content's top to the last line's foot, each line the font's own height — the label's padding (the
// leading ui::FitLineBox adds) left out.
Box FontBox(lv_obj_t *o)
{
    lv_area_t c;
    lv_obj_get_content_coords(o, &c);
    const int32_t h = lv_obj_get_self_height(o);  // a label's: its lines, at the font's height and its line space
    return {c.x1, c.y1, c.x2, std::min<int32_t>(c.y2, c.y1 + h - 1)};
}

// The glass, and the glass with every label's text drawn clear: their difference is each text's ink.
void DrawFrames(View &v)
{
    v.frame = Render();
    std::vector<std::pair<lv_obj_t *, lv_style_value_t>> kept;
    std::vector<lv_obj_t *> labels;
    for (lv_obj_t *o : AllObjects()) {
        if (lv_obj_check_type(o, &lv_label_class)) {
            lv_style_value_t value;
            if (lv_obj_get_local_style_prop(o, LV_STYLE_TEXT_OPA, &value, 0) == LV_STYLE_RES_FOUND) {
                kept.push_back({o, value});
            }
            labels.push_back(o);
            lv_obj_set_style_text_opa(o, LV_OPA_TRANSP, 0);
        }
    }
    v.bare = Render();
    for (lv_obj_t *o : labels) {
        lv_obj_remove_local_style_prop(o, LV_STYLE_TEXT_OPA, 0);
    }
    for (const auto &k : kept) {
        lv_obj_set_local_style_prop(k.first, LV_STYLE_TEXT_OPA, k.second, 0);
    }
    Render();
}

// An overlay — a floating child of the screen, as a dialog's catcher, or anything on the top layer — draws over the page:
// its opaque surfaces, with where each stands in the drawing order.
std::vector<std::pair<size_t, Box>> Covers(const std::vector<lv_obj_t *> &all)
{
    std::vector<std::pair<size_t, Box>> covers;
    for (size_t i = 0; i < all.size(); ++i) {
        bool overlay = false;
        for (lv_obj_t *p = all[i]; p != nullptr && !overlay; p = lv_obj_get_parent(p)) {
            lv_obj_t *up = lv_obj_get_parent(p);
            overlay = (up == lv_layer_top()) || (up == lv_screen_active() && lv_obj_has_flag(p, LV_OBJ_FLAG_FLOATING));
        }
        if (overlay && !Hidden(all[i]) && lv_obj_get_style_bg_opa(all[i], LV_PART_MAIN) >= LV_OPA_COVER) covers.push_back({i, OnGlass(all[i])});
    }
    return covers;
}

// Whether an overlay drawn after the object, and not its own ancestor, covers it: its ink there is the overlay's.
bool Covered(const std::vector<lv_obj_t *> &all, const std::vector<std::pair<size_t, Box>> &covers, size_t i, Box glass)
{
    for (const auto &[at, box] : covers) {
        bool under = at > i;
        for (lv_obj_t *c = all[at]; c != nullptr && under; c = lv_obj_get_parent(c)) under = c != all[i];
        if (under && !Meet(glass, box).Empty()) return true;
    }
    return false;
}

// One object as the glass shows it: its box, and a text's words, font box and ink, or anything else's black pixels.
Node MeasureNode(const View &v, lv_obj_t *o)
{
    Node n;
    n.obj = o;
    n.glass = OnGlass(o);
    n.text = IsText(o, &n.face);
    if (n.text) {
        n.words = lv_label_get_text(o);
        n.font = FontBox(o);
        n.ink = InkBox(v.frame, &v.bare, n.glass);
        n.text = !n.ink.Empty();  // drawn under something, or clear
    } else {
        n.ink = InkBox(v.frame, nullptr, n.glass);
    }
    return n;
}

void Capture(View &v)
{
    DrawFrames(v);
    v.order.clear();
    v.nodes.clear();
    const std::vector<lv_obj_t *> all = AllObjects();
    const std::vector<std::pair<size_t, Box>> covers = Covers(all);
    for (size_t i = 0; i < all.size(); ++i) {
        const Box glass = OnGlass(all[i]);
        if (Hidden(all[i]) || glass.Empty() || Covered(all, covers, i, glass)) continue;
        v.nodes[all[i]] = MeasureNode(v, all[i]);
        v.order.push_back(all[i]);
    }
    for (lv_obj_t *o : v.order) {  // each object holds the ink of every text in it
        const Node &n = v.nodes[o];
        if (!n.text) continue;
        for (lv_obj_t *p = o; p != nullptr; p = lv_obj_get_parent(p)) {
            const auto it = v.nodes.find(p);
            if (it != v.nodes.end()) it->second.held = Join(it->second.held, n.ink);
        }
    }
}

// What a group shows for spacing: the ink of the words it holds, or its drawn pixels when it holds none (LAYOUT §7.1).
Box GroupInk(const Node &n) { return n.held.Empty() ? n.ink : n.held; }

// A dialog's box: a surface that floats (ui::AddOffset at Elevation::kFloating). Its title is a modal's, which stands alone.
lv_event_cb_t s_offset_cb = nullptr;
void FindOffsetCb()
{
    lv_obj_t *probe = lv_obj_create(lv_screen_active());
    ui::AddOffset(probe, ui::Elevation::kFloating, ui::OffsetSide::kBottomRight);
    if (lv_obj_get_event_count(probe) > 0) s_offset_cb = lv_event_dsc_get_cb(lv_obj_get_event_dsc(probe, 0));
    lv_obj_delete(probe);
}

bool Floating(lv_obj_t *o)
{
    for (uint32_t i = 0; s_offset_cb != nullptr && i < lv_obj_get_event_count(o); ++i) {
        lv_event_dsc_t *dsc = lv_obj_get_event_dsc(o, i);
        const uintptr_t packed = reinterpret_cast<uintptr_t>(lv_event_dsc_get_user_data(dsc));
        if (lv_event_dsc_get_cb(dsc) == s_offset_cb && (packed & 0xFF) == static_cast<uint8_t>(ui::Elevation::kFloating)) return true;
    }
    return false;
}

// The pair gap a pair's larger text allows, between the two font boxes (the upper's less its p/q cell, ui::PqCell): about 0.3–0.5 em of the larger text, rounded to the
// spacing scale, never under 8 (LAYOUT §7.1); a modal's title over its message up to spacing.xl, as it stands alone. LAYOUT
// sets no numbers, so these are the approved pair tokens — pair-sm 8, pair-md 16, pair-lg 24, pair-xl 32 — on the scale's
// steps until the token header names them.
struct PairRange {
    int lo, hi;
    const char *tokens;
};

PairRange PairRangeFor(int larger, bool modal)
{
    // The smallest text is 26 px, 8 to 13 px by the rule, so a pair of captions and a label over one both take the first range.
    PairRange r = larger <= 30 ? PairRange{dt::kSpacingSm, dt::kSpacingMd, "pair-sm to pair-md"}
                  : larger <= 40 ? PairRange{dt::kSpacingMd, dt::kSpacingMd, "pair-md"}
                                 : PairRange{dt::kSpacingLg, dt::kSpacingLg, "pair-lg"};
    if (modal && r.hi < dt::kSpacingXl) {
        r.hi = dt::kSpacingXl;
        r.tokens = r.lo == dt::kSpacingSm ? "pair-sm to pair-xl" : "pair-md to pair-xl";
    }
    return r;
}

const Node *Seen(const View &v, lv_obj_t *o)
{
    const auto it = v.nodes.find(o);
    return it == v.nodes.end() || it->second.ink.Empty() ? nullptr : &it->second;
}

// The children of `o` the glass shows, in order, laid out (no floating one).
std::vector<const Node *> Kids(const View &v, lv_obj_t *o)
{
    std::vector<const Node *> kids;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); ++i) {
        lv_obj_t *c = lv_obj_get_child(o, static_cast<int32_t>(i));
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_FLOATING)) {
            continue;
        }
        if (const Node *n = Seen(v, c)) {
            kids.push_back(n);
        }
    }
    return kids;
}

// The first words in an object, to name it in a finding.
std::string Name(lv_obj_t *o)
{
    std::vector<lv_obj_t *> all;
    Collect(o, all);
    for (lv_obj_t *c : all) {
        Face f;
        if (IsText(c, &f)) {
            return "'" + Short(lv_label_get_text(c)) + "'";
        }
    }
    const Box b = Coords(o);
    return std::string(lv_obj_check_type(o, &lv_button_class) ? "a button" : "an object") + " at " + std::to_string(b.x1) + ", " +
           std::to_string(b.y1);
}

// A screen-level object — the screen, the top layer, or a column directly on either: what holds blocks, not a component.
bool PageLevel(lv_obj_t *o)
{
    lv_obj_t *p = lv_obj_get_parent(o);
    return p == nullptr || lv_obj_get_parent(p) == nullptr || lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE);
}

int GapBetween(Box above, Box below) { return below.y1 - above.y2 - 1; }

std::string Join(const std::vector<std::string> &items, size_t most = 3)
{
    std::string s;
    for (size_t i = 0; i < items.size() && i < most; ++i) {
        s += (i ? "; " : "") + items[i];
    }
    if (items.size() > most) {
        s += "; +" + std::to_string(items.size() - most) + " more";
    }
    return s;
}

// --- The checks of one view ---------------------------------------------------------------------------------------------------

struct PairSeen {
    std::string roles;
    int gap;  // between the font boxes, less the upper's p/q cell
};
std::vector<std::pair<std::string, PairSeen>> s_pairs_seen;  // view, pair — for the spread across views
std::map<std::string, std::string> s_off_role;                 // "size/weight in view" -> its screen

void CheckType(View &v)
{
    std::set<int> sizes;
    std::vector<std::string> named;
    for (lv_obj_t *o : v.order) {
        const Node &n = v.nodes[o];
        if (!n.text) continue;
        if (!IsRole(n.face)) {
            s_off_role.emplace(RoleOf(n.face) + " '" + Short(n.words) + "' in " + v.name, ScreenOf(v.name));
        }
        if (sizes.insert(n.face.size).second) {
            named.push_back(std::to_string(n.face.size) + " px '" + Short(n.words) + "'");
        }
    }
    if (!sizes.empty()) {
        Add("hierarchy", "type sizes on the view", static_cast<double>(sizes.size()), 1, 3, v.name + ": " + Join(named, 4));
    }
}

// A pair: two texts one over the other in one component (not the page's own column). Its gap is glued — set between the
// font boxes, in its larger text's range, and checked by ink; the ink gap round the component, or round the two texts where
// the component holds more, is spaced, and never less than the pair's (LAYOUT §7.1).
struct PairWorst {
    double ratio = 0, order = -1000, contrast = 1, glue = 0;
    std::string ratio_at, order_at, contrast_at, glue_at;
    bool glue_seen = false;
};
struct BoxWorst {
    int gap = 0, off = -1;
    PairRange range{};
    std::string at;
};
struct PairFindings {
    std::map<std::string, PairWorst> worst;    // by roles
    std::map<std::string, BoxWorst> box_worst;  // by roles, a modal's title apart
};

// The pair's type: its size ratio, the secondary never heavier, and a difference by size or weight at all.
void NoteType(PairWorst &w, const Node &a, const Node &b, const std::string &at)
{
    const double ratio = static_cast<double>(std::max(a.face.size, b.face.size)) / std::min(a.face.size, b.face.size);
    if (ratio > w.ratio) { w.ratio = ratio; w.ratio_at = at; }
    // The primary is the larger text, or the upper of two the same size: a key over its value, an eyebrow over its
    // items, gives way by size, and must not then stand heavier (TYPOGRAPHY §17.2).
    const Node &primary = a.face.size >= b.face.size ? a : b, &secondary = &primary == &a ? b : a;
    const double order = secondary.face.weight - primary.face.weight;
    if (order > w.order) { w.order = order; w.order_at = at; }
    const double contrast = (a.face.size != b.face.size || a.face.weight != b.face.weight) ? 1 : 0;
    if (contrast < w.contrast || w.contrast_at.empty()) { w.contrast = contrast; w.contrast_at = at; }
}

// The gap from a group's box to the blocks beside it in `around`, the nearer one; 1 << 20 when nothing is above or below.
// `beside` counts a block above or below that shares no column with the group.
int GapAround(const std::vector<const Node *> &around, size_t first, size_t last, Box group, bool beside = false)
{
    int gap = 1 << 20;
    if (first > 0) {
        const Box prev = GroupInk(*around[first - 1]);
        if (!prev.Empty() && prev.y2 < group.y1 && (beside || OverlapX(prev, group))) gap = std::min(gap, GapBetween(prev, group));
    }
    if (last + 1 < around.size()) {
        const Box next = GroupInk(*around[last + 1]);
        if (!next.Empty() && next.y1 > group.y2 && (beside || OverlapX(next, group))) gap = std::min(gap, GapBetween(group, next));
    }
    return gap;
}

// The ink gap round the pair's group: the component when it holds only the pair, lifted while its parent holds only it;
// else the two texts among the component's other children, or the component among its own neighbours.
int GroupGap(View &v, lv_obj_t *p, const std::vector<const Node *> &kids, size_t i)
{
    const Node &a = *kids[i], &b = *kids[i + 1];
    if (kids.size() == 2) {
        lv_obj_t *unit = p;
        while (!PageLevel(unit) && Kids(v, lv_obj_get_parent(unit)).size() == 1) unit = lv_obj_get_parent(unit);
        const std::vector<const Node *> around = Kids(v, lv_obj_get_parent(unit));
        size_t at = 0;
        for (size_t k = 0; k < around.size(); ++k) if (around[k]->obj == unit) at = k;
        return GapAround(around, at, at, GroupInk(v.nodes[unit]));
    }
    int gap = GapAround(kids, i, i + 1, Join(a.ink, b.ink));
    if (gap == (1 << 20) && !PageLevel(p)) {
        // The two texts share the component with something beside them: the component's own neighbours space it.
        const std::vector<const Node *> outer = Kids(v, lv_obj_get_parent(p));
        for (size_t k = 0; k < outer.size(); ++k) {
            if (outer[k]->obj == p) gap = std::min(gap, GapAround(outer, k, k, GroupInk(v.nodes[p]), true));
        }
    }
    return gap;
}

// One pair, `kids[i]` over `kids[i + 1]` in `p`: its type, its gap by font box (less the upper text's p/q cell) against its range,
// its gap against its group's, and the gap kept for the spread across views.
void NotePair(View &v, lv_obj_t *p, const std::vector<const Node *> &kids, size_t i, PairFindings &found)
{
    const Node &a = *kids[i], &b = *kids[i + 1];
    const std::string roles = RoleOf(a.face) + "/" + RoleOf(b.face);
    const std::string at = "'" + Short(a.words) + "' over '" + Short(b.words) + "'";
    PairWorst &w = found.worst[roles];
    NoteType(w, a, b, at);
    // The pair's gap by font box, less the cell under the upper text only "p" and "q" use, against its larger text's range: the
    // worst outside, else the first seen.
    const int pair_gap = GapBetween(a.ink, b.ink);
    const int box_gap = GapBetween(a.font, b.font) + ui::PqCell(lv_obj_get_style_text_font(a.obj, LV_PART_MAIN));
    const bool modal = i == 0 && Floating(p);
    const PairRange range = PairRangeFor(std::max(a.face.size, b.face.size), modal);
    const int off = box_gap < range.lo ? range.lo - box_gap : box_gap > range.hi ? box_gap - range.hi : 0;
    BoxWorst &bw = found.box_worst[roles + (modal ? " in a modal" : "")];
    if (off > bw.off) {
        bw = {box_gap, off, range, at + ": " + std::to_string(box_gap) + " px by font box, " + std::to_string(pair_gap) + " px by ink"};
    }
    // A title over a wrapped text may take a step more than a label over its one line (LAYOUT §7.1): spread apart.
    const bool wrapped = b.font.y2 - b.font.y1 + 1 > lv_font_get_line_height(lv_obj_get_style_text_font(b.obj, LV_PART_MAIN));
    s_pairs_seen.push_back({v.name, {roles + (wrapped ? " over wrapped lines" : ""), box_gap}});
    const int group_gap = GroupGap(v, p, kids, i);
    if (group_gap != (1 << 20) && group_gap > 0) {
        const double glue = static_cast<double>(pair_gap) / group_gap;
        if (!w.glue_seen || glue > w.glue) {
            w.glue = glue; w.glue_seen = true;
            w.glue_at = at + ": " + std::to_string(pair_gap) + " px inside, " + std::to_string(group_gap) + " px round, by ink";
        }
    }
}

void CheckPairs(View &v)
{
    PairFindings found;
    for (lv_obj_t *p : v.order) {
        if (PageLevel(p) || v.nodes[p].text) continue;
        const std::vector<const Node *> kids = Kids(v, p);
        for (size_t i = 0; i + 1 < kids.size(); ++i) {
            const Node &a = *kids[i], &b = *kids[i + 1];
            if (a.text && b.text && b.ink.y1 > a.ink.y2 && OverlapX(a.glass, b.glass)) NotePair(v, p, kids, i, found);
        }
    }
    for (const auto &[roles, w] : found.worst) {
        Add("hierarchy", "pair size ratio " + roles, w.ratio, 1.0, 1.5, v.name + ": " + w.ratio_at);
        Add("hierarchy", "pair weight order " + roles + " (secondary − primary)", w.order, -400, 0, v.name + ": " + w.order_at);
        Add("hierarchy", "pair differs by size or weight " + roles, w.contrast, 1, 1, v.name + ": " + w.contrast_at);
        if (w.glue_seen) Add("spacing", "pair gap / group gap by ink " + roles, w.glue, 0, 1, v.name + ": " + w.glue_at);
    }
    for (const auto &[key, bw] : found.box_worst) {
        Add("spacing", "pair gap by font box " + key + " (" + bw.range.tokens + ")", bw.gap, bw.range.lo, bw.range.hi,
            v.name + ": " + bw.at);
    }
}

// What a block shows for spacing is its ink, but a paged list shows the boxes its rows stand in: the row a person aims at is its whole 64 px box, so the gap
// to a block beside a list is read from the rows' boxes (DESIGN → Layout → Spacing; LAYOUT §7.3). A block with no list in it is its ink.
Box SpacingExtent(const View &v, const Node &n)
{
    Box box{};
    bool any = false;
    std::vector<lv_obj_t *> all;
    Collect(n.obj, all);
    for (lv_obj_t *c : all) {
        if (c == n.obj || Hidden(c) || !lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) || !v.nodes.count(c)) continue;
        // Only the rows of a list: a clickable control standing inside a scrollable ancestor (below `n`) is read as a
        // row of a paged list's band, the only scrollable the kit puts controls in (widgets::ListView's band, and
        // widgets::SectionView's). A heuristic: a control in any other scrolling box would count too, so a block that
        // holds one is measured by its controls' boxes rather than its ink.
        bool in_band = false;
        for (lv_obj_t *p = lv_obj_get_parent(c); p != nullptr && p != n.obj; p = lv_obj_get_parent(p)) in_band = in_band || lv_obj_has_flag(p, LV_OBJ_FLAG_SCROLLABLE);
        if (!in_band) continue;
        box = any ? Join(box, Coords(c)) : Coords(c);
        any = true;
    }
    return any ? box : n.ink;
}

// A label alone between two blocks in a column belongs to the nearer: the two gaps 25 % apart at least. The status bar is the device's own, no block of the page's
// content: the title is the first line of the content, and no label is read against the bar (DESIGN → Layout → Regions).
void CheckProximity(View &v)
{
    double worst = -1;
    std::vector<std::string> where;
    for (lv_obj_t *p : v.order) {
        if (v.nodes[p].text) continue;
        const lv_flex_flow_t flow = lv_obj_get_style_flex_flow(p, LV_PART_MAIN);
        if (lv_obj_get_style_layout(p, LV_PART_MAIN) != LV_LAYOUT_FLEX || (flow != LV_FLEX_FLOW_COLUMN && flow != LV_FLEX_FLOW_COLUMN_WRAP)) continue;
        const std::vector<const Node *> kids = Kids(v, p);
        for (size_t i = 1; i + 1 < kids.size(); ++i) {
            const Node &prev = *kids[i - 1], &l = *kids[i], &next = *kids[i + 1];
            if (!l.text || prev.text || next.text) continue;
            if (prev.glass.y2 < dt::kSpacingStatusBar) continue;
            const int above = GapBetween(SpacingExtent(v, prev), l.ink), below = GapBetween(l.ink, SpacingExtent(v, next));
            if (above <= 0 || below <= 0) continue;
            const double r = static_cast<double>(std::min(above, below)) / std::max(above, below);
            if (r > 0.8) where.push_back("'" + Short(l.words) + "' " + std::to_string(above) + " px below a block, " + std::to_string(below) + " px above the next");
            worst = std::max(worst, r);
        }
    }
    if (worst >= 0) {
        Add("spacing", "lone label nearer one neighbour (nearer gap / farther)", worst, 0, 0.8,
            v.name + ": " + (where.empty() ? std::string("every lone label sits nearer one block") : Join(where)));
    }
}

// Padding, margins and gaps from DESIGN.md's spacing tokens only: the ladder, and the named component spacings.
bool OnScale(int px)
{
    static const std::set<int> kScale = {0, dt::kSpacingXs, dt::kSpacingSm, dt::kSpacingMd, dt::kSpacingLg, dt::kSpacingXl,
                                         dt::kSpacing2xl, dt::kSpacingEdge, dt::kSpacingFocusOffset, dt::kSpacingCardInset,
                                         dt::kSpacingKeyGap, dt::kSpacingStepGap, dt::kSpacingOverlayOffset};
    return px <= dt::kSpacingStrokeDefault || kScale.count(px) != 0;  // 3 px and under: a stroke's detail, not spacing
}

// A button anchored `xl` over the footer's tiles takes the page's room above it: a button in a column whose foot stands `xl` over where the footer's tiles begin
// (widgets::FooterTilesTop, the one place the kit gives that Y). Its gap is what the content leaves, not a step (DESIGN → Layout → Spacing).
bool IsAnchored(bool column, lv_obj_t *next, Box b)
{
    return column && lv_obj_check_type(next, &lv_button_class) && b.y2 + 1 + dt::kSpacingXl == widgets::FooterTilesTop(kH);
}

void CheckOneOffs(View &v)
{
    std::map<std::string, std::string> found;  // "28 px gap" -> where
    auto note = [&](int px, const std::string &what, lv_obj_t *o, int edge = 0) {
        if (OnScale(px) || (edge > 0 && OnScale(px + edge))) return;
        const std::string key = std::to_string(px) + " px " + what;
        if (!found.count(key)) found[key] = key + " at " + Name(o);
    };
    for (lv_obj_t *o : v.order) {
        const bool label = lv_obj_check_type(o, &lv_label_class);
        const int border = lv_obj_get_style_border_width(o, LV_PART_MAIN);
        const std::vector<const Node *> kids = Kids(v, o);
        const bool room = lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE);
        // A list view's band pads its last page out to a whole page's height (widgets::ListViewSpare), and a section
        // view's its last position (widgets::SectionViewSpare): that filler is the view's room, not a gap, so the
        // bottom padding is read without it — the designed `spacing.sm` alone.
        const int filler = static_cast<int>(widgets::ListViewSpare(o) + widgets::SectionViewSpare(o));
        const int pads[4] = {lv_obj_get_style_pad_top(o, LV_PART_MAIN),
                             lv_obj_get_style_pad_bottom(o, LV_PART_MAIN) - filler,
                             lv_obj_get_style_pad_left(o, LV_PART_MAIN), lv_obj_get_style_pad_right(o, LV_PART_MAIN)};
        static const char *const kSides[4] = {"padding top", "padding bottom", "padding left", "padding right"};
        const lv_border_side_t sides = lv_obj_get_style_border_side(o, LV_PART_MAIN);
        static const lv_border_side_t kSideBits[4] = {LV_BORDER_SIDE_TOP, LV_BORDER_SIDE_BOTTOM, LV_BORDER_SIDE_LEFT, LV_BORDER_SIDE_RIGHT};
        for (int s = 0; s < 4; ++s) {
            if (label ? pads[s] > dt::kSpacingSm : (!kids.empty() && pads[s] > 0 && !(room && pads[s] > dt::kSpacingTarget))) {
                // A label's padding up to 8 is its line box's leading (ui::FitLineBox). A box's inset is on the scale as its
                // padding or as the padding with the stroke it sits inside (13 inside a 3 px edge is the 16 the eye sees).
                note(pads[s], kSides[s], o, (sides & kSideBits[s]) != 0 ? border : 0);
            }
        }
        const int margins[4] = {lv_obj_get_style_margin_top(o, LV_PART_MAIN), lv_obj_get_style_margin_bottom(o, LV_PART_MAIN),
                                lv_obj_get_style_margin_left(o, LV_PART_MAIN), lv_obj_get_style_margin_right(o, LV_PART_MAIN)};
        static const char *const kMargins[4] = {"margin top", "margin bottom", "margin left", "margin right"};
        for (int s = 0; s < 4; ++s) {
            if (margins[s] != 0) note(margins[s], kMargins[s], o);
        }
        if (lv_obj_get_style_layout(o, LV_PART_MAIN) != LV_LAYOUT_FLEX || kids.size() < 2) continue;
        const lv_flex_flow_t flow = lv_obj_get_style_flex_flow(o, LV_PART_MAIN);
        const bool column = flow == LV_FLEX_FLOW_COLUMN || flow == LV_FLEX_FLOW_COLUMN_WRAP;
        note(column ? lv_obj_get_style_pad_row(o, LV_PART_MAIN) : lv_obj_get_style_pad_column(o, LV_PART_MAIN),
             column ? "row gap" : "column gap", o);
        for (size_t i = 0; i + 1 < kids.size(); ++i) {
            const Box a = Coords(kids[i]->obj), b = Coords(kids[i + 1]->obj);
            const int gap = column ? b.y1 - a.y2 - 1 : b.x1 - a.x2 - 1;
            // Past a footer's height a gap is placement — a sheet set at the glass's foot — not spacing between blocks.
            // A button anchored `xl` over the footer's tiles takes the page's room above it: the gap is what the content leaves, not a step (DESIGN → Layout → Spacing).
            if (!IsAnchored(column, kids[i + 1]->obj, b) && gap > 0 && gap <= dt::kSpacingFooter && (column ? b.y1 > a.y2 : b.x1 > a.x2)) {
                note(gap, column ? "between blocks, above" : "between blocks, before", kids[i + 1]->obj);
            }
        }
    }
    std::vector<std::string> where;
    for (const auto &f : found) where.push_back(f.second);
    Add("spacing", "spacing values off the token scale", static_cast<double>(found.size()), 0, 0,
        v.name + ": " + (where.empty() ? std::string("none") : Join(where, 4)));
}

// Whether the view clips a word: its box is not whole inside what an ancestor lets it show (or the glass). A scrolled page's window cuts
// the words at its top and foot wherever the content falls, so what shows of such a word begins at the cut and is no edge of the layout.
bool ClippedByView(const Node &n, lv_obj_t *o)
{
    const Box whole = Coords(o);
    return !(whole.x1 >= n.glass.x1 && whole.x2 <= n.glass.x2 && whole.y1 >= n.glass.y1 && whole.y2 <= n.glass.y2);
}

// The left edges of the start-aligned words on a view, each with the first word that stands there, in order: a label at its parent's
// content edge, not centred, not set to the right, and not clipped by the view (a clipped word shows only what the cut leaves).
std::vector<std::string> LeftEdges(const View &v)
{
    std::vector<int> lefts;
    std::map<int, std::string> first;
    // A view with a sheet or a dialog open reads the layer on top: the screen under it is measured by its own view (DESIGN → Layout → Regions).
    auto in_overlay = [](lv_obj_t *o) {
        for (lv_obj_t *p = o; p != nullptr; p = lv_obj_get_parent(p)) {
            lv_obj_t *up = lv_obj_get_parent(p);
            if (up == lv_layer_top() || (up == lv_screen_active() && lv_obj_has_flag(p, LV_OBJ_FLAG_FLOATING))) return true;
        }
        return false;
    };
    bool overlay_words = false;
    for (lv_obj_t *o : v.order) overlay_words = overlay_words || (v.nodes.at(o).text && in_overlay(o));
    for (lv_obj_t *o : v.order) {
        const Node &n = v.nodes.at(o);
        if (!n.text) continue;
        if (overlay_words && !in_overlay(o)) continue;
        if (ClippedByView(n, o)) continue;  // a word the view cuts is no left edge: what shows of it starts at the cut
        const lv_text_align_t align = lv_obj_get_style_text_align(o, LV_PART_MAIN);
        if (align == LV_TEXT_ALIGN_CENTER || align == LV_TEXT_ALIGN_RIGHT) continue;
        lv_obj_t *p = lv_obj_get_parent(o);
        if (lv_obj_check_type(p, &lv_button_class) || lv_obj_get_style_width(p, LV_PART_MAIN) == LV_SIZE_CONTENT) {
            continue;  // a box that hugs its words — a compact button, a chip — gives them no edge to align
        }
        const int content_left = Coords(p).x1 + lv_obj_get_style_pad_left(p, LV_PART_MAIN) + lv_obj_get_style_border_width(p, LV_PART_MAIN);
        if (Coords(o).x1 - content_left > 3) continue;  // placed off the content edge: centred, or after a mark
        lefts.push_back(n.ink.x1);
        if (!first.count(n.ink.x1)) first[n.ink.x1] = "'" + Short(n.words) + "'";
    }
    std::sort(lefts.begin(), lefts.end());
    std::vector<std::string> edges;
    int last = -100;
    for (int x : lefts) {
        if (x - last > 2) edges.push_back(std::to_string(x) + " px " + first[x]);  // 2 px: a glyph's own bearing
        last = x;
    }
    return edges;
}

// Where start-aligned words begin, measured on a view (LeftEdges). A list's count line stands at `edge` with the list's band and ring, so its left edge is the
// column's, the title's: no edge of its own (DESIGN → Layout → Spacing).
void CheckLeftEdges(View &v)
{
    const std::vector<std::string> edges = LeftEdges(v);
    if (edges.empty()) return;
    Add("balance", "left edges of start-aligned words", static_cast<double>(edges.size()), 1, 3, v.name + ": " + Join(edges, 6));
}

// Words wider than the box that holds them are cut at its edge: a button's label past its sides. A page or a pager that
// scrolls them out of view is not a cut.
void CheckCut(View &v)
{
    std::vector<std::string> cut;
    for (lv_obj_t *o : v.order) {
        const Node &n = v.nodes[o];
        if (!n.text) continue;
        const Box whole = Coords(o);
        // Cut at a side by the box that holds it, or under its bottom edge — a note that runs under the footer is cut by the column above it.
        if (!ClippedByView(n, o)) continue;
        bool scrolled = false;
        for (lv_obj_t *p = lv_obj_get_parent(o); p != nullptr && !scrolled; p = lv_obj_get_parent(p)) {
            scrolled = lv_obj_has_flag(p, LV_OBJ_FLAG_SCROLLABLE) && (lv_obj_get_scroll_left(p) > 0 || lv_obj_get_scroll_right(p) > 0 ||
                                                                      lv_obj_get_scroll_top(p) > 0 || lv_obj_get_scroll_bottom(p) > 0);
        }
        if (whole.x1 < 0 || whole.x2 >= kW || whole.y1 < 0 || whole.y2 >= kH || scrolled) continue;
        cut.push_back("'" + Short(n.words) + "' " + std::to_string(whole.W()) + " px in " + std::to_string(n.glass.W()));
    }
    Add("balance", "words cut off by their box", static_cast<double>(cut.size()), 0, 0,
        v.name + ": " + (cut.empty() ? std::string("none") : Join(cut)));
}

// No screen but Welcome draws an instruction: a sentence that opens with Press, Hold, Tap or Swipe, or a line that names what
// a key does (DESIGN → Accessibility). The kit's pages and FolloUp's overlays are screens too; a fact that holds the word ("No tap yet", "3 presses") is not an instruction.
bool IsInstruction(const std::string &words)
{
    std::string t;
    for (char c : words) t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (const char *phrase : {"hold ok", "press ok", "or press", "up or down", "ok keeps", "to wake", "to turn on now", "to go back"}) {
        if (t.find(phrase) != std::string::npos) return true;
    }
    size_t at = 0;
    while (at < t.size()) {
        const size_t end = std::min(t.find(". ", at), t.size());
        const size_t space = t.find(' ', at);
        const std::string first = t.substr(at, space - at);
        // A lone word is a name ("Touch" the screen, "Click" the sound), never an instruction.
        for (const char *verb : {"press", "hold", "tap", "swipe", "click", "scroll"}) {
            if (space < end && first == verb) return true;
        }
        at = end + 2;
    }
    return false;
}

void CheckInstructions(View &v)
{
    std::vector<std::string> found;
    if (v.name.rfind("welcome", 0) != 0) {  // onboarding teaches the keys, and only there
        for (lv_obj_t *o : v.order) {
            const Node &n = v.nodes[o];
            if (n.text && IsInstruction(n.words)) found.push_back("'" + Short(n.words) + "'");
        }
    }
    Add("hierarchy", "instructions drawn off Welcome", static_cast<double>(found.size()), 0, 0,
        v.name + ": " + (found.empty() ? std::string("none") : Join(found)));
}

// The instruction finder on known words: the strings the screens once drew, and the facts it must leave alone.
int CheckInstructionFixture()
{
    int bad = 0;
    const char *const drawn[] = {"Tap each corner mark. The dot lands where you tap.", "Press Listen, then speak or clap.",
                                 "Hold OK to turn on.", "Press OK, UP or DOWN to wake.", "Hold AI or press Record.",
                                 "On battery it turns off; hold OK to turn on.", "Bands run black to white. Press the button."};
    const char *const facts[] = {"No tap yet", "Last: UP · 3 presses", "Every press ticks.", "Touch", "Click",
                                 "Turns on in 60 s.", "Asleep", "100 px and up holds figures only."};
    for (const char *w : drawn) {
        if (!IsInstruction(w)) { ++bad; std::printf("screen audit instruction fixture: FAIL missed '%s'\n", w); }
    }
    for (const char *w : facts) {
        if (IsInstruction(w)) { ++bad; std::printf("screen audit instruction fixture: FAIL flagged '%s'\n", w); }
    }
    std::printf("screen audit instruction fixture: %s\n", bad ? "FAIL" : "the strings once drawn are found, the facts are left");
    return bad;
}

// The words a control names as why it is disabled (widgets::LinkDisabledReason), when they stand on this view.
bool LinkedReasonShown(View &v, lv_obj_t *control)
{
    lv_obj_t *reason = widgets::DisabledReason(control);
    const auto it = reason != nullptr ? v.nodes.find(reason) : v.nodes.end();
    return it != v.nodes.end() && it->second.text && !it->second.ink.Empty();
}

// Whether a control carries its reason whatever the view shows of it: two texts of its own, or words it names as its reason.
bool TellsOwnReason(lv_obj_t *control, lv_obj_t *host)
{
    if (widgets::DisabledReason(control) != nullptr || (host != control && widgets::DisabledReason(host) != nullptr)) return true;
    std::vector<lv_obj_t *> own;
    Collect(host, own);
    int texts = 0;
    for (lv_obj_t *c : own) {
        const char *t = lv_obj_check_type(c, &lv_label_class) ? lv_label_get_text(c) : nullptr;
        texts += t != nullptr && t[0] != '\0';
    }
    return texts >= 2;
}

// Every disabled control says why in words: a second text inside it, a text just under it, or the words it names as its
// reason wherever they stand on the view — the keyboard's count line, above its footer (DESIGN → Components).
void CheckDisabled(View &v)
{
    std::vector<std::string> silent;
    int count = 0;
    for (lv_obj_t *o : v.order) {
        if (!lv_obj_has_state(o, LV_STATE_DISABLED) || lv_obj_check_type(o, &lv_label_class)) continue;
        lv_obj_t *p = lv_obj_get_parent(o);
        if (p != nullptr && lv_obj_has_state(p, LV_STATE_DISABLED)) continue;  // the outermost disabled object speaks for it
        // The control's row speaks for it when the control is the row's one control: a checkbox row's box, a toggle row's
        // switch.
        lv_obj_t *host = o;
        if (p != nullptr && !PageLevel(p)) {
            std::vector<lv_obj_t *> in_row;
            Collect(p, in_row);
            int controls = 0;
            for (lv_obj_t *c : in_row) controls += lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE) && !lv_obj_check_type(c, &lv_label_class);
            if (controls <= 1 + lv_obj_has_flag(p, LV_OBJ_FLAG_CLICKABLE)) host = p;
        }
        const Box box = v.nodes.count(host) ? v.nodes[host].glass : v.nodes[o].glass;
        // A control the view's top cuts and that tells its own reason — two texts of its own, or a reason it names — is judged in
        // the view before it, where those words stand whole. One with neither is judged here, where a reason under it stands.
        if (Coords(host).y1 != box.y1 && TellsOwnReason(o, host)) continue;
        lv_obj_t *page = host;
        while (page != nullptr && !(lv_obj_has_flag(page, LV_OBJ_FLAG_SCROLLABLE) && PageLevel(page))) page = lv_obj_get_parent(page);
        std::vector<lv_obj_t *> inside;
        Collect(host, inside);
        int texts = 0;
        for (lv_obj_t *c : inside) texts += v.nodes.count(c) && v.nodes[c].text;
        bool told = texts >= 2 || LinkedReasonShown(v, o) || (host != o && LinkedReasonShown(v, host));
        // Where a reason below would stand is off this view (the page scrolls on): the next view sees it. Words the control holds
        // itself, or a reason it names, are in view whole, so a control the bottom edge clips by a pixel is still judged here.
        if (!told && (Coords(host).y2 != box.y2 || (page != nullptr && box.y2 + dt::kSpacingXl > OnGlass(page).y2))) continue;
        ++count;
        for (lv_obj_t *c : v.order) {
            const Node &n = v.nodes[c];
            if (told || !n.text || std::find(inside.begin(), inside.end(), c) != inside.end()) continue;
            told = n.ink.y1 > box.y2 - 4 && n.ink.y1 - box.y2 <= dt::kSpacingXl && OverlapX(n.glass, box);
        }
        if (!told) silent.push_back(Name(o));
    }
    if (count > 0) {
        Add("state", "disabled controls with no reason in words", static_cast<double>(silent.size()), 0, 0,
            v.name + ": " + (silent.empty() ? std::to_string(count) + " disabled, each with its reason" : Join(silent, 4)));
    }
}

std::vector<lv_obj_t *> Focusables()
{
    std::vector<lv_obj_t *> out;
    lv_group_t *g = lvgl_display::Group();
    if (g == nullptr) return out;
    for (uint32_t i = 0; i < lv_group_get_obj_count(g); ++i) {
        lv_obj_t *o = lv_group_get_obj_by_index(g, i);
        if (!Hidden(o) && !lv_obj_has_state(o, LV_STATE_DISABLED)) out.push_back(o);
    }
    return out;
}

void Ring(lv_obj_t *o, bool on)
{
    if (on) {
        lv_group_focus_obj(o);
        lv_obj_add_state(o, LV_STATE_FOCUS_KEY);
    } else {
        lv_obj_remove_state(o, LV_STATE_FOCUS_KEY);
    }
    lv_obj_update_layout(lv_screen_active());
}

// The share of the glass the first ring move on the view changes: DOWN from the first control in view to the next.
void CheckRingMove(View &v)
{
    std::vector<lv_obj_t *> in_view;
    for (lv_obj_t *o : Focusables()) {
        const Box whole = Coords(o), seen = OnGlass(o);
        if (v.nodes.count(o) && whole.y1 == seen.y1 && whole.y2 == seen.y2) in_view.push_back(o);  // wholly in view: no scroll
    }
    if (in_view.size() < 2) return;
    lv_obj_t *scroller = nullptr;
    for (lv_obj_t *p = lv_obj_get_parent(in_view[0]); p != nullptr && scroller == nullptr; p = lv_obj_get_parent(p)) {
        if (lv_obj_has_flag(p, LV_OBJ_FLAG_SCROLLABLE) && PageLevel(p)) scroller = p;
    }
    const int32_t y = scroller != nullptr ? lv_obj_get_scroll_y(scroller) : 0;
    Ring(in_view[0], true);
    const std::vector<uint8_t> before = RenderChanged();
    Ring(in_view[0], false);
    Ring(in_view[1], true);
    const std::vector<uint8_t> after = RenderChanged();
    Ring(in_view[1], false);
    lv_group_focus_obj(nullptr);
    if (scroller != nullptr) lv_obj_scroll_to_y(scroller, y, LV_ANIM_OFF);
    const double share = static_cast<double>(Changed(before, after)) / (kW * kH);
    Add("medium", "glass changed by a ring move (share)", share, 0, 0.15,
        v.name + ": " + Name(in_view[0]) + " to " + Name(in_view[1]) + ", " + std::to_string(Changed(before, after)) + " px");
}

// --- The ring as LVGL draws it: its outline, and what its ancestors let it draw in (BYTE-90's ui_probe RingClip, RingCount) ---

// Where an object lets its children draw: its box, or — overflow visible — its box grown by its own ext_draw_size, as LVGL's
// lv_obj_redraw clips them; an overflow-visible container with no ext_draw_size still cuts at its box (ui::LetRingOut sets
// both).
Box ChildClip(lv_obj_t *p)
{
    Box b = Coords(p);
    if (lv_obj_has_flag(p, LV_OBJ_FLAG_OVERFLOW_VISIBLE)) {
        const int ext = lv_obj_get_ext_draw_size(p);
        b = {b.x1 - ext, b.y1 - ext, b.x2 + ext, b.y2 + ext};
    }
    return b;
}

constexpr const char *kRingSides[4] = {"left", "top", "right", "bottom"};

// A ring's outer edge, LVGL's: the object's box grown by its outline's width and pad. The pixels of it each side loses to
// the glass or to an ancestor, and which one cuts it. Not measured: a sibling or an overlay drawn over the ring (the status
// bar or the footer over scrolled content, an overlay over a lower screen), and an ancestor's clip_corner rounding the cut.
struct RingCut {
    Box ring;
    int px[4] = {};       // left, top, right, bottom
    std::string by[4];
    int Worst(int *side) const
    {
        int s = 0;
        for (int k = 1; k < 4; ++k) if (px[k] > px[s]) s = k;
        *side = s;
        return px[s];
    }
};

RingCut CutOf(lv_obj_t *o, int width, int pad)
{
    RingCut c;
    const Box box = Coords(o);
    const int grow = width + pad;
    c.ring = {box.x1 - grow, box.y1 - grow, box.x2 + grow, box.y2 + grow};
    Box seen{0, 0, kW - 1, kH - 1};
    std::string by[4] = {"the glass", "the glass", "the glass", "the glass"};
    for (lv_obj_t *p = lv_obj_get_parent(o); p != nullptr; p = lv_obj_get_parent(p)) {
        const Box clip = ChildClip(p);
        if (clip.x1 > seen.x1) { seen.x1 = clip.x1; by[0] = Name(p); }
        if (clip.y1 > seen.y1) { seen.y1 = clip.y1; by[1] = Name(p); }
        if (clip.x2 < seen.x2) { seen.x2 = clip.x2; by[2] = Name(p); }
        if (clip.y2 < seen.y2) { seen.y2 = clip.y2; by[3] = Name(p); }
    }
    const int cut[4] = {seen.x1 - c.ring.x1, seen.y1 - c.ring.y1, c.ring.x2 - seen.x2, c.ring.y2 - seen.y2};
    for (int k = 0; k < 4; ++k) {
        c.px[k] = std::max(0, cut[k]);
        c.by[k] = c.px[k] > 0 ? by[k] : "";
    }
    return c;
}

// The outline an object draws in its current state, if any: width and pad.
bool Outline(lv_obj_t *o, int *width, int *pad)
{
    *width = lv_obj_get_style_outline_width(o, LV_PART_MAIN);
    *pad = lv_obj_get_style_outline_pad(o, LV_PART_MAIN);
    return *width > 0 && lv_obj_get_style_outline_opa(o, LV_PART_MAIN) > LV_OPA_MIN &&
           lv_obj_get_style_opa(o, LV_PART_MAIN) > LV_OPA_MIN;
}

// The ring a control draws open for editing, from the styles ui::RingEditing sets at FOCUS_KEY | EDITED, read without
// putting the control in that state (a roller opens on it).
bool EditingOutline(lv_obj_t *o, int *width, int *pad)
{
    constexpr lv_style_selector_t kEditing = LV_STATE_FOCUS_KEY | LV_STATE_EDITED;
    lv_style_value_t w, p;
    if (lv_obj_get_local_style_prop(o, LV_STYLE_OUTLINE_WIDTH, &w, kEditing) != LV_STYLE_RES_FOUND || w.num <= 0) return false;
    *width = w.num;
    *pad = lv_obj_get_local_style_prop(o, LV_STYLE_OUTLINE_PAD, &p, kEditing) == LV_STYLE_RES_FOUND ? p.num
                                                                                                    : lv_obj_get_style_outline_pad(o, LV_PART_MAIN);
    return true;
}

// The objects in a focused state whose outline is drawn on the glass now: shown, its ring's box in what its ancestors show.
std::vector<lv_obj_t *> RingsDrawn()
{
    std::vector<lv_obj_t *> out;
    for (lv_obj_t *o : AllObjects()) {
        int width = 0, pad = 0;
        if (!lv_obj_has_state(o, LV_STATE_FOCUSED) && !lv_obj_has_state(o, LV_STATE_FOCUS_KEY)) continue;
        if (Hidden(o) || !Outline(o, &width, &pad)) continue;
        const RingCut c = CutOf(o, width, pad);
        if (c.px[0] + c.px[2] < c.ring.W() && c.px[1] + c.px[3] < c.ring.y2 - c.ring.y1 + 1) out.push_back(o);
    }
    return out;
}

std::string FileName(const std::string &s)
{
    std::string f;
    for (char c : s) {
        const bool keep = std::isalnum(static_cast<unsigned char>(c));
        if (keep) f += c;
        else if (!f.empty() && f.back() != '_') f += '_';
    }
    while (!f.empty() && f.back() == '_') f.pop_back();
    return f;
}

// Every control in the screen's walk shows a ring on the glass when focused — the focus brings it into view first. Each
// ringed frame is kept in build/host/audit/rings/, by screen and stop, so a refactor can be proven pixel-identical (cmp);
// the ring cut off by a container or the glass, and the rings drawn at once, are measured on it.
void CheckRings(const std::string &screen, lv_obj_t *scroller)
{
    s_screen = ScreenOf(screen);
    std::vector<std::string> bare;
    std::vector<std::pair<int, std::string>> cuts;  // px, where
    std::vector<std::string> many;
    int count = 0, worst_rings = 1;
    const std::vector<lv_obj_t *> walk = Focusables();
    for (size_t k = 0; k < walk.size(); ++k) {
        lv_obj_t *o = walk[k];
        lv_group_focus_obj(o);
        lv_obj_update_layout(lv_screen_active());
        const Box seen = OnGlass(o);
        if (seen.Empty()) continue;
        ++count;
        lv_obj_remove_state(o, LV_STATE_FOCUS_KEY);  // focused, as a touch leaves it: no ring
        const std::vector<uint8_t> plain = RenderChanged();
        lv_obj_add_state(o, LV_STATE_FOCUS_KEY);
        const std::vector<uint8_t> ringed = RenderChanged();
        const std::string stop = "stop " + std::to_string(k + 1) + " " + Name(o);
        char index[8];
        std::snprintf(index, sizeof index, "%02zu", k + 1);
        SavePng("build/host/audit/rings/" + FileName(screen) + "__" + index + "_" + FileName(Name(o)) + ".png", ringed);
        int width = 0, pad = 0;
        if (Outline(o, &width, &pad)) {
            const RingCut c = CutOf(o, width, pad);
            for (int s = 0; s < 4; ++s) {
                if (c.px[s] > 0) cuts.push_back({c.px[s], stop + " " + kRingSides[s] + " " + std::to_string(c.px[s]) + " px (by " + c.by[s] + ")"});
            }
        }
        if (EditingOutline(o, &width, &pad)) {
            const RingCut c = CutOf(o, width, pad);
            for (int s = 0; s < 4; ++s) {
                if (c.px[s] > 0) cuts.push_back({c.px[s], stop + " editing " + kRingSides[s] + " " + std::to_string(c.px[s]) + " px (by " + c.by[s] + ")"});
            }
        }
        const std::vector<lv_obj_t *> drawn = RingsDrawn();
        if (drawn.size() != 1) {
            std::vector<std::string> names;
            for (lv_obj_t *d : drawn) names.push_back(Name(d));
            many.push_back(stop + ": " + std::to_string(drawn.size()) + " rings (" + Join(names, 4) + ")");
            if (std::abs(static_cast<int>(drawn.size()) - 1) > std::abs(worst_rings - 1)) worst_rings = static_cast<int>(drawn.size());
        }
        lv_obj_remove_state(o, LV_STATE_FOCUS_KEY);
        if (Changed(plain, ringed) < 4 * seen.W()) bare.push_back(Name(o));  // a ring is at least a 4 px stroke along the top
    }
    lv_group_focus_obj(nullptr);
    if (scroller != nullptr) lv_obj_scroll_to_y(scroller, 0, LV_ANIM_OFF);
    if (count > 0) {
        Add("state", "focusable controls with no visible ring", static_cast<double>(bare.size()), 0, 0,
            screen + ": " + (bare.empty() ? std::to_string(count) + " controls, each ringed" : Join(bare, 4)));
        std::stable_sort(cuts.begin(), cuts.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
        std::vector<std::string> hits;
        for (const auto &c : cuts) hits.push_back(c.second);
        Add("state", "focus rings cut off (px)", cuts.empty() ? 0 : cuts.front().first, 0, 0,
            screen + ": " + (hits.empty() ? std::to_string(count) + " rings, each whole" : Join(hits, hits.size())));
        Add("state", "rings drawn at once", worst_rings, 1, 1,
            screen + ": " + (many.empty() ? "one ring at each of " + std::to_string(count) + " stops" : Join(many, many.size())));
    }
}

// --- Views ---------------------------------------------------------------------------------------------------------------------

std::vector<std::string> s_views;
std::map<std::string, Box> s_back;  // the footer's Back on each screen
// The frames gate (DESIGN → Layout → The kit is the one source): every view's file name and its PNG's SHA-256 — FolloUp's screens and overlays, the kit's
// overlays and the status line, and each page of the kit.
std::map<std::string, std::string> s_frames;

void Measure(const std::string &name)
{
    s_screen = ScreenOf(name);
    View v;
    v.name = name;
    Capture(v);
    CheckType(v);
    CheckPairs(v);
    CheckProximity(v);
    CheckOneOffs(v);
    CheckLeftEdges(v);
    CheckCut(v);
    CheckInstructions(v);
    CheckDisabled(v);
    CheckRingMove(v);
    std::string file = name;
    for (char &c : file) if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
    const std::string sha = SavePng("build/host/audit/" + file + ".png", v.frame);
    s_frames[file + ".png"] = sha;
    // The controls standing on the light dither, each its glass box and name, beside the view: the words and marks on them are the only pixels the
    // keyline may change, so a before and after of the views is diffed control by control (docs: the keyline's gate-2 sheet).
    if (FILE *faces = std::fopen(("build/host/audit/" + file + ".faces.txt").c_str(), "w")) {
        for (lv_obj_t *o : v.order) {
            if (Hidden(o) || lv_obj_get_style_bg_opa(o, LV_PART_MAIN) < LV_OPA_COVER ||
                !lv_color_eq(lv_obj_get_style_bg_color(o, LV_PART_MAIN), ui::Fill(dt::kColorBand))) {
                continue;
            }
            const Box b = Coords(o);
            std::fprintf(faces, "%d %d %d %d %s\n", b.x1, b.y1, b.x2, b.y2, Name(o).c_str());
        }
        std::fclose(faces);
    }
    s_views.push_back(name);
    for (lv_obj_t *o : v.order) {
        const Node &n = v.nodes[o];
        if (n.text && n.words == "Back" && n.glass.y1 >= kH - dt::kSpacingFooter && lv_obj_check_type(lv_obj_get_parent(o), &lv_button_class)) {
            s_back[name.substr(0, name.find(" p"))] = Coords(lv_obj_get_parent(o));
        }
    }
}

// The view's page that scrolls by pixel, if it has one.
lv_obj_t *Scroller()
{
    std::vector<lv_obj_t *> all;
    Collect(lv_screen_active(), all);
    for (lv_obj_t *o : all) {
        if (lv_obj_get_parent(o) == lv_screen_active() && lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE) &&
            lv_obj_get_scroll_bottom(o) > 0 && !Hidden(o)) {
            return o;  // the screen's own column; a paged list view inside it turns pages, never scrolls by pixel
        }
    }
    return nullptr;
}

// A screen: each glass-full of it, then its rings.
void Screen(const std::string &name)
{
    Settle();
    lv_obj_t *scroller = Scroller();
    if (scroller == nullptr) {
        Measure(name);
    } else {
        // A glass-full a view, each overlapping the last by the page's own padding; the ring move inside a view may scroll, so
        // each view sets its own place.
        const int step = Coords(scroller).y2 - Coords(scroller).y1 + 1 - 2 * dt::kSpacingMd;
        lv_obj_scroll_to_y(scroller, 0, LV_ANIM_OFF);
        Settle();
        const int room = lv_obj_get_scroll_bottom(scroller);
        const int pages = 1 + (room + step - 1) / step;
        for (int page = 0; page < pages; ++page) {
            lv_obj_scroll_to_y(scroller, std::min(page * step, room), LV_ANIM_OFF);
            Settle();
            Measure(name + " p" + std::to_string(page + 1));
        }
        lv_obj_scroll_to_y(scroller, 0, LV_ANIM_OFF);
        Settle();
    }
    CheckRings(name, scroller);
}

// Presses a control by its words, as OK on it would.
bool Press(const char *words)
{
    for (lv_obj_t *o : AllObjects()) {
        Face f;
        if (!IsText(o, &f) || std::strcmp(lv_label_get_text(o), words) != 0) continue;
        for (lv_obj_t *p = o; p != nullptr; p = lv_obj_get_parent(p)) {
            if (lv_obj_has_flag(p, LV_OBJ_FLAG_CLICKABLE)) {
                if (lv_obj_has_state(p, LV_STATE_DISABLED)) break;  // the kit's disabled Delete is not the dialog's
                lv_obj_scroll_to_view_recursive(p, LV_ANIM_OFF);
                lv_obj_send_event(p, LV_EVENT_CLICKED, nullptr);
                Settle();
                return true;
            }
        }
    }
    return false;
}

// --- Across views -------------------------------------------------------------------------------------------------------------

// The screens Back stands apart on: those away from the place most screens share, or every screen when no place leads.
std::set<std::string> BackOutliers(const std::map<std::string, std::set<std::string>> &at_place)
{
    size_t most = 0, leaders = 0;
    for (const auto &[place, screens] : at_place) most = std::max(most, screens.size());
    for (const auto &[place, screens] : at_place) leaders += screens.size() == most;
    std::set<std::string> out;
    for (const auto &[place, screens] : at_place) {
        if (leaders > 1 || screens.size() != most) out.insert(screens.begin(), screens.end());
    }
    return out;
}

// Across views, each metric names the screens it found: the views with an off-role face, the two views a pair's gap spreads
// between, the screens whose Back stands apart.
void CheckAcross()
{
    s_screen.clear();
    std::vector<std::string> faces;
    std::set<std::string> face_screens;
    for (const auto &[entry, screen] : s_off_role) {
        faces.push_back(entry);
        face_screens.insert(screen);
    }
    Add("consistency", "type faces that are no DESIGN.md role", static_cast<double>(s_off_role.size()), 0, 0,
        faces.empty() ? std::string("every text is a role: hero, display, headline, body, label, caption")
                      : Join(faces, 4), face_screens);
    std::map<std::string, std::pair<int, int>> spread;  // roles -> min, max pair gap
    std::map<std::string, std::pair<std::string, std::string>> at;
    for (const auto &[view, p] : s_pairs_seen) {
        auto it = spread.find(p.roles);
        if (it == spread.end()) {
            spread[p.roles] = {p.gap, p.gap};
            at[p.roles] = {view, view};
            continue;
        }
        if (p.gap < it->second.first) { it->second.first = p.gap; at[p.roles].first = view; }
        if (p.gap > it->second.second) { it->second.second = p.gap; at[p.roles].second = view; }
    }
    for (const auto &[roles, mm] : spread) {
        Add("consistency", "pair gap spread across views, by font box " + roles, mm.second - mm.first, 0, dt::kSpacingXs,
            std::to_string(mm.first) + " px in " + at[roles].first + ", " + std::to_string(mm.second) + " px in " + at[roles].second,
            {ScreenOf(at[roles].first), ScreenOf(at[roles].second)});
    }
    if (!s_back.empty()) {
        std::map<std::string, std::set<std::string>> at_place;  // "x, y" -> the screens Back stands there on
        std::string where;
        for (const auto &[screen, b] : s_back) {
            const std::string place = std::to_string(b.x1) + ", " + std::to_string(b.y1);
            if (at_place[place].empty()) where += (where.empty() ? "" : "; ") + screen + " at " + place;
            at_place[place].insert(screen);
        }
        Add("consistency", "places Back stands across screens", static_cast<double>(at_place.size()), 1, 1, where,
            BackOutliers(at_place));
    }
}

std::string Escape(const std::string &s)
{
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (c == '\n') out += "\\n";
        else if (static_cast<unsigned char>(c) < 0x20) out += ' ';
        else out += c;
    }
    return out;
}

void WriteJson(const char *path, const char *judge, const std::vector<Metric> &metrics)
{
    char at[32];
    const std::time_t now = std::time(nullptr);
    std::strftime(at, sizeof at, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&now));
    FILE *f = std::fopen(path, "w");
    if (f == nullptr) {
        std::printf("screen audit: cannot write %s\n", path);
        return;
    }
    std::fprintf(f, "{\"judge\": \"%s\", \"at\": \"%s\", \"scope\": \"product\", \"metrics\": [\n", judge, at);
    for (size_t i = 0; i < metrics.size(); ++i) {
        const Metric &m = metrics[i];
        std::string screens;
        for (const std::string &name : m.screens) screens += (screens.empty() ? "\"" : ", \"") + Escape(name) + "\"";
        std::fprintf(f, "  {\"dimension\": \"%s\", \"name\": \"%s\", \"value\": %.4g, \"range\": [%.4g, %.4g], \"ok\": %s, \"where\": \"%s\", \"screens\": [%s]}%s\n",
                     m.dimension.c_str(), Escape(m.name).c_str(), m.value, m.lo, m.hi, m.ok ? "true" : "false",
                     Escape(m.where).c_str(), screens.c_str(), i + 1 < metrics.size() ? "," : "");
    }
    std::fprintf(f, "]}\n");
    std::fclose(f);
}

// --- The world each view is drawn over (FOLLOUP_UI_PORT §6, step 3b) ----------------------------------------------------------
//
// Each view's state is set up in the services' stand-ins and the live model booted over it again, as a boot reads a card: the
// recordings, the clock, the gauge, Wi-Fi joined, Gemini ready, the summaries. Every view stands on the bar the approved frames
// show — 10:42 AM, Wi-Fi joined, the Gemini star, 82 % on battery. The views do not share one card: each screen's approved
// frame was drawn on its own, and their counts differ (Home's three follow-ups beside Follow-ups' twelve), so each screen has
// the card that gives its frame.

namespace archive = recording_archive_service;
using archive::RecordingTag;

// One recording on a world's card: its day of the month and its start in 24-hour time, its length in whole seconds, its
// transcript ("" none) and its marks.
struct Rec {
    const char *id;
    RecordingTag tag;
    int day, hour, minute, seconds;
    const char *words;
    bool follow_up = false, completed = false, follow_up_completed = false;
};

// The clock, the gauge, Wi-Fi and Gemini as the bar shows them, and the card's recordings, all in November 2026 with today
// the `today`th: the world before a boot. Wi-Fi joined and Gemini ready are the services' answers; the live model hears them
// as their events (JoinAndCheck).
void World(int today, std::initializer_list<Rec> recordings)
{
    world::Reset();
    world::clock_valid = true;
    world::now = world::At(2026, 11, today, 10, 42);
    world::percent = 82;
    world::usb = false;
    world::gemini_ready = true;
    world::gemini_network = true;
    world::wifi.wifi_enabled = true;
    world::wifi.connected = true;
    world::wifi.has_saved_credentials = true;
    world::wifi.ssid = "Home Studio";
    world::wifi.saved_ssid = "Home Studio";
    world::wifi.ip_address = "192.168.1.42";
    world::wifi.netmask = "255.255.255.0";
    world::wifi.rssi = -45;
    // What a scan finds, in the order Wi-Fi's approved list shows: three bars from -50 dBm, two from -60, one from -70.
    world::scan.state = wifi_service::ScanState::kComplete;
    world::scan.networks = {{"Home Studio", -45, WIFI_AUTH_WPA2_PSK},  {"Maple Cafe Guest", -46, WIFI_AUTH_OPEN},
                            {"Office-5G", -48, WIFI_AUTH_WPA2_PSK},    {"NETGEAR42", -55, WIFI_AUTH_WPA2_PSK},
                            {"Pixel_7731", -65, WIFI_AUTH_WPA2_PSK},   {"Library Free WiFi", -49, WIFI_AUTH_OPEN}};
    for (const Rec &r : recordings) {
        world::listing.push_back(world::Recording(r.id, r.tag, world::At(2026, 11, r.day, r.hour, r.minute),
                                                  static_cast<uint32_t>(r.seconds) * 1000, r.words, r.follow_up,
                                                  r.completed, r.follow_up_completed));
    }
}

// The live model reads the world afresh, as a boot does, and LVGL lands what it handed its next pass.
void BootWorld()
{
    world::Boot();
    Settle();
}

// Wi-Fi's service tells the join to Home Studio, and Gemini's that its key was checked: the bar's glyph and star follow.
void JoinAndCheck()
{
    world::WifiEvent(wifi_service::State::kConnected, "192.168.1.42");
    world::GeminiEvent();
    Settle();
}

// The scan Wi-Fi's page asked for as it opened ends, as the service tells it.
void ScanEnds()
{
    world::WifiEvent(wifi_service::State::kScanCompleted);
    Settle();
}

constexpr auto kTask = RecordingTag::kTask;
constexpr auto kNote = RecordingTag::kNote;
constexpr auto kIdea = RecordingTag::kIdea;

// Home, Sunday 29 November: five to-dos, two of them done, twelve notes and ideas, three follow-ups among them.
void HomeWorld()
{
    World(29, {
        {"rec-01", kTask, 29, 9, 15, 8, "Send Maya the revised budget by Friday", true},
        {"rec-02", kIdea, 29, 8, 40, 4, "A shared list for the team offsite", true},
        {"rec-03", kTask, 29, 8, 2, 10, "Call the bank about the card limit", false, true},
        {"rec-04", kTask, 28, 18, 30, 6, "Ask Sam for the design files", true},
        {"rec-05", kNote, 28, 16, 10, 2, ""},
        {"rec-06", kNote, 28, 11, 5, 9, "Water the plants on the balcony"},
        {"rec-07", kIdea, 28, 9, 20, 5, "Book the venue before the price goes up"},
        {"rec-08", kTask, 26, 17, 45, 7, "Renew the parking permit online"},
        {"rec-09", kNote, 26, 13, 15, 3, ""},
        {"rec-10", kIdea, 24, 19, 50, 1, "A reading corner by the window"},
        {"rec-11", kTask, 24, 15, 30, 6, "Send the signed lease back to Priya", false, true},
        {"rec-12", kNote, 24, 10, 0, 10, "Pick up the dry cleaning on Thursday"},
        {"rec-13", kNote, 23, 18, 0, 4, "Notes from the call with the landlord"},
        {"rec-14", kIdea, 23, 16, 10, 3, "A podcast about old maps"},
        {"rec-15", kNote, 22, 9, 30, 2, "Ideas for the garden: raised beds by the fence"},
        {"rec-16", kIdea, 21, 12, 0, 5, "A monthly walk with the team, somewhere without screens"},
        {"rec-17", kNote, 20, 8, 30, 6, "Name tags with a small drawing instead of a job title"},
    });
}

// The lists' frames stand Today over "Sat 28 Nov", which the live lists name only when the 28th is two days back or more —
// on the 29th it is "Yesterday" — so their card's today is Monday the 30th; the bar shows the time and no date.

// Follow-ups: twelve over four days, the third of today and the last of Tue 24 Nov done (their box), each still a follow-up.
void FollowupsWorld()
{
    World(30, {
        {"rec-01", kTask, 30, 9, 15, 8, "Send Maya the revised budget by Friday", true},
        {"rec-02", kIdea, 30, 8, 40, 4, "A shared list for the team offsite", true},
        {"rec-03", kTask, 30, 8, 2, 10, "Call the bank about the card limit", true, false, true},
        {"rec-04", kTask, 28, 18, 30, 6, "Ask Sam for the design files", true},
        {"rec-05", kNote, 28, 16, 10, 2, "", true},
        {"rec-06", kNote, 28, 11, 5, 9, "Water the plants on the balcony", true},
        {"rec-07", kIdea, 28, 9, 20, 5, "Book the venue before the price goes up", true},
        {"rec-08", kTask, 26, 17, 45, 7, "Renew the parking permit online", true},
        {"rec-09", kNote, 26, 13, 15, 3, "", true},
        {"rec-10", kIdea, 24, 19, 50, 1, "A reading corner by the window", true},
        {"rec-11", kTask, 24, 15, 30, 6, "Send the signed lease back to Priya", true},
        {"rec-12", kTask, 24, 10, 0, 10, "Pick up the dry cleaning on Thursday", true, false, true},
    });
}

// Notes: eleven notes and ideas over four days, two of them follow-ups (their pin), two with no transcript.
void NotesWorld()
{
    World(30, {
        {"note-01", kNote, 30, 9, 30, 2, "Ideas for the garden: raised beds by the fence"},
        {"note-02", kIdea, 30, 8, 40, 4, "A shared list for the team offsite", true},
        {"note-03", kNote, 30, 8, 2, 3, ""},
        {"note-04", kNote, 28, 18, 30, 1, "Notes from the call with the landlord"},
        {"note-05", kIdea, 28, 16, 10, 3, "A podcast about old maps"},
        {"note-06", kNote, 28, 11, 5, 9, "Water the plants on the balcony", true},
        {"note-07", kIdea, 28, 9, 20, 4, "Book the venue before the price goes up"},
        {"note-08", kNote, 26, 17, 45, 2, "Renew the parking permit online"},
        {"note-09", kNote, 26, 13, 15, 8, ""},
        {"note-10", kIdea, 24, 19, 50, 1, "A reading corner by the window"},
        {"note-11", kNote, 24, 15, 30, 3, "Send the signed lease back to Priya"},
    });
}

// To-dos: nine over three days, three done (their box), two follow-ups (their pin), one with no transcript.
void TodosWorld()
{
    World(30, {
        {"todo-01", kTask, 30, 9, 15, 8, "Send Maya the revised budget by Friday"},
        {"todo-02", kTask, 30, 8, 40, 4, "Call the bank about the card limit", true},
        {"todo-03", kTask, 30, 8, 2, 10, "Ask Sam for the design files", false, true},
        {"todo-04", kTask, 28, 18, 30, 6, ""},
        {"todo-05", kTask, 28, 16, 10, 2, "Renew the parking permit online", false, true},
        {"todo-06", kTask, 28, 11, 5, 9, "Water the plants on the balcony"},
        {"todo-07", kTask, 28, 9, 20, 4, "Book the venue before the price goes up", true},
        {"todo-08", kTask, 26, 17, 45, 2, "Pick up the dry cleaning on Thursday"},
        {"todo-09", kTask, 26, 13, 15, 8, "Send the signed lease back to Priya", false, true},
    });
}

// The Sticky: five open follow-ups, three today and two the day before, one with no transcript. Home stands under the card
// and its date line shows at the card's corner, so today is Sunday the 29th, as Home's; the two of the 28th, on the card's
// fourth and fifth pages, are "Yesterday" where the approved Sticky's are "Sat 28 Nov".
void StickyWorld()
{
    World(29, {
        {"rec-01", kTask, 29, 9, 15, 8, "Send Maya the revised budget by Friday", true},
        {"rec-02", kIdea, 29, 8, 40, 6,
         "A shared list for the team offsite, so everyone can add what they want to bring and we stop doubling up on snacks", true},
        {"rec-03", kNote, 29, 8, 2, 2, "", true},
        {"rec-04", kTask, 28, 18, 30, 1, "Call the bank about the card limit", true},
        {"rec-05", kTask, 28, 16, 10, 5, "Ask Sam for the design files", true},
    });
}

// Vibe check: nine ideas when the session begins; three are followed up on the screen (VibeAfterThree), and six of nine
// stand, the reading corner on show. The deck picks the idea on show at random (esp_random, a counter on the host), so the
// order below puts the reading corner where the picks leave it.
void VibeWorld()
{
    World(29, {
        {"idea-a", kIdea, 29, 23, 0, 6, "Ask the neighbours about a shared herb garden on the roof."},
        {"idea-b", kIdea, 29, 22, 10, 5, "A monthly walk with the team, somewhere without screens."},
        {"idea-c", kIdea, 29, 21, 0, 2, "Name tags with a small drawing instead of a job title."},
        {"idea-d", kIdea, 29, 19, 30, 7, "A shared list for the team offsite, so everyone can add what they want to bring."},
        {"idea-e", kIdea, 29, 17, 45, 3, ""},
        {"idea-f", kIdea, 29, 16, 20, 4, "A reading corner by the window, with the old armchair and a lamp on a timer."},
        {"idea-g", kIdea, 28, 11, 12, 9, "Pick up the print from the market, and ask Sam whether the spare side table still fits."},
        {"idea-h", kIdea, 26, 8, 30, 5, "A podcast about old maps."},
        {"idea-i", kIdea, 25, 14, 15, 2, "Book the venue before the price goes up."},
    });
}

// The card's summaries, as the summary service read them from `summaries/` and tells them.
void SummariesKept()
{
    summary_service::Event event;
    event.sequence = 1;
    event.snapshot.notes.available = true;
    event.snapshot.notes.text =
        "You planned the team offsite: a shared list for what to bring, so nobody doubles up on snacks; a fridge at the venue, and getting in the night before to "
        "set up the tables; car pools from the office at eight, because the lot by the lake fills by nine; the spare extension leads, the speaker and printed "
        "maps for the afternoon walk. Last year the walk ran long, so lunch is at one and the talks stay short. Maya needs the revised budget by Friday, with the "
        "finance team copied in before the review. Sam still has the design files, and the bank wants a call about the card limit. The parking permit runs out at "
        "the end of the month, and the dry cleaning is ready on Thursday. Ask Priya about the fridge, and book the minibus for the walk.";
    event.snapshot.todos.available = true;
    event.snapshot.todos.text =
        "Five things are open and two are done. The budget for Maya is due Friday, and the finance team is copied in before the review. The bank wants a call "
        "about the card limit, and Sam still has the design files. The parking permit runs out at the end of the month, so renew it online this week. The signed "
        "lease goes back to Priya once the dry cleaning is picked up on Thursday. Done: the minibus is booked and the venue's fridge is confirmed.";
    world::SummaryEvent(event);
    Settle();
}

// folloup.cpp's Install, its screens' part: the routes it adds at kBoardUp (added here at once, so a boot of another world adds
// none twice), Home's build and entry, Welcome at a first entry, and Record's, the power-off dialog's and auto-sleep's hooks.
esp_err_t InstallFolloup()
{
    namespace f = folloup;
    static constexpr router::Route kRoutes[] = {{"followups", router::NoParam<f::followups::Make>},
                                                {"summary", router::NoParam<f::summary::Make>},
                                                {"vibe-check", router::NoParam<f::vibe::Make>},
                                                {"notes", router::NoParam<f::notes::Make>},
                                                {"todos", router::NoParam<f::todos::Make>},
                                                {"details", f::details::Make},
                                                {"settings", router::NoParam<f::settings::Make>},
                                                {"settings.wifi", router::NoParam<f::wifi::Make>},
                                                {"settings.wifi.network", router::NoParam<f::network_details::Make>},
                                                {"settings.time", router::NoParam<f::time_page::Make>},
                                                {"welcome", router::NoParam<f::welcome::Make>}};
    app_hooks::OnHomeBuilt(f::home::Build);
    app_hooks::OnHomeEntered(f::home::Enter);
    app_hooks::OnHomeEntered(f::welcome::OpenAtFirstEntry);
    f::record::Install();
    f::power_off::Install();
    f::auto_sleep::Install();
    f::lock_screen::Install();
    return router::AddRoutes({kRoutes, sizeof(kRoutes) / sizeof(kRoutes[0])});
}

// Each screen's world, booted before it opens.
void HomeBoot() { HomeWorld(); BootWorld(); }
void FollowupsBoot() { FollowupsWorld(); BootWorld(); }
void NotesBoot() { NotesWorld(); BootWorld(); }
void TodosBoot() { TodosWorld(); BootWorld(); }
void StickyBoot() { StickyWorld(); BootWorld(); }
void VibeBoot() { VibeWorld(); BootWorld(); }
void SummaryBoot() { HomeWorld(); BootWorld(); SummariesKept(); }
void TimeBoot()
{
    HomeWorld();
    world::zone = 3;  // Pacific Time, as the service holds it
    BootWorld();
}

// An icon button on Vibe check by the action words it was made with (widgets::IconButtonWords: every button there is an icon
// button — the card's foot and the footer's tiles), pressed as OK on it would: false when none is there.
bool PressVibeButton(const char *words)
{
    for (lv_obj_t *o : Focusables()) {
        if (!lv_obj_check_type(o, &lv_button_class)) continue;
        const char *made = widgets::IconButtonWords(o);
        if (made != nullptr && std::strcmp(made, words) == 0) {
            lv_obj_send_event(o, LV_EVENT_CLICKED, nullptr);
            Settle();
            return true;
        }
    }
    return false;
}

// Vibe check after three of its nine ideas were followed up on the screen and Refresh pressed three times, the toast the last
// follow-up said gone. Each pick of the idea on show draws one random number (the session's start, each follow-up, each
// Refresh), as each Home entry's greeting does, and Home picks among its seven greetings by it: seven picks here leave Home's
// later greetings as approved, and the reading corner on show.
void VibeAfterThree()
{
    for (int i = 0; i < 3; ++i) {
        if (!PressVibeButton("Follow up")) {
            std::printf("screen audit: Vibe check's Follow up was not there\n");
        }
    }
    for (int i = 0; i < 3; ++i) {
        if (!PressVibeButton("Another idea")) {
            std::printf("screen audit: Vibe check's Refresh was not there\n");
        }
    }
    widgets::ClearToast();
    Settle();
}

// rec-09's Details opened as Follow-ups' Open opens it (OpenDetailsFrom kNone, then `details` with its id), pressed as OK on
// it would press it, and false when the screen or the control is not there.
bool OpenRec09Details()
{
    folloup::OpenDetailsFrom(folloup::DetailsFrom::kNone);
    if (router::PushRoute("details", "rec-09") != ESP_OK) {
        std::printf("screen audit: rec-09's Details did not open from Follow-ups\n");
        return false;
    }
    Settle();
    return true;
}

// One of a screen's parts pressed as OK on it would; the audit's log says so when it is not on show.
void PressPart(lv_obj_t *control, const char *what)
{
    if (control == nullptr || lv_obj_has_flag(control, LV_OBJ_FLAG_HIDDEN)) {
        std::printf("screen audit: %s was not there\n", what);
        return;
    }
    lv_obj_send_event(control, LV_EVENT_CLICKED, nullptr);
    Settle();
}

// Follow-ups while the 1:15 PM Note of Thu 26 Nov (rec-09, page 3) is being transcribed, as a person gets there: its Details
// opened from Follow-ups, Transcribe pressed (the session's transcription starts, and the live lists mark the row
// Transcribing…), and Back. The transcription still runs as Follow-ups' frame is drawn; Follow-ups has no request of its
// own, so it tells nothing.
void FollowupsTranscribing()
{
    if (!OpenRec09Details()) return;
    PressPart(folloup::details::PartsNow().transcribe, "rec-09's Transcribe");
    if (!world::transcription_in_flight || world::transcribing_id != "rec-09") {
        std::printf("screen audit: rec-09's Transcribe started no transcription\n");
    }
    PressPart(folloup::details::PartsNow().back_half, "rec-09's Back");
    // Back tapped, not pressed by a key: the touch leaves no ring on the row Follow-ups keeps its focus on (router.h's
    // ClearRing, which the touch hook calls as a contact begins), as the approved frame has none.
    router::ClearRing();
    Settle();
}

// The transcription FollowupsTranscribing started ends where it was started, so no later view inherits it: rec-09's Details
// opened again, the end told there (Details tells its own outcome once, so no later Details tells it), the toast taken away,
// and Home again.
void FollowupsTranscriptionEnds()
{
    if (OpenRec09Details()) {
        world::TranscriptionEnds("");
        Settle();
    }
    widgets::ClearToast();
    router::PopToRoot();
    Settle();
}

// --- The screens, by route -------------------------------------------------------------------------------------------------

// Every routed screen the audit opens, by its route and the param it takes, and the name its views and metrics carry — the
// names screen_audit.py maps to the sources that build each screen. `root` gives the screen's LVGL screen while it is built,
// which is how the route walk knows the screen a press opened; the kit's pages are the audit's own, and no control opens them.
// `boot` sets up the world the screen's frame is drawn over and boots the live model on it; `opened`, when there is one, is
// what happens on the screen once it is open, before its frame; `closed`, when there is one, undoes after the frame what
// `opened` started and a later view must not inherit.
struct Route { const char *id, *param, *name; lv_obj_t *(*root)(); void (*boot)(); void (*opened)(); void (*closed)() = nullptr; };
const Route kScreens[] = {
    {"followups", nullptr, "follow-ups", folloup::followups::Root, FollowupsBoot, FollowupsTranscribing, FollowupsTranscriptionEnds},
    {"summary", nullptr, "summary", folloup::summary::Root, SummaryBoot, nullptr},
    {"vibe-check", nullptr, "vibe check", folloup::vibe::Root, VibeBoot, VibeAfterThree},
    {"notes", nullptr, "notes", folloup::notes::Root, NotesBoot, nullptr},
    {"todos", nullptr, "to-dos", folloup::todos::Root, TodosBoot, nullptr},
    {"details", "rec-01", "details", folloup::details::Root, FollowupsBoot, nullptr},
    {"settings", nullptr, "settings", folloup::settings::Root, HomeBoot, nullptr},
    {"settings.wifi", nullptr, "wi-fi", folloup::wifi::Root, HomeBoot, ScanEnds},
    {"settings.wifi.network", nullptr, "network details", folloup::network_details::Root, HomeBoot, nullptr},
    {"settings.time", nullptr, "time", folloup::time_page::Root, TimeBoot, nullptr},
    {"welcome", nullptr, "welcome", folloup::welcome::Root, HomeBoot, nullptr},
    {"kit", nullptr, "kit", nullptr, HomeBoot, nullptr},
};

// --- The ux-designer's proxy: the presses from Home to each screen, pressing each control in turn -----------------------------

// The routed screen on the glass, by its root; nullptr for Home or a screen the audit does not know.
const Route *ScreenOnGlass()
{
    for (const Route &r : kScreens) {
        if (r.root != nullptr && r.root() != nullptr && r.root() == lv_screen_active()) return &r;
    }
    return nullptr;
}

// A control whose press changes a setting rather than going anywhere: a switch or a box. The walk leaves it as it is, so
// the screens it builds again are the ones it saw first.
bool ChangesASetting(lv_obj_t *o)
{
    return lv_obj_has_flag(o, LV_OBJ_FLAG_CHECKABLE) || lv_obj_check_type(o, &lv_switch_class) ||
           lv_obj_check_type(o, &lv_checkbox_class);
}

// Home again, nothing over it, then the stops at `stops` pressed one after another, each the k-th stop of the screen it is on:
// a screen the walk reached, built again. False when a stop is not there.
bool Replay(const std::vector<size_t> &stops)
{
    router::DismissOverlays();
    router::PopToRoot();
    Settle();
    for (size_t k : stops) {
        const std::vector<lv_obj_t *> walk = Focusables();
        if (k >= walk.size()) return false;
        lv_obj_send_event(walk[k], LV_EVENT_CLICKED, nullptr);
        Settle();
    }
    return true;
}

struct Reach { std::vector<size_t> stops; std::vector<std::string> path; int presses; std::string trail; };

// The screens a walk passes: Home and each it opens on the way.
std::set<std::string> PathScreens(const Reach &r)
{
    std::set<std::string> out = {"home"};
    out.insert(r.path.begin(), r.path.end());
    return out;
}

// The ux-designer's metrics: the screens opened to reach each, and the most presses to reach any.
void WriteFlow(const std::map<std::string, Reach> &seen)
{
    const size_t before = s_metrics.size();
    s_screen.clear();
    int most = 0;
    const Reach *farthest = nullptr;
    for (const auto &[route, r] : seen) {
        if (route.empty()) continue;
        Add("flow", "screens opened from Home to " + route, static_cast<double>(r.path.size()), 0, 3,
            r.trail + ": " + std::to_string(r.presses) + " presses", PathScreens(r));
        if (r.presses > most) { most = r.presses; farthest = &r; }
    }
    // [J] ten presses: ten partial refreshes, about ten seconds on the glass
    Add("flow", "most presses from Home to a screen", most, 0, 10,
        (farthest ? farthest->trail : std::string()) + ": " + std::to_string(most) + " presses",
        farthest ? PathScreens(*farthest) : std::set<std::string>{"home"});
    const std::vector<Metric> flow(s_metrics.begin() + static_cast<long>(before), s_metrics.end());
    s_metrics.resize(before);
    router::PopToRoot();
    Settle();
    WriteJson(".cache/harness/proxies/ux-designer.json", "ux-designer", flow);
    std::printf("route walk: %zu screens reached from Home, the farthest %d presses — .cache/harness/proxies/ux-designer.json\n",
                seen.size() - 1, most);
}

// From Home, breadth first: a fresh screen's first press only rings its first control (DESIGN → Focus and input), DOWN or UP
// walks the walk one control a press, OK opens. Depth is the screens opened on the way; past 3 a person loses the way back
// (ux-designer: the task flow, fewest steps).
void WalkRoutes()
{
    // A press that opens a sheet or a dialog opens no screen here: it is closed, and the walk goes on. So Details, which an item's
    // actions sheet opens, is out of its reach — pressing through those sheets would mark items done and change what it walks.
    std::map<std::string, Reach> seen;
    std::vector<std::string> queue = {""};
    seen[""] = {{}, {}, 0, "Home"};
    for (size_t q = 0; q < queue.size(); ++q) {
        const Reach here = seen[queue[q]];
        if (!Replay(here.stops)) continue;
        const size_t stops = Focusables().size();
        for (size_t k = 0; k < stops; ++k) {
            if (!Replay(here.stops)) break;
            const std::vector<lv_obj_t *> walk = Focusables();
            if (k >= walk.size() || ChangesASetting(walk[k])) continue;
            const std::string name = Name(walk[k]);
            const size_t depth = router::Depth();
            lv_obj_send_event(walk[k], LV_EVENT_CLICKED, nullptr);
            Settle();
            const Route *opened = router::Depth() == depth + 1 ? ScreenOnGlass() : nullptr;
            if (opened == nullptr || seen.count(opened->name)) continue;
            Reach next = here;
            next.stops.push_back(k);
            next.path.push_back(opened->name);
            // The ring, then DOWN k times or UP round the end (the walk wraps, router.cpp), then OK.
            next.presses = here.presses + 1 + static_cast<int>(std::min(k, walk.size() - k)) + 1;
            next.trail = here.trail + " > " + name;
            seen[opened->name] = next;
            queue.push_back(opened->name);
        }
    }
    router::DismissOverlays();
    WriteFlow(seen);
}

// Every routed screen, opened by its route over Home, as a Home row, a footer tile or a screen's own control opens it.
void AuditScreens()
{
    for (const Route &r : kScreens) {
        router::PopToRoot();
        Settle();
        r.boot();
        if (router::PushRoute(r.id, r.param) != ESP_OK) {
            std::printf("screen audit: %s did not open\n", r.id);
            continue;
        }
        if (r.opened != nullptr) {
            Settle();
            r.opened();
        }
        Screen(r.name);
        if (r.closed != nullptr) {
            r.closed();
        }
    }
}

// The status line under a screen's title, showing news as a screen says it when no card is in (router::Say). No FolloUp
// screen has one yet: the kit's `kit.status` page holds it.
void AuditStatusLine()
{
    router::PopToRoot();
    Settle();
    if (router::PushRoute("kit.status") != ESP_OK) {
        std::printf("screen audit: kit.status did not open for the status line\n");
        return;
    }
    Settle();
    if (router::Say(router::StatusKind::kError, "No card. Insert one to read it.") == 0) {
        std::printf("screen audit: the status line said nothing\n");
        return;
    }
    Screen("status line");
}

// FolloUp's overlays over Home: the Sticky, Home while Record listens (the mic on the bar), the sheet that saves what it heard,
// and the dialog the UP and OK chord asks with. Each is opened as its own code opens it, and closed unanswered.
// The Sticky over Home: its card's five open follow-ups (StickyWorld), opened as the footer's Sticky tile opens it.
void OpenSticky()
{
    StickyBoot();
    folloup::sticky::Open();
}
// The lock screen over Home: OK pressed twice, as the display's watcher tells lock_screen.cpp's hook (world::ok_double), on Monday the 30th, 10:42 — the mock's
// own clock — or with the clock not set.
void OpenLockAt(bool clock_set)
{
    HomeWorld();
    world::now = world::At(2026, 11, 30, 10, 42);
    world::clock_valid = clock_set;
    BootWorld();
    if (world::ok_double != nullptr && world::ok_double_live != nullptr && world::ok_double_live()) {
        world::ok_double();
    }
}
void OpenLock() { OpenLockAt(true); }
void OpenLockUnset() { OpenLockAt(false); }
// Record listening over Home: OK held past the hold, as the display's watcher tells record.cpp's hook (world::ok_hold_start).
void OpenRecord()
{
    HomeBoot();
    if (world::ok_hold_start != nullptr) {
        world::ok_hold_start();
    }
}
// The sheet that saves what Record heard: the hold, about 2.4 s heard, and its end, the session holding a clip that waits for
// its kind (recording_session_service's kAwaitingTagSelection), as the release leaves a clip long enough to keep.
void OpenSaveAs()
{
    OpenRecord();
    for (int i = 0; i < 20; ++i) Settle();  // about 2.4 s heard: a clip long enough to keep
    world::session.phase = recording_session_service::Phase::kAwaitingTagSelection;
    world::session.duration_ms = 2400;
    if (world::ok_hold_end != nullptr) {
        world::ok_hold_end();
    }
}
// "Shut down device?" over Home: OK pressed while UP is held, as the display's watcher tells power_off.cpp's hook.
void OpenPowerOff()
{
    HomeBoot();
    if (world::up_ok_chord != nullptr) {
        world::up_ok_chord();
    }
}

void AuditFolloupOverlays()
{
    struct Overlay { const char *name; void (*open)(); bool sheet; };
    static const Overlay kOverlays[] = {{"sticky", OpenSticky, true},
                                        {"record", OpenRecord, false},
                                        {"save as", OpenSaveAs, true},
                                        {"power off", OpenPowerOff, true},
                                        {"lock", OpenLock, true},
                                        {"lock not set", OpenLockUnset, true}};
    for (const Overlay &o : kOverlays) {
        router::DismissOverlays();
        router::PopToRoot();
        Settle();
        o.open();
        Settle();
        if (o.sheet && !router::OverlayOpen()) {
            std::printf("screen audit: the %s overlay did not open\n", o.name);
            continue;
        }
        Measure(o.name);
        CheckRings(o.name, nullptr);
        folloup::record::End();  // Record's listening stops; nothing else is recording
        router::DismissOverlays();
        Settle();
        widgets::ClearToast();  // what closing said ("Too short", the clip thrown away) stands on no later view
        Settle();
    }
}

// The kit's overlays: the keyboard, the dialog and the select sheet, each opened from the kit page as OK opens it.
void AuditOverlays()
{
    struct Overlay { const char *control, *name; };
    static const Overlay kOverlays[] = {{"Password", "keyboard"}, {"Delete", "dialog"}, {"Remind me", "select sheet"}};
    for (const Overlay &o : kOverlays) {
        router::PopToRoot();
        Settle();
        router::PushRoute("kit");
        Settle();
        if (!Press(o.control)) {
            std::printf("screen audit: the kit's %s did not open\n", o.name);
            continue;
        }
        Measure(o.name);
        CheckRings(o.name, nullptr);
        router::DismissOverlays();
        Settle();
    }
}

// --- The fixture: the measures themselves, on two labels set at known gaps ---------------------------------------------------

// The rows the glass inks in a box, drawn with only `keep` showing of `labels`.
Box InkAlone(lv_obj_t *keep, const std::vector<lv_obj_t *> &labels)
{
    for (lv_obj_t *l : labels) {
        if (l != keep) lv_obj_add_flag(l, LV_OBJ_FLAG_HIDDEN);
    }
    const std::vector<uint8_t> glass = Render();
    for (lv_obj_t *l : labels) lv_obj_remove_flag(l, LV_OBJ_FLAG_HIDDEN);
    return InkBox(glass, nullptr, Coords(keep));
}

constexpr int kFixtureGaps[2] = {dt::kSpacingSm, dt::kSpacingLg};

// On a screen of paper, a column of two cards, each a label's line over a caption's, `kFixtureGaps[k]` px apart by font box:
// the labels, title then caption, card by card; none when the faces are missing.
std::vector<lv_obj_t *> BuildFixture(lv_obj_t *scr)
{
    const lv_font_t *title = ui::Bitcount(dt::kTypographyLabel.size_px, dt::kTypographyLabel.weight);
    const lv_font_t *body = ui::Bitcount(dt::kTypographyCaption.size_px, dt::kTypographyCaption.weight);
    std::vector<lv_obj_t *> labels;
    if (title == nullptr || body == nullptr) return labels;
    lv_obj_set_style_bg_color(scr, lv_color_white(), 0);  // LVGL's own default theme is none here: paper, as a screen sets
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_t *column = lv_obj_create(scr);
    lv_obj_set_size(column, kW, kH);
    lv_obj_remove_flag(column, LV_OBJ_FLAG_SCROLLABLE);
    for (int k = 0; k < 2; ++k) {
        lv_obj_t *card = lv_obj_create(column);
        lv_obj_set_pos(card, 40, 100 + 300 * k);
        lv_obj_set_size(card, 400, 200);
        lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *a = lv_label_create(card), *b = lv_label_create(card);
        lv_obj_set_style_text_font(a, title, 0);
        lv_obj_set_style_text_font(b, body, 0);
        lv_label_set_text(a, "Hello there");
        lv_label_set_text(b, "A line below it");
        lv_obj_set_pos(a, 0, 0);
        lv_obj_set_pos(b, 0, lv_font_get_line_height(title) + kFixtureGaps[k]);
        labels.push_back(a);
        labels.push_back(b);
    }
    return labels;
}

// The fixture's labels measured as every view is: the audit's font boxes must stand exactly the set gap apart, its ink gaps
// must match each label drawn alone, and its pair metric must carry the worst font-box gap.
int CheckFixture()
{
    lv_obj_t *before = lv_screen_active();
    lv_obj_t *scr = lv_obj_create(nullptr);
    lv_screen_load(scr);
    const std::vector<lv_obj_t *> labels = BuildFixture(scr);
    if (labels.empty()) {
        std::printf("screen audit fixture: FAIL no Bitcount face for label or caption\n");
        return 1;
    }
    const int *gaps = kFixtureGaps;
    Settle();
    int bad = 0;
    auto check = [&](bool ok, const std::string &what) {
        if (!ok) { ++bad; std::printf("screen audit fixture: FAIL %s\n", what.c_str()); }
    };
    View v;
    v.name = "fixture";
    const size_t metrics = s_metrics.size(), pairs = s_pairs_seen.size();
    Capture(v);
    for (int k = 0; k < 2; ++k) {
        const Node &a = v.nodes[labels[2 * k]], &b = v.nodes[labels[2 * k + 1]];
        const Box ink_a = InkAlone(labels[2 * k], labels), ink_b = InkAlone(labels[2 * k + 1], labels);
        const std::string at = "the pair " + std::to_string(gaps[k]) + " px apart";
        check(a.text && b.text, at + ": both labels read as text");
        check(GapBetween(a.font, b.font) == gaps[k], at + ": font-box gap " + std::to_string(GapBetween(a.font, b.font)));
        check(GapBetween(a.ink, b.ink) == GapBetween(ink_a, ink_b),
              at + ": ink gap " + std::to_string(GapBetween(a.ink, b.ink)) + ", drawn alone " + std::to_string(GapBetween(ink_a, ink_b)));
        check(a.ink.y1 >= a.font.y1 && a.ink.y2 <= a.font.y2 && b.ink.y1 >= b.font.y1, at + ": the ink inside its font box");
    }
    CheckPairs(v);
    std::set<double> seen;
    for (size_t i = metrics; i < s_metrics.size(); ++i) {
        if (s_metrics[i].name.rfind("pair gap by font box", 0) == 0) seen.insert(s_metrics[i].value);
    }
    // The label's "p" and "q" go a cell deeper than its "g": 3 px at 30 px, left out of the box the metric measures.
    const int cell = ui::PqCell(ui::Bitcount(dt::kTypographyLabel.size_px, dt::kTypographyLabel.weight));
    check(cell == 3, "the label's p/q cell is 3 px, read " + std::to_string(cell));
    check(seen.count(dt::kSpacingLg + cell) == 1,
          "the pair metric carries the worst font-box gap, " + std::to_string(dt::kSpacingLg) + " px and the " + std::to_string(cell) + " px cell");
    s_metrics.resize(metrics);
    s_pairs_seen.resize(pairs);
    lv_screen_load(before);
    lv_obj_delete(scr);
    std::printf("screen audit fixture: %s\n", bad ? "FAIL" : "font boxes and ink at their known gaps");
    return bad;
}

// --- The ring fixture: rings cut a known amount on each side, let out, and drawn two at once ------------------------------------

// A button with the one ring (ui::RingOutside), 160 x 64 at x, y in `parent`, out of the group: the fixture sets its states.
lv_obj_t *RingFixtureButton(lv_obj_t *parent, int x, int y)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_group_remove_obj(b);
    lv_obj_remove_state(b, static_cast<lv_state_t>(LV_STATE_FOCUSED | LV_STATE_FOCUS_KEY));
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, 160, dt::kSpacingTarget);
    ui::RingOutside(b);
    return b;
}

// A box 400 x 200 at 40, 300 on the screen, no padding and no scroll: it cuts its children at its edge unless it lets them out.
lv_obj_t *RingFixtureBox(lv_obj_t *scr)
{
    lv_obj_t *box = lv_obj_create(scr);
    lv_obj_remove_style_all(box);
    lv_obj_set_pos(box, 40, 300);
    lv_obj_set_size(box, 400, 200);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    return box;
}

lv_obj_t *RingFixtureScreen()
{
    lv_obj_t *scr = lv_obj_create(nullptr);
    lv_screen_load(scr);
    lv_obj_set_style_bg_color(scr, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    return scr;
}

// The ring's measures on known layouts, each on a screen of its own: a button in a clipping box, placed so the box cuts its
// ring a known amount on one side; the same in a box that lets it out (ui::LetRingOut), whole; in a box set overflow visible
// with no ext_draw_size, still cut; a button open for editing (ui::RingEditing, its 6 px stroke), read by EditingOutline. Each
// is read by the measure and drawn so on the glass: the ring's changed pixels end where the measure says. Then two buttons
// ringed at once read two rings, and one alone one.
int CheckRingFixture()
{
    lv_obj_t *before = lv_screen_active();
    int bad = 0;
    auto check = [&](bool ok, const std::string &what) {
        if (!ok) { ++bad; std::printf("screen audit ring fixture: FAIL %s\n", what.c_str()); }
    };
    constexpr int kReach = dt::kSpacingFocusOffset + dt::kSpacingStrokeFocus;   // 8
    constexpr int kEditReach = dt::kSpacingFocusOffset + dt::kSpacingStrokeEdit;  // 10
    constexpr int kRight = 400 - 160, kBottom = 200 - dt::kSpacingTarget, kMid = (200 - dt::kSpacingTarget) / 2;
    enum class Box_ { kClips, kLetOut, kOverflowOnly };
    struct Case { const char *what; Box_ box; bool editing; int x, y; int cut[4]; };
    const Case cases[] = {
        {"cut at the bottom", Box_::kClips, false, 120, kBottom, {0, 0, 0, kReach}},
        {"cut on the left", Box_::kClips, false, 3, kMid, {kReach - 3, 0, 0, 0}},
        {"cut at the top", Box_::kClips, false, 120, 0, {0, kReach, 0, 0}},
        {"cut on the right", Box_::kClips, false, kRight, kMid, {0, 0, kReach, 0}},
        {"let out", Box_::kLetOut, false, 120, kBottom, {0, 0, 0, 0}},
        {"overflow visible with no ext_draw_size", Box_::kOverflowOnly, false, 120, kBottom, {0, 0, 0, kReach}},
        {"open for editing, cut on the right", Box_::kClips, true, kRight - 3, kMid, {0, 0, kEditReach - 3, 0}},
    };
    for (const Case &t : cases) {
        lv_obj_t *scr = RingFixtureScreen();
        lv_obj_t *box = RingFixtureBox(scr);
        if (t.box == Box_::kLetOut) ui::LetRingOut(box);
        if (t.box == Box_::kOverflowOnly) lv_obj_set_overflow_visible(box, true);
        lv_obj_t *button = RingFixtureButton(box, t.x, t.y);
        if (t.editing) ui::RingEditing(button);
        Settle();
        const std::vector<uint8_t> plain = Render();
        lv_obj_add_state(button, t.editing ? static_cast<lv_state_t>(LV_STATE_FOCUS_KEY | LV_STATE_EDITED) : LV_STATE_FOCUS_KEY);
        lv_obj_update_layout(scr);
        const std::vector<uint8_t> ringed = Render();
        const std::string at = std::string(t.what) + ": ";
        int width = 0, pad = 0, edit_width = 0, edit_pad = 0;
        const bool drawn = Outline(button, &width, &pad);
        check(drawn && width + pad == (t.editing ? kEditReach : kReach), at + "an outline " + std::to_string(width) + " + " + std::to_string(pad));
        if (t.editing) {
            check(EditingOutline(button, &edit_width, &edit_pad) && edit_width == width && edit_pad == pad,
                  at + "the editing outline read " + std::to_string(edit_width) + " + " + std::to_string(edit_pad));
        }
        const RingCut c = t.editing ? CutOf(button, edit_width, edit_pad) : CutOf(button, width, pad);
        std::string read, want;
        bool same = true;
        for (int k = 0; k < 4; ++k) {
            same = same && c.px[k] == t.cut[k];
            read += (k ? ", " : "") + std::to_string(c.px[k]);
            want += (k ? ", " : "") + std::to_string(t.cut[k]);
        }
        check(same, at + "cut " + read + " px (left, top, right, bottom), not " + want);
        const Box ink = InkBox(ringed, &plain, {0, 0, kW - 1, kH - 1});
        const Box drawn_at{c.ring.x1 + t.cut[0], c.ring.y1 + t.cut[1], c.ring.x2 - t.cut[2], c.ring.y2 - t.cut[3]};
        check(ink.x1 == drawn_at.x1 && ink.y1 == drawn_at.y1 && ink.x2 == drawn_at.x2 && ink.y2 == drawn_at.y2,
              at + "the glass draws the ring at " + std::to_string(ink.x1) + ", " + std::to_string(ink.y1) + " to " + std::to_string(ink.x2) +
                  ", " + std::to_string(ink.y2) + "; the measure " + std::to_string(drawn_at.x1) + ", " + std::to_string(drawn_at.y1) + " to " +
                  std::to_string(drawn_at.x2) + ", " + std::to_string(drawn_at.y2));
        check(RingsDrawn().size() == 1, at + std::to_string(RingsDrawn().size()) + " rings drawn at once");
        lv_screen_load(before);
        lv_obj_delete(scr);
    }
    // Two rings at once: both buttons' states set here, then one taken off.
    lv_obj_t *scr = RingFixtureScreen();
    lv_obj_t *a = RingFixtureButton(scr, 40, 100), *b = RingFixtureButton(scr, 40, 300);
    lv_obj_add_state(a, LV_STATE_FOCUS_KEY);
    lv_obj_add_state(b, LV_STATE_FOCUS_KEY);
    lv_obj_update_layout(scr);
    check(RingsDrawn().size() == 2, "two ringed: " + std::to_string(RingsDrawn().size()) + " rings drawn at once");
    lv_obj_remove_state(b, LV_STATE_FOCUS_KEY);
    lv_obj_update_layout(scr);
    check(RingsDrawn().size() == 1, "one ringed: " + std::to_string(RingsDrawn().size()) + " rings drawn at once");
    lv_screen_load(before);
    lv_obj_delete(scr);
    std::printf("screen audit ring fixture: %s\n", bad ? "FAIL" : "rings cut a known amount on each side, open for editing and in a box overflow visible without reach; one let out whole; two rings at once");
    return bad;
}

// --- The disabled fixture: a reason far from its control, found only when the control names it ----------------------

// The disabled-reason metric on a fixture screen holding a disabled "Join" at y, with a caption far above it linked as its
// reason or not (none: no caption): the silent count, or -1 when the check judged nothing. The screen is gone after.
double SilentDisabled(int y, bool caption, bool linked)
{
    lv_obj_t *before = lv_screen_active();
    lv_obj_t *scr = RingFixtureScreen();
    lv_obj_t *button = widgets::MakeButton(scr, "Join", widgets::ButtonVariant::kAction, 200);
    lv_obj_set_pos(button, 40, y);
    lv_obj_add_state(button, LV_STATE_DISABLED);
    if (caption) {
        lv_obj_t *words = lv_label_create(scr);
        const auto &style = dt::kTypographyCaption;
        lv_obj_set_style_text_font(words, ui::Bitcount(style.size_px, style.weight), 0);
        lv_label_set_text(words, "3 of 8 characters needed");
        lv_obj_set_pos(words, 40, 100);
        if (linked) widgets::LinkDisabledReason(button, words);
    }
    Settle();
    View v;
    v.name = "fixture";
    const size_t metrics = s_metrics.size();
    Capture(v);
    CheckDisabled(v);
    const double silent = s_metrics.size() > metrics ? s_metrics.back().value : -1;
    s_metrics.resize(metrics);
    lv_screen_load(before);
    lv_obj_delete(scr);
    return silent;
}

// A disabled action button low on a screen of paper and a caption far above it, linked as its reason or not: the reason
// metric reads 0 linked and 1 unlinked. A disabled button the view's top cuts, with no reason of its own and none under
// it, is judged in this view and silent: the view before skips it as clipped at its bottom, so skipping it here too would
// leave it unjudged.
int CheckDisabledFixture()
{
    lv_obj_t *before = lv_screen_active();
    int bad = 0;
    struct Case {
        const char *what;
        int y;
        bool caption, linked;
        double silent;
    };
    for (const Case &c : {Case{"a linked reason 500 px above", 600, true, true, 0},
                          Case{"an unlinked reason 500 px above", 600, true, false, 1},
                          Case{"a control the top cuts, with no reason", -30, false, false, 1}}) {
        const double silent = SilentDisabled(c.y, c.caption, c.linked);
        if (silent != c.silent) {
            ++bad;
            std::printf("screen audit disabled fixture: FAIL %s: %g silent\n", c.what, silent);
        }
    }
    // The link: a second call replaces the reason, and the reason's deletion clears it, either going first.
    lv_obj_t *scr = RingFixtureScreen();
    lv_obj_t *control = lv_obj_create(scr), *one = lv_label_create(scr), *two = lv_label_create(scr);
    widgets::LinkDisabledReason(control, one);
    widgets::LinkDisabledReason(control, two);
    const bool replaced = widgets::DisabledReason(control) == two;
    lv_obj_delete(two);
    const bool cleared = widgets::DisabledReason(control) == nullptr;
    widgets::LinkDisabledReason(control, one);
    lv_obj_delete(control);
    lv_obj_delete(one);  // its unhooked link is not called on a freed cell
    if (!replaced || !cleared) {
        ++bad;
        std::printf("screen audit disabled fixture: FAIL the link %s\n",
                    replaced ? "outlives its reason" : "was not replaced");
    }
    lv_screen_load(before);
    lv_obj_delete(scr);
    std::printf("screen audit disabled fixture: %s\n",
                bad ? "FAIL" : "a reason far above is told when linked, silent when not; a cut control with none is judged");
    return bad;
}

// --- The left-edge fixture: a word the view clips is no edge ------------------------------------------------------------------

// A window 400 x 120 at 40, 100 with no padding and no scroll, holding one line of `label` words at its left edge and a `headline` "T"
// set half a line above the window's top: the window cuts its crossbar and what shows of it is the stem, which starts further in. The
// audit reads one edge, the window's, and not a second at the stem; the stem stands more than the 2 px of a glyph's bearing from the
// other's, so a count that took it would read two.
int CheckLeftEdgeFixture()
{
    lv_obj_t *before = lv_screen_active();
    lv_obj_t *scr = RingFixtureScreen();
    const lv_font_t *label = ui::Bitcount(dt::kTypographyLabel.size_px, dt::kTypographyLabel.weight);
    const lv_font_t *headline = ui::Bitcount(dt::kTypographyHeadline.size_px, dt::kTypographyHeadline.weight);
    if (label == nullptr || headline == nullptr) {
        std::printf("screen audit left-edge fixture: FAIL no Bitcount face for label or headline\n");
        lv_screen_load(before);
        lv_obj_delete(scr);
        return 1;
    }
    lv_obj_t *window = lv_obj_create(scr);
    lv_obj_remove_style_all(window);
    lv_obj_set_pos(window, 40, 100);
    lv_obj_set_size(window, 400, 120);
    lv_obj_remove_flag(window, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *whole = lv_label_create(window), *cut = lv_label_create(window);
    lv_obj_set_style_text_font(whole, label, 0);
    lv_label_set_text(whole, "Hello there");
    lv_obj_set_pos(whole, 0, 60);
    lv_obj_set_style_text_font(cut, headline, 0);
    lv_label_set_text(cut, "T");
    lv_obj_set_pos(cut, 0, -lv_font_get_line_height(headline) / 2);
    Settle();
    int bad = 0;
    auto check = [&](bool ok, const std::string &what) {
        if (!ok) { ++bad; std::printf("screen audit left-edge fixture: FAIL %s\n", what.c_str()); }
    };
    View v;
    v.name = "fixture";
    Capture(v);
    const Node &a = v.nodes[whole], &b = v.nodes[cut];
    check(a.text && b.text, "both labels read as text");
    check(!ClippedByView(a, whole) && ClippedByView(b, cut), "the window clips the 'T' and not the other words");
    check(b.ink.x1 - a.ink.x1 > 2, "the cut 'T' shows a stem " + std::to_string(b.ink.x1 - a.ink.x1) + " px in from the other words' edge, more than a bearing");
    const std::vector<std::string> edges = LeftEdges(v);
    check(edges.size() == 1, "the audit reads " + std::to_string(edges.size()) + " left edges, not 1: " + Join(edges, 6));
    lv_screen_load(before);
    lv_obj_delete(scr);
    std::printf("screen audit left-edge fixture: %s\n", bad ? "FAIL" : "a word the view clips is no left edge");
    return bad;
}

// --- The exemption fixture: each exemption of the spacing and edge measures, on a known layout ----------------------------------
// The measures carry four exemptions (DESIGN → Layout → Spacing, Regions): the status bar is no neighbour of the title; a paged list's rows are read by their boxes; a button
// anchored `xl` over the footer's tiles takes the page's room above it; an overlay's words are read apart from the page under it. Each stands here on a layout that
// would be a finding without it: one layout the exemption clears, and the same layout one step off it, still found, so a measure that exempted too much or too little fails.

// A black block `w` by `h` that draws, and takes no touch and no scroll.
lv_obj_t *FixtureBlock(lv_obj_t *parent, int w, int h)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_remove_flag(b, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    return b;
}

// A flex column 480 wide and `h` tall at `y`, no padding and no gap.
lv_obj_t *FixtureColumn(lv_obj_t *parent, int y, int h)
{
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_remove_style_all(c);
    lv_obj_set_pos(c, 0, y);
    lv_obj_set_size(c, kW, h);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    return c;
}

// A fixed-size box at (`x`, `y`) with no style, no scroll and no touch: the parent a label's left edge is read against.
lv_obj_t *FixtureBox(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_remove_flag(b, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    return b;
}

lv_obj_t *FixtureLabel(lv_obj_t *parent, const char *words, const lv_font_t *font, int x = 0, int y = 0)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_label_set_text(l, words);
    lv_obj_set_pos(l, x, y);
    return l;
}

// What `check` adds to the metrics of `v` under `name`, put back after: whether it added one, and its value.
bool MetricAdded(void (*check)(View &), View &v, const char *name, double &value)
{
    const size_t before = s_metrics.size();
    check(v);
    bool added = false;
    for (size_t i = before; i < s_metrics.size(); ++i) {
        if (s_metrics[i].name.rfind(name, 0) == 0) { added = true; value = s_metrics[i].value; }
    }
    s_metrics.resize(before);
    return added;
}

bool SameBox(Box a, Box b) { return a.x1 == b.x1 && a.y1 == b.y1 && a.x2 == b.x2 && a.y2 == b.y2; }

// The exemption fixture's shared state: the screen it draws on, the label face, the view it captures and its failures.
struct ExemptionFixture {
    lv_obj_t *scr = nullptr;
    const lv_font_t *label = nullptr;
    View v;
    double value = 0;
    int bad = 0;
    void check(bool ok, const std::string &what)
    {
        if (!ok) { ++bad; std::printf("screen audit exemption fixture: FAIL %s\n", what.c_str()); }
    }
};

void CheckBarExemption(ExemptionFixture &f)
{
    lv_obj_t *scr = f.scr;
    const lv_font_t *label = f.label;
    View &v = f.v;
    double &value = f.value;
    auto check = [&](bool ok, const std::string &what) { f.check(ok, what); };
    // The status bar is no neighbour: a block, a lone label and a block in a column, the label as near the one as the other. Standing in the bar's rows the first
    // block is the bar's, and no pair is read; 100 px down the same column is a lone label with two near neighbours, found.
    lv_obj_t *column = FixtureColumn(scr, 0, 300);
    lv_obj_set_style_pad_row(column, dt::kSpacingMd, 0);
    FixtureBlock(column, 200, 20);
    lv_obj_t *lone = FixtureLabel(column, "Hello", label);
    FixtureBlock(column, 200, 20);
    Settle();
    Capture(v);
    {  // the ink's bearings above and below the word differ: a margin under it makes the two gaps one
        const std::vector<const Node *> kids = Kids(v, column);
        check(kids.size() == 3 && kids[1]->text, "the column reads as block, label, block");
        if (kids.size() == 3) {
            const int above = GapBetween(kids[0]->ink, kids[1]->ink), below = GapBetween(kids[1]->ink, kids[2]->ink);
            if (above > below) lv_obj_set_style_margin_bottom(lone, above - below, 0);
            else lv_obj_set_style_margin_top(lone, below - above, 0);
        }
    }
    Settle();
    Capture(v);
    check(!MetricAdded(CheckProximity, v, "lone label nearer", value), "a pair under the status bar's rows was read");
    lv_obj_set_y(column, 100);
    Settle();
    Capture(v);
    check(MetricAdded(CheckProximity, v, "lone label nearer", value) && value > 0.8,
          "the same column below the bar did not read as a lone label at the middle of two blocks (" + std::to_string(value) + ")");
    lv_obj_delete(column);
}

void CheckListRowsExemption(ExemptionFixture &f)
{
    lv_obj_t *scr = f.scr;
    const lv_font_t *label = f.label;
    View &v = f.v;
    auto check = [&](bool ok, const std::string &what) { f.check(ok, what); };
    // A paged list's rows are read by their 64 px boxes: a block holding a scrolling band of clickable rows reads as the rows' union, wider than the words' ink. A clickable
    // directly in a block, and a scrolling band of words alone, read as the ink.
    lv_obj_t *list = FixtureBox(scr, 40, 300, 400, 200);
    lv_obj_t *band = lv_obj_create(list);
    lv_obj_remove_style_all(band);
    lv_obj_set_size(band, 400, 200);
    lv_obj_add_flag(band, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *rows[2];
    for (int i = 0; i < 2; ++i) {
        rows[i] = FixtureBox(band, 0, 70 * i, 400, dt::kSpacingTarget);
        lv_obj_add_flag(rows[i], LV_OBJ_FLAG_CLICKABLE);
        FixtureLabel(rows[i], "Row", label);
    }
    lv_obj_t *direct = FixtureBox(scr, 40, 520, 400, 80);
    lv_obj_t *button = FixtureBox(direct, 0, 0, 400, dt::kSpacingTarget);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    FixtureLabel(button, "Direct", label);
    lv_obj_t *words = FixtureBox(scr, 40, 620, 400, 80);
    lv_obj_t *words_band = lv_obj_create(words);
    lv_obj_remove_style_all(words_band);
    lv_obj_set_size(words_band, 400, 80);
    lv_obj_add_flag(words_band, LV_OBJ_FLAG_SCROLLABLE);
    FixtureLabel(words_band, "Words", label);
    Settle();
    Capture(v);
    check(v.nodes.count(list) && v.nodes.count(direct) && v.nodes.count(words), "the three blocks are on the view");
    if (v.nodes.count(list) && v.nodes.count(direct) && v.nodes.count(words)) {
        const Box rows_union = Join(Coords(rows[0]), Coords(rows[1]));
        const Box got = SpacingExtent(v, v.nodes[list]);
        check(SameBox(got, rows_union), "a list's extent is its rows' boxes, " + std::to_string(rows_union.y1) + ".." + std::to_string(rows_union.y2) + " not " + std::to_string(got.y1) + ".." + std::to_string(got.y2));
        check(!SameBox(got, v.nodes[list].ink), "the rows' boxes are no wider than the words' ink, so the fixture proves nothing");
        check(SameBox(SpacingExtent(v, v.nodes[direct]), v.nodes[direct].ink), "a clickable standing directly in a block read as a list's row");
        check(SameBox(SpacingExtent(v, v.nodes[words]), v.nodes[words].ink), "a scrolling band with no clickable in it read as a list");
    }
    lv_obj_delete(list);
    lv_obj_delete(direct);
    lv_obj_delete(words);
}

void CheckAnchoredButtonExemption(ExemptionFixture &f)
{
    lv_obj_t *scr = f.scr;
    View &v = f.v;
    double &value = f.value;
    auto check = [&](bool ok, const std::string &what) { f.check(ok, what); };
    // A button anchored `xl` over the footer's tiles takes the page's room above it. A column 688 tall holds a block and the button at its foot, 37 px between them: the
    // button stands at the anchored Y and the gap is the page's. One pixel shorter, the button is a pixel off and the gap 36, and a block in the button's place leaves
    // the gap 37 with no button: each is found.
    for (int variant = 0; variant < 3; ++variant) {
        lv_obj_t *page = FixtureColumn(scr, 0, widgets::AnchoredButtonY(kH) + dt::kSpacingTarget - (variant == 1 ? 1 : 0));
        lv_obj_set_flex_align(page, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        FixtureBlock(page, 200, 587);
        if (variant == 2) {
            FixtureBlock(page, 200, dt::kSpacingTarget);
        } else {
            lv_obj_t *anchored = lv_button_create(page);
            lv_obj_remove_style_all(anchored);
            lv_obj_set_size(anchored, 200, dt::kSpacingTarget);
            lv_obj_set_style_bg_color(anchored, lv_color_black(), 0);
            lv_obj_set_style_bg_opa(anchored, LV_OPA_COVER, 0);
            lv_group_remove_obj(anchored);
        }
        Settle();
        Capture(v);
        const bool found = MetricAdded(CheckOneOffs, v, "spacing values off", value) && value > 0;
        check(found == (variant != 0),
              variant == 0 ? "a button anchored xl over the footer's tiles was found as a gap off the scale"
              : variant == 1 ? "a button one pixel off the anchored place was not found"
                             : "a block, no button, in the anchored place was not found");
        lv_obj_delete(page);
    }
}

void CheckOverlayExemption(ExemptionFixture &f)
{
    lv_obj_t *scr = f.scr;
    const lv_font_t *label = f.label;
    View &v = f.v;
    auto check = [&](bool ok, const std::string &what) { f.check(ok, what); };
    // An overlay's words are read apart from the page under it: a page's word at x 40 and a sheet's at x 100 are one edge when the sheet is open — on the top layer, or
    // a floating child of the screen — and the page's alone when it is not.
    lv_obj_t *page = FixtureBox(scr, 40, 100, 400, 100);
    FixtureLabel(page, "Page", label);
    Settle();
    Capture(v);
    const std::vector<std::string> alone = LeftEdges(v);
    check(alone.size() == 1 && alone[0].find("'Page'") != std::string::npos, "the page alone reads one left edge, its word's, not " + Join(alone, 6));
    for (int where = 0; where < 2; ++where) {
        lv_obj_t *sheet = FixtureBox(where == 0 ? lv_layer_top() : scr, 100, 400, 300, 100);
        if (where == 1) lv_obj_add_flag(sheet, LV_OBJ_FLAG_FLOATING);
        FixtureLabel(sheet, "Sheet", label);
        Settle();
        Capture(v);
        const std::vector<std::string> edges = LeftEdges(v);
        const std::string at = where == 0 ? "a sheet on the top layer" : "a floating sheet";
        check(edges.size() == 1, at + " reads " + std::to_string(edges.size()) + " left edges, not the sheet's one: " + Join(edges, 6));
        check(edges.size() == 1 && edges[0].find("'Sheet'") != std::string::npos, at + "'s edge is not its own word: " + Join(edges, 6));
        lv_obj_delete(sheet);
    }
}

int CheckExemptionFixture()
{
    lv_obj_t *before = lv_screen_active();
    ExemptionFixture f;
    f.scr = RingFixtureScreen();
    f.label = ui::Bitcount(dt::kTypographyLabel.size_px, dt::kTypographyLabel.weight);
    if (f.label == nullptr) {
        std::printf("screen audit exemption fixture: FAIL no Bitcount face for label\n");
        lv_screen_load(before);
        lv_obj_delete(f.scr);
        return 1;
    }
    f.v.name = "fixture";
    CheckBarExemption(f);
    CheckListRowsExemption(f);
    CheckAnchoredButtonExemption(f);
    CheckOverlayExemption(f);
    lv_screen_load(before);
    lv_obj_delete(f.scr);
    std::printf("screen audit exemption fixture: %s\n", f.bad ? "FAIL" : "the bar, a list's rows, the anchored button and a sheet's words, each as exempt as it should be");
    return f.bad;
}

// LVGL on the host: its heap grown as the firmware's PSRAM grows it, a glass-sized display read as the glass reads it, and
// a keypad in a group, as the buttons are.
bool StartLvgl()
{
    lv_init();
    // LVGL's own defaults give it a 64 KB heap, and no pool it adds may be larger; the kit page alone needs megabytes, as the
    // firmware's PSRAM gives it: 256 more pools of 60 KB.
    constexpr size_t kPool = 60 * 1024, kPools = 256;
    alignas(16) static uint8_t heap[kPool * kPools];
    for (size_t i = 0; i < kPools; ++i) {
        if (lv_mem_add_pool(heap + i * kPool, kPool) == nullptr) {
            std::printf("screen audit: LVGL took no more memory\n");
            return false;
        }
    }
    lv_tick_set_cb(Ticks);
    lv_display_t *display = lv_display_create(kW, kH);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_L8);
    lv_display_set_buffers(display, s_l8, nullptr, sizeof s_l8, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, Flush);
    lv_display_set_theme(display, nullptr);
    s_keys = lv_indev_create();
    lv_indev_set_type(s_keys, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(s_keys, [](lv_indev_t *, lv_indev_data_t *data) { data->state = LV_INDEV_STATE_RELEASED; });
    s_group = lv_group_create();
    lv_group_set_default(s_group);
    lv_indev_set_group(s_keys, s_group);
    return true;
}

// --- The frames gate: the approved frames, as a committed record ----------------------------------------------------------------
// The person approved each view on the glass — FolloUp's screens and overlays, the kit's overlays and the status line, and each page of the kit; tests/host/approved_frames.sha
// holds each one's hash, in `shasum -a 256` form (so `cd build/host/audit && shasum -a 256 -c ../../../tests/host/approved_frames.sha` reads it too). The audit fails when
// a view's frame differs from its line, a view has no line, a line has no view, a line is malformed or doubled, or there is no record at all: a UI layer that drifts — a
// margin, a gap, a face — moves a pixel and stops here, whoever wrote it. A change meant to move a frame is approved first (the ui-designer's gates 1 and 2); then the
// run's own record, build/host/audit/approved_frames.proposed, replaces the committed one, written with the Write tool.
constexpr const char *kApprovedFrames = "tests/host/approved_frames.sha";
constexpr const char *kProposedFrames = "build/host/audit/approved_frames.proposed";

// The record as read: its lines by file, whether there was such a file, and each line that could not be taken as one frame.
struct Record {
    bool found = false;
    std::map<std::string, std::string> frames;
    std::vector<std::string> faults;
};

// Whether `s` is `n` lower-case hex digits: a SHA-256, as `shasum -a 256` prints it.
bool IsHash(const std::string &s)
{
    return s.size() == 64 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

// A record's text: "<hash>  <file>.png" a line, blank lines allowed. A line of any other shape, or a file named twice, is a fault, never skipped.
Record ParseFrames(const std::string &text)
{
    Record rec;
    rec.found = true;
    size_t at = 0, number = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        ++number;
        std::vector<std::string> words;
        size_t i = 0;
        while (i < line.size()) {
            while (i < line.size() && std::isspace(static_cast<unsigned char>(line[i]))) ++i;
            size_t j = i;
            while (j < line.size() && !std::isspace(static_cast<unsigned char>(line[j]))) ++j;
            if (j > i) words.push_back(line.substr(i, j - i));
            i = j;
        }
        if (words.empty()) continue;
        const bool png = words.size() == 2 && words[1].size() > 4 && words[1].compare(words[1].size() - 4, 4, ".png") == 0 && words[1].find('/') == std::string::npos;
        if (!png || !IsHash(words[0])) {
            rec.faults.push_back("line " + std::to_string(number) + " is no \"<sha-256>  <file>.png\": " + line.substr(0, 60));
        } else if (rec.frames.count(words[1])) {
            rec.faults.push_back("line " + std::to_string(number) + " names " + words[1] + " again");
        } else {
            rec.frames[words[1]] = words[0];
        }
    }
    return rec;
}

// The record in the file at `path`; `found` stays false when there is no such file.
Record ReadFrames(const char *path)
{
    FILE *f = std::fopen(path, "r");
    if (f == nullptr) return {};
    std::string text;
    char chunk[512];
    size_t got;
    while ((got = std::fread(chunk, 1, sizeof chunk, f)) > 0) text.append(chunk, got);
    std::fclose(f);
    return ParseFrames(text);
}

// What stops the gate, one line each: no record, a line that is no frame, and each frame that differs from the approved one, has no line, or is a line with no view.
// An empty list is the only pass; a record or a run with nothing in it is a finding, never a pass.
std::vector<std::string> GateFindings(const Record &rec, const std::map<std::string, std::string> &drawn)
{
    std::vector<std::string> findings;
    if (!rec.found) {
        findings.push_back(std::string("no ") + kApprovedFrames + " — the record of the approved frames");
        return findings;
    }
    for (const std::string &fault : rec.faults) findings.push_back(fault);
    if (drawn.empty()) findings.push_back("this run drew no frames");
    for (const auto &[name, sha] : drawn) {
        const auto it = rec.frames.find(name);
        if (it == rec.frames.end()) findings.push_back(name + ": a view with no line in the record");
        else if (it->second != sha) findings.push_back(name + ": the frame is not the approved one");
    }
    for (const auto &entry : rec.frames) {
        if (!drawn.count(entry.first)) findings.push_back(entry.first + ": a line in the record, no such view");
    }
    return findings;
}

// The hash and the gate itself, before any screen: a known digest, a pass, and each way to fail — a changed frame, a view with no line, a line with no view, no record
// file, a malformed line, a doubled line, an empty record — every one stops the gate.
int CheckFramesFixture()
{
    int bad = 0;
    auto expect = [&](bool ok, const char *what) {
        if (!ok) { std::printf("screen audit: frames gate fixture: %s\n", what); ++bad; }
    };
    expect(Sha256Hex({'a', 'b', 'c'}) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 of \"abc\" misread");
    expect(Sha256Hex({}) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 of nothing misread");
    const std::string h1(64, '1'), h2(64, '2'), h3(64, '3'), h4(64, '4'), h5(64, '5');
    const std::string record = h1 + "  a.png\n" + h2 + "  b.png\n\n" + h4 + "  d.png\n";
    const std::map<std::string, std::string> same = {{"a.png", h1}, {"b.png", h2}, {"d.png", h4}};
    const std::map<std::string, std::string> drawn = {{"a.png", h1}, {"b.png", h3}, {"c.png", h5}};
    const Record good = ParseFrames(record);
    expect(good.found && good.faults.empty() && good.frames.size() == 3, "a well-formed record, with a blank line, misread");
    expect(GateFindings(good, same).empty(), "the approved frames against themselves find a change");
    expect(GateFindings(good, drawn).size() == 3, "a changed frame, a new view and a view that is gone make three findings");
    expect(GateFindings(ReadFrames("build/host/no_such_record.sha"), same).size() == 1, "no record file did not stop the gate");
    const Record malformed = ParseFrames(h1 + "  a.png\n" + "not-a-hash  b.png\n" + h4 + "  d.png\n");
    expect(malformed.faults.size() == 1 && !GateFindings(malformed, same).empty(), "a line with no hash did not stop the gate");
    expect(!GateFindings(ParseFrames(h1 + "  a.png extra\n" + h2 + "  b.png\n" + h4 + "  d.png\n"), same).empty(), "a line with a third word did not stop the gate");
    expect(!GateFindings(ParseFrames(h1 + "  a\n" + h2 + "  b.png\n" + h4 + "  d.png\n"), same).empty(), "a file with no .png did not stop the gate");
    expect(!GateFindings(ParseFrames(h1 + "  a.png\n" + h1 + "  a.png\n" + h2 + "  b.png\n" + h4 + "  d.png\n"), same).empty(), "a doubled line did not stop the gate");
    expect(!GateFindings(ParseFrames(h1 + "  a.png\n" + h3 + "  a.png\n" + h2 + "  b.png\n" + h4 + "  d.png\n"), same).empty(), "a file named twice with two hashes did not stop the gate");
    expect(!GateFindings(ParseFrames(h1 + "  a.png\n" + h2 + "  b.png\n"), same).empty(), "a view with no line in the record did not stop the gate");
    expect(!GateFindings(ParseFrames(record + h5 + "  e.png\n"), same).empty(), "a line with no view did not stop the gate");
    expect(!GateFindings(ParseFrames(""), {}).empty(), "an empty record against an empty run did not stop the gate");
    return bad;
}

// Writes the run's own record beside the frames, then compares it with the committed one. 0 when they are the same.
int CheckFrames()
{
    if (FILE *f = std::fopen(kProposedFrames, "w")) {
        for (const auto &[name, sha] : s_frames) std::fprintf(f, "%s  %s\n", sha.c_str(), name.c_str());
        std::fclose(f);
    }
    const std::vector<std::string> findings = GateFindings(ReadFrames(kApprovedFrames), s_frames);
    for (const std::string &c : findings) std::printf("screen audit: FRAMES GATE: %s\n", c.c_str());
    if (!findings.empty()) {
        std::printf("screen audit: FRAMES GATE: %zu findings over %zu views against %s — a change meant to move a frame goes through the ui-designer's gates 1 and 2 first, "
                    "then this run's %s replaces the record\n", findings.size(), s_frames.size(), kApprovedFrames, kProposedFrames);
        return 1;
    }
    std::printf("screen audit: frames gate: %zu views, each the approved frame\n", s_frames.size());
    return 0;
}

// The folders the audit writes, with last run's views taken away, as this run may not have them all.
void PrepareOutput()
{
    mkdir("build/host/audit", 0755);
    mkdir("build/host/audit/rings", 0755);
    for (const std::string folder : {"build/host/audit/", "build/host/audit/rings/"}) {
        if (DIR *dir = opendir(folder.c_str())) {
            while (const dirent *e = readdir(dir)) {
                const std::string file = e->d_name;
                if (file.size() > 4 && (file.compare(file.size() - 4, 4, ".png") == 0 || file.compare(file.size() - 4, 4, ".txt") == 0)) {
                    std::remove((folder + file).c_str());
                }
            }
            closedir(dir);
        }
    }
    mkdir(".cache", 0755);
    mkdir(".cache/harness", 0755);
    mkdir(".cache/harness/proxies", 0755);
}

// LVGL, ui and the router started, the measures proven on their fixtures and the output folders emptied; false when one fails.
bool StartAndCheckMeasures()
{
    if (!StartLvgl()) return false;
    if (ui::Start() != ESP_OK || router::Init() != ESP_OK) {
        std::printf("screen audit: ui or the router did not start\n");
        return false;
    }
    MapFaces();
    FindOffsetCb();
    // A measure that misreads a known layout would misread every screen.
    if (CheckFixture() != 0 || CheckRingFixture() != 0 || CheckDisabledFixture() != 0 || CheckLeftEdgeFixture() != 0 || CheckInstructionFixture() != 0 || CheckFramesFixture() != 0 ||
        CheckExemptionFixture() != 0) {
        return false;
    }
    PrepareOutput();
    return true;
}

// FolloUp booted with Home as the root, Home audited, and the router's four-deep stack proven; false, having said why, when
// a step is refused.
bool BootFolloup()
{
    // FolloUp as main's feature list and app_shell start it — its Install, its routes, Home the root — over the live model booted
    // on Home's world, and the kit's pages beside it. folloup.cpp's Install also installs the board's sleep and the microphone's
    // bench word, which need the board: its screens' part is stood in for here, and the live model's own Install is the world's
    // (world::Boot). NVS holds Welcome seen, so Home's first entry leaves Home on the glass (FOLLOUP_UI_PORT §18).
    if (InstallFolloup() != ESP_OK) {
        std::printf("screen audit: FolloUp's routes were refused\n");
        return false;
    }
    HomeWorld();
    world::Boot();
    app_hooks::Seal();
    JoinAndCheck();
    if (kit_page::AddRoutes() != ESP_OK) {
        std::printf("screen audit: the kit's routes were refused\n");
        return false;
    }
    if (router::SetRoot(router::MakeScreen(screen_home::Build, screen_home::Enter)) != ESP_OK || router::Depth() != 1) {
        std::printf("screen audit: home did not build\n");
        return false;
    }
    Screen("home");
    // The deepest FolloUp goes: Home, then Settings, Wi-Fi and Network details is the router's limit of four.
    router::PopToRoot();
    Settle();
    if (router::PushRoute("settings") != ESP_OK || router::PushRoute("settings.wifi") != ESP_OK ||
        router::PushRoute("settings.wifi.network") != ESP_OK || router::Depth() != router::kMaxDepth) {
        std::printf("screen audit: Home > Settings > Wi-Fi > Network details did not stand four deep (%zu)\n", router::Depth());
        return false;
    }
    return true;
}

}  // namespace

int main()
{
    if (!StartAndCheckMeasures() || !BootFolloup()) {
        return 1;
    }
    ScanEnds();  // the scan Wi-Fi's page asked for as it opened
    router::PopToRoot();
    Settle();
    AuditScreens();
    AuditStatusLine();
    AuditFolloupOverlays();
    AuditOverlays();
    router::PopToRoot();
    Settle();
    HomeBoot();  // the route walk presses through Home's world

    CheckAcross();
    WriteJson(".cache/harness/proxies/ui-designer.json", "ui-designer", s_metrics);
    WalkRoutes();
    int outside = 0;
    for (const Metric &m : s_metrics) outside += !m.ok;
    std::printf("screen audit: %zu views, %zu metrics, %d outside their range (reported, never failed) — "
                ".cache/harness/proxies/ui-designer.json, build/host/audit/\n",
                s_views.size(), s_metrics.size(), outside);
    return CheckFrames();
}
