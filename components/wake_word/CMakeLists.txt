# wake_word — "Hey Sticky" (WAKE_WORD §1): a microWakeWord streaming model run with TensorFlow Lite Micro
# (espressif/esp-tflite-micro, ESP-NN's kernels) on features from microWakeWord's micro frontend
# (esphome/esp-micro-speech-features), and its listener, which runs it on the Sticky's PDM microphone through
# microphone_service on a task of its own. wake_logic.h is its pure part, host-tested in tests/host/wake_logic_test.cpp.
# A shared component that names no feature: folloup decides when it listens (FOLLOUP_UI_PORT §20).
#
# The model is the pack's: pack/ holds the person's "Hey Sticky" and the source that hands it out; with
# -DWAKE_WORD_PACK=OFF, or without the folder, no_pack/ stands in with none and Available() is false (WAKE_WORD §7.4).
set(wake_root "${CMAKE_CURRENT_LIST_DIR}")
if(EXISTS "${wake_root}/pack/pack.cmake" AND NOT "${WAKE_WORD_PACK}" STREQUAL "OFF")
    set(WAKE_PACK_DIR "${wake_root}/pack")
else()
    set(WAKE_PACK_DIR "${wake_root}/no_pack")
endif()
set(WAKE_PACK_SOURCES)
set(WAKE_PACK_EMBED)
include("${WAKE_PACK_DIR}/pack.cmake")
list(TRANSFORM WAKE_PACK_SOURCES PREPEND "${WAKE_PACK_DIR}/")
list(TRANSFORM WAKE_PACK_EMBED PREPEND "${WAKE_PACK_DIR}/")

idf_component_register(
    SRCS "wake_word.cpp" "listener.cpp" ${WAKE_PACK_SOURCES}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "."
    EMBED_FILES ${WAKE_PACK_EMBED}
    PRIV_REQUIRES espressif__esp-tflite-micro esphome__esp-micro-speech-features esp_timer freertos heap log
                  microphone_service board_config
)

# The frontend and the model run every 10 ms while it listens: compiled -O2, over the build's -Og (WAKE_WORD §8). The
# two libraries are managed components, so the project's root CMakeLists sets theirs.
target_compile_options(${COMPONENT_LIB} PRIVATE -O2)
