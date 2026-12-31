// The services the live model reads, stood in for on the computer: the card, the archive, the clock, the gauge and USB,
// NVS, the recorder and the session, the transcription and summary services, Gemini and Wi-Fi. A screen test drawn from
// the live model (FOLLOUP_UI_PORT §6, step 3b) sets the world here, boots the live model over it with Boot(), and the
// screens draw what the ported logic makes of it — never a mock's variant. The behaviour of each stand-in is the
// service's own as live_model_test scripts it; that test keeps its own copies, which also count what the model asked.
// Every screen test that draws from the live model links tests/host/stand_ins/live.sources, which names this file.

#pragma once

#include <cstdint>
#include <ctime>
#include <map>
#include <string>
#include <vector>

#include "gemini_service.h"
#include "key_rules.h"
#include "lvgl_display.h"
#include "recording_archive_service.h"
#include "recording_session_service.h"
#include "storage_service.h"
#include "summary_service.h"
#include "web_portal.h"
#include "wifi_service.h"

namespace world {

namespace archive = recording_archive_service;

// --- The card and the archive ----------------------------------------------------------------------------------------
extern bool mounted;                          // a card in and mounted
extern bool card_changed;                     // what the next ReconcileCard answers
extern bool refresh_ok;                       // the archive's scan reads the card
extern std::vector<archive::RecordingEntry> listing;  // the card's recordings, `snippet` holding the
                                              // whole words, which ListRecordings gives as the index's snippets
extern esp_err_t list_status;                 // what ListRecordings answers
extern bool write_ok;                         // a write to a recording (delete, mark, retag) lands
extern int save_fails_at;                     // the save (1 on) that fails; 0 never
extern bool write_busy;                       // a write holds the card
extern bool formatting;                       // a format holds the card
extern bool stats_ok;                         // the card's space can be read
extern uint64_t free_bytes, total_bytes;
extern int used_percent;
extern esp_err_t format_answer;               // what the next RequestFormatSdCard answers

// The archive's counts, worked out from `listing` as the archive's scan does: recordings, notes, to-dos and the done
// ones, follow-ups. Boot() and every write set them; a test may set them by hand after.
extern archive::Snapshot counts;
void Count();

// One recording on the card: its id ("20261129-091500-ab12" style, which the lists sort by), its tag, its start in
// local time, its length in ms, its transcript ("" none), and its follow-up and completed marks.
archive::RecordingEntry Recording(const char *id, archive::RecordingTag tag, const std::tm &started, uint32_t ms,
                                  const char *transcript, bool follow_up = false, bool completed = false,
                                  bool follow_up_completed = false);

// A recording's words as the card holds them (ReadTranscript), when they differ from `listing`'s transcript, which
// stands for the index's; "" there is a file that fails to read. words_read_ok false fails every read, and
// words_reads logs each read's id in order.
extern std::map<std::string, std::string> card_words;
extern bool words_read_ok;
extern std::vector<std::string> words_reads;

// --- Archive (APP_ARCHITECTURE §12) ----------------------------------------------------------------------------------
// The stand-in's CountArchivable counts `listing` by the archive's own rule (Newer past kKeptRecordings, Archivable);
// -1 with no card, or with either of these false. StartArchive keeps the handler: the test moves and ends the Archive.
extern bool card_read;                        // the card read against the flash's copy (CardRead)
extern bool index_stands;                     // IndexStands
extern bool archive_starts;                   // what StartArchive answers
extern int archive_started;                   // StartArchive's calls that took
extern int refresh_asyncs;                    // RefreshAsync's calls
bool ArchiveRunning();                        // started and not yet ended
// The oldest `count` movable recordings leave `listing`, and the handler hears kMoving, as before a hold.
void ArchiveMoves(int count);
// The handler hears how it ended; with kDone the rest move first, and the archive tells the change.
void ArchiveEnds(archive::ArchiveOutcome outcome = archive::ArchiveOutcome::kDone);

// --- Scan files (APP_ARCHITECTURE §12) ------------------------------------------------------------------------------
// StartScan keeps the handler: the test reports the scan's reading and ends it. StopScan only counts: the test ends a
// stopped scan itself, as the archive's task does once the recording it reads is read.
extern bool scan_starts;                      // what StartScan answers
extern int scans_started, scan_stops;         // StartScan's calls that took, StopScan's that found one
bool ScanRunning();                           // started and not yet ended
// The handler hears kReading, `read` of `total`, as before a hold.
void ScanReads(int read, int total);
// The handler hears how it ended, with `found` and `unread` at kDone; kDone and kNone tell the archive changed first.
void ScanEnds(archive::ScanOutcome outcome, int found = 0, int unread = 0);

// --- The clock, the gauge, USB and NVS -------------------------------------------------------------------------------
extern bool clock_valid;
extern std::tm now;                           // the local time ReadLocalTime answers
extern bool clock_write_ok;
extern int zone;
extern bool sync_ok;
extern bool gauge;                            // the fuel gauge found
extern esp_err_t battery_err;
extern int percent, current_ma;
extern bool usb;                              // USB plugged in
extern bool onboarded_stored;                 // NVS's app_state/onboarded
extern uint8_t onboarded_value;
extern bool arch_mark_stored;                 // NVS's app_state/arch_told, the archive's told mark over 25
extern uint8_t arch_mark_value;
extern int voice_reads;                      // NVS's voice namespace opened to read Mic and Wake word

// A local time: year, month 1–12, day, hour, minute.
std::tm At(int year, int month, int day, int hour, int minute);

// --- Recording, transcription, summaries and Gemini ------------------------------------------------------------------
extern recording_session_service::Snapshot session;  // what the session's GetSnapshot answers
extern bool press_down_ok, long_press_ok, tag_saves;
// A save the session takes (SubmitTagSelection of Note, To-do or Idea), as its own does — both off by default:
// `tag_writes_card` writes the clip to the card as the archive's SaveClip does (the listing gains "rec_<n>" at `now`,
// the clip's session.duration_ms long, 3 s with none, and the archive tells the change; save_fails_at refuses one),
// its id the session's last saved; `tag_transcribes` starts the clip's transcription with the save, as the session
// does with Gemini ready (phase Transcribing, the request in flight, transcribing_id the clip's).
extern bool tag_writes_card, tag_transcribes;
extern bool transcription_in_flight;
extern std::string transcribing_id;           // the recording BeginArchivedTranscription last began
extern bool gemini_ready, gemini_network;
extern bool summary_request_ok;
extern summary_service::Snapshot summaries;  // the card's summaries, as the service holds them

// --- Wi-Fi -----------------------------------------------------------------------------------------------------------
extern wifi_service::UiState wifi;           // what GetUiState answers
extern wifi_service::ScanSnapshot scan;      // what GetScanSnapshot answers
extern bool wifi_accept;                     // the service takes a request
extern bool wifi_erase_ok;                   // a saved network's erase lands
extern uint8_t mac[6];                       // the station's MAC ReadStationMac answers: 24:0A:C4:A1:B2:C3, so the access
                                             // point is "Followup-A1B2C3"; read at Wi-Fi's start
extern char ap_password[13];                 // the access point's password ReadAccessPointPassword answers:
                                             // "k7m2x9pq4rtn", as ap_password_mock1.png draws it; "" before one is made

// --- Driving the live model ------------------------------------------------------------------------------------------
// Every field above back to its default: a card in with nothing on it, the clock unset, the gauge at 50 %, no USB,
// Welcome seen, Wi-Fi on and not joined, Gemini not ready.
void Reset();

// Boots the live model over the world: Install() once, then app_hooks' kBoardUp and kReady steps and one pass of the
// status task, so every accessor the screens read returns the live data. Again after the world changes, it reads it
// afresh, as a boot does. Call it with the display's lock free; it takes it as the device does. kReady runs once only,
// at the first Boot() with `board_up_only` off.
void Boot();

// Boot() stops after kBoardUp, as the device stands once Home is up and before kReady installs the recorder's, the
// summaries' and Wi-Fi's tables: a screen opened then reads none of them. Off by default and at Reset(); a later Boot()
// with it off runs kReady.
extern bool board_up_only;

// The live model was installed already, by folloup::Install() (folloup.cpp with the services' headers): Boot() runs
// the boot's steps over it and installs it no more. Call it before the first Boot().
void LiveInstalled();

// The status task's next poll, once: the card, the gauge and the clock read again, the archive listed again after a
// change, and each screen on top drawn again where its data changed.
void Poll();

// A poll the minute turns during, as the device's does: the status task has read the clock as it was, waits its 2 s, and reads it as `next` — the tick (`motion.clock-tick`) the
// bars and the lock screen draw (`valid` false: the clock is lost and reads as not set). Poll() alone starts the task over, so it reads the same minute twice and ticks nothing.
void PollAsMinuteTurns(const std::tm &next, bool valid = true);

// The archive tells the live model it changed, as its rescan does after a write on another task.
void ArchiveChanged();

// The storage service tells a format's step, as its worker does.
void FormatStep(storage_service::OperationPhase phase, esp_err_t error = ESP_OK);

// The summary service tells its outcome, as its worker does (summary_service::Event).
void SummaryEvent(const summary_service::Event &event);

// Wi-Fi's service tells a change, as its handlers' task does.
void WifiEvent(wifi_service::State state, const char *detail = "");

// Gemini's service tells a change (its key's check, the network), as its worker does: live_gemini reads
// gemini_ready and gemini_network afresh on LVGL's next pass, and the bar's star follows.
void GeminiEvent();

// The key stored (gemini_service::SetApiKey) and erased (ClearStoredApiKey) are the stand-in's own, as the service's: each sets the three below as the service does, and tells its event. Google's
// answer to the check of the stored key: accepted (ready), refused (a 400, 401 or 403: `key_refused`), or none (no answer, a 429 or a 5xx: neither).
extern bool gemini_configured, gemini_refused;
extern uint32_t gemini_stores;  // keys stored since the world began, as the service counts them
extern std::string gemini_status;
enum class GeminiAnswer { kAccepted, kRefused, kNone };
void GeminiAnswers(GeminiAnswer answer);

// The clock's sync ends, as timezone_service's sync task tells it (SetSyncHandler): `asked` when Save's RequestSync
// started it, not a join's. A sync that succeeded has set the clock first: set `now` to the network's time before.
void SyncEnds(bool succeeded, bool asked);

// A setup page write was decided, as the server's task tells it (web_portal::SetWriteHandler): the page has changed
// the services first — `now`, `zone`, the key or Wi-Fi's state; a join started carries `wifi.join_generation`.
void PageWrites(const web_portal::WriteOutcome &outcome);
// The setup page's time write landed: the clock set to the moment sent, or the zone moved (`zone_changed`) with the wall clock
// kept. The page has set `now` or `zone` in the services first.
void PageSetsTime(bool zone_changed);

// The transcription service tells its end, as its task does: the request no longer in flight, `transcript` its words
// ("" none) and `error_code` Gemini's ("RESOURCE_EXHAUSTED" its limit). The live model lands it on LVGL's next pass,
// where the session writes the words beside the recording it began.
void TranscriptionEnds(const char *transcript, const char *error_code = "");

// The frame LVGL draws next ends: what waited for it (lvgl_display::AfterNextFrame) runs.
void DrawFrame();

// --- The display's calls the screens' hooks and the live model make --------------------------------------------------
// world.cpp defines lvgl_display's Lock, Unlock, AfterNextFrame, RefreshBusy, HoldInput, DropStalePresses, InputDown,
// SleepPanel, SetOkHoldHandlers,
// SetUpOkChordHandler, SetOkDoublePressHandlers, SetPressGate and HoldGlass, keeping what each was handed here; a screen test defines the rest
// (Group, SetGroup, ClearGroup, the read hooks, PlayCue and the like) as before.
extern void (*ok_hold_start)();  // OK held past the hold, as record.cpp's hook asked
extern void (*ok_hold_end)();
extern void (*up_ok_chord)();    // OK pressed while UP is held, as power_off.cpp's hook asked
extern bool (*ok_double_live)();  // whether OK pressed twice means something now, as lock_screen.cpp's hook asked
extern void (*ok_double)();       // OK pressed twice, as lock_screen.cpp's hook asked
extern bool (*press_gate)(lvgl_display::Press);  // auto_sleep.cpp's gate on every press
extern bool glass_held;          // HoldGlass's last word
extern bool input_held;          // HoldInput's last word
extern lvgl_display::InputHold hold;  // the same word with the control it lets through: what input.cpp asks of a press
extern bool input_down;          // what InputDown answers: a key or a finger down, as the watcher reads the pins and the panel
extern bool refresh_busy;        // what RefreshBusy answers: a V1.0's scans still driving the glass after a frame's refresh-ready
extern int stale_marks;          // DropStalePresses' calls since Reset()
extern int panel_sleeps;               // SleepPanel's calls since Reset()
extern esp_err_t panel_sleep_answer;   // what SleepPanel answers: ESP_OK, or ESP_ERR_TIMEOUT as a BUSY timeout would
bool FrameWaiting();                   // something waits for the next frame's end (lvgl_display::AfterNextFrame)
// LVGL's timers now, and how many were made while lvgl_display's lock was held, since the test began: a boot step on
// the main task makes its timer under the lock, as LVGL's task is already running (archive_news, hands_free).
int TimerCount();
extern int timers_made_locked;

}  // namespace world
