// Host tests of the keyboard's pages (components/widgets/src/internal/keyboard_pages.h), on the computer with no board: six rows of
// six slots on four pages, every letter, digit and printable ASCII symbol reachable, no two keys on one slot, the bottom row's
// three keys equal and in the same slots on every page so a page switch keeps the place, and the one row with no keys the
// symbols page's fourth; and the number pad, BYTE-90's four rows of four, its 99 x 102 keys, and the keys a digits-only
// pad disables.
// Build and run: bash tests/host/run.sh

#include <cstdio>
#include <cstring>

#include "design_tokens.h"
#include "internal/keyboard_pages.h"

using namespace widgets::detail;
namespace dt = design_tokens;

namespace {

int s_failures = 0;
int s_checks = 0;

void Check(bool ok, const char *what)
{
    ++s_checks;
    if (!ok) {
        ++s_failures;
        std::printf("FAIL  %s\n", what);
    }
}

constexpr KeyPage kAll[] = {KeyPage::kLower, KeyPage::kUpper, KeyPage::kNumbers, KeyPage::kSymbols};

constexpr int SlotsWidth(int slots)
{
    return slots * dt::kSpacingTarget + (slots - 1) * dt::kSpacingKeyGap;
}

void TestGeometry()
{
    bool in_range = true, ascending = true, sized = true;
    int empty_rows = 0;
    for (KeyPage page : kAll) {
        const RowDef *rows = PageRows(page);
        for (int r = 0; r < kKeyRows; ++r) {
            const RowDef &row = rows[r];
            if (row.count == 0) {
                ++empty_rows;
                continue;
            }
            int end = 0;
            for (int i = 0; i < row.count; ++i) {
                const KeyDef &key = row.keys[i];
                sized = sized && key.slots >= 1 && key.slots <= 2;
                in_range = in_range && key.slot < kKeySlots && key.slot + key.slots <= kKeySlots;
                ascending = ascending && key.slot >= end;  // no two keys on one slot
                end = key.slot + key.slots;
            }
        }
    }
    Check(in_range, "every key stands inside the six slots of its row");
    Check(ascending, "no two keys of a row share a slot, and they run left to right");
    Check(sized, "a key takes one slot or two");
    Check(empty_rows == 1 && PageRows(KeyPage::kSymbols)[3].count == 0, "the one row with no keys is the symbols page's fourth");
    Check(kKeyRows * dt::kSpacingTarget + (kKeyRows - 1) * dt::kSpacingKeyGap == 444, "six rows of 64 px and five 12 px gaps are 444 px tall");
    Check(kKeySlots * dt::kSpacingTarget + (kKeySlots - 1) * dt::kSpacingKeyGap == 444 && (480 - 444) / 2 == 18,
          "six slots across are 444 px, 18 px from each side of the glass");
}

void TestBottomRow()
{
    bool same_slots = true, equal = true;
    for (KeyPage page : kAll) {
        const RowDef &row = PageRows(page)[kKeyRows - 1];
        same_slots = same_slots && row.count == 3 && row.keys[0].slot == 0 && row.keys[1].slot == 2 && row.keys[2].slot == 4;
        equal = equal && row.keys[0].slots == 2 && row.keys[1].slots == 2 && row.keys[2].slots == 2;
    }
    Check(same_slots, "the bottom row's three keys stand in slots 0, 2 and 4 on every page, so a switch keeps the place");
    Check(equal, "the bottom row's three keys are two slots each, equal");
    Check(SlotsWidth(2) == 140 && 3 * SlotsWidth(2) + 2 * dt::kSpacingKeyGap == 444, "three equal keys of 140 px and two 12 px gaps fill the 444 px grid");
    // Each label is centred: the widest, "Shift" or "Space", is five characters of `label`, 18 px each.
    Check((SlotsWidth(2) - 5 * 18) / 2 == 25 && (SlotsWidth(2) - 3 * 18) / 2 == 43, "Shift and Space keep 25 px each side, 123, ABC and #+= 43");
    const RowDef &lower = PageRows(KeyPage::kLower)[kKeyRows - 1];
    const RowDef &upper = PageRows(KeyPage::kUpper)[kKeyRows - 1];
    const RowDef &numbers = PageRows(KeyPage::kNumbers)[kKeyRows - 1];
    const RowDef &symbols = PageRows(KeyPage::kSymbols)[kKeyRows - 1];
    Check(lower.keys[0].kind == KeyKind::kShift && upper.keys[0].kind == KeyKind::kShift, "Shift is in the first slot of both letter pages");
    Check(numbers.keys[0].kind == KeyKind::kToSymbols && symbols.keys[0].kind == KeyKind::kToNumbers,
          "the first slot reads #+= on the digits page and 123 on the symbols page");
    Check(lower.keys[1].kind == KeyKind::kToNumbers && numbers.keys[1].kind == KeyKind::kToLetters && symbols.keys[1].kind == KeyKind::kToLetters,
          "the second slot is 123 on the letters and ABC beside them");
    Check(lower.keys[2].kind == KeyKind::kSpace && numbers.keys[2].kind == KeyKind::kSpace && symbols.keys[2].kind == KeyKind::kSpace,
          "Space is the last key of every page");
    Check(lower.keys[0].label == nullptr && lower.keys[0].word == &tr::kKeyShift, "Shift is the word alone, no glyph in its label");
}

// How many keys on `page` type `c`.
int Count(KeyPage page, char c)
{
    int n = 0;
    for (int r = 0; r < kKeyRows; ++r) {
        const RowDef &row = PageRows(page)[r];
        for (int i = 0; i < row.count; ++i) {
            n += row.keys[i].kind == KeyKind::kChar && row.keys[i].label[0] == c;
        }
    }
    return n;
}

void TestCoverage()
{
    bool lower = true, upper = true, digits = true, once = true;
    for (char c = 'a'; c <= 'z'; ++c) {
        lower = lower && Count(KeyPage::kLower, c) == 1;
        upper = upper && Count(KeyPage::kUpper, static_cast<char>(c - 'a' + 'A')) == 1;
    }
    for (char c = '0'; c <= '9'; ++c) {
        digits = digits && Count(KeyPage::kNumbers, c) == 1;
    }
    for (KeyPage page : kAll) {
        for (char c = 0x21; c <= 0x7E; ++c) {
            once = once && Count(page, c) <= 1;
        }
    }
    Check(lower, "every lower-case letter is on the letters page once, in the order of the alphabet");
    Check(upper, "every capital is on the capitals page once");
    Check(digits, "every digit is on the digits page once");
    Check(once, "no page types one character on two keys");
    bool reachable = true;
    for (char c = 0x21; c <= 0x7E; ++c) {
        int n = 0;
        for (KeyPage page : kAll) {
            n += Count(page, c);
        }
        if (n == 0) {
            reachable = false;
            std::printf("      '%c' is on no page\n", c);
        }
    }
    Check(reachable, "every printable ASCII character is on some page (a Wi-Fi password may hold any of them)");
    // Order: a..f on the first row, then g..l, m..r, s..x.
    Check(PageRows(KeyPage::kLower)[0].keys[0].label[0] == 'a' && PageRows(KeyPage::kLower)[3].keys[5].label[0] == 'x' &&
              PageRows(KeyPage::kLower)[4].keys[0].label[0] == 'y',
          "the letters run a to x over four rows, then y and z");
}

void TestEditKeys()
{
    bool delete_found = true;
    for (KeyPage page : kAll) {
        const RowDef &row = PageRows(page)[4];
        delete_found = delete_found && row.keys[row.count - 1].kind == KeyKind::kDelete && row.keys[row.count - 1].slot == 4 &&
                       row.keys[row.count - 1].slots == 2;
    }
    Check(delete_found, "Delete ends the fifth row on every page, two slots wide at the right");
    Check(RowFirstSlot(PageRows(KeyPage::kSymbols)[4]) == 4 && RowEndSlot(PageRows(KeyPage::kSymbols)[4]) == 6,
          "a row with only Delete has a ring round that key alone");
    Check(RowFirstSlot(PageRows(KeyPage::kLower)[0]) == 0 && RowEndSlot(PageRows(KeyPage::kLower)[0]) == 6, "a full row's ring wraps all six slots");
}

// The number pad: 1 2 3 − / 4 5 6 + / 7 8 9 Del / . 0 , OK, four columns, no page key, geometry from the tokens.
void TestPad()
{
    const RowDef *rows = PageRows(KeyPage::kPad);
    const char *const want[kPadRows][kPadColumns] = {{"1", "2", "3", "-"}, {"4", "5", "6", "+"}, {"7", "8", "9", "Del"}, {".", "0", ",", "OK"}};
    bool order = true, columns = true, one_wide = true;
    for (int r = 0; r < kPadRows; ++r) {
        order = order && rows[r].count == kPadColumns;
        for (int c = 0; c < kPadColumns && c < rows[r].count; ++c) {
            // The word a key draws, in English (the plain tests' words): its label, or its translated word.
            const KeyDef &key = rows[r].keys[c];
            order = order && std::strcmp(key.word != nullptr ? static_cast<const char *>(*key.word) : key.label, want[r][c]) == 0;
            columns = columns && rows[r].keys[c].slot == c;
            one_wide = one_wide && rows[r].keys[c].slots == 1;
        }
    }
    Check(order, "the pad is BYTE-90's map: 1 2 3 -, 4 5 6 +, 7 8 9 Del, . 0 , OK");
    Check(columns && one_wide, "each key stands in its column, one column wide");
    Check(rows[4].count == 0 && rows[5].count == 0, "the pad has four rows: the last two draw nothing and hold no stop");
    bool page_keys = false;
    for (int r = 0; r < kPadRows; ++r) {
        for (int c = 0; c < rows[r].count; ++c) {
            const KeyKind k = rows[r].keys[c].kind;
            page_keys = page_keys || k == KeyKind::kShift || k == KeyKind::kToLetters || k == KeyKind::kToNumbers || k == KeyKind::kToSymbols ||
                        k == KeyKind::kSpace;
        }
    }
    Check(!page_keys, "the pad has no page key and no Space: a number field never reaches letters");
    Check(kPadKeyWidth == 99 && kPadKeyHeight == 102, "a key is 99 x 102: four columns across the content, four rows across the grid, key-gap between");
    Check(kPadColumns * kPadKeyWidth + (kPadColumns - 1) * dt::kSpacingKeyGap == dt::kSpacingContent, "the four columns fill the content exactly");
    Check(kPadRows * kPadKeyHeight + (kPadRows - 1) * dt::kSpacingKeyGap == 6 * dt::kSpacingTarget + 5 * dt::kSpacingKeyGap,
          "the four rows fill the letter pages' grid height exactly");
    const KeyDef &del = rows[2].keys[3];
    Check(del.kind == KeyKind::kDelete && std::strcmp(del.name, "Delete") == 0, "Del is Delete, and its accessible name is \"Delete\"");
    const KeyDef &ok = rows[3].keys[3];
    Check(ok.kind == KeyKind::kDone, "OK is the one commit");
    int dones = 0;
    for (KeyPage page : kAll) {
        for (int r = 0; r < kKeyRows; ++r) {
            for (int c = 0; c < PageRows(page)[r].count; ++c) {
                dones += PageRows(page)[r].keys[c].kind == KeyKind::kDone;
            }
        }
    }
    Check(dones == 0, "no letter page has an OK key: its footer's action commits");
}

// A digits-only pad keeps − + . , in place, disabled; Delete, OK and the digits stay pressable.
void TestDigitsOnly()
{
    const RowDef *rows = PageRows(KeyPage::kPad);
    int disabled = 0;
    bool right_ones = true;
    for (int r = 0; r < kPadRows; ++r) {
        for (int c = 0; c < rows[r].count; ++c) {
            const KeyDef &key = rows[r].keys[c];
            const bool off = !KeyEnabled(key, true);
            disabled += off;
            const char l = key.label != nullptr ? key.label[0] : '\0';
            right_ones = right_ones && (off == (l == '-' || l == '+' || l == '.' || l == ','));
            right_ones = right_ones && KeyEnabled(key, false);
        }
    }
    Check(disabled == 4 && right_ones, "digits only disables exactly - + . , and nothing when the pad is open");
    Check(KeyEnabled(rows[2].keys[3], true) && KeyEnabled(rows[3].keys[3], true), "Delete and OK stay pressable");
    Check(IsDigitKey(rows[3].keys[1]) && !IsDigitKey(rows[3].keys[0]), "0 is a digit key and . is not");
}

}  // namespace

int main()
{
    TestGeometry();
    TestBottomRow();
    TestCoverage();
    TestEditKeys();
    TestPad();
    TestDigitsOnly();
    std::printf("keyboard_pages: %d of %d checks pass\n", s_checks - s_failures, s_checks);
    return s_failures == 0 ? 0 : 1;
}
