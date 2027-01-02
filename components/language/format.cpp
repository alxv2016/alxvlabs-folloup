#include <cstdio>
#include <cstring>

#include "language/text.h"

namespace language {

const char *Format(char *out, size_t size, const char *text, std::initializer_list<Value> values)
{
    if (size == 0) {
        return out;
    }
    size_t n = 0;
    bool full = false;
    const auto put = [&](const char *from, size_t count) {
        const size_t room = size - 1 - n;
        size_t take = count;
        if (take > room) {
            take = room;
            while (take > 0 && (static_cast<unsigned char>(from[take]) & 0xC0) == 0x80) {
                --take;  // inside a character: back to its first byte
            }
            full = true;
        }
        std::memcpy(out + n, from, take);
        n += take;
    };
    while (*text != '\0' && !full) {
        const Value *value = nullptr;
        size_t name = 0;
        if (*text == '{') {
            name = std::strcspn(text + 1, "}");
            for (const Value &v : values) {
                if (text[1 + name] == '}' && std::strlen(v.name) == name && std::memcmp(v.name, text + 1, name) == 0) {
                    value = &v;
                }
            }
        }
        if (value == nullptr) {
            const size_t plain = 1 + std::strcspn(text + 1, "{");
            put(text, plain);
            text += plain;
            continue;
        }
        if (value->words != nullptr) {
            put(value->words, std::strlen(value->words));
        } else {
            char number[24];
            put(number, static_cast<size_t>(
                            std::snprintf(number, sizeof number, "%0*lld", value->digits, value->number)));
        }
        text += name + 2;
    }
    out[n] = '\0';
    return out;
}

}  // namespace language
