// Where the app plugs together — the shell's extension points, so the shell never names a feature (APP_ARCHITECTURE
// §1), and the core's own boot steps go in the way a feature's do (APP_ARCHITECTURE §3).
//
// A feature is a component listed in main/app_features.def. main calls app_shell::Install() — the core's own
// registrations — then each feature's <name>::Install(), then app_shell::Run(). An Install() only registers here — no
// hardware, no tasks, nothing drawn — and the shell runs what was registered as it boots.
//
// Single owner, no lock: registration happens on the main task before app_shell::Run(), which calls Seal() before the
// first read. A registration after Seal() is logged and ignored. The tables are fixed-size; a registration past one is
// logged and dropped, naming the table — raise its size here.

#pragma once

#include <cstddef>
#include <cstdint>

#include "lvgl.h"

namespace app_hooks {

// The points in app_shell::Run() where registered steps run, in boot order and, within one, in registration order —
// the core's first. All on the main task.
//   kBoardUp  the board is up: its rails, buses and devices; nothing is drawn yet
//   kReady    the shell is up and home is on screen; start a feature's services and tasks here
//   kLate     the last thing in Run()
enum class Phase : uint8_t { kBoardUp, kReady, kLate };

inline constexpr size_t kMaxBootSteps = 24;  // the bench build registers the most; a step past the table is dropped

// --- The registering side: called from an Install() -----------------------------------------------------------

void OnBoot(Phase phase, void (*step)());

// What a feature adds to the home screen, built under the LVGL lock after the shell's own content.
inline constexpr size_t kMaxHomeBuilders = 8;
void OnHomeBuilt(void (*build)(lv_obj_t *home));

// Home was entered — at boot, and on every return to it — so a feature that shows something on home can refresh it, or push a screen over it before the first
// full refresh: the root screen's OnEnter calls these, under the LVGL lock. Names no feature.
inline constexpr size_t kMaxHomeEntered = 4;
void OnHomeEntered(void (*entered)());

// A bench word a feature adds to the serial console: a line that starts with `word` (then a space or the end) runs `run` with the rest of
// the line, `nullptr` when there is none. The console that reads the line is whichever feature owns the UART (bench_console).
inline constexpr size_t kMaxConsoleWords = 16;
void OnConsoleWord(const char *word, void (*run)(const char *arg));

// --- The shell's side: called from app_shell::Run() -----------------------------------------------------------

void Seal();
void RunBoot(Phase phase);
void BuildHome(lv_obj_t *home);
void EnterHome();
// Runs the registered word `line` starts with; false when it starts with none.
bool RunConsoleWord(const char *line);
// The registered words, for the console's help: how many, and the word at `index`.
size_t ConsoleWordCount();
const char *ConsoleWord(size_t index);

}  // namespace app_hooks
