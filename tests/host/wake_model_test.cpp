// The wake word's stand-in on the host (components/wake_word/no_pack/wake_model.cpp; WAKE_WORD §7.4), ported from Byte
// 90's tests/wake_word/test_wake_model.cpp: no model and no phrase, so wake_word::Available() is false and nothing
// listens in a build with -DWAKE_WORD_PACK=OFF. The pack's own is wake_model_pack_test.cpp. Plain: no ESP-IDF, no LVGL.
// Run: bash tests/host/run.sh wake_model

#include <cstdio>

#include "../../components/wake_word/no_pack/wake_model.cpp"

using namespace wake_word;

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

}  // namespace

int main()
{
    const Model &model = PackModel();
    Check(model.data == nullptr && model.size == 0, "the stand-in hands out no model");
    Check(model.phrase != nullptr && model.phrase[0] == '\0', "the stand-in names no phrase");
    Check(&PackModel() == &model, "the stand-in's is one for the boot");
    std::printf("wake_model: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
