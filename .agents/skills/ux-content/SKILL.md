---
name: ux-content
description: How the words on FolloUp's glass are written — every title, label, button, row, status line, toast, dialog, error, empty state and wait on the reTerminal Sticky's 480 × 800 e-paper panel, read at a glance, set in Bitcount Single at one bit a pixel, with touch and the UP, DOWN and OK keys, a buzzer with a few set sounds and no screen reader — carried in the skill (references/ux-content.md); FolloUp's voice, sentence case and word list from DESIGN.md → Voice & Content Strategy (Idea, To-do, Note, Follow-up, Sticky, Vibe check, Summary; Record, never "capture"); the four tests and editing passes (purposeful, short, human, one meaning); the important words first, plain words, and the room each element has in Bitcount (a button's 22, 10 or 6 characters of label, the status line's 54 of caption, the toast's three lines, 24 characters of body a line), wrapping rather than cutting and LVGL's label long modes; punctuation with "…" and "’" in the glyph ranges, numbers and units, dates from the RTC in DESIGN's forms; one name per thing and per key; the pattern for each element — a button one verb for its result, a destructive dialog's title and verb, an error that says what happened and what to do, an empty state that names what is empty and never how to fill it, a wait that says what is happening, success only once it happened, news in the status line or a toast with its sound by kind, Welcome the one screen that teaches the keys and no key legend anywhere else; accessible content with no screen reader — the visible word as the name, status read alone with the outcome first, cognitive accessibility, inclusive language, strings ready for translation; plus ux_lint.py, which reads the UI strings in FolloUp's C++ and flags generic buttons, "please", exclamation marks, blame, "Error" titles, title case, all capitals, three full stops, "e.g.", "successfully", "click here", "the user" and "enable", and ux_proxies.py, which measures each string against its element's room for the ux-designer judge. Builds on the accessibility skill's floors. Use when writing or changing any string on the glass, naming a feature or a setting, writing an error, a status line, a toast or an empty state, reviewing a screen's words or a diff that changes strings, or adding a term to DESIGN's word list.
user-invocable: false
metadata:
  scope: project
---

# UX content

How the words on every FolloUp screen are written — clearly, briefly, in one voice — and how they work for everyone on
a glass with no screen reader. The rules and their reasons are kept in this skill at
[references/ux-content.md](references/ux-content.md) (cited `UX_CONTENT §n`); this page indexes them in one-line rules
and holds the steps: writing the words for a screen, reviewing them, and the string check. FolloUp's own content
decisions — its voice, sentence case, word list, how a button is labelled, its dates and numbers — are
[DESIGN.md](../../../DESIGN.md) → Voice & Content Strategy; that section wins over the reference, and the reference over
this page.

**The device.** The reTerminal Sticky: a 3.97-inch e-paper glass, 480 × 800 portrait, read in a glance from a fridge, a
desk or a wall. Words are Bitcount Single at one bit a pixel, and Noto Sans SC where a character is Chinese, each
compiled with only the glyphs it was given (TYPOGRAPHY §18); `label` is 18 px a Latin character and `caption` 16. The inputs are touch on the GT911 and three keys — UP, DOWN and OK — and the buzzer's
sounds carry the outcome's kind; there is no screen reader, so the visible word is each control's only name. Every word
that changes is a partial refresh.

**The scripts.** [scripts/ux_lint.py](scripts/ux_lint.py), the string check, reads `UX_STRINGS` from
`.agents/project.py` — the English of the words' one table, `components/language/strings.json`, and the C++ files of
FolloUp's screens and the widgets kit (`UI_PATHS`), with the calls that carry words (`widgets::Make…`, `ui::NewLine`, `router::Say`, LVGL's own). [scripts/ux_proxies.py](scripts/ux_proxies.py)
measures each string against the room its element has (UX_CONTENT §2.4) and the share each rule flags; the screen
audit adds its numbers to the `ux-designer` judge's results (UX_CONTENT_RUBRIC §5). Both need git and Python 3.9+.

