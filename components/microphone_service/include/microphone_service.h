// The microphone service, ported from the earlier firmware's with its names and logic kept (FOLLOUP_UI_PORT §19, slice
// 3): the PDM channel behind Init, Enable, Disable and ReadSamples, and the level of the last read. The one owner of the
// microphone — `devices`' listener and the capture both go through it, one at a time (STICKY_HARDWARE_SPECS §4.2).

#ifndef MICROPHONE_SERVICE_H_
#define MICROPHONE_SERVICE_H_

#include <cstddef>
#include <cstdint>

#include "esp_err.h"

namespace microphone_service {

constexpr uint32_t kSampleRateHz = 16000;

esp_err_t Init();
bool IsInitialized();
// Takes the microphone: the claim is atomic, so of two callers one gets it and the other gets ESP_ERR_INVALID_STATE at
// once, even while the first is still in PDM_EN's 20 ms lead; nothing is shared. The old's answered ESP_OK to a second
// caller (STICKY_HARDWARE_SPECS §4.2). A failed Enable holds nothing.
esp_err_t Enable();
// Powers the microphone off and lets the claim go. Only the caller whose Enable answered ESP_OK calls it: a Disable
// from anyone else cuts the holder, since the claim keeps no name.
esp_err_t Disable();
esp_err_t ReadSamples(int16_t* dest, size_t sample_count, size_t* samples_read,
                      uint32_t timeout_ms);
uint8_t CalculateLevelPercent(const int16_t* samples, size_t sample_count);
uint8_t LastInputLevelPercent();
void LogDebugStatus();

// What the port adds to the old. Whether the microphone is claimed now, for a status line: never a check before Enable,
// which is the claim itself.
bool IsEnabled();
// Reads and drops `ms` of the enabled channel's samples, and leaves the last level alone: the power-up and the PDM
// filter's start swing far louder than a room, so a level or a capture starts after them (`kMicLevelSettleMs`,
// STICKY_HARDWARE_SPECS §4.2).
esp_err_t DiscardMs(uint32_t ms);
// The last ReadSamples block's swing about its own mean, in raw samples: the larger of its peak over the mean and its
// mean over its trough. The capture rides a slow offset of 1400 to 1900, which the level's mean of |sample| counts as
// sound; the swing leaves it out, as the session's speech check does with its 700 (FOLLOUP_UI_PORT §20). 0 before any
// read; DiscardMs leaves it alone.
uint16_t SwingAboutMean(const int16_t* samples, size_t sample_count);
uint16_t LastInputSwing();

}  // namespace microphone_service

#endif  // MICROPHONE_SERVICE_H_
