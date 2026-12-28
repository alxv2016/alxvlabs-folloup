// The wake word, "Hey Sticky": the person's open-source microWakeWord v2 model and its manifest's settings
// (hey_sticky.json, beside it), kept as the manifest gives them until the Sticky measures otherwise (WAKE_WORD §7.1).
// tests/host/wake_model_test.cpp holds the two to the same values.
#include "../wake_model.h"  // by its path, so the host test compiles this file as it is

// EMBED_FILES names the symbols from the file's basename, hey_sticky.tflite.
extern const uint8_t kModelStart[] asm("_binary_hey_sticky_tflite_start");
extern const uint8_t kModelEnd[] asm("_binary_hey_sticky_tflite_end");

namespace wake_word {

const Model &HeySticky()
{
    static const Model model{
        kModelStart, static_cast<size_t>(kModelEnd - kModelStart), "Hey Sticky", 0.90f, 5, 30000, 10};
    return model;
}

}  // namespace wake_word