**Builds on.** The `accessibility` skill owns the floors the words serve — every control carries a word that is its
name (`ACCESSIBILITY §4`), a field has a visible label and an entry is checked on commit (`ACCESSIBILITY §9`), a status
is seen and heard where the person is (`ACCESSIBILITY §10`), keys are named and one function has one name
(`ACCESSIBILITY §13`), and what a device with no screen reader does instead (`ACCESSIBILITY §14`). Its focus reference
says where a message puts focus (`FOCUS §9`). The `input-and-feedback` skill's feedback reference says when pending, done
and failed show (`FEEDBACK §3`, `FEEDBACK §5`), and DESIGN → Motion → Sound which sound each outcome makes. The
`design-system` skill's brief chooses a destructive action's dialog and its first focus (`DESIGN_BRIEF §13`) and the
glyph ranges Bitcount is compiled with (`DESIGN_BRIEF §6`). This skill writes the words on them and does not restate the
floors. The `ux-designer` agent applies it in its write, rewrite and review modes — it writes the words and judges them
on every UI change — and the `ui-designer` skill records the person's yes on a copy draft; `verify.py run` runs the check.

## When to use

- Writing or changing any string on the glass: a title, a label, a button, a row, a status line, a toast, a dialog, an
  error, an empty state, a wait, a Welcome card.
- Naming a feature, a setting or a screen; choosing between two words for one thing; adding a term to DESIGN's word list.
- Choosing the word a glyph carries, or writing news to be understood at a glance.
- Reviewing a screen's or a flow's words, or a diff that changes strings.

## The four tests

Every string is purposeful, short, human and means one thing — and is edited in four passes in that order
(UX_CONTENT §2):

| Pass | Ask | Cut or add |
| --- | --- | --- |
| Purpose | Does it help the person do what they came to do, here? | Cut what serves no decision; add the missing next step or reason |
| Short | Can a word go without losing meaning? | Filler, "please", "successfully", "you can", repetition |
| Human | Would a person say it aloud? | "An error occurred" → what happened |
| One meaning | Could it be misread at a glance? | Specific verbs, one term per thing, no double negative |

## Rules

### Do

1. **Put the words that carry the meaning first** — the glass is glanced at from across a room, and the first words may
   be all that is read (UX_CONTENT §2.1).
2. **Use the common word and the present tense, active voice, addressed to "you"** — no idioms, no jargon, nothing
   about how the firmware is built (UX_CONTENT §1.3, §2.3).
3. **Set the tone by the moment, in DESIGN's calm, plain and warm voice** — plain when something failed, brief for the
   routine, serious before something that cannot be undone (UX_CONTENT §1.1, §1.2).
4. **Use sentence case, and no full stop on a label, button, title, row or one-line status** (UX_CONTENT §3.1, §3.2).
5. **Give every measured number its unit, and dates and times from the RTC in DESIGN's forms** — "Today, 8:12",
   "Yesterday", "Mon 17 Nov"; "80%" (UX_CONTENT §3.3).
6. **Give each thing, each key and each action one name everywhere — DESIGN's word list — and keep a flow's verbs the
   same in every flow** (UX_CONTENT §4.1).
7. **Name a feature or a setting for what the person gets; describe a setting by what happens when it is on**
   (UX_CONTENT §4.2, §5.5).
8. **Name a button in one word for its result** — "Save", "Keep", "Discard", "Record", "Delete" — a second word only
   where one is unclear, never restating the title, never "OK" on its own — "Ok" only where the dialog's title names
   the action and its message asks the question (UX_CONTENT §5.2).
9. **Fit a button's words on one line in its room** — 22 characters of `label` full width, 10 for a half or a dialog's,
   6 for a third; shorten, never cut or wrap (UX_CONTENT §2.4).
10. **Confirm only what cannot be undone, in a dialog: the title the specific action asked, one verb, and Cancel** —
    "Delete this note?" — "Delete"; it opens on Cancel (UX_CONTENT §5.6).
