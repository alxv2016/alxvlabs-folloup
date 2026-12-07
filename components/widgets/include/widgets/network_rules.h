// The network line's rules, with no LVGL in them so the computer tests them alone (tests/host/network_rules_test.cpp): how much of a name a row's room shows as a plain
// cut, and how a name too long for it is paged by whole words (DESIGN → Components → The kit → Network line; Exceptions → A long network name's pages).

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace widgets {

// The width in px of `length` bytes of `text`, measured in the role's font by the caller.
using NameWidth = int32_t (*)(const char *text, size_t length, void *user);

// A page of a long name: the bytes of the name it shows, and whether a mark "…" stands before and after them. The first page has no lead and the last no trail.
struct NamePage {
    size_t from = 0;
    size_t to = 0;
    bool lead = false;
    bool trail = false;
};

// A name takes at most this many pages: an SSID is 32 bytes and a page holds about 15 characters at the narrowest room.
inline constexpr int kMaxNamePages = 4;

namespace detail {

// The byte after the UTF-8 character that starts at `at`.
inline size_t NextChar(const char *text, size_t at)
{
    size_t next = at + 1;
    while ((static_cast<uint8_t>(text[next]) & 0xC0) == 0x80) {
        ++next;
    }
    return next;
}

// The byte after the word that starts at `at`: up to the next space, or the end.
inline size_t WordEnd(const char *text, size_t length, size_t at)
{
    while (at < length && text[at] != ' ') {
        ++at;
    }
    return at;
}

inline size_t SkipSpaces(const char *text, size_t length, size_t at)
{
    while (at < length && text[at] == ' ') {
        ++at;
    }
    return at;
}

}  // namespace detail

// The longest run of whole characters from the start of `text` that fits `room`: a plain cut, with no mark. All of it when it fits.
inline size_t NameFit(const char *text, int32_t room, NameWidth width, void *user)
{
    const size_t length = std::strlen(text);
    size_t end = 0;
    while (end < length) {
        const size_t next = detail::NextChar(text, end);
        if (width(text, next, user) > room) {
            break;
        }
        end = next;
    }
    return end;
}

// The pages of `text` for a room of `room` px: one page, no marks, when it fits; otherwise pages of whole words, each page but the first leading with "…" and each but the last
// trailing with it, `mark` px wide each. A word wider than a page is split by whole characters. Returns the count, at most `max`; the last page takes what is left, however long.
inline int NamePages(const char *text, int32_t room, int32_t mark, NameWidth width, void *user, NamePage *pages, int max)
{
    const size_t length = std::strlen(text);
    if (width(text, length, user) <= room) {
        pages[0] = {0, length, false, false};
        return 1;
    }
    int count = 0;
    size_t start = 0;
    while (start < length && count < max) {
        const bool lead = count > 0;
        const int32_t left = room - (lead ? mark : 0);
        // The rest of the name fits behind a lead mark alone: the last page.
        if (width(text + start, length - start, user) <= left || count == max - 1) {
            pages[count++] = {start, length, lead, false};
            break;
        }
        // Whole words while they fit beside both marks; at least one word, split by characters if it is wider than the page.
        const int32_t fits = left - mark;
        size_t end = start;
        size_t word = start;
        while (word < length) {
            const size_t after = detail::WordEnd(text, length, word);
            if (width(text + start, after - start, user) > fits) {
                break;
            }
            end = after;
            word = detail::SkipSpaces(text, length, after);
        }
        if (end == start) {
            end = start + NameFit(text + start, fits, width, user);
            if (end == start) {
                end = detail::NextChar(text, start);
            }
        }
        pages[count++] = {start, end, lead, true};
        start = detail::SkipSpaces(text, length, end);
    }
    return count;
}

}  // namespace widgets
