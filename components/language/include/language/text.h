// A text of components/language/strings.json, by its key: what it says is read from LVGL's translation module each time
// it is used, in the language the glass shows (APP_ARCHITECTURE §13). The build writes one constant a key into
// language/strings.h, so a mistyped key does not compile: LVGL itself answers an unknown tag with the tag, which would
// show on the glass.
//
//     widgets::MakeButton(foot, tr::kCommonCancel, ...);
//     language::Format(words, sizeof words, tr::kCommonPageCount, {{"at", page + 1}, {"all", pages}});
//
// A Text reads as a `const char *` that lives in flash for good, in the language of that moment: keep the Text, not the
// pointer, for words drawn again after a change. Under LVGL's lock only, as every lv_ call.

#pragma once

#include <cstddef>
#include <initializer_list>

namespace language {

class Text {
public:
    constexpr explicit Text(const char *tag) : tag_(tag) {}
    // Never copied, so passing one to printf's `...`, which would read the tag's address as the words, does not compile.
    Text(const Text &) = delete;
    Text &operator=(const Text &) = delete;

    operator const char *() const;
    constexpr const char *Tag() const { return tag_; }

private:
    const char *tag_;
};

// A value for a text's `{name}`: words, or a whole number with zeros in front up to `digits`.
struct Value {
    Value(const char *value_name, const char *value_words) : name(value_name), words(value_words) {}
    Value(const char *value_name, long long value_number, int value_digits = 0)
        : name(value_name), number(value_number), digits(value_digits)
    {
    }
    // An int is exact, so a literal 0 is the number and not a null pointer to words.
    Value(const char *value_name, int value_number, int value_digits = 0)
        : Value(value_name, static_cast<long long>(value_number), value_digits)
    {
    }

    const char *name;
    const char *words = nullptr;  // nullptr: the number
    long long number = 0;
    int digits = 0;
};

// Writes `text` into `out` with each `{name}` replaced by its value, cut at a character's edge when it does not fit, and
// always ended. A `{name}` with no value stays as it is. Returns `out`. A pure function of its arguments.
const char *Format(char *out, size_t size, const char *text, std::initializer_list<Value> values);

}  // namespace language