11. **Write an error as what happened and what to do next** — "Couldn’t save the time. Try again." — where the
    screen says news, with `sound.error` as its words are set (UX_CONTENT §5.7).
12. **Make an empty state say what is empty, or why, and never how to fill it** — "No notes yet", "No SD card"
    (UX_CONTENT §5.8).
13. **Say what was done in a success, past tense, only once it happened, and only where the glass does not already show
    it** — "Idea deleted", with `sound.success`; "Marked complete" has its own, `sound.complete` (UX_CONTENT §5.9).
14. **Say a wait as what is happening, with "…"** — "Transcribing…", never "Loading" (UX_CONTENT §5.10).
15. **Write news to be understood glimpsed alone, the outcome first, within its room** — the status line's two lines
    of 27, the toast's three of about 23 (UX_CONTENT §6.3).
16. **Give every glyph that carries meaning a word for its action**, or keep it to DESIGN → Exceptions' closed set
    (UX_CONTENT §6.2).
17. **Wrap words people read rather than cut them, and never build a sentence from fragments** — one string with a
    placeholder: "Couldn’t connect to %s" (UX_CONTENT §2.4, §6.6).
18. **Put every character the strings use in the compiled fonts** — "…", "’", "–" in Bitcount, Chinese in Noto Sans SC —
    rather than dropping the rule the character serves (UX_CONTENT §3.4; TYPOGRAPHY §18).
19. **Keep DESIGN's word list current** — a new term joins it with the words not to use and its meaning, in the change
    that brings it in (UX_CONTENT §4.1).

### Never

- **A generic button where the action has a name** — OK, Yes, No, Submit, Confirm (UX_CONTENT §5.2).
- **Blame, alarm or jokes in an error** — "invalid", "illegal", "Oops", "Error" as a title, an exclamation
  (UX_CONTENT §5.7).
- **An exclamation mark anywhere** — DESIGN's voice has none (UX_CONTENT §3.2).
- **"Please" in an instruction, "we" for FolloUp, or "sorry" for a routine fault** (UX_CONTENT §1.3, §7.5).
- **A key legend or an instruction on any screen but Welcome** — "UP or DOWN steps", "OK keeps", "Hold OK cancels",
  "Tap each corner mark", in a footer, sheet, roller, dialog, empty state or caption; every screen and overlay
  included; a legend the code draws is a defect to remove (UX_CONTENT §5.14; DESIGN → Accessibility).
- **"How to fill it" in an empty state** — "Hold OK to record a note" (UX_CONTENT §5.8).
- **A placeholder as the only label** — an `lv_textarea`'s placeholder included (UX_CONTENT §5.4).
- **A direction, a shape or a place as the only way to find a control** — name it or its key (UX_CONTENT §4.3).
- **Something essential only in a toast or an empty state** (UX_CONTENT §5.8, §5.9).
- **Words cut to fit a box** — `LV_LABEL_LONG_MODE_DOTS` on words that must be read, or a scrolling label, which is
  motion (UX_CONTENT §2.4).
- **All capitals for words** — UP, DOWN and OK, the keys' printed names, on Welcome alone (UX_CONTENT §3.1).
- **A readability score as the test of interface words** — test the words with people, on the glass (UX_CONTENT §7.4).

## Procedure

### Writing the words for a screen or a flow

1. **Know the moment** — who reads it, from where, what they are doing, what is at stake; DESIGN → Voice & Content
   Strategy for the voice, the word list and the labels (UX_CONTENT §1).
2. **Write what you would say to the person**, then shape it to the element's pattern (UX_CONTENT §5).
3. **Edit in the four passes** — purpose, short, human, one meaning.
4. **Check each name against DESIGN's word list and the rest of FolloUp**; add a new term to the list.
5. **Read every string aloud, and every status as if glimpsed alone**; give each glyph that carries meaning its word
   (UX_CONTENT §6.2, §6.3).
6. **Check the room** — each string against its element's room in UX_CONTENT §2.4, in the host build where it is close;
   it wraps rather than cuts, and every glyph is in the compiled fonts (UX_CONTENT §2.4, §3.4).
