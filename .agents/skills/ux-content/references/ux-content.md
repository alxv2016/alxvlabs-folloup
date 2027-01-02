# UX Content

How the words on FolloUp's glass are written — every title, label, button, status line, toast, error and empty state a
person reads on the reTerminal Sticky's 480 × 800 e-paper panel, and every outcome its buzzer sounds. It covers how they
sound, how they read, how they are set in Bitcount Single, and what each element says. It also covers how they work for
people with no screen reader to lean on, people with cognitive disabilities and people reading in a second language.
People read it to write or judge a screen's words; coding agents read it, through the `ux-content` skill, before they
write, change or review a UI string.

**Where it lives.** In the `ux-content` skill, beside the steps and the string check that apply it —
[its SKILL.md](../SKILL.md).

**Source of truth.** FolloUp's own content decisions — its voice, sentence case, its word list, how a button is
labelled, its dates and numbers — live in [DESIGN.md](../../../../DESIGN.md) → Voice & Content Strategy, and the keys'
conventions in DESIGN → Focus and input and DESIGN → Accessibility. They win over this reference. This reference wins
for the rules, and its sources (§7) for what the guides themselves say.

**What it builds on.** The floors are the `accessibility` skill's: words and names (`ACCESSIBILITY §4`), entries and
errors — when an entry is checked and where the problem is said (`ACCESSIBILITY §9`), status messages
(`ACCESSIBILITY §10`), sensory instructions, a row that goes somewhere and consistent names (`ACCESSIBILITY §13`), and a
device with no screen reader (`ACCESSIBILITY §14`). Where a message puts focus is `FOCUS §9`'s. When a pending, done or
failed state shows, and that success is said only once it happened, is the `input-and-feedback` skill's `FEEDBACK §3`
and `FEEDBACK §5`. A destructive action's dialog and its first focus are `DESIGN_BRIEF §13`'s and DESIGN → Components →
The kit → Dialog's. This doc does not restate them; it says how the words are written.

**The device.** A 3.97-inch glass read in a glance from a fridge, a desk or a wall. Its fonts, Bitcount Single and
Noto Sans SC for Chinese, are compiled at one bit a pixel and hold only the glyphs they are converted with. Input is touch on the GT911 and three keys, UP, DOWN and OK;
a buzzer has a few set sounds and no speaker; there is no screen reader. Every refresh costs time and battery, so a word that changes is a refresh.
LVGL names are LVGL 9's.

