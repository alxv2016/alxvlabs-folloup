# wake_word — "Hey Sticky" (WAKE_WORD §1): a microWakeWord streaming model run with TensorFlow Lite Micro
# (espressif/esp-tflite-micro, ESP-NN's kernels) on features from microWakeWord's micro frontend
# (esphome/esp-micro-speech-features), and its listener, which runs it on the Sticky's PDM microphone through
# microphone_service on a task of its own. wake_logic.h is its pure part, host-tested in tests/host/wake_logic_test.cpp.
# A shared component that names no feature: folloup decides when it listens (FOLLOUP_UI_PORT §20).
#
# model/ holds "Hey Sticky", open source and built into every image: its .tflite, embedded, its manifest and the
# source that hands it out (WAKE_WORD §7.4).
idf_component_register(
    SRCS "wake_word.cpp" "listener.cpp" "model/wake_model.cpp"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "."
    EMBED_FILES "model/hey_sticky.tflite"
    PRIV_REQUIRES espressif__esp-tflite-micro esphome__esp-micro-speech-features esp_timer freertos heap log
                  microphone_service board_config
)

# The frontend and the model run every 10 ms while it listens: compiled -O2, over the build's -Og (WAKE_WORD §8). The
# two libraries are managed components, so the project's root CMakeLists sets theirs.
target_compile_options(${COMPONENT_LIB} PRIVATE -O2)
