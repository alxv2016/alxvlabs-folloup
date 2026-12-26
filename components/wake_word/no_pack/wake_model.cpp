// The stand-in: no wake word, so wake_word::Available() is false and nothing listens (WAKE_WORD §7.4).
#include "../wake_model.h"  // by its path, so the host test compiles this file as it is

namespace wake_word {

const Model &PackModel()
{
    static const Model model{nullptr, 0, "", 0.f, 0, 0, 0};
    return model;
}

}  // namespace wake_word
