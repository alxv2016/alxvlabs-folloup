// What the server does to a body's text before it lets go of it (APP_ARCHITECTURE §10; SECRETS §5): a secret — the
// Gemini key, a Wi-Fi password — is read from a write's body, handed to its service, and must not be left in the heap by
// free(). Byte 90's, with only cJSON, so the host builds it as it is (tests/host/portal_wipe_test). No route writes yet:
// the write routes of the later slices end every body through FreeBody.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "cJSON.h"
#include "portal_logic.h"

namespace web_portal {

// Zeroes `n` bytes in a way the compiler may not drop as a dead store.
inline void Wipe(void *p, size_t n)
{
    volatile uint8_t *bytes = static_cast<volatile uint8_t *>(p);
    while (n-- > 0) {
        *bytes++ = 0;
    }
}

// A parsed body's every string wiped where it sits — a value, and a name the tree owns — whichever member held it: a
// second "key" member, or a body that is no object. The walk goes no deeper than kMaxNesting, which the parse is held
// to (Nesting), so it needs no more than that of the server's small stack.
inline void WipeTree(cJSON *node, int depth = 0)
{
    for (; node != nullptr; node = node->next) {
        const int type = node->type & 0xFF;
        if ((type == cJSON_String || type == cJSON_Raw) && node->valuestring != nullptr) {
            Wipe(node->valuestring, std::strlen(node->valuestring));
        }
        if ((node->type & cJSON_StringIsConst) == 0 && node->string != nullptr) {
            Wipe(node->string, std::strlen(node->string));
        }
        if (depth < kMaxNesting) {
            WipeTree(node->child, depth + 1);
        }
    }
}

// The one way a body's tree is ended, on every path: wiped, then freed. Null is nothing.
inline void FreeBody(cJSON *body)
{
    WipeTree(body);
    cJSON_Delete(body);
}

}  // namespace web_portal