**Stability.** Cite this doc as `UX_CONTENT §n`. Do not renumber; add new material under the next free number.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Voice and tone](#1-voice-and-tone) | FolloUp's one voice, a tone set by the moment; you, not the user; no "we" |
| 2 | [Clear and short](#2-clear-and-short) | The four tests, front-loading, cutting, plain words, the reason before the request, the room each element has on the glass |
| 3 | [Mechanics](#3-mechanics) | Sentence case, punctuation, numbers and units, dates from the RTC, abbreviations, the glyphs the fonts hold |
| 4 | [Names and consistency](#4-names-and-consistency) | One name per thing, DESIGN's word list, naming a feature or a setting, verbs for the keys and touch |
| 5 | [Patterns by element](#5-patterns-by-element) | Titles, buttons, rows that go somewhere, fields, settings, dialogs, errors, empty states, success, waits, news, Welcome, hints |
| 6 | [Accessible content](#6-accessible-content) | The criteria that govern words, the visible word as the name, status lines and toasts, cognitive accessibility, inclusive language, translation |
| 7 | [Sources](#7-sources) | Apple; the other design systems; the standards; research; where the guides disagree and what this doc chooses; LVGL |

---

## 1. Voice and tone

**FolloUp has one voice and many tones: the voice is who is speaking, the tone is how they speak to someone in this
moment** — the same Sticky is brisk on "Marked complete" and plain and calm on "Couldn’t save the time. Try again."
(§7.1, §7.2).

### 1.1 Voice

- **FolloUp's voice is DESIGN → Voice & Content Strategy → Voice's: calm, plain and warm** — short sentences, everyday
  words, no exclamation marks, no jargon, since the glass is read in passing.
- **The voice holds on every screen and overlay, the dialogs and the host's kit page included**; nothing in a corner of the
  product gets a different personality.
- **A new trait is added to DESIGN.md with a pair of examples**, one that sounds like FolloUp and one that does not — a
  trait with no example is a wish.

### 1.2 Tone

**Set the tone from four things: why the words are there (to inform, to ask, to confirm), what the person is doing,
how they are likely to feel, and what is at stake.**

| The moment | The tone | On the Sticky |
| --- | --- | --- |
| Something failed, or is blocked | Plain, calm, specific | "Couldn’t scan for networks. Try again." — no joke, no exclamation, no apology for a routine fault |
| First use, or something unfamiliar | Patient, explanatory | Welcome's cards: one idea a card, the reason before the request |
| A routine task, done often | Brief | "Marked complete", "Moved to to-dos" |
| A step that cannot be undone | Serious, transparent | "Delete this note?" — "Delete", with Cancel first in the walk |
| Something achieved | Warm, in proportion | Says what was done; a small win gets a small word |

- **Match the tone to the stakes** — a light word on a heavy moment reads as indifference, a heavy word on a light one
  as alarm.
- **No humour in the words that tell the person what happened** — it wears thin on the tenth glance at the fridge and
  rarely survives translation. Sample content in a draft or a test's stand-in data may be playful; it is content, not the product
  speaking.

### 1.3 Who is speaking, and to whom

- **Speak to the person as "you"** — never "the user", "the owner" or "the customer" on the glass.
- **Prefer no subject at all for a status**: "Couldn’t connect", "Idea deleted". Status words that name no one are the
  shortest and blame no one.
- **No "we"** — FolloUp is a device on a wall, not a company in the room; "Couldn’t reach Gemini", not "We couldn't
  reach Gemini".
- **"Your" only where ownership matters** — "Couldn’t summarize your notes" where the summary is of theirs; "Notes",
  never "Your notes", as a title.
- **"My" only in the person's own voice** — a consent they give, never a label on their things.

---

## 2. Clear and short

**Every string passes four tests, in this order, and is edited in four passes the same way: it has a purpose, it is as
short as it can be, it sounds like a person, and it means one thing** (§7.2, §7.4).

| Pass | The question | Typical edits |
| --- | --- | --- |
| Purpose | Does it help the person do what they came to do, right here? | Cut words that serve no decision; add the missing next step or reason |
| Short | Can any word go without losing meaning? | Drop filler ("just", "really", "please", "successfully"), repetition, "you can" |
| Human | Would a person say it aloud to someone? | Replace system-speak ("An error occurred", "Operation completed") with what happened |
| One meaning | Could it be read two ways, or misread at a glance? | Specific verbs, one term per thing, no double negatives |

### 2.1 Put the important words first

- **People glance; they read the first words of a line and decide whether to read on** — start a title, a row, a status
  line and each toast with the words that carry its meaning (§7.4). From across a room the first words may be all that
  is read.
- **Lead with the reason, then the request, when the reason is what persuades**: "To summarize your notes, connect to
  Wi-Fi", not "Connect to Wi-Fi to summarize your notes".
- **One idea a sentence, one idea a screen** — the second idea is the second screen, the second sentence, or Welcome.

### 2.2 Cut

- **Remove every word that has no job** — adverbs and adjectives that add nothing ("quickly", "easily", "really"),
  pleasantries ("please" in an instruction), and anything said twice.
- **Keep a word that changes what the person expects** — "automatically" is information; "easily" is not.
- **Never restate the title on a button** — under "Delete this note?" the button is "Delete" (DESIGN → Voice & Content
  Strategy → Labels and states).
- **Never trail off with an ellipsis**, except in the two places it means something (§3.2).

### 2.3 Plain words

- **Use the common word**: "use", not "utilise"; "end", not "terminate"; "connect", not "establish a connection";
  "restart", not "reboot".
- **Say what the person sees and does, never how the firmware is built** — "Restarting", not "Rebooting the ESP32";
  "Saving…", not "Writing to the SD card"; a feature is named for what it gives them (§4.2).
- **No idioms, metaphors or culture-bound references** — they confuse readers in a second language, people who read
  literally, and translators (§6.4).
- **Define a term the person must learn where it first appears**, or replace it — "Vibe check" is taught by its screen's
  title and words, never assumed.
- **Active voice and the present tense by default**; the passive only where the actor is unknown or irrelevant.
- **State things positively** — "at least 8 characters", not "no fewer than 8"; never a double negative.

### 2.4 Length and room

**Short is a means, not the goal: the right length is the fewest words that answer the person's next question.** The
guides' numbers are heuristics that help an editor notice a long string, never limits a string is cut to fit (§7.4).
FolloUp's rooms are the glass's arithmetic, from DESIGN → Typography → Reading, DESIGN → Voice & Content Strategy and
DESIGN → Components, measured in Bitcount at the role's size, and the table gives each element's room.

| Element | Its role | The room |
| --- | --- | --- |
| A full-width or compact button | `label`, 18 px a character | 22 characters (19 beside a glyph) |
| A half button, a dialog's button | `label` | 10 characters (7 beside a glyph) |
| A third-width button, the keyboard's foot | `label` | 6 characters (none beside a glyph) |
| A home row's name, its line | `label`, `body` | 22 and 33 characters |
| A Wi-Fi network's name | `caption` | 28 characters |
| A text field | `label` | 19 characters |
| A title bar's title | `caption`, 16 px a character | 36 characters |
| The status line | `caption`, two lines of 27 | 54 characters, written to fit two lines |
| A toast | `caption`, three lines of about 23 | Three lines; no approved string takes a fourth |
| Words people read | `body` | 24 characters a line across the content, wrapped |

- **The room is a label's width in pixels, in the compiled fonts at one bit a pixel, on a glass that never scrolls sideways.**
  Measure the longest string in the host build at the role's real size (`tests/host`), or count it against the table;
  [ux_proxies.py](../scripts/ux_proxies.py) measures each sized element's strings against these rooms.
- **A string that does not fit wraps, or the element is rethought; it is never cut to the box** — cut words are wrong
  words. A label set to `LV_LABEL_LONG_MODE_WRAP` grows in height, so the layout leaves it the lines; a list's band is
  cut to whole rows (DESIGN → Layout → Paging).
- **`LV_LABEL_LONG_MODE_DOTS` cuts, and is only for text the person supplied** — a network's name, a note's first line —
  whose whole text is one press away (DESIGN → Typography → Reading). LVGL writes those dots as three full stops and
  offers no other character (DESIGN → Voice & Content Strategy → Labels and states).
- **Never `LV_LABEL_LONG_MODE_SCROLL` or `_SCROLL_CIRCULAR`** — a marquee is motion, which e-paper cannot show and
  trying costs a refresh a step (DESIGN → Motion → Nothing animates).
- **A button's words fit it on one line, shortened, never cut or wrapped** (DESIGN → Voice & Content Strategy → Labels
  and states).
- **A larger text setting is open (DESIGN → Accessibility)** — until it exists, a string's room is measured at the
  role's one size; when it comes, every string is measured again one role up.

---

## 3. Mechanics

### 3.1 Case

**Sentence case for everything on the glass — titles, labels, buttons, rows, tags, messages: capitalise the first word
and proper nouns only** (DESIGN → Voice & Content Strategy → Voice). It survives translation, and Bitcount holds the
lowercase letters as well as the capitals (§3.4).

- **Never all capitals for words** — harder to read in a run, read as shouting, and on the glass at a glance the word
  shapes go. The keys' names are the one capitalised set — UP, DOWN, OK, as printed on the case — and they appear on
  Welcome's cards alone (§5.13).
- **Proper nouns keep their capitals** — FolloUp, Gemini, Wi-Fi, ALXV Labs, a person's network name as they typed it.
- **Refer to an on-glass element in the case it is shown in.**

### 3.2 Punctuation

- **No full stop on a label, a button, a title, a row or a one-line status**; a message of whole sentences ends each one
  with its stop — "Couldn’t save the time. Try again."
- **No colon after a field label** — the layout already ties the label to its field.
- **No exclamation mark, ever** — DESIGN's voice has none; the string check (U3) flags each.
- **The ellipsis means two things only**: a command that needs more before it acts, and work under way ("Connecting…",
  "Transcribing…"). It is the one character "…" (U+2026), never three full stops; Bitcount holds it (DESIGN → Voice &
  Content Strategy → Labels and states).
- **The apostrophe is "’" (U+2019)** — "Couldn’t" — in the glyph ranges, as every string FolloUp writes uses it.
- **No quotation marks round the name of a control you refer to** — write the name exactly as shown.
- **A question mark only on a real question** — a dialog's title that asks ("Delete this note?") earns one.

### 3.3 Numbers, units, dates and times

- **Numerals for every quantity on the glass** — "3 of 5", "6 s"; a glass is glanced at, and digits are found faster
  than words.
- **A unit on every measured number, with a space**: "6 s", "20 MB"; a percentage with no space, "80%" (DESIGN → Voice &
  Content Strategy → Dates, times and numbers).
- **Ranges with "to"** — "1 to 10 s"; an en dash only where room forces it.
- **Dates and times come from the PCF8563's clock and the time zone set in Time** (`TZ`, `localtime_r`, `strftime`), in
  DESIGN's forms — "Today, 8:12", "Yesterday", then "Mon 17 Nov" — and the clock in the person's 12- or 24-hour setting.
- **A clock that is not set says so** — "--:--" in the status bar, "Date not set" — never 1970.
- **Figures keep their width** — Bitcount's digits are one width, so a changing number redraws the same area and costs
  the smallest refresh (DESIGN → Typography → Reading).
- **No false precision** — a battery percentage in the steps the BQ27220 can support; a time left only when it is
  honest.
- **Every symbol a string writes is a glyph the compiled fonts must hold** (§3.4).

### 3.4 Abbreviations, symbols and glyphs

- **Spell it out unless the abbreviation is the word people use** ("Wi-Fi", "SD card", "AM", "PM").
- **"For example", not "e.g."; "that is", not "i.e."; no "etc.", "and/or" or "via"** — they read oddly and translate
  badly.
- **Words, not symbols, in a sentence**: "and", not "&"; "about", not "~".
- **A glyph never carries meaning alone, and never stands in a sentence for a word** (§6.2); the glyphs that stand
  without a word are DESIGN → Exceptions' closed set — the icon button's, the signal, the check and the lock, the
  status glyphs.
- **Every character a string uses is a glyph the compiled fonts hold: Bitcount's, or Noto Sans SC's for Chinese**
  (`TYPOGRAPHY §18`) — a missing glyph draws as a box or nothing
  (`DESIGN_BRIEF §6`; `LV_USE_FONT_PLACEHOLDER` decides which). The rules here call for "…" (U+2026), "’" (U+2019) and
  "–" (U+2013) beside ASCII, so the glyph ranges list them; dropping a rule because its character is missing is the
  wrong fix — add the glyph.
- **LVGL's built-in symbols (`LV_SYMBOL_…`) are not FolloUp's** — its glyphs are the widgets kit's (`widgets::Glyph`),
  drawn at one bit a pixel.

---

## 4. Names and consistency

### 4.1 One name for one thing

- **Each thing, action and setting has exactly one name, on every screen, in every row, toast, status line and dialog**
  — "Note" here and "Memo" there is two things to a reader; the floor is `ACCESSIBILITY §13` (WCAG 3.2.4).
- **DESIGN → Voice & Content Strategy → Words FolloUp uses is the word list** — Idea, To-do, Note (the three kinds of
  capture); Follow-up (one kept in view); Sticky (a follow-up shown as a card); Vibe check (deciding whether an idea is
  still worth keeping); Summary (Gemini's short version); Record, never "capture" or "dictate", on a button. A new term
  joins it in the change that brings it in, with the words not to use and its meaning.
- **A flow's buttons are a set**: one word to begin, one to go on ("Next", never "Continue" beside it), one to finish
  ("Done").
- **The same action keeps its verb in its button, its dialog, its status and its toast**: "Delete" → "Delete this
  note?" → "Delete" → "Note deleted"; "Mark complete" → "Marked complete".
- **The keys have one name each, everywhere they are named**: UP, DOWN and OK, as printed on the case — never "the
  button" on one card and "the key" on another; OK is the key's name, and a button reads "Ok" only on the confirm
  §5.2 allows.

### 4.2 Naming a feature or a setting

- **Name it for what the person gets, not for how it works** — "Summary", not "Gemini transcription"; "Setup guide",
  not "Onboarding carousel".
- **Prefer the plain, expected word over a coined one**; a name a person must learn is a cost they pay on every screen,
  and DESIGN's few coined names (Sticky, Vibe check) are each taught where they first appear.
- **A setting is named for what it turns on or does, and its words say what happens when it is on** — people infer the
  off state.
- **A toggle's label names the setting; the toggle shows its state** — never "Sound on" where it could be read as a
  state or a command.
- **Test a name by saying it inside a sentence**: "Turn on ___", "___ is off".

### 4.3 Verbs for each input

**The words on a screen say what is true, never which key or gesture does what (DESIGN → Accessibility).** Where a
verb for an input is needed — on Welcome, which teaches the keys, and in docs — use the input's own word and name the
key, as the table sets out.

| Input | Its own verbs |
| --- | --- |
| UP, DOWN | "Press UP", "press DOWN"; "hold" for a held key that walks on |
| OK | "Press OK"; "press OK twice" to lock; "hold OK" to record |
| OK and UP together | "Hold OK and UP" to turn FolloUp off |
| The touch panel | "Tap", "swipe up", "swipe down" — never the only way to anything (DESIGN → Focus and input) |

- **Never "click", "double-click" or "long-press"** — they are a computer's words; a person presses a key.
- **Never "tap on" or "click on".**
- **"Turn on" and "turn off", not "enable", "disable" or "toggle"**, for anything a person switches (§7.5).
- **"Enter" information; "type" only for pressing the on-glass keyboard's keys.**
- **Never only a direction, a shape or a place as the way to find a control** — "the button on the right" fails anyone
  who cannot see it; name the control or the key (`ACCESSIBILITY §13`, WCAG 1.3.3). DESIGN's conformance names the keys
  "UP" and "OK", never by their position.

---

## 5. Patterns by element

**What each element says, and how: its job, its shape, and a before and after.** The rules every pattern follows are
§1–§4; what each needs with no screen reader is §6. The examples are FolloUp's own strings or written in its voice.

### 5.1 Titles

**A title tells the person where they are or what they are doing** — the screen's name, the task, or the question. It
is the screen's `headline`, the first line of its content, under the status bar (DESIGN → Layout → Regions).

| Kind | Shape | Example |
| --- | --- | --- |
| Content | A noun for what is on the screen | "Notes", "Follow-ups", "Wi-Fi" |
| Task | The one job the screen does | "Vibe check" — a named task, taught by its screen |
| Question | The decision, asked | "Delete this note?", "Format SD card?" |

- **Every screen has a title, and no two different screens share one** — the floor is `ACCESSIBILITY §4` (WCAG
  2.4.2).
- **The title matches the row that opens it** — Home's "Notes" opens "Notes" (§5.3).
- **Never the product's name on its own screens**, and never "Welcome" as a title that names nothing.

### 5.2 Buttons and actions

**A button names what happens in one word — "Save", "Keep", "Discard", "Record" — and a second word only where one
would be unclear** (DESIGN → Voice & Content Strategy → Labels and states).

- **A specific verb, never a generic one** — "Save", "Join", "Delete", "Format"; not "OK", "Yes", "Submit", "Go" or
  "Confirm" on its own. OK is the key's name.
- **"Ok" confirms only where the dialog's title names the action and its message asks the question** — "Shut down
  device?" over "Your device will power off. Do you want to continue?", with Cancel and Ok; where either leaves the
  action unnamed, the button names it (DESIGN → Voice & Content Strategy → Labels and states).
- **Never restate the title or the object it names** — under "Delete this note?" the button is "Delete"; in a list of
  actions, "Make it a to-do".
- **No articles, no end punctuation, sentence case.**
- **A pair is the action and the way out**: "Delete" and "Cancel". "Cancel" always means back out with nothing changed.
- **The keyboard's action is named for what it does** — "Join", "Done" (DESIGN → Components → The kit → Keyboard).
- **The icon button's closed set is named by its glyph alone** (DESIGN → Exceptions → The icon button); every other
  button carries words.
- **A button that is busy keeps its word, and the wait is said in the toast or the status line** (§5.10), so the
  button's width never changes and no extra refresh draws it.

| Before | After | Why |
| --- | --- | --- |
| OK / Cancel on "Discard this recording?" | Discard / Cancel | The action names its result |
| Submit | Save | The verb is the outcome |
| Yes / No | Delete / Cancel | Read without the question |
| Delete note, under "Delete this note?" | Delete | The title already names the note |

### 5.3 Links

**A row that goes somewhere says where, read alone** — "Notes", "Wi-Fi", "Setup guide", never "More" or "Details" on
their own; the floor is `ACCESSIBILITY §13` (WCAG 2.4.4). FolloUp has no links; this section holds its rows that open a
screen.

- **Two rows that open the same screen have the same words; two that open different screens, different words.**
- **The row's words match the title of the screen it opens**, so the person knows they arrived.

### 5.4 Form fields

**A field has a label, a placeholder and an error, each with one job and one pattern, set out in the table.**

| Part | Job | Pattern |
| --- | --- | --- |
| Label | Names what goes in | A short noun, always visible, over the field: "Password", "Network" |
| Placeholder | An example of the format, never the label | `caption`, beside a visible label (DESIGN → Typography → Scale and roles) |
| Error | What is wrong and how to fix it | §5.7 |

- **The floors — a visible label, an error tied to its field, when an entry is checked — are `ACCESSIBILITY §9`'s.**
  This section says what the label and the error say.
- **An `lv_textarea`'s placeholder (`lv_textarea_set_placeholder_text`) is an example, never the label.**
- **Ask only for what the task needs, and never ask twice for what the person already gave** — a network joined once
  keeps its password.
- **Typing on the on-glass keyboard is slow** — a key at a time, each a partial refresh — so a rule a field holds is
  known before the first key, and checked when the action is pressed, not key by key.

### 5.5 Settings and toggles

- **The name is what it turns on, in a few words; the words under it, if any, say what happens when it is on.**
- **The state is the control's own** — the toggle shows on or off in its thumb; the row's state word, in `body`, says it
  for a row that has one (DESIGN → Components).
- **A setting that cannot be changed now says why, in words** — a disabled row's reason in `caption`, solid
  `text-secondary`, beside or under it, never the sparse dither alone (DESIGN → Colors → Contrast floors).

### 5.6 Confirmations

**Ask only before something that cannot be undone, or that the person may not expect; a confirmation asked too often is
answered without reading.** FolloUp asks in a dialog (DESIGN → Accessibility: "a destructive action asks first in a
dialog").

- **The title is the specific action, asked**: "Delete this note?", "Format SD card?" — not "Are you sure?" and not
  "Confirm".
- **The message says what will happen and whether it can be undone, only if the title has not**: "Everything on the
  card goes for good."
- **The action is one verb, and Cancel is the way out**: "Delete" and "Cancel"; never "Yes" and "No". The dialog opens
  with focus on Cancel for a destructive action (DESIGN → Components → The kit → Dialog).
- **A confirmed destructive action sounds the press's tick alone**, and its outcome says what is done ("Note
  deleted") (DESIGN → Motion → Sound).

| Before | After |
| --- | --- |
| Confirm format — Cancel / Confirm | Format SD card? Everything on the card goes for good. — Cancel / Format |
| Are you sure you want to delete? — Yes / No | Delete this note? — Cancel / Delete |

### 5.7 Errors

**An error names what went wrong and the next step — "Couldn’t reach Wi-Fi. Check the network in Settings." — blames
no one, and leaves the fix one action away** (DESIGN → Voice & Content Strategy → Labels and states). Prevent it first; an
error many people hit is a design to change, not a message to write.

| Kind | When | Shape | Example |
| --- | --- | --- | --- |
| Inline | An entry is wrong | What the field needs, in the field's own words | "Wrong password. Check it and try again." |
| Recoverable | An action failed and can be tried again | What failed. What to do | "Couldn’t save the time. Try again." |
| Blocking | FolloUp cannot go on until something changes | What is unavailable, and what fixes it | "No SD card. Insert one to format it." |
| Needs something | Something the feature needs is missing | What is needed, said as a fact | "Couldn’t mark complete: no SD card." |

- **Name the thing and the action, never "Error", a code alone, or "Something went wrong" when the cause is known.**
- **Say what the person can do** — the next step with its verb first; where the fix is elsewhere, name the screen
  ("in Settings").
- **No blame and no alarm** — not "invalid", "illegal", "failed to"; not "Oops", "Uh-oh", or a joke.
- **"Sorry" only when FolloUp failed the person at a cost to them** — a lost recording; never for a routine fault.
- **When the cause is unknown, do not invent one** — say what failed and the way out: "Couldn’t summarize your notes.
  Try again."
- **Keep what the person entered** — an error never clears a field or a recording.
- **An error is said in words on the glass and sounds `sound.error` as its words are set** (DESIGN → Motion → Sound) —
  in the status line where the screen reserves one, in a toast where it does not; a decision the person must make now is
  a dialog (`FOCUS §9`).

| Before | After |
| --- | --- |
| The operation could not be completed (code 12). | Couldn’t save the time. Try again. |
| Invalid password | Wrong password. Check it and try again. |
| Error: SD | No SD card. Insert one to format it. |
| Oops! Something went wrong :( | Couldn’t scan for networks. Try again. |

### 5.8 Empty states

**An empty screen says what is empty, or why, and never how to fill it** — "No follow-ups yet", "No to-dos yet",
"No SD card" (DESIGN → Voice & Content Strategy → Labels and states). A key or a gesture is taught in Welcome alone
(DESIGN → Accessibility), so the next action is the screen's own control, never a sentence about one.

| Kind | Shape | Example |
| --- | --- | --- |
| First use | What will be here, as a fact | "No notes yet" |
| Nothing to act on | What the action needs is missing | "No notes to summarize yet", "No ideas to check" |
| No results | What was not found | "No networks found" |
| Not possible now | What is missing | "No SD card" |

- **Neutral, never negative** — "No notes yet", not "You have no notes"; no exclamation.
- **Never put something essential only in an empty state** — it is gone the moment the screen fills.

### 5.9 Success and status

- **Say what has been done, in the past tense, no "successfully", no exclamation**: "Marked complete", "Idea deleted",
  "Moved to to-dos".
- **Say it only once it happened** — `sound.success` and its words come when the action has succeeded, never for a
  request merely sent (DESIGN → Motion → Sound; `FEEDBACK §3`, `FEEDBACK §5`). "Marked complete" comes with
  `sound.complete` in its place.
- **Confirm only what the person cannot see** — a row that moved, a toggle that flipped is its own confirmation; a
  result the glass does not show gets its words.
- **An outcome is told once** — a screen built again after Home shows it quietly, with no toast and no sound
  (DESIGN → Components → The kit → Toast).

### 5.10 Progress and waiting

- **A wait says what is happening, with a present participle and the ellipsis**: "Transcribing…", "Connecting…",
  "Formatting SD card…", never "Loading" (DESIGN → Voice & Content Strategy → Labels and states).
- **A wait shows nothing for its first second, then still words** (`motion.wait-indicator`); nothing moves, and
  nothing updates on its own faster than every 5 s (DESIGN → Motion → Waits and things that update on their own).
- **Say how long only when it is honest** — no countdown that jumps, no percentage FolloUp cannot keep.
- **The end of the wait says how it ended** — done or failed (§5.7, §5.9), in the same place, replacing the wait.

### 5.11 Notifications

**The Sticky has no notification centre: news is the status line under a screen's title, or a toast on a screen with
no band, and a sound by its kind** (DESIGN → Components → The kit → Status line, Toast).

- **The news first; the detail after it** — "Connected to Maple Cafe Guest".
- **Specific and worth a refresh** — every word drawn is a partial refresh; news that asks nothing and changes nothing
  is not drawn.
- **Something the person must decide now is a dialog**, never a status line or a toast.
- **A sound alone never carries the news** — the words are on the glass too (`ACCESSIBILITY §2`). A setup page
  write's words are on the page (DESIGN → Exceptions → A setup page write sounds on the Sticky).

### 5.12 Permission requests

There is no platform permission prompt on the Sticky. A consent FolloUp asks for — to send a recording to Gemini — is a
dialog (§5.6) that says what the person gets and what is sent.

### 5.13 Onboarding

**Welcome is the one screen that teaches the keys and the device, like an instruction manual, in plain steps**
(DESIGN → Accessibility). It opens at the first run and from Settings' Setup guide.

- **One idea a card** — the keys' conventions taught once, as DESIGN → Accessibility sets them: UP and DOWN move or
  step, OK presses, a hold of OK records, a held key repeats, and the first press shows the ring and moves nothing.
- **Name the key and its verb** — "Hold OK: record", "DOWN: move down" — the one place a key and its job stand together
  on the glass.
- **Skippable, never forced back**, and found again in Settings.
- **The words that teach the keys appear on no other screen** — the rule that keeps every other screen free of a
  legend (§5.14).

### 5.14 Help, hints and tooltips

- **There are no tooltips** — no hover; help is a word on the glass, or Welcome behind Settings' Setup guide.
- **No hint stands for an interaction, unusual or not** — no "UP or DOWN steps", "OK keeps", "Hold OK cancels", "Tap
  each corner mark", "Press Listen" in a footer, sheet, roller, dialog, empty state or caption, on any screen but
  Welcome. Every overlay and the host's kit page are included (DESIGN → Accessibility; `ACCESSIBILITY §14`).
  A legend the
  code draws today is a defect to remove, never a precedent to copy.
- **A screen states what is true** — "Asleep", "Off", "Turns on in 60 s", "No tap yet" — and never which key or gesture
  does what.
- **The interface implies its interactions** — a button looks pressable, a roller shows its neighbours, an open control
  has its heavier ring (DESIGN → Accessibility).

---

## 6. Accessible content

**The words a device needs so that everyone can use it.** The floors are the `accessibility` skill's, and each row
below names the one it meets; this section says what the writer does about each. Contrast, type size, target size and
focus are not words, and live there too.

### 6.1 The success criteria that govern words

**WCAG 2.2's criteria that a writer meets or breaks** — the level, what each asks of the words, and the floor that
owns it (§7.3). The Sticky is closed functionality with no screen reader: the criteria that need one give way to
`ACCESSIBILITY §14` and DESIGN → Accessibility → Conformance, so every word on the glass is the only name its control
has.

| SC | Level | What the words do | Floor |
| --- | --- | --- | --- |
| 1.1.1 Non-text Content | A | A glyph that carries meaning has a word for its purpose, or is one of DESIGN → Exceptions' glyphs without a word; decoration has none | `ACCESSIBILITY §4` |
| 1.3.1 Info and Relationships | A | A meaning shown by layout, the ring or the inversion is also in words where it matters | `ACCESSIBILITY §4` |
| 1.3.3 Sensory Characteristics | A | Keys are named, "UP", "OK", never by position or shape | `ACCESSIBILITY §13` |
| 1.4.1 Use of Color | A | A state the dither or the inversion shows is also said: a disabled control's reason in words | `ACCESSIBILITY §2` |
| 2.2.1 Timing Adjustable | A | Only a toast's outcome, a password's last character and a hands-free recording's save sheet, which saves as Note, leave on a timer (DESIGN → Exceptions), and no words warn of it | `ACCESSIBILITY §8` |
| 2.4.2 Page Titled | A | Every screen has a `headline` that says what it is | `ACCESSIBILITY §4` |
| 2.4.4 Link Purpose (In Context) | A | A row's words say where it goes | `ACCESSIBILITY §13` |
| 2.4.6 Headings and Labels | AA | Headings and labels describe their topic or purpose | `ACCESSIBILITY §4` |
| 3.1.3 Unusual Words | AAA | Vibe check and Sticky are taught where they appear; jargon is not used | This doc, §2.3 |
| 3.1.4 Abbreviations | AAA | An abbreviation is the word people use, or spelled out | This doc, §3.4 |
| 3.1.5 Reading Level | AAA | Short sentences in everyday words — simplify first | This doc, §6.4 |
| 3.2.4 Consistent Identification | AA | One function, one name, everywhere | `ACCESSIBILITY §13` |
| 3.3.1 Error Identification | A | An error is identified and described in words on the glass | `ACCESSIBILITY §9` |
| 3.3.2 Labels or Instructions | A | Input has a label; no instruction is drawn but on Welcome | `ACCESSIBILITY §9`, `§14` |
| 3.3.3 Error Suggestion | AA | A known fix is suggested | `ACCESSIBILITY §9` |
| 3.3.4 Error Prevention | AA | Deleting is confirmed in a dialog | `ACCESSIBILITY §9` |
| 3.3.7 Redundant Entry | A | What the person already entered is not asked again | `ACCESSIBILITY §9` |
| 4.1.2 Name, Role, Value | n/a on a closed device | Every control carries a word; its state is drawn | `ACCESSIBILITY §4`, `§14` |
| 4.1.3 Status Messages | n/a on a closed device | A status is written to be understood on its own, and sounds by its kind | `ACCESSIBILITY §10` |

- **The A and AA criteria are the floor; the AAA criteria on words are this doc's target** — plain words, taught terms
  and spelled-out abbreviations cost a writer little and help many.

### 6.2 The visible word as the name

**There is no screen reader, so the visible word is the name; the floor that every control carries one is
`ACCESSIBILITY §4`'s, and how the word is chosen is this section's.**

- **An accessible name is never drawn as text to stand in for a screen reader** — words on the glass do not replace one
  (EN 301 549 5.1.3.1 asks for speech or touch, not text); a control's own word is its name (DESIGN → Accessibility).
- **A glyph's word is its action** — "Record", "Close", "Delete"; the glyphs without a word are DESIGN → Exceptions'
  closed set, each with the names it carries in DESIGN (the mic's "Ready to record", "Recording", "Can’t record: no SD
  card").
- **The visible words are the name everywhere else too** — in Welcome, in the README's product page; "Record" on the
  glass is never "Capture" in a guide.
- **Names in a list are distinct** — an actions sheet's rows each name their own result: "Mark complete", "Make it a
  to-do", "Delete".
- **A word changes when the control's action changes** — "Mark complete" to "Mark incomplete".

### 6.3 Status and error messages

**How a status reaches the person is `ACCESSIBILITY §10`'s; where focus sits when a message appears is `FOCUS §9`'s.
This section says how the message reads.**

- **A status is glimpsed, or caught only by its sound, so its first words say the outcome** ("Saved", "Couldn’t
  save") and the detail follows.
- **Its sound tells its kind** — `sound.success` for a done, `sound.error` for a failure, silence for info and a wait —
  and the words say the rest (DESIGN → Motion → Sound). Info, success and error look alike on the status line; the words
  and the sound tell them apart.
- **A status is written to be understood without the screen round it** — "Connected to Home Studio", "Idea deleted",
  "Couldn’t scan for networks" make sense alone; "Done" does not.
- **The status line holds two lines of `caption`, 54 characters** — written to fit two lines, since a long word can
  spill a third before the cap (DESIGN → Components → The kit → Status line).
- **A toast holds three lines of about 23 characters**, its mark beside the first (DESIGN → Components → The kit →
  Toast).
- **A toast's outcome is read in 5 s** — it leaves that long after it shows, or at the next press not on its raiser, so
  its first words say the outcome. A status stays until the next change of screen or its caller retracts it, and a
  toast's wait until its outcome (DESIGN → Exceptions → The toast's outcome leaves by itself).

### 6.4 Cognitive accessibility

**Clear words help everyone and are essential for people with cognitive and learning disabilities** — the W3C's
patterns for usable content (§7.3), applied as the rules below.

- **Common words** — start with titles, rows, buttons and errors; do not invent words beyond DESIGN's list.
- **Present tense, active voice, addressed to the person.**
- **Literal language** — no metaphors, similes or idioms, unless explained.
- **No double negatives and no nested clauses.**
- **One point a sentence, one task a screen** (DESIGN → Accessibility: "one task per screen").
- **Each step its own card** on Welcome, including the obvious ones.
- **Feedback for every action** — the buzzer's tick on every press, and words for every outcome.
- **Before a choice, its consequence** — a dialog's message says what goes for good.
- **Easy recovery** — a dialog before a delete, and an error that keeps what the person entered.

### 6.5 Inclusive language

- **Gender-neutral by default** — "they" for a person of unknown gender; never "he/she".
- **People first, as the community prefers** — mention a disability only when it matters.
- **No pity, no "normal"** — not "suffers from", "special needs", and not "normal" for people without a disability.
- **No violent, ableist or loaded terms where a plain one exists** — "stops responding", not "hangs"; "allow list" and
  "block list".
- **Avoid a sense verb where it is the only cue** — "A message appears" over "You'll see a message".
- **Questions do not assume** — a family, a gender, a country; ask only what the task needs.

### 6.6 Ready for translation

**FolloUp ships in two languages, English and Simplified Chinese, from one table
([APP_ARCHITECTURE §13](../../../../docs/APP_ARCHITECTURE.md#13-language)).** The person approved all 407 texts in both,
"Approve them all" (`[P]` 2027-01-01). A new or changed text is written in both.

For a further language, the shorter the English, the more it grows. Plan by the W3C guide's figures, gathered from
IBM's: a heuristic, as the growth depends on the language and the words.

| English length | Plan for a translation of |
| --- | --- |
| Up to 10 characters | 200–300 % |
| 11–20 | 180–200 % |
| 21–30 | 160–180 % |
| 31–50 | 140–160 % |
| 51–70 | 151–170 % (as the guide prints it) |
| Over 70 | About 130 % |

- **A layout wraps a string; it never fixes a label's width to the English** — on the glass that means a second line
  for words people read, and a shorter word for a button, which never wraps (§2.4).
- **Never build a sentence from fragments** — "Couldn’t connect to " + name works in English only; one whole string
  with a placeholder the translator can move ("Couldn’t connect to {name}"), and a note saying what it holds.
- **Plurals by the language's rules, or worded to avoid them** — "3 of 5".
- **Dates, times and numbers by rule** (§3.3), never assembled by hand.
- **No idioms, puns or culture-bound references; one word per concept.**
- **No text baked into images** — the glyphs and art carry no words.
- **A language Bitcount cannot draw needs a fallback font** at a flash cost, as Chinese has
  ([TYPOGRAPHY §18](../../design-system/references/typography.md#18-compiled-fonts-and-glyph-ranges)).

---

## 7. Sources

**Where this doc's rules come from, what each source gave it, and how it settles the places they disagree.** Every
rule is this doc's own wording, and its examples are FolloUp's strings or written for it — except those marked with
their source. The writing guides below are written for phones, computers and the web; this doc keeps their rules on
words and reads each for the Sticky's glass and its three keys. Read 2026-11-15; the LVGL names checked against LVGL
9's headers.

### 7.1 Apple

**Apple's guidance is a first source for the rules on words**: the Human Interface Guidelines' Writing page and the
component pages that carry rules for words, the Apple Style Guide, and four WWDC sessions on writing.

| Source | What it gave this doc |
| --- | --- |
| [HIG — Writing](https://developer.apple.com/design/human-interface-guidelines/writing) | Voice and tone; a word list; the important thing first; consistent flow buttons; errors that say how to fix; settings described by what they do on; avoid "we" in status text |
| [HIG — Alerts](https://developer.apple.com/design/human-interface-guidelines/alerts) | Alerts sparingly; the title says what happened; specific button verbs, not OK, Yes or No; Cancel always backs out; warn only before unexpected, irreversible loss |
| [HIG — Buttons](https://developer.apple.com/design/human-interface-guidelines/buttons) | A verb that names the result; the ellipsis for work under way |
| [HIG — Feedback](https://developer.apple.com/design/human-interface-guidelines/feedback) | Confirm success only for important actions; explain why a command can't run |
| [HIG — Onboarding](https://developer.apple.com/design/human-interface-guidelines/onboarding) | Fast, useful and optional; teach by doing |
| [HIG — Inclusion](https://developer.apple.com/design/human-interface-guidelines/inclusion) | "You", not "the user"; humour with care; a unique title per screen |
| [Apple Style Guide](https://support.apple.com/guide/applestyleguide/welcome/web) | Terms for each input (press; turn on); numbers and units; no "please" in instructions; no "e.g."; inclusive and disability language |
| [WWDC22 — Writing for interfaces](https://developer.apple.com/videos/play/wwdc2022/10037/) | Words as a conversation; the next question answered; no "Oops" |
| [WWDC25 — Make a big impact with small writing changes](https://developer.apple.com/videos/play/wwdc2025/404/) | Cut what adds nothing, keep what changes expectations; lead with the reason; the word-list columns |
| [WWDC26 — Craft clear names for features and labels](https://developer.apple.com/videos/play/wwdc2026/290/) | Name a feature for what it gives; the plain word; say the name inside a sentence |

- **Apple's platform conventions are not adopted** — title case for buttons and menus, notification interruption
  levels; this doc keeps the rules on words, not the platform's look.
- **Apple's Style Guide is written for documentation**; its terms ("turn on" rather than "enable", "enter" rather than
  "type", no "please", no "e.g.") are adopted here for interface words by choice (§7.5).

### 7.2 The other design systems

**Each design system below gave this doc the rules in its row.**

| Source | What it gave this doc |
| --- | --- |
| [Microsoft Writing Style Guide — top 10 tips](https://learn.microsoft.com/en-us/style-guide/top-10-tips-style-voice), [capitalization](https://learn.microsoft.com/en-us/style-guide/capitalization), [bias-free communication](https://learn.microsoft.com/en-us/style-guide/bias-free-communication) | Front-load, fewer words, verb-first instructions, cut "you can"; sentence case; bias-free terms |
| The legacy Windows 7 UX guide, still published, on [errors](https://learn.microsoft.com/en-us/windows/win32/uxguide/mess-error), [confirmations](https://learn.microsoft.com/en-us/windows/win32/uxguide/mess-confirm), [progress](https://learn.microsoft.com/en-us/windows/win32/uxguide/progress-bars) | Problem, cause, solution; "Cancel" leaves nothing; progress words |
| [Material — communication codelab](https://codelabs.developers.google.com/codelabs/material-communication-guidance), [Android for Cars — writing](https://developer.android.com/design/ui/cars/guides/foundations/writing-guidelines) | Errors with a solution; one term per concept; glanceable limits for a screen read in a moment |
| [Shopify Polaris — content](https://github.com/Shopify/polaris-react-archive/tree/main/polaris.shopify.com/content) | Lean writing; verb buttons; errors near the problem; "your", not "my" |
| [Atlassian — content](https://atlassian.design/foundations/content/voice-tone), [error](https://atlassian.design/foundations/content/designing-messages/error-messages), [success](https://atlassian.design/foundations/content/designing-messages/success-messages) | Message shape — a short title, one or two sentences, one action; no "successfully"; "please" can make a step sound optional |
| [GOV.UK — writing for user interfaces](https://www.gov.uk/service-manual/design/writing-for-user-interfaces), [error message](https://design-system.service.gov.uk/components/error-message/), [button](https://design-system.service.gov.uk/components/button/), [text input](https://design-system.service.gov.uk/components/text-input/) | Errors in the field's own words; never clear a field; labels always visible, no placeholder as a label, no colon; no "please" or "valid/invalid"; ranges with "to" |
| [Mailchimp content style guide](https://styleguide.mailchimp.com/voice-and-tone/) | Voice against tone; when in doubt, no joke; no exclamation in failure |

- **What they share is the consensus this doc rests on.** People scan, so the key words come first, in fewer and plain
  words, in sentence case. The voice says "you" in the active, a button takes a specific verb, and an error says what
  happened and what to do, without blame. One word names a concept, the voice is steady, the tone follows the moment,
  and the language is inclusive.

### 7.3 Accessibility standards

**Each accessibility standard below gave this doc the rules in its row.**

| Source | What it gave this doc |
| --- | --- |
| [WCAG 2.2 — Understanding](https://www.w3.org/WAI/WCAG22/Understanding/) | The criteria in §6.1, each from its Understanding page |
| [W3C — Making content usable for people with cognitive and learning disabilities](https://www.w3.org/TR/coga-usable/) | §6.4's patterns: clear words, simple tense, literal language, separate steps, feedback, consequences before a choice |
| [Digital.gov plain language guide](https://digital.gov/guides/plain-language); ISO 24495-1:2023 | Active voice, present tense, short sentences, positive phrasing |
| [W3C Internationalization — text size](https://www.w3.org/International/articles/article-text-size), [composite messages](https://www.w3.org/International/articles/composite-messages/) | §6.6's expansion table; no concatenation |
| [Microsoft — writing for all abilities](https://learn.microsoft.com/en-us/style-guide/accessibility/writing-all-abilities); [Google — inclusive documentation](https://developers.google.com/style/inclusive-documentation) | Person-first and identity-first; ableist terms and their replacements |
| ETSI EN 301 549 V3.2.1, clause 5.1 (closed functionality) | A device with no screen reader: the visible word as the name; words on the glass do not stand in for speech |

### 7.4 Books and research

**Each book and study below gave this doc the rules in its row.**

| Source | What it gave this doc |
| --- | --- |
| [Nielsen Norman Group — how users read on the web](https://www.nngroup.com/articles/how-users-read-on-the-web/) | People scan; concise and scannable text measured as more usable; front-loading |
| [Nielsen Norman Group — error messages](https://www.nngroup.com/articles/error-message-guidelines/), [confirmation dialogs](https://www.nngroup.com/articles/confirmation-dialog/), [placeholders](https://www.nngroup.com/articles/form-design-placeholders/) | Error, confirmation and placeholder patterns; outcome labels instead of Yes and No |
| [GOV.UK — sentence length](https://insidegovuk.blog.gov.uk/2014/08/04/sentence-length-why-25-words-is-our-limit/) | Comprehension falls as sentences lengthen, from research on print |
| Torrey Podmajersky, *Strategic Writing for UX* (O'Reilly, 2019) — not re-read for this doc | The four standards — purposeful, concise, conversational, clear — that §2's four tests adapt |
| [UXmatters — readability formulas](https://www.uxmatters.com/mt/archives/2019/07/readability-formulas-7-reasons-to-avoid-them-and-what-to-do-instead.php) | Why a grade-level score is not a test of interface words |

- **Heuristics, not limits** — the sentence-length figures come from research on print and the web; this doc uses
  them to flag a long string, never to cut one to a number (§2.4). A readability formula is not used on interface
  words: fragments and labels break it. Test words with the people who will read them, on the glass.

### 7.5 Where the guides disagree, and what this doc chooses

**Where the guides disagree, the last column of each row is this doc's choice.**

| Question | The guides | This doc |
| --- | --- | --- |
| Title case or sentence case | Apple: title case for buttons and menus; nearly everyone else: sentence case | Sentence case (DESIGN → Voice & Content Strategy → Voice) |
| "We" | Apple: avoid it in status text; Microsoft and Atlassian: "We couldn't…" | No "we"; no subject for a status |
| "Please" | Microsoft: only for inconvenience; GOV.UK and Atlassian: avoid | Never in an instruction |
| "Sorry" | Most: only for serious problems; Atlassian: avoid | Only when FolloUp failed the person at a cost to them |
| Exclamation marks | Rare (Apple, Polaris); never in errors (Mailchimp, Microsoft) | Never (DESIGN's voice) |
| "Invalid", "incorrect" | The legacy Windows guide: "incorrect"; Nielsen Norman: "incorrect" blames too | Neither; say what is needed |
| Contractions | Encouraged by most; GOV.UK: avoid negative ones | Common ones, with "’": "Couldn’t" |
| Button length | 1–2 words (Atlassian), 1–3 (Material) | One word; a second only where one is unclear (DESIGN) |
| Yes and No | Nielsen Norman and Apple: outcome labels | Outcome labels, always |
| "Turn on" or "enable" | Apple's Style Guide: "turn on"; many products: "enable" | "Turn on" |
| Numbers | Apple's Style Guide spells out one to nine in running text | Numerals for every quantity, which is glanced at |
| Instructions on screen | Most guides: a hint beside an unusual control | None but Welcome — the person's decision (DESIGN → Accessibility) |
| Empty states | Most guides: what will be here and one next action | What is empty, never how to fill it (DESIGN → Voice & Content Strategy) |

### 7.6 Platform documentation

**Each platform document below gave this doc the facts in its row.**

| Source | What it gave this doc |
| --- | --- |
| LVGL 9 documentation and headers (`lv_label.h`, `lv_textarea.h`, `lv_translation.h`, `lv_conf_template.h`) | §2.4's label long modes; §3.4's missing glyphs (`LV_USE_FONT_PLACEHOLDER`); §5.4's placeholder; §6.6's translation module |
| ESP-IDF's newlib time functions (`TZ`, `localtime_r`, `strftime`) | §3.3's dates and times from the RTC |