7. **Return a string table**: element, string, its length against its room, its sound where it is news, and why it is
   worded so where that is not obvious. The person's yes on the words is recorded as the `ui-designer` skill's copy
   draft (`verify.py approve <file> --kind copy`).

### Reviewing a screen's words or a diff

1. **Run the string check on the changed files** (below) and read every hit on a changed line.
2. **Read each changed string through the four tests and its element's pattern** (UX_CONTENT §5).
3. **Check consistency against the rest of FolloUp**: the same thing, the same name; the same action, the same verb;
   DESIGN's word list (UX_CONTENT §4.1).
4. **Check the glyphs' words, the news, the room and the glyph ranges** (UX_CONTENT §2.4, §3.4, §6).
5. **Report each finding with the string, the rule (`UX_CONTENT §n` or `DESIGN → <section>`) and a rewrite.** Voice,
   tone and whether a word helps are judgment — the reviewer's, never the script's.
6. **Score it against [references/rubric.md](references/rubric.md)** (UX_CONTENT_RUBRIC): the verdict, items C1–C6,
   and the quality score, each dimension 0–4 against `.agents/evals/anchors/`.

## Checks

```sh
python3 .agents/skills/ux-content/scripts/ux_lint.py              # every file UX_STRINGS names, against its baseline
python3 .agents/skills/ux-content/scripts/ux_lint.py <file> …     # the files a change touched, every hit
python3 .agents/skills/ux-content/scripts/ux_lint.py --test       # the self-test
python3 .agents/skills/ux-content/scripts/ux_proxies.py           # the changed strings against their room
python3 .agents/skills/ux-content/scripts/ux_proxies.py --self-test
```

- [ ] (script) **U1** a generic button word where the action has a name — 0 hits, or an information-only "OK" marked
- [ ] (script) **U2** "please" — 0 hits
- [ ] (script) **U3** an exclamation mark — 0 hits
- [ ] (script) **U4** "oops", "uh-oh" or "whoops" — 0 hits
- [ ] (script) **U5** "invalid" or "illegal" — 0 hits
- [ ] (script) **U6** "Error" as a title or a prefix — 0 hits
- [ ] (script) **U7** title case — 0 hits
- [ ] (script) **U8** three full stops — 0 hits
- [ ] (script) **U9** "e.g.", "i.e.", "etc.", "and/or" or "via" — 0 hits
- [ ] (script) **U10** "successfully" — 0 hits
- [ ] (script) **U11** "click here", "tap on" or "click on" — 0 hits
- [ ] (script) **U12** "the user" — 0 hits
- [ ] (script) **U13** "enable", "disable" or "toggle" for something a person switches — 0 hits
- [ ] (script) **U14** words in all capitals, counting letters only — 0 hits, or the term in `names` (common acronyms
  such as USB, SD, PIN, AM and PM never count)
- [ ] (script) No string over its element's room (ux_proxies.py)
- [ ] Each changed string passes the four tests and its element's pattern
- [ ] One name for each thing and each key, one verb for each action; DESIGN's word list updated
- [ ] Every glyph that carries meaning has a word, or is in DESIGN → Exceptions; every status reads alone, outcome first
- [ ] No key legend or instruction outside Welcome
- [ ] Every glyph the strings use is in the compiled fonts, Bitcount's or Noto Sans SC's
- [ ] The words read on the glass at a glance — needs the person

