// A stand-in for the board component's board.h, for the host tests: lvgl_display.h names its Display type, and the
// storage service holds the shared SPI bus — a test that compiles storage_service.cpp defines the two lock calls; the
// live model reads whether USB is plugged in — live_model_test defines UsbPresent.
#pragma once
namespace board {
struct Display {};
void LockSharedBus();
void UnlockSharedBus();
bool UsbPresent();
}  // namespace board
