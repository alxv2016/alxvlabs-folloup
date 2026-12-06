// The words FolloUp's own screens share, as the approved tables have them (followups_strings3, sticky_strings2, vibe_strings1, notes_todos_strings1): the
// `ux-content-writer`'s, kept in one place so Follow-ups, the Sticky, Vibe check, Notes and To-dos say the same thing the same way. A curly apostrophe is \xE2\x80\x99 and
// the ellipsis \xE2\x80\xA6.

#pragma once

namespace folloup::words {

inline constexpr const char *kNoFollowups = "No follow-ups yet";
inline constexpr const char *kNoCard = "No SD card";
inline constexpr const char *kTranscribing = "Transcribing\xE2\x80\xA6";  // Transcribing…
inline constexpr const char *kNoTranscript = "No transcript";

// The action Follow-ups', Notes' and To-dos' sheets share, the Delete dialog's action (the same word), and the word after a day's label when it runs onto the next page.
inline constexpr const char *kOpen = "Open";
inline constexpr const char *kDelete = "Delete";
inline constexpr const char *kContinued = "continued";

// The Delete dialog's message, and the news the screens that delete, follow up and transcribe tell (FOLLOUP_UI_PORT §10, §11, §12).
inline constexpr const char *kDeleteMessage = "The recording goes for good.";
inline constexpr const char *kDeleteNoCard = "Couldn\xE2\x80\x99t delete: no SD card. Insert one and try again.";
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

}  // namespace folloup::words
