// Power-off: OK pressed while UP is held opens "Shut down device?" over the screen on top, and its Ok turns the Sticky off — the
// earlier firmware's chord, dialog and shutdown (`app_shell.cpp`'s chord and `ShutdownTask`, `power_service::RequestShutdown`), kept
// (FOLLOUP_UI_PORT §19). The chord reaches it through `lvgl_display::SetUpOkChordHandler`, registered at `app_hooks::Phase::kReady`.

#pragma once

namespace folloup::power_off {

// Registers the chord's handler with `app_hooks` (called from `folloup::Install`).
void Install();

// What only the device does, set by the live model at boot: whether the card is being written — the chord does nothing then, as
// the earlier firmware's did — and the leaving itself, run once the bar's power mark is on the glass. With none set, as on the
// host, nothing is busy and Ok leaves nothing.
struct Leaving {
    bool (*busy)();
    void (*leave)();
};
void SetLeaving(const Leaving *leaving);

// The chord, as the keys tell it, from the keypad's read on LVGL's task: deferred to LVGL's next pass (`lv_async_call`), since it
// builds the dialog.
void OnChord();

// What the deferred call runs, and what a test calls: opens the dialog over the screen or overlay on top, unless the card is
// being written, a dialog or the keyboard is open, or Ok was already chosen (FOLLOUP_UI_PORT §19). Under the lock.
void Open();

// The leaving fell through — the board still runs after deep sleep: the keys come back and the power mark goes, as the earlier
// firmware's `ShutdownTask` gave them back on a failed shutdown, so the glass promises nothing it did not do. Under the lock.
void Failed();

}  // namespace folloup::power_off
