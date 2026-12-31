#include "hands_free.h"

#include "app_hooks.h"
#include "hands_free_rules.h"
#include "lock_screen.h"
#include "lvgl.h"
#include "lvgl_display.h"
#include "model.h"
#include "record.h"
#include "router/router.h"

namespace folloup::hands_free {

namespace {

// How often the conditions are looked at: a phrase heard waits at most this long for its recording, and a press, an
// overlay or a sleep stops the listener within it.
constexpr uint32_t kPollMs = 200;

bool s_listening = false;  // what the listener was last asked, so each change is asked once

hands_free_rules::Moment Now()
{
    const RecordData &record = Record();
    return {Voice().mic,
            Voice().wake_word,
            Asleep(),
            router::OverlayOpen(),
            lock_screen::Locked(),
            record.phase == RecordPhase::kRecording || record.phase == RecordPhase::kChoosing,
            record.card,
            NothingResponds()};
}

void OnTimer(lv_timer_t *)
{
    Poll();
}

// A kReady step runs on the main task, with LVGL's task already running, so the timer list is LVGL's to guard.
void Hook()
{
    lvgl_display::Lock();
    lv_timer_create(OnTimer, kPollMs, nullptr);
    lvgl_display::Unlock();
}

}  // namespace

void Install()
{
    app_hooks::OnBoot(app_hooks::Phase::kReady, Hook);
}

void Poll()
{
    const bool listen = hands_free_rules::Listen(Now());
    // The phrase is acted on only while it still could be. The listener has let the microphone go by now — it raises
    // the heard flag only after MicHeld() falls — so the recording finds it free. One heard as the glass was covered
    // or the setting turned off is dropped.
    if (TakeWakeWord() && listen) {
        s_listening = false;  // the listener stopped itself on hearing it
        record::BeginHandsFree();
        return;
    }
    if (listen != s_listening) {
        s_listening = ListenForWakeWord(listen) && listen;
    }
}

void ReleaseMic()
{
    // Whatever the poll last asked: a stop it sent may still be in flight, the listener still in its start and settle.
    // A listener already off returns at once.
    ReleaseWakeWordMic();
    s_listening = false;
}

}  // namespace folloup::hands_free
