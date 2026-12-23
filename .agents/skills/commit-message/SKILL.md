---
name: commit-message
description: >-
  Writes a commit message in FolloUp's convention — a subject `<areas>: <outcome the person sees on the Sticky>` naming every area touched (components, main, sdkconfig, tests, kit, design, docs, in that order), a body of per-area bullets, a `Docs:` bullet naming each doc § and DESIGN.md section updated, an honest verification line (what verify.py ran, the judges' scores, what the person approved by file, the sign-off on a V1.0 and a V2.0 in their words or the walk that stood for it, what the glass has not shown), moved and removed items for a doc rewrite, and the coding tool's trailer. Use when asked to commit, write or review a commit message, or squash; never commit unless the person asked.
metadata:
  scope: project
---

# Commit message

The shape of a commit message in the FolloUp repo. The DOCUMENTATION_GUIDELINES rules it carries — docs in the same
commit, rewrites reporting what moved — are cited; the docs win if this skill and a doc disagree — fix the skill. The
convention is the repo's own, read from `git log`: no Conventional Commits, no ticket prefix.

## When to use

- The person asks for a commit, a commit message, or a squash.
- Drafting a message for review from the staged diff.
- Checking that a change carries its docs before it is committed.

## Rules

### Do

1. **Commit only when the person asks.** Drafting a message is not permission to run `git commit`; the guard asks
   before every commit.
2. **Subject: `<areas>: <outcome>`** — the areas, in this order and comma-separated with no spaces: `components`
   (`components/`), `main`, `sdkconfig` (`sdkconfig.defaults`, `partitions.csv`), `tests` (`tests/host`,
   `tests/bench`), `kit` (`.agents/`, `.claude/`, `.codex/`), `design` (`DESIGN.md`), `docs` last (`docs/`,
   `README.md`, `AGENTS.md`). A docs-only commit is `docs: …`.
3. **Write the outcome as the person sees it on the Sticky, present tense** — "the Wi-Fi list's signal, padlock and
   check are larger", not "fix icon sizes". An em dash may follow with the mechanism.
4. **Leave a blank line after the subject**, then the body; wrap the body near 100 columns, continuation lines
   indented 2 spaces.
5. **One bullet per area**, `- <area>: <what it does now and why>`; a new one says `(new)`. Name components, tokens
   and settings by their names, values with units.
6. **End with a `Docs:` bullet naming every doc and § the change updated** — docs change in the same commit as the
   code they describe (GUIDELINES §7). DESIGN.md's sections are unnumbered and named: `DESIGN.md (Components → Toast)`.
7. **State the verification honestly** — what `verify.py finish` shows ran and passed, and the judges' scores; the
   person's approvals by file name, in their words; their sign-off on each board in their words ("Signed off on the
   target by the person: "Looks right" on a V2.0"), or the walk that stood for it ("Walked on a V1.0 by the bench
   scripts: …"); and what the glass has not shown ("Built; not yet seen on the glass", "Not seen on a V1.0").
8. **For a doc rewrite, report what moved and what was removed, with the §4.6 reason**, and old → new § numbers for
   moved sections; say "Nothing dropped" when true (GUIDELINES §8).
9. **Name renumbered sections and the inbound citations fixed** (GUIDELINES §3.4, §7).
10. **End with the trailer the coding tool asks for**, after a blank line. Add no trailer the tool did not ask for.

### Never

- **Commit, amend or push unasked** — the person decides when.
- **Split docs into a later commit** — the code commit then describes a repo the docs contradict (GUIDELINES §7).
- **Claim a result on the target that nobody saw** — write "not yet seen on the target" instead.
- **Stage or quote a secret** — a key, a token, an `.env` file; the pre-commit hook refuses them, and a quote in a
  message is just as public.

## Procedure

1. Read the change: `git diff --cached --stat` and `git diff --cached` (or `git diff` when nothing is staged).
2. List the areas: `git diff --cached --name-only | awk -F/ '{print (NF>1 ? $1 : "root")}' | sort -u` — then name
   each the way earlier commits do (`git log -20 --format=%s`), and put `docs` last.
