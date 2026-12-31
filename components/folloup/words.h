// The words FolloUp's own screens share, as the approved tables have them (followups_strings3, sticky_strings2, vibe_strings1, notes_todos_strings1): the
// `ux-content-writer`'s, kept in one place so Follow-ups, the Sticky, Vibe check, Notes and To-dos say the same thing the same way. A curly apostrophe is \xE2\x80\x99 and
// the ellipsis \xE2\x80\xA6.

#pragma once

namespace folloup::words {

inline constexpr const char *kNoFollowups = "No follow-ups yet";
inline constexpr const char *kNoCard = "No SD card";
// A clock never set, in Home's date line and as the timeline's day header for the recordings saved with no date, which
// stand last; a row with no time says the status bar's "--:--" (FOLLOUP_UI_PORT §19, the lists).
inline constexpr const char *kDateNotSet = "Date not set";
inline constexpr const char *kTimeNotSet = "--:--";
inline constexpr const char *kTranscribing = "Transcribing\xE2\x80\xA6";  // Transcribing…
inline constexpr const char *kNoTranscript = "No transcript";
// What Archive recordings and Scan files answer while a recording transcribes (FOLLOUP_UI_PORT §15).
inline constexpr const char *kStillTranscribing = "A recording is transcribing. Try again when it\xE2\x80\x99s done.";

// The action Follow-ups', Notes' and To-dos' sheets share, the Delete dialog's action (the same word), and the word after a day's label when it runs onto the next page.
inline constexpr const char *kOpen = "Open";
inline constexpr const char *kDelete = "Delete";
inline constexpr const char *kContinued = "continued";

// The Delete dialog's message, and the news the screens that delete, follow up and transcribe tell (FOLLOUP_UI_PORT §10, §11, §12).
inline constexpr const char *kDeleteMessage = "The recording goes for good.";
inline constexpr const char *kDeleteNoCard = "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.";
// Follow-ups' refused Delete, and the refused Mark complete and Mark incomplete To-dos and Follow-ups both tell (FOLLOUP_UI_PORT §5, the person's yes of 2026-12-21).
inline constexpr const char *kDeleteFollowupFailed = "Couldn\xE2\x80\x99t delete the follow-up. Try again.";
inline constexpr const char *kCompleteFailed = "Couldn\xE2\x80\x99t mark complete. Try again.";
inline constexpr const char *kIncompleteFailed = "Couldn\xE2\x80\x99t mark incomplete. Try again.";
inline constexpr const char *kFollowed = "Added to follow-ups";
inline constexpr const char *kFollowFailed = "Couldn\xE2\x80\x99t add it to follow-ups. Try again.";
inline constexpr const char *kFollowNoCard = "Couldn\xE2\x80\x99t add it: no SD card. Insert one and try again.";
inline constexpr const char *kRemoved = "Removed from follow-ups";
inline constexpr const char *kRemoveFailed = "Couldn\xE2\x80\x99t remove it from follow-ups. Try again.";
// The no-SD-card sentence for an action whose own, "Couldn’t <action>: no SD card. Insert one and try again.", runs past 60 characters (notes_todos_strings1's section 6; FOLLOUP_UI_PORT §12).
inline constexpr const char *kNothingChanged = "No SD card, so nothing changed. Insert one and try again.";
inline constexpr const char *kTranscriptSaved = "Transcript saved";
inline constexpr const char *kTranscribeFailed = "Couldn\xE2\x80\x99t transcribe. Try again.";
inline constexpr const char *kTranscribeLimit = "Couldn\xE2\x80\x99t transcribe: Gemini\xE2\x80\x99s at its limit. Try later.";

// Record's sheet and news (FOLLOUP_UI_PORT §14): `settings_record_details_strings1.md` table 2 with `settings_record_details_strings2.md`, and `toast_and_summary_strings1.md` table 3.
inline constexpr const char *kSaveAs = "Save recording as";
inline constexpr const char *kRecordNote = "Note";
inline constexpr const char *kRecordTodo = "To-do";
inline constexpr const char *kRecordIdea = "Idea";
inline constexpr const char *kRecordDiscard = "Discard";
inline constexpr const char *kSaving = "Saving recording\xE2\x80\xA6";  // Saving recording…
inline constexpr const char *kRecordingSaved = "Recording saved";
inline constexpr const char *kRecordingDiscarded = "Recording discarded";
inline constexpr const char *kSaveFailed = "Couldn\xE2\x80\x99t save the recording. Check the SD card.";
inline constexpr const char *kRecordFailed = "Couldn\xE2\x80\x99t record. Try again.";
inline constexpr const char *kTooShort = "Recording too short to keep. Hold AI longer.";
inline constexpr const char *kNoSpeech = "No speech heard, so it wasn\xE2\x80\x99t kept. Speak closer.";
// A hold while Settings' Mic is off (FOLLOUP_UI_PORT §20).
inline constexpr const char *kMicOff = "Mic is off. Turn it on in Settings.";
// A flip of Settings' Mic or Wake word whose write was refused: the switch is back where it was
// (`voice_toast_strings3.md`, "A"; FOLLOUP_UI_PORT §20).
inline constexpr const char *kMicTurnOffFailed = "Mic didn\xE2\x80\x99t turn off. Try again.";
inline constexpr const char *kMicTurnOnFailed = "Mic didn\xE2\x80\x99t turn on. Try again.";
inline constexpr const char *kWakeWordTurnOffFailed = "Wake word didn\xE2\x80\x99t turn off. Try again.";
inline constexpr const char *kWakeWordTurnOnFailed = "Wake word didn\xE2\x80\x99t turn on. Try again.";
inline constexpr const char *kSavedNoTranscriptLimit = "Saved, no transcript. Gemini\xE2\x80\x99s at its limit; try later.";
inline constexpr const char *kSavedNoTranscript = "Saved, no transcript. Open it to try again.";

}  // namespace folloup::words