The check reads the English in the words' table and the strings it can find in C and C++: every string literal at the own level of a call `calls` names —
each argument, so a dialog's title and message are both read, but never a literal inside a nested call — and the literal
after an assignment `calls` names, or each literal of a `{…}` list (a button matrix's map, a table of rows). A small lexer
reads each file, so comments, character literals, raw strings and C's adjacent literals are read as the language reads
them; files are UTF-8, so "…" and "’" read as written. Its settings, from `UX_STRINGS` in `.agents/project.py`: `paths`
(the files to read; empty falls back to `UI_PATHS`), `calls` (regular expressions that replace its LVGL defaults),
`names` (proper nouns and acronyms that keep their capitals — FolloUp, Gemini, Wi-Fi, ALXV Labs), `baseline` (the hits
accepted today) and an optional `case`. It reports the hits, the strings checked and the files read, and says "nothing
was checked" when it read no files or found no UI strings. A hit is a string to look at, not always a fault; a sanctioned
one carries `ux-exception` on its line with the reason. It cannot read a string built at run time, whether a glyph is in
the compiled fonts, or whether a word helps.

## Traps

- **The fix makes it longer than the room** → the old words fitted, the rewrite does not → a shorter word on a button,
  a second line for words people read; never cut to a box (UX_CONTENT §2.4).
- **A hint creeps back as "help"** → an empty state or a sheet gets "Press OK to…" because the screen felt bare →
  name what is true and leave the key to Welcome (UX_CONTENT §5.8, §5.14).
- **"Save" on a button, "Saved" in its toast and "Stored" in the README** → three words for one action → DESIGN's word
  list (UX_CONTENT §4.1).
- **A friendly error is still a vague one** → "Hmm, something's not right" names nothing → what failed and what to do
  (UX_CONTENT §5.7).
- **A glyph nobody can name** → no screen reader speaks it, and Welcome calls it something else → a word with it, or
  its row in DESIGN → Exceptions, and the same word everywhere (UX_CONTENT §6.2).
- **News that makes sense only next to the screen** → "Done" glimpsed alone tells the person nothing → name the
  outcome first (UX_CONTENT §6.3).
- **Success sounded for a request merely sent** → the toast said "Saved" before the SD card answered → words and
  `sound.success` once the write returned (UX_CONTENT §5.9).
- **A sentence built from pieces** → "Connected to " + name cannot be translated → one string with a placeholder
  (UX_CONTENT §6.6).
- **"Saving…" shows a box on the glass** → Bitcount was compiled without U+2026 → add it to the glyph range; three full
  stops is the wrong fix (UX_CONTENT §3.4).
- **A label ends in three dots** → `LV_LABEL_LONG_MODE_DOTS` on words that must be read → wrap it and give it the lines,
  or shorten the words; dots are for a name the person typed, whole one press away (UX_CONTENT §2.4).
- **A guide's rule taken as FolloUp's** → a phone's title case, a hint beside a control, an empty state with "one next
  action" → DESIGN's convention, and UX_CONTENT §7.5's choices.

## Sources

| Topic | Where |
| --- | --- |
| The rules, the patterns, accessible content, and every source with what it gave | [references/ux-content.md](references/ux-content.md) |
| How a content review is scored | [references/rubric.md](references/rubric.md) |
| FolloUp's voice, word list, labels, dates and numbers | [DESIGN.md](../../../DESIGN.md) → Voice & Content Strategy |
| No legend, Welcome teaches the keys, the conformance table | [DESIGN.md](../../../DESIGN.md) → Accessibility |
| The status line, the toast, the dialog, the keyboard | [DESIGN.md](../../../DESIGN.md) → Components → The kit |
| The sounds and when each plays | [DESIGN.md](../../../DESIGN.md) → Motion → Sound |
| Voice, tone, writing, alerts, buttons | Apple Human Interface Guidelines (Writing and the component pages); Apple Style Guide; WWDC22, WWDC25 and WWDC26 sessions on writing |
| Sentence case, plain words, errors, buttons, fields | Microsoft Writing Style Guide; Material; GOV.UK Design System; Shopify Polaris; Atlassian; Mailchimp |
| The criteria that govern words; closed functionality; cognitive accessibility; translation | WCAG 2.2 Understanding; ETSI EN 301 549 clause 5.1; W3C, Making content usable for people with cognitive and learning disabilities; W3C Internationalization |
| How people read; errors, confirmations, placeholders | Nielsen Norman Group |
| Labels, placeholders, fonts and translation | LVGL 9 documentation and headers (`lv_label.h`, `lv_textarea.h`, `lv_translation.h`, `lv_conf_template.h`) |