3. Check docs came with the code: for each component, token, setting or behaviour the diff changes,
   `git grep -n "<name>" docs`; a hit in a doc outside the diff, or one whose value differs from the new code, is a doc
   not yet updated (GUIDELINES §7). For a deeper pass, ask the [`doc-reviewer`](../../agents/doc-reviewer.md).
4. Find the § touched: `git diff --cached -U0 docs | grep -E '^@@|^[-+]#{2,4} '` and read the headings above each hunk.
5. Read `python3 .agents/skills/harness/scripts/verify.py status` for what ran, what the person approved, what they
   signed off and which walks stood for a sign-off.
6. Write the subject, the area bullets, the `Docs:` bullet, the verification line, the trailer.
7. Show the message to the person; commit only on their word, passing the body through a file or heredoc so the blank
   line and wrapping survive (`git commit -F <file>`).

## Checks

- [ ] Subject is `areas: outcome`, `docs` last, no spaces after commas
- [ ] Blank line after the subject
- [ ] Every area in the diff named in the subject and has a bullet
- [ ] `Docs:` bullet lists each doc and §; no code change left without its doc (GUIDELINES §7)
- [ ] Verification stated: what ran, what was approved and signed off, what was not checked
- [ ] Rewrites list moved and removed items, or "Nothing dropped" (GUIDELINES §8)
- [ ] (script) Subject shape — prints nothing when it fits: `git log -1 --format=%s | grep -vE '^[a-z0-9_.-]+(,[a-z0-9_.-]+)*: '`
- [ ] (script) Blank line after subject — prints nothing when present: `git log -1 --format=%B | sed -n 2p | grep .`

## Traps

- **The subject reads as the whole body in `git log --oneline`** → no blank line after the subject → always leave
  line 2 empty.
- **`git commit -m` with a long body loses the wrapping or the blank line** → write the message to a file and use
  `git commit -F <file>`.
- **A `§n` in the message drifts from the doc** → a heading was renumbered in the same change → cite the final
  numbers, after running the inbound-link grep (GUIDELINES §7).
- **The commit carries an earlier commit's message** → the message file already existed, its write failed unread, and
  `git commit -F` took the old text → write each message to a new file named for the commit, and read
  `git log -1 --format=%s` after committing; a wrong one is amended before anything else, never pushed.

## Example

```text
components,tests,design,docs: the Wi-Fi list's signal, padlock and check are larger, and one 30 px cross matches the Sticky's chevrons everywhere

- components: make_marks.py cuts the network line's marks at a 28 px art box: signal 28 x 21, padlock
  20 x 26, check 28 x 20, no stroke under the 2 px floor. The cross, glyph_close, is 30 x 30; Close, the
  text field's clear and the error toast all draw it.
- tests: wifi_lvgl_test asserts the new mark sizes and the name's room; toast_lvgl_test the error mark.
- design: DESIGN.md drops the exception that kept mock 3's small cut; Components state the new sizes.
- Docs: DESIGN.md (Components -> Icons, Network line; Exceptions), FOLLOUP_UI_PORT §5 (a [P] row dated
  2026-12-21), §16 (the row's marks and rooms), STICKY_DESIGN_TOKENS §9 (the network line's glyphs).

Verified: verify.py run passes all 14 checks (build, host tests, docs, design, a11y and the rest).
Reviews pass: code-reviewer 86, doc-reviewer 81, ui-designer 75. Approved by the person:
wifi_marks_mock1.png ("A is good") and the built wifi_marks_side1.png. Signed off on the target by the
person: "Looks right" on a V2.0 and on a V1.0. Not seen on the glass: the keyboard's clear button.
```

## Sources

| Topic | Where |
| --- | --- |
| Docs change with the code | [DOCUMENTATION_GUIDELINES §7](../docs-authoring-and-sync/references/guidelines.md#7-keeping-docs-true) |
| Reporting moved and removed items | [DOCUMENTATION_GUIDELINES §8](../docs-authoring-and-sync/references/guidelines.md#8-rewriting-an-existing-doc) |
| Renumbering and citations | [DOCUMENTATION_GUIDELINES §3.4](../docs-authoring-and-sync/references/guidelines.md#34-numbering-and-headings) |
| What ran, what was approved | [`harness`](../harness/SKILL.md) |
| The convention itself | `git log -40 --format='%h %s%n%b'` |
