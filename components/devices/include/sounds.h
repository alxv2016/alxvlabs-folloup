// FolloUp's sound words — tick, at end, error, success, recording start, recording stop, lock, unlock and complete —
// each one of DESIGN.md's sound tokens (design_tokens.h `kSound*`), chosen by the person by ear from candidates in the
// agent deck's 8-bit style. devices::Play(Word) plays one; the hardware test's audition lists them, and the bench
// console's `sound <name>` plays one by its token's name (DESIGN → Motion → Sound; FEEDBACK §10).

#pragma once

#include <cstddef>
#include <cstdint>

#include "design_tokens.h"
#include "sound_rules.h"

namespace devices::sound {

enum class Word : uint8_t { kTick, kAtEnd, kError, kSuccess, kRecordingStart, kRecordingStop, kLock, kUnlock, kComplete };

struct NamedSound {
    Word word;
    const char *id;    // the console's name, `sound <id>`, and the token's: sound.<id>
    const char *name;  // the word, as the audition row says it
    const char *what;  // the chosen sound, as the row's value says it
    Sound sound;
};

// In Word's order, so kSounds[Word] is that word's.
inline constexpr NamedSound kSounds[] = {
    {Word::kTick, "tick", "Tick", "Click", Of(design_tokens::kSoundTick)},
    {Word::kAtEnd, "at-end", "At end", "Double tick", Of(design_tokens::kSoundAtEnd)},
    {Word::kError, "error", "Error", "Womp womp", Of(design_tokens::kSoundError)},
    {Word::kSuccess, "success", "Success", "Rise", Of(design_tokens::kSoundSuccess)},
    {Word::kRecordingStart, "recording-start", "Recording start", "Nudge up", Of(design_tokens::kSoundRecordingStart)},
    {Word::kRecordingStop, "recording-stop", "Recording stop", "Nudge down", Of(design_tokens::kSoundRecordingStop)},
    // Lock and unlock: the earlier firmware's two, two octaves up into the band, as 45 ms notes round a 15 ms rest (its
    // 28 ms notes are a tick's length and may click rather than pitch: the person's B, on a V1.0, 2026-12-24). They are
    // told from success, which shares the pitches, by the full square against its 25 % pulse, 105 ms against 260 and
    // the rest.
    {Word::kLock, "lock", "Lock", "Fall", Of(design_tokens::kSoundLock)},
    {Word::kUnlock, "unlock", "Unlock", "Rise", Of(design_tokens::kSoundUnlock)},
    // A Mark complete that took, in place of success (DESIGN → Motion → Sound).
    {Word::kComplete, "complete", "Complete", "Ta-ta-taa", Of(design_tokens::kSoundComplete)},
};
inline constexpr size_t kSoundCount = sizeof(kSounds) / sizeof(kSounds[0]);

constexpr const Sound &SoundOf(Word word)
{
    return kSounds[static_cast<size_t>(word)].sound;
}

}  // namespace devices::sound
