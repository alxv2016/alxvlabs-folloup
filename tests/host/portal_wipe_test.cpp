// What the setup page's server does to a write's parsed body before it frees it (components/web_portal/portal_wipe.h),
// ported from Byte 90's tests/web_portal/test_portal_wipe.cpp: every string of the tree is zeroed in place, so the
// Gemini key or a Wi-Fi password leaves no text in the heap — the member the handler read, a second member of the same
// name, a body that is no object, a name, a nested value. The strings are read through the pointers the parse gave,
// between the wipe and the free (APP_ARCHITECTURE §10; SECRETS §5). Built with the managed cJSON.
// host-sources: managed_components/espressif__cjson/cJSON/cJSON.c
// Run: bash tests/host/run.sh portal_wipe

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../../components/web_portal/portal_wipe.h"
#include "cJSON.h"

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

// Whether any of `n` bytes at `p` is non-zero.
bool Holds(const char *p, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        if (p[i] != 0) {
            return true;
        }
    }
    return false;
}

// The tree of `text`, wiped; true when the `index`th member called `member` held text before and holds none after.
bool WipesValue(const char *text, const char *member, int index)
{
    cJSON *root = cJSON_Parse(text);
    if (root == nullptr) {
        return false;
    }
    const cJSON *found = nullptr;
    int seen = 0;
    for (const cJSON *c = root->child; c != nullptr; c = c->next) {
        if (c->string != nullptr && std::strcmp(c->string, member) == 0 && seen++ == index) {
            found = c;
        }
    }
    if (found == nullptr || !cJSON_IsString(found)) {
        cJSON_Delete(root);
        return false;
    }
    const char *value = found->valuestring;
    const size_t n = std::strlen(value);
    const bool before = Holds(value, n);
    web_portal::WipeTree(root);
    const bool after = Holds(value, n);
    cJSON_Delete(root);
    return before && !after;
}

// FreeBody's own order, seen from cJSON's free: what the watched string holds at the moment it is freed.
const char *g_watched = nullptr;
size_t g_watched_n = 0;
bool g_clear_at_free = false;
void *HookMalloc(size_t n) { return std::malloc(n); }
void HookFree(void *p)
{
    if (p != nullptr && p == g_watched) {
        g_clear_at_free = !Holds(g_watched, g_watched_n);
    }
    std::free(p);
}

// Wipe, and a member's value wherever the parse put it.
void TestValues()
{
    using namespace web_portal;

    char buf[8] = {'s', 'e', 'c', 'r', 'e', 't', '!', '!'};
    Wipe(buf, sizeof(buf));
    Check(!Holds(buf, sizeof(buf)), "Wipe zeroes every byte");

    Check(WipesValue("{\"agent\":\"gemini\",\"key\":\"AIzaSECRETSECRET\"}", "key", 0),
          "a key's value is wiped where the parse put it");
    Check(WipesValue("{\"key\":\"FIRSTSECRET\",\"key\":\"SECONDSECRET\"}", "key", 1),
          "a second member of the same name is wiped too, though a handler reads only the first");
    Check(WipesValue("{\"key\":\"FIRSTSECRET\",\"key\":\"SECONDSECRET\"}", "key", 0), "and the first");
    Check(WipesValue("{\"ssid\":\"Home\",\"password\":\"hunter2hunter2\"}", "password", 0),
          "a Wi-Fi password is wiped");
}

// A body of another shape: an array, a bare string, a nested value, a name.
void TestShapes()
{
    using namespace web_portal;

    cJSON *array = cJSON_Parse("[\"SECRETONE\",\"SECRETTWO\"]");
    const char *one = array->child->valuestring;
    const char *two = array->child->next->valuestring;
    WipeTree(array);
    Check(!Holds(one, 9) && !Holds(two, 9), "an array of strings is wiped, every element");
    cJSON_Delete(array);

    cJSON *bare = cJSON_Parse("\"BARESECRET\"");
    const char *text = bare->valuestring;
    WipeTree(bare);
    Check(!Holds(text, 10), "a bare string is wiped");
    cJSON_Delete(bare);

    const char *nested_text = "{\"a\":{\"b\":[\"DEEPSECRET\"]}}";
    cJSON *nested = cJSON_Parse(nested_text);
    const char *deep = nested->child->child->child->valuestring;
    Check(Nesting(nested_text, std::strlen(nested_text)) <= kMaxNesting,
          "three levels are within what the parse takes");
    WipeTree(nested);
    Check(!Holds(deep, 10), "a string three levels down is wiped");
    cJSON_Delete(nested);

    cJSON *named = cJSON_Parse("{\"NAMESECRET\":1}");
    const char *name = named->child->string;
    WipeTree(named);
    Check(!Holds(name, 10), "a member's name is wiped");
    cJSON_Delete(named);
}

// FreeBody's order, and no body at all.
void TestFreeBody()
{
    using namespace web_portal;

    cJSON_Hooks hooks = {HookMalloc, HookFree};
    cJSON_InitHooks(&hooks);
    cJSON *freed = cJSON_Parse("{\"key\":\"FREEDSECRET\"}");
    g_watched = freed->child->valuestring;
    g_watched_n = std::strlen(g_watched);
    g_clear_at_free = false;
    FreeBody(freed);
    Check(g_clear_at_free, "FreeBody hands the heap back with the key's text already zeroed");
    g_watched = nullptr;
    cJSON_InitHooks(nullptr);

    WipeTree(nullptr);
    FreeBody(nullptr);
    Check(true, "no body, nothing to wipe, nothing to free");
}

}  // namespace

int main()
{
    TestValues();
    TestShapes();
    TestFreeBody();
    std::printf("portal_wipe: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
