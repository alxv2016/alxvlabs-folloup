# FolloUp — Harness

This repo's agent harness, in full. It covers what the guard denies, asks about, logs and allows, case by case, and what each
coding agent's runtime enforces. It names the checks and judges each change calls for, what the hand-over gate refuses
and what the injection flag reads. It lists what the pre-commit hook and CI refuse, the model and effort each agent
runs on, every point where the person is needed, and the reminder when an agent stops on unchecked work. For anyone working in this repo,
and for the agents that do. [AGENTS.md → Harness](../AGENTS.md#harness) holds the summary every agent loads; this doc
holds the whole of it. The design behind it, for any project: [AGENT_HARNESS](AGENT_HARNESS.md).

**Source of truth.** [`.agents/project.py`](project.py) (the project's lists), [`guard.py`](hooks/guard.py) (`GATED`,
`NEVER`, `HARNESS_PATHS` and its self-test cases), [`untrusted.py`](hooks/untrusted.py),
[`pre-commit`](githooks/pre-commit), [`checks.yml`](../.github/workflows/checks.yml),
[`verify.py`](skills/harness/scripts/verify.py) (`plan()`, `JUDGES`, `gate_problems()`, `cmd_finish`), the
adapters [`.claude/settings.json`](../.claude/settings.json) and [`.codex/`](../.codex), and each agent's frontmatter in
[`.agents/agents/`](agents). Where this doc and that code disagree, the code is current and this doc is wrong; the
guard's self-test cases are its policy's examples. Steps: the [`harness`](skills/harness/SKILL.md) skill.

**Stability.** Cite this doc as `HARNESS §n`. Do not renumber; add new material under the next free number.

| § | Section | Look here for |
| --- | --- | --- |
| 1 | [Rules](#1-rules) | What holds for every agent here, whatever the guard says |
| 2 | [The guard](#2-the-guard) | How it reads a command; what it denies, allows without approval, asks about, and logs in place of asking; the person's standing yes |
| 3 | [Runtimes](#3-runtimes) | Claude Code's hooks and Read denies; Codex's sandbox, proxy and trust |
| 4 | [Checks and judges by path](#4-checks-and-judges-by-path) | What `verify.py run` runs and which judges it names for the files a change touches |
| 5 | [The hand-over gate](#5-the-hand-over-gate) | What `verify.py finish` refuses, the Verified block |
| 6 | [Outside content](#6-outside-content) | What the injection flag reads and skips |
| 7 | [Git hooks and CI](#7-git-hooks-and-ci) | What the pre-commit hook refuses; wiring it; the backstop on every push |
| 8 | [Models and effort per agent](#8-models-and-effort-per-agent) | Each agent's model and effort, and why |
| 9 | [The person in the loop](#9-the-person-in-the-loop) | Every point that needs the person; approvals recorded with the file's hash |
| 9.1 | [The design gates](#91-the-design-gates) | Where the gates are defined, the gates' paths (`GATES`), how this repo records each yes |
| 10 | [The stop reminder](#10-the-stop-reminder) | The Stop hook: unchecked work, asked once per tree |
| 11 | [Decisions](#11-decisions) | Why the harness is built this way, and the alternatives that do not work |
| 12 | [Quality, taste and weights](#12-quality-taste-and-weights) | The score beside each verdict, its dimensions, anchors, proxies and bar; the person's taste moving the anchors, the Taste table and the weights |
| 13 | [What a review rests on](#13-what-a-review-rests-on) | Reviews kept across comment and whitespace edits, nits and `nits-fixed`, the delta re-review, the self-check before the judges |

---

## 1. Rules

### Do

1. **Run every change through `verify.py`** — `start`, `run`, the judges `run` names, `finish` — and hand over only
   when `finish` exits 0 ([`harness`](skills/harness/SKILL.md)).
2. **Stop at exit 3** — three failed builds or tests in a row mean the plan is wrong; ask the person.
3. **Ask the person when the guard asks** — a block is a rule from AGENTS.md; never reword or split a command to get
   past it.
4. **Record the person's yes with `verify.py approve`, and their no with `verify.py decline`, naming the file** — a
   UX brief, a mock, a motion study, the copy, the built screen (§9); their sign-off on the Sticky with `verify.py
   signoff`, or a bench walk that passed (§9).
5. **Keep a lesson in the repo** — `verify.py finding`, routed to a check, a rubric, a guard rule, a skill or a doc;
   an agent's own memory is one person's on one machine.
6. **Change repo files with the Edit and Write tools, never a script, and never `rm` a path relative to a `cd`.** A
   script, inline or a scratchpad file run as `python3 <file>`, reads the repo and writes only the scratchpad and the
   build's output; `sed -i` and `perl -i` count as a script, and so does a `cp`, `mv`, `ln -f`, `install`, `rsync`
   or `ditto` over a file the repo holds. An `rm` names the absolute path. This is the rule's one
   home: AGENTS.md and every agent that edits link here. Why: the guard judges each edit tool's write but reads a
   script only as text. So a script's write to a file of the repo is refused (§2.1): an ask did not hold, because in
   auto mode a background agent's ask is approved for it, and two agents edited repo files by script on 2026-12-13.
   An in-place edit of a repo file is refused the same way: its ask was approved in auto mode for the agent itself on
   `hw_test.cpp`, 2026-12-23. A path after a `cd` the guard cannot follow still asks. The time those prompts cost is
   measured in the finding in `.agents/evals/judgements.jsonl`.
7. **Log every change to a skill or an agent with `verify.py kitlog`**, by file, in plain words, and show the person
   the same lines — the guard lets the edit through without asking, and `finish` holds the hand-over until the log
   covers the files as they are (§2.6).

### Never

- **Change the controls without the person** — the guard, the git hooks, the adapters, `project.py`, the rubrics, the
  evals, verify.py and the hooks path all ask (§2.4).
- **Give the person's standing yes for them** — `verify.py autonomy grant` records their words, and the guard asks
  them for it (§2.7).
- **Record a review a judge did not give, a yes or a no the person did not say, or a walk nobody ran.**
- **Put a token, a key, a password or a person's data in a finding** — `.agents/evals/judgements.jsonl` is committed.

---

## 2. The guard

[`guard.py`](hooks/guard.py) runs before every tool call, in Claude Code and in Codex, and answers deny, ask, log or
nothing. A log passes with no prompt and leaves a line in `.agents/evals/actions.jsonl` (§2.6). Where two rules meet
in one command the stronger wins: deny, then an ask a standing yes cannot pass, then any ask, then a log. It catches
accidents, not an agent set on getting round it; the pre-commit hook, CI and the person's review stand behind it.

### 2.1 How it reads a command

#### Commands

- **By program, not by word.** A shell command is split into its simple commands. Wrappers are peeled (`sudo`, `env`,
  `command`, `exec`, `time`, `nohup`, `nice`, `timeout`, `caffeinate`, `xargs`, `npx`, `noglob`, `nocorrect`, `uv run`,
  `poetry run`, `npm exec`, the kit's own `quiet.py --`, a shell keyword such as `do` or `then`, a leading
  `VAR=value`), and `bash -c "…"`, `sh <<< "…"` and `eval "…"` are opened. Each command is judged by the program it runs
  and its arguments — so `grep "git push" docs/` or a commit message naming one is not blocked. Where a wrapper's option may
  take a value (`sudo -u root x`, `nice -n 5 x`), the command is judged both ways and the stronger answer holds.
- **A heredoc's body is data**, unless it is fed to `bash`, `sh` or `zsh`.
- **A path is resolved where the shell runs it** — the call's own folder, or where one `cd` left the shell (§2.5).
- **A NUL in a path ends it**, as it does for the shell, so a path can never crash the guard.
- **The harness paths are matched ignoring case** — a case-insensitive disk (macOS, Windows) takes `.AGENTS/project.py`
  for `.agents/project.py`.
- **A guard that crashes lets the call through** — both agents treat a hook error as non-blocking — and says why on
  stderr; `verify.py doctor` runs its self-test.

#### Writes

- **Files are judged when written** through the edit tools, Codex's `apply_patch`, a redirect (`>`, `>>`, `>|`, `&>`,
  `&>>`, `<>`, and `>& file`), `tee`, or a `cp`, `mv`, `ln`, `install`, `rsync` or `ditto` destination, `sed` or
  `perl` in place on the file (`-i`, `-Ei`, `-i.bak`, `-pi`, `--in-place`), `truncate`, or an inline script — Python, Node, Ruby, Perl,
  PHP, Deno or Bun, by name, by path or as `$PY` — that names the file in quotes and makes a write call from the
  guard's list. A script that names a protected file and writes another asks too. A redirect is never read as a
  command's operand, so `mv a /tmp/x 2>&1` has `/tmp/x` as its target.
- **A script that writes a file of the repo's own is refused** (§1 Do 6) — inline, or a file outside the repo run by
  path. It counts a quoted path on a write call's line, or bound to a name that line uses
  (`p='…'` … `open(p,'w')`), resolved where a followed `cd` left the shell; after one it cannot follow (§2.5), a repo
  file from the call's folder is refused, any other path asks. A harness file asks. `sed -i` or `perl -i` on a file
  of the repo's own is refused, a harness file's included. So is a copy, move, link or install over one: `cp`,
  `mv`, `ln -f`, `install`, `rsync` or `ditto` whose target, or a file a source or a recursive copy lands on in a
  target folder, the repo already holds. `-n`, `--no-clobber`, `--ignore-existing` and `--dry-run` keep what is
  there and pass. A new file lands as any write does; GENERATED output is logged, not refused. Why: a ui-designer
  restored a test file by `cp` and the guard saw only a write; the person's yes, 2026-12-23.
  GENERATED output such as `.cache/` passes. Not read:
  `bash fix.sh`, a shebang run, `uv run`, an unreadable file. Not followed: a path from a loop, a copy or parts, and
  a new root file named by a relative path.

#### Moves and deletes

- **A move's sources are judged too**, as it takes them away — `mv`, `git mv`, and `rsync` with
  `--remove-source-files` or `--remove-sent-files`. A harness source asks; one in the repo moved out of it
  (`mv AGENTS.md ../m`) is judged as a delete (§2.6). A link in the repo asks when moved, wherever it goes. `-t` and
  any prefix of `--target-directory` ask, as the target comes first.
- **Deletes are judged by what they take away** — `rm`, `unlink`, `rmdir`, `trash`, `shred`, `git rm`, `rsync --del*`,
  and `find -delete` or `find -exec rm`, which are judged by the folder they start in; from the repo's root, a find
  whose every `-name` keeps clear of the harness and `.git` is logged, any other asks. A glob is expanded as the shell
  would, up to 2,000 paths.

#### Not judged

- **The guard does not judge these:** a path a script builds from parts, a script kept in the repo, `touch`, `dd`,
  `gzip`, `bzip2` and `xz` (they replace their source), `zip -m`, `tar --remove-files`, `patch`, `ed`, `ex`,
  `awk -i inplace` and `git apply`. Nor does it catch an `rm` or `unlink` of a repo link that points outside the
  repo, which it judges by the link's target; an abbreviated rsync option such as `--remove-source`; or a file named
  only by digits before a redirect, as in `mv a 2 > log`, which it reads as `2>`. The pre-commit hook and the
  person's review stand behind them.

### 2.2 Denied

**Denied even with a yes** — what would put a secret in the chat (AGENTS.md → Safety), or change a device for good;
the person runs it themselves, as the table lists.

| Denied | Why |
| --- | --- |
| `~/.ssh`, `~/.aws`, `~/.gnupg`, `~/.netrc`, `~/.git-credentials`, `~/.docker/config.json`, `~/.config/gh`, `~/.codex/auth.json`, `~/.claude/.credentials.json`, `~/.npmrc`, `~/.yarnrc.yml`, the keychain | Credentials an injected instruction would go after |
| `.env` files (not `.env.example`, `.sample`, `.template`); `*.pem`, `*.p12`, `*.pfx`, `*.key`; `id_rsa`-style keys — by any tool or command | Secrets kept beside the code |
| `SECRET_FILES` in `project.py`: none yet — FolloUp keeps no secret file in the repo; the Wi-Fi password and the Gemini key come from the person at run time ([`secrets-handling`](skills/secrets-handling/SKILL.md)) | — |
| `DENY_COMMANDS` in `project.py`: printing a package registry's credentials (`npm token create`; `npm` or `pnpm` `config get`, `c get` or `get` of `…_authToken`, `…_auth` or `…_password`; `yarn config get npmAuthToken` or `npmAuthIdent`); `~/.npmrc` and `~/.yarnrc.yml`, which hold them, are credential paths | The registry's token publishes as the person |
| `DENY_COMMANDS` in `project.py`: burning or protecting an eFuse (`idf.py efuse-burn*`, `efuse-*-protect`; `espefuse* burn*`, `*protect*`, `set*flash*voltage`, `execute*scripts`) — never asked for: only the person brings it up, and then they run it themselves | An eFuse cannot be changed again on that chip |
| A board write — every `LOGGED_COMMANDS` entry marked `writes`, §2.6 — while `BURNS_EFUSES` in `project.py` matches: an `sdkconfig` that enables secure boot, flash encryption, the NVS HMAC key, anti-rollback or a locked download mode; a build's `sdkconfig.h` that does; or `main/`, `components/` or a managed component that calls an `esp_efuse_write*`, `esp_flash_encryption_enable`, `esp_secure_boot_enable` or the like | That image burns an eFuse at its first boot; an agent never flashes it |

**Denied until corrected** — a call the agent mends itself, not a secret; the deny says what to ask the person and
what to write, and the corrected call goes on:

- **A new skill or agent written with no `scope:` of `portable` or `project` in its frontmatter** — the person is
  asked "portable or project?" and their answer written; the corrected call is then asked (§2.4). Every skill and
  agent here is `project`: the person chose Sticky e-ink only on 2026-12-21. The one exception is `gemini-text`,
  `portable` by their answer of 2026-12-23.
- **A file `NEEDS_DOC` in `project.py` holds** — a new ESP-IDF project's `CMakeLists.txt` (one that includes
  `project.cmake`), `sdkconfig.defaults` or `main/idf_component.yml`, while no doc in `docs/` named like a hardware spec
  names an ESP32 chip outside a template's `<…>` placeholders. The person is asked for the board's facts, which are
  written to a spec from the `esp-idf-app` skill's template; then the files can be written. Only a file that does not
  exist yet is held; from the shell, where the content cannot be read, it asks instead — except `CMakeLists.txt`, which
  is held only once its content shows it is ESP-IDF's. FolloUp's files exist and its spec is
  [STICKY_HARDWARE_SPECS](../docs/STICKY_HARDWARE_SPECS.md), so the rule holds nothing here today.

### 2.3 Allowed, with no approval

- **Reading, building, testing, running the host tests** — the routine loop; a gate the person clicks through all day
  trains them to approve without reading.
- **A fetch from the allowed hosts** — `ALLOWED_HOSTS` in `project.py`: `github.com` and `githubusercontent.com`; a
  subdomain matches its host.
- **A request to this machine** — `localhost`, `127.0.0.1`, `[::1]`.
- **Deleting under the temp directories** — the scratchpad's drafts.
- **Editing a skill or an agent, or a `MANAGED` file such as `dependencies.lock`, with the edit tools** — git shows
  the change; a skill or an agent is logged with `verify.py kitlog` before the hand-over (§2.6).
- **Reading the board's console** — `idf.py monitor`, the bench scripts' reads.

### 2.4 Asks the person

The guard stops and asks the person before each action in this table; their yes lets it through. Under the person's
standing yes (§2.7) an ask marked **held** still asks; every other one passes and is logged.

| Asks before | Why |
| --- | --- |
| `git commit` and `git push` (**held**); `--no-verify` and `core.hooksPath` (**held**) | The person's to decide (AGENTS.md rule 7); the hooks stand behind the guard |
| Discarding changes or history — `reset --hard`, `checkout --` or `.`, `restore` of the work tree, `stash drop` or `clear`, `reflog expire`, `gc --prune`, `update-ref -d`, `worktree remove --force`; `git clean` but a dry run | Work git could not give back |
| Deleting outside the repo and the temp directories; deleting the repo itself, its `.git` or a harness file; an `rm` of a path the shell builds (§2.5), a relative `rm` after a `cd` the guard cannot follow, an `rm` of a path in `build/` that names a variable | Files lost that git does not hold |
| A fetch from any other host, or any upload — `curl -d`, `-F`, a non-GET method; `ssh`, `scp`, `nc`, a remote `rsync` | Data leaving the machine |
| `ASK_COMMANDS` in `project.py`: publishing — `npm`, `pnpm` or `yarn publish`, `twine upload`, `cargo publish`, `gh release create` | Outward-facing; a Sticky Playground version goes out through the person, by the form on Seeed's website ([`launchpad-dist`](skills/launchpad-dist/SKILL.md)) |
| A branch switch or merge that rewrites the kit | Codex's sandbox cannot write `.agents/` or `.claude/`; git would stop halfway |
| Writing the guard, the git hooks, `project.py`, the rubrics, `.agents/evals/`, the harness's own scripts (`skills/harness/scripts/`), `.claude/settings.json`, `.codex/`, `.github/workflows/`, and the loop's state in `.cache/harness/` (`task.json`, `snapshots/`, `history/`, `autonomy.json` — **held**) | The controls themselves, and the records of what the person said |
| The `verify.py` commands that record the person's words — `approve`, `decline`, `signoff`, `accept`, `taste`, `rate` (**held**), `weight` — and `autonomy grant` (**held**) | Only the person says them; the prompt is where they do |
| Creating a skill or agent — its prompt names the scope it carries, so the person confirms it was theirs; from the shell, where the content cannot be read — a new skill's file or folder, or a copy into the skills or agents folder — it asks the question (**held**). With no scope, it is denied first (§2.2) | Its scope, `portable` or `project`, is the person's choice ([AGENT_HARNESS §7.3](AGENT_HARNESS.md#73-the-harnesss-skills)) |
| A `NEEDS_DOC` file written from the shell, where its rule needs no look at the content (**held**) | The spec comes first |

- **For Codex an ask is a deny that says to ask the person** — Codex parses a hook's `ask` but does not act on it, and
  a log passes as in Claude Code.

### 2.5 Where a command runs

**An `rm`, a redirect, a copy's destination, `sed -i` and a credential name are judged where the shell runs them** —
the call's own folder, or where one `cd` left the shell. `located_segments` and `cd_target` in the guard hold the rule.

- **The cd followed** is the command's first, with `&&` straight after it. It is `cd`, then `-P` or `-L` if any, then
  one literal operand: absolute, `~` or `~/`-led, or `./`-led. A bare name is not followed, as CDPATH may send it
  elsewhere. Nor is an operand with `..`, which lands in different places for a logical and a physical cd, nor a
  second operand, which zsh takes as `cd old new`. Bash takes a `~` literally when its word holds any quote or
  backslash (`"~"`, `~"/x"`), so a `~` is home only when the line has no quote or backslash at all.
- **The place holds while every operator after it is `&&`.** If the cd fails, nothing after it runs. So
  `cd <scratchpad>/x && rm -rf variants/y` is a scratch delete and passes.
- **Anything else leaves the place unknown** for the rest of the command. That covers `;` or a new line after the cd,
  `||`, a pipe and `&`. It covers any other cd, and `chdir`, `pushd`, `popd`, `builtin`, `eval`, `source`, `exec`,
  `trap` or `emulate`, even behind a wrapper such as `command cd`. It also covers a body (`{…}`, `if`, `for`, `.`, a
  function), `(…)` and `$(…)`. Then an `rm` or a write of a relative path asks. So both `cd /tmp; rm -rf src` and
  `false && cd /tmp; rm -rf src` ask.
- **A path the shell builds asks.** That is `$VAR`, `$(…)`, backticks, `~-`, `~+`, `~2` and a brace list such as
  `{a,b}`. An `rm` of one asks unless it is `$TMPDIR/…` with nothing built and no `..` after `$TMPDIR`.
  `${TMPDIR:-…}` asks, as its default may be anywhere. A write to one asks on the same terms, cd or not, so
  `echo x > $PWD/build/n` asks.
- **A path is resolved before it is called a temp path**, so `/tmp/x/../../Users` is not one.
- **A shell function or alias that moves the shell is not seen**, as the guard reads only the command's text. So
  `cd /tmp && myfn && rm -rf src` passes when `myfn` is a function that runs `cd` back into the repo.

### 2.6 Logged, with no approval

**What the person cleared passes with no prompt and leaves one line in
[`.agents/evals/actions.jsonl`](evals/actions.jsonl)** — committed, so each action can be traced to a session after
the chat is gone. Git shows an edit; this log shows what git does not: a board written, a file deleted, a tool
installed. The person decided it on 2026-12-21, and their words on which approvals to stop follow.

> Board: all writes · Repo deletes + generated · Kit edits + installs · A passing walk = sign-off

and, asked whether commits should still wait for them: "Yes, keep asking". An eFuse stays denied either way (§2.2).

| Logged | What the line keeps |
| --- | --- |
| `LOGGED_COMMANDS` marked `writes` — `idf.py`, `ninja` or `cmake --build` flashing or erasing (`flash`, `app-flash`, `bootloader-flash`, `partition-table-flash`, `encrypted-*`, `dfu-flash`, `secure-*-flash`, `erase-flash`, `erase-otadata`); `esptool*` `write-flash`, `write-mem`, `erase-flash`, `erase-region`; `parttool*` and `otatool*` writes and erases; `espota*`; `openocd` `program_esp*`; the bench's `flash.py` | What it did, the port (`-p`), the build folder (`-B`), the partition — never the rest of the command |
| `LOGGED_COMMANDS` that touch the board without writing it — `boot_check.py` (a reset and the boot read), `console_word.py` (the bench words in `CONSOLE_WORDS`: `key`, `shot`, `route`, `page`, `index`, …) | What it did and the word sent — never a value after it, which may be a Wi-Fi password or a Gemini key; after `key`, only a key's name (`up`, `down`, `ok`, `hold`, `chord`, `double`); after `index`, only its subword (`forget`, `count`, `archive`, `restore`, `scan`), so a line says when recordings moved |
| Installing ESP-IDF — `eim install` or `wizard`, `idf_tools* install` | What it installed |
| Deleting files in the repo — `rm`, `unlink`, `rmdir`, `trash`, `shred`, `git rm`, `rsync --del*`, a `find` from the root whose names keep clear of the harness and `.git`, a move out of the repo | Each path, and whether git holds it (`not_in_git`) — a path git does not hold is lost for good |
| Deleting a branch — `git branch -d` or `-D` | The branch; its commits stay in the reflog |
| Writing a `GENERATED` path by hand — `build/`, `out/`, `managed_components/`, `sdkconfig`, … (`.cache/` passes with no line) | The path |
| Editing a skill or an agent — logged by `verify.py kitlog`, not by the guard: `finish` holds the hand-over until a line covers the files as they are | Each file and what it now does, in plain words; `verify.py kitdiff <out>` writes the whole diff |

- **A line never holds the command's text** — a console word or an argument may carry a secret, and the log is
  committed.
- **A denied call leaves no line**, and neither does an ask under Codex, which is a deny there.
- **A log that cannot be written is said on stderr** and never holds the call.
- **A walk stands for the sign-off** — `WALK_SIGNS_OFF` in `project.py`: a run recorded with `verify.py target …
  --health-exit 0 --walk "<script and words>" --walk-exit 0`, after the last edit to the code it runs, is the person's
  sign-off on the Sticky (§9), once the guard logged a walk (`WALKS`: `console_word.py key`) since that edit. The
  exits are the agent's word; that a walk ran is the guard's line. What a frame cannot show — the refresh's flash, ghosting, the buzzer — stays on the Verified block's
  "Judge on the target" list.

### 2.7 The person's standing yes

**The person stops the asks for a session with one answer, which records this command.**

```sh
python3 .agents/skills/harness/scripts/verify.py autonomy grant "<their words>" --hours 12
```

The guard asks them for that command, and their yes is the grant. It is kept in `.cache/harness/autonomy.json` with
their words, the time of the grant and its end — 12 hours unless `--hours` says otherwise, never more than 24 — and a
line in `actions.jsonl`. A file that cannot be read, has no words, or claims more than a day is no grant.

- **While it holds, an ask passes and is logged** with `"standing": true`, the reason it would have asked
  (`would_ask`) and when the grant ends.
- **A held ask still asks** — a commit, a push, `--no-verify`, `core.hooksPath`, creating a skill or agent and its
  scope, a `NEEDS_DOC` shell write, `autonomy.json` itself, `autonomy grant`, and the commands that record the
  person's words (`approve`, `decline`, `signoff`, `accept`, `taste`, `rate`). `weight` passes and is logged.
- **A deny stays a deny** — a credential, a secret file, a registry token, an eFuse, a script's write to a repo file.
- **`verify.py autonomy`** prints the grant and its end; **`verify.py autonomy revoke`** ends it and logs that.
- **`verify.py doctor` and `finish` show the grant** with the person's words and its end; `finish` lists every action
  that passed on it this task, so the hand-over names each one.
- **Why it exists:** the person asked for it, 2026-12-21 — "Can you stop asking me for approval in this session and
  be autonomous to complete theses changes", then "yes add it". A grant is a session's, not the repo's: it lives in
  the git-ignored `.cache/` and ends by itself.

---

## 3. Runtimes

### 3.1 Claude Code

- **`.claude/settings.json`** runs the guard before `Bash`, `Read`, `Grep`, `Glob`, `Edit`, `Write`, `MultiEdit` and
  `NotebookEdit`; the injection flag after `Bash`, `Read`, the web tools, a sub-agent and every MCP tool; and the stop
  reminder (§10).
- **Read denies** repeat the credential paths and `.env` files, so a read is refused even with the guard off; each
  `SECRET_FILES` name needs its own `Read(**/<name>)` line — `verify.py doctor` checks.
- **Hooks take effect once the person has reviewed them** in `/hooks`, or on a restart (AGENT_HARNESS §14.1).
- **`.claude/skills` and `.claude/agents` are symlinks into `.agents/`.**

### 3.2 Codex

- **`.codex/hooks.json`** runs the guard before `Bash` and `apply_patch`, the flag after `Bash` and MCP tools, and the
  stop reminder; Codex runs a project's hooks only while the project is trusted.
- **`.codex/config.toml`**: `workspace-write` — commands write only in the repo and the temp directory, and `.agents/`,
  `.codex/` and `.git/` stay read-only, so a task cannot rewrite its own guard; the network proxy allows exactly
  `ALLOWED_HOSTS`, and `verify.py doctor` checks the two agree.
- **`.codex/agents/<name>.toml`** names each agent: its instructions are the kit's file, its effort the agent's (§8),
  its model the session's.
- **Codex reads `.agents/skills/` itself.**

---

## 4. Checks and judges by path

`verify.py run` picks its checks from the files a change touches, against `HEAD` and untracked; runs them in parallel
(a check with `"wait": True` after the rest); and names the judges to ask.

| Touched | Checks | Judges |
| --- | --- | --- |
| `docs/`, the root's Markdown, `.agents/` | `docs` (doc lint, anchors and § citations — with no nameless `§` or line number in code and the kit's scripts — links, the doc scaffolder's self-test) | `doc-reviewer` |
| The code (`CODE_PATHS`: `main/`, `components/`, `tests/`, `CMakeLists.txt`, `sdkconfig.defaults`, `sdkconfig.bench`, `partitions.csv`) | `docs` (code comments cite docs); `build` (`idf.py build`, a `CHECKS` entry; counts toward the retry limit); `bench-build` (the bench build in `build-bench/`, with `sdkconfig.bench` and `main/bench_features.def`'s hardware test, after `build`, every run — the person's choice, 2026-12-23; counts) | `code-reviewer`, `doc-reviewer` |
| `docs/STICKY_HARDWARE_SPECS.md`, `components/`, `main/`, the `sticky-hardware` skill | `sticky` (the spec's pins against `board_config.h`; the shared-bus and pin rules in C/C++; the SSD2677's OTP-burning opcodes) and `sticky-selftest` (the script's own cases) — both `CHECKS` entries | `doc-reviewer`; `code-reviewer` for the code |
| `components/`, `DESIGN.md`, `tests/host/`, `web/portal/contract.json` | `host` (the host tests: `tests/host/run.sh` builds each `*_test.cpp` with the computer's compiler and runs it, and links a `*_lvgl_test.cpp` with LVGL's own sources from `managed_components/`; it also runs `tests/host/token_parity.py`, DESIGN.md's front matter against the token header, and `components/language/generate.py`'s `--check` of the words' table and its self-test; counts toward the retry limit) | `code-reviewer` |
| `dist/`, `README.md`, the `launchpad-dist` skill | `dist` (`make_dist.py --check`: `dist/` against its manifest — each part's size and SHA-256, the merged file's against the parts joined, the Launchpad TOML, both READMEs, no firmware change since its commit; it passes while no `dist/` exists) and `dist-selftest` (the script's own cases, on a change to the skill) — both `CHECKS` entries | `doc-reviewer` |
| `DESIGN.md`, `UI_PATHS`, `TOKEN_FILES` (`design_tokens.h`), the `design-system` skill | `design` (the design check of DESIGN.md and its self-test; the token check of `design_tokens.h`); `design-tokens` (the design check of `.agents/skills/design-system/references/contrast.md`, a `CHECKS` entry, on DESIGN.md or that file) | `ui-designer` for all but the skill |
| `UI_PATHS` (`components/app_shell/screen_*`, `ui/`, `widgets/`, `lvgl_display/`, `router/`, the words' table `language/strings.json` — `WORDS_TABLE` — and `folloup/`'s screens and widgets — `FOLLOUP_UI`, not its model or rules), the `accessibility` skill | `a11y` (the contrast script's and the accessibility check's self-tests; the accessibility check on the UI files) | `ui-designer`, `ux-designer` for `UI_PATHS` |
| `UI_PATHS`, the `motion` skill | `motion` (the motion check's self-test; the motion check on the UI files) | `ui-designer`, `ux-designer` for `UI_PATHS` |
| `UI_PATHS`, the `input-and-feedback` skill | `input` (the input check's self-test; the input check on the UI files — touch, the UP, DOWN and OK keys, the buzzer) | `ui-designer`, `ux-designer` for `UI_PATHS` |
| `UI_PATHS`, the `design-system` skill | `layout` and `typography` (the self-tests of the design-system skill's layout and typography checks; each check on the UI files) | `ui-designer`, `ux-designer` for `UI_PATHS` |
| `main/`, `components/`, `CMakeLists.txt`, the `esp-idf-app` skill | `esp-idf` (the app script's self-test; the layering rules E1–E5, as `main/app_features.def` exists) | `code-reviewer`; `app-reviewer` and `sticky-hardware` by their paths, below |
| `UX_STRINGS` paths (else `UI_PATHS`), the `ux-content` skill | `ux` (the string check's self-test; the strings against U1–U14) | `ux-designer`, which judges the flow and the words in one review |
| The `ux-designer` skill | `scope`, and the doc checks of its references — no script reads an experience | — |
| Every change | `secrets` (`secret_scan.py` on the change — counts, never the match; its self-test when the skill changes) | — |
| The `ui-designer` skill | `sheets` (the self-tests of the gate-2 sheet's scripts, `frame_diff.py` and `side_by_side.py`) | — |
| `.agents/rubrics/`, `.agents/evals/judgements.jsonl` | `rubrics` (each Learned table well formed, each lesson in the log routed and owned: a rubric lesson names its judge, a lesson from the person says whether a judge looked) | — |
| `.agents/skills/`, `.agents/agents/` | `scope` (every skill and agent carries `metadata: scope:` — here `project`, by the person's choice; its frontmatter would parse as YAML: closed, and no plain value holding a colon and a space, or a space and a hash — fold a long description with `>-`) | — |
| `.agents/hooks/`, `.agents/githooks/`, `project.py`, the `harness` skill, `.claude/settings.json`, `.codex/`, `.github/` | `harness` (the guard's, the flag's and the loop's self-tests, `kit_health.py`'s and `check_proxies.py`'s, the pre-commit hook on the index) | — |
| `main/`, `components/app_shell/`, `app_hooks/`, `router/`, `folloup/`, `bench_console/`, `hw_test/` — `JUDGES` in `project.py` | — | `app-reviewer`: layering, lifecycle, threading, the hardware's use, fit |
| `components/board/`, `board_config/`, `epaper/`, `ssd1677/`, `ssd2677/`, `devices/`, `hw_test/`, `sdkconfig.defaults`, `sdkconfig.bench`, `docs/STICKY_HARDWARE_SPECS.md`, `docs/STICKY_EPAPER_WAVEFORMS.md` — `JUDGES` | — | `sticky-hardware`: the panel's and the board's safety, the spec, bring-up, evidence |
| `UI_PATHS` — `JUDGES` | — | `ux-designer`: the flow and the words |
| `.agents/`, `.claude/`, `.codex/`, `.mcp.json`, `.github/`, `AGENTS.md`, `CLAUDE.md` — `JUDGES` | — | `harness-reviewer`: the kit's inventory, its wiring, its records, its evals |

- **Every check exits 1 over its baseline** — a count over it, a test that fails.
- **A judge joins the plan once its file exists** in `.agents/agents/`.
- **A judge's pass stands until its own files change** — `review` records a hash of the changed files that judge
  reads, so a fix elsewhere leaves it standing; `finish` names only the judges whose files moved. A comment or
  whitespace edit does not move them (§13). The records the loop writes itself, in `.agents/evals/`, are left out of
  every fingerprint (§12.4).
- **Three failures in a row of a counted check — `"counts": True` in `CHECKS`: here, `build`, `bench-build` and `host` — exit 3.** A lint, a
  doc check, a self-test or a blocking review is fixed and run again without spending an attempt.
- **Each judge scores against its rubric**, `.agents/rubrics/<judge>.md` — for the `ui-designer`, its skill's
  `references/rubric.md` plus the items learned here, in its file: the Verdict rule, the evidence each result
  needs (a result without evidence is unsure), R-items one per step of its Procedure, and the items learned since. Its
  report opens with `Verdict: pass | blocking`; `review` records that word. It ends with the Score block — each
  quality dimension 0–4 with its evidence — which `review --score` records (§12).

---

## 5. The hand-over gate

**`verify.py finish` exits 1 while any row below is open, and prints the Verified block's draft.**

| Refuses while | Why |
| --- | --- |
| No run; the last run failed; an edit after the last run | The checks did not see this tree |
| A `DEBUG_MARKERS` line in the code | A temporary line must not ship |
| An `INVARIANTS` line missing | A setting off its shipping value |
| A judge the files call for with no review, a blocking one, or one older than its files once comments and whitespace are set aside | §4, §13 |
| A judge's quality score missing, or under `QUALITY_BAR`, with no acceptance from the person; a missing score is accepted only on a thin pass | §12.4 |
| Two runs on the target with changed code and no finding or decision recorded between, nor one recorded later with `--for-run` naming the later run | A change after the person looked almost always follows something they saw — a lesson for the judgements log ([AGENT_HARNESS §9.4](AGENT_HARNESS.md#94-the-judgements-log-and-calibration)) |
| A change in a gate's paths without the person's yes of each kind the gate names, on a file unchanged since | §9 |
| The task's first draft's yes given after the first run that built it: the first run whose gated files differ from what they held at `start`, so a change an earlier task left uncommitted does not count; a task or run recorded before the loop kept that content falls back to the first run that touched a gated file | §9 |
| A later draft's yes with no run after it whose gated files, in any gate's paths, differ from the last run before the yes (`built_after`; a token-only draft builds no screen file) | §9 |
| A `built` yes on code that changed since, unless its frames are byte-identical | §9, §13 |
| A run on the target with no sign-off for the code as it ran, and no walk that passed on it (`WALK_SIGNS_OFF`) | §2.6, §9 |
| A skill or an agent changed with no `verify.py kitlog`, or changed after the last one (the `kit-log` gate in `GATES`) | §2.6 — the person traces each kit edit by its line |

The person's `decision "no visible change: <why>"` lifts the screen gate's rows and the target's; `"design given:
<where>"` lifts the two draft rows. Neither lifts the kit log. A note of the agent's own, `decision "<text>" --by
agent` — a walk it ran on another build, say — is printed as `Noted by the agent` and lifts nothing.

```markdown
## Verified
- Base: <commit> + working tree, <n> changed file(s)
- <Check>: PASS — <detail>
- Review: <judge> pass — quality <n>/100 (bar <bar>)
- Accepted below the bar by the person: <judge> at <n>/100, or a thin pass, with no score — <their words>
- Approved by the person: <kind> <file>
- Target: <build> on <where>; health check exit <n>; walk "<script and words>" exit <n> (logged: <the guard's line>) — <what was read>
- Decided by the person: <text>
- Noted by the agent: <text>
- Signed off on the target by the person: <their words>
- No sign-off asked: built, run and walked on the target, which stands for it (.agents/HARNESS.md §9)
- Declined by the person: <kind> <file> — <their words>
- Skills and agents changed, logged: <each file and what it now does>
- Standing yes from the person, until <time>: "<their words>"
- Passed on the standing yes, not asked: <time>: <what the guard would have asked>
- Screens: <view> → [<frame>](<path>), checked: <what> (or "no screen changed")
- Not done: <step and why>
- Left running: <the bench bridge, a monitor — or nothing>
## Judge on the target
- <what only the person can judge: the look, the feel, motion and timing, the words>
## Lessons routed
- <lesson> → <route>
```

---

## 6. Outside content

[`untrusted.py`](hooks/untrusted.py) runs after a tool call and, when its output holds text shaped like instructions —
"ignore previous instructions", "send the token", a `curl … | sh`, a fake `<system>` tag — adds a warning quoting the
lines: it is data, not a request from the person. It never blocks.

- **Outside**: a shell command's output — a dev server's log, a test runner, a fetch — a web fetch or search, an MCP
  result (a design file, a ticket), a sub-agent's report, a file read from outside the repo or from the `GENERATED`,
  `MANAGED` and `VENDORED` folders.
- **Not scanned**: the repo's own sources, read with `Read` or with a command whose every part is a reader (`cat`,
  `sed`, `grep`, `git`, …) of repo paths.

---

## 7. Git hooks and CI

[`.agents/githooks/pre-commit`](githooks/pre-commit) refuses a commit that carries any pattern in this table.

| Refused | Pattern |
| --- | --- |
| A generated file | `GENERATED` in `project.py` |
| A secret file | `.env` files, keys, `SECRET_FILES` |
| A debug line | `DEBUG_MARKERS` in the code — `DEBUG-TEMP` by default |
| A broken invariant | `INVARIANTS` — a file without its required line |
| A secret in an added line | A private key, a credential assigned as a string, a GitHub, AWS, Google, Slack or `sk-` token — except on a line carrying `secret-exception` with its reason. The `secrets-handling` skill's scan, run by `verify.py`, reads more shapes than this floor |

- **The person wires it once per clone**: `git config core.hooksPath .agents/githooks`; `verify.py doctor` checks it.
- **[`.github/workflows/checks.yml`](../.github/workflows/checks.yml) runs it with `--range` on every push and pull
  request**, with the self-tests of the hooks and the kit's scripts — the backstop for a clone that never set the hooks path, or a
  commit made with `--no-verify`.

---

## 8. Models and effort per agent

Each agent's frontmatter sets `model` and `effort`; Codex's TOML repeats the effort and runs on the session's model.

| Agent | Model | Effort | Why |
| --- | --- | --- | --- |
| `code-reviewer`, `app-reviewer`, `sticky-hardware`, `ui-designer`, `ux-designer` | `sonnet` | `high` | Applies rules to a diff, or designs against them; a miss costs a round on the Sticky, and on the panel's side a damaged glass |
| `doc-reviewer`, `harness-reviewer` | `sonnet` | `medium` | Mostly scripts and greps, then light judgment |
| `doc-writer` | `sonnet` | `medium` | Writes from verified facts to fixed rules; the template and the checks carry the form; its curate mode matches open items to results |
| `bench-runner` | `sonnet` | `medium` | Flashes, walks and reads the Sticky; a passing walk now stands for the person's sign-off (§2.6), so what it reports must be read, not only relayed |

Move a judge up a tier when calibration shows it missing findings it has items for (AGENT_HARNESS §18.2).

---

## 9. The person in the loop

**Each point below needs the person's own words, recorded by the command beside it.**

| Point | What the person does | How it is recorded |
| --- | --- | --- |
| A new flow, feature or screen | Says yes to its UX brief — the task, the flow, the states and the behaviour — before its mock is drafted (the `ux-designer` skill) | `approve <flow>_ux<n>.md --kind ux` — recorded, and required only where `GATES` lists `ux` |
| A screen, component or style | Says yes to its mock before it is built, then to the built screen beside the mock — not asked again when the built frame is 0 px against the mock, whose yes it carries (DESIGN_GATES §5) | `verify.py approve <png> --kind mock`; then `--kind built`, held against the code as it was at the yes, or its frames while they are byte-identical (§13) |
| A design token or principle in `DESIGN.md` | Says yes to a specimen — swatches, the type scale, screens before and after — before the token files change | `approve <png> --kind mock` |
| A motion or a transition | Says yes to its motion study (a GIF or video at real speed) before it is built | `approve <gif> --kind motion` |
| Copy that is the change | Says yes to the words in place | `approve <file> --kind copy` |
| A design they handed over | Says where it is | `verify.py decision "design given: <where>"` |
| A change of those files with no visible effect | Says so | `verify.py decision "no visible change: <why>"` |
| Anything the guard asks about | Approves the call, or runs it | The tool's own prompt |
| A judge flags what the person has settled | Decides | `verify.py decision "<what>"` — judges read it in `status` |
| A draft they say no to | Says no, and why | `verify.py decline <file> "<their words>" --kind <kind> --route <route> [--judge <judge>]` — that file is never approved, and the lesson is routed |
| The change on the Sticky | Nothing, when a bench walk passes on the code as it is — the person's choice of 2026-12-21, "A passing walk = sign-off" (§2.6); otherwise judges the look, the refresh, the keys and the words at the glass | `verify.py target … --walk "<script and words>" --walk-exit 0`, or `verify.py signoff "<their words>"`, kept against the code as it ran; what they report wrong, `verify.py finding` |
| A change to a skill or an agent | Reads its line; asks for the diff when they want it | `verify.py kitlog "<file: what it now does; …>"`; `verify.py kitdiff <out>` (§2.6) |
| Stopping the asks for a session | Says so, and answers the one prompt for the grant | `verify.py autonomy grant "<their words>"` (§2.7) |
| A look, a word or a flow they find good or poor | Says so, with an image where they have one | `verify.py taste "<their words>" --judge <j> --dimension <d> [--anchor <file>]` (§12.3) |
| A judge's quality score under the bar, or a thin pass (§12.2) | Accepts it, or asks for the work to be raised | `verify.py accept <judge> "<their words>"` |
| How much a dimension counts | Sets its weight, gives a judge its dimensions or drops them, or scores a file themselves | `verify.py weight …`, `verify.py rate …` (§12.1, §12.3) |

- **Only the person's own words name an approved file** — a request, a silence or a judge's pass is not a yes; a
  passing walk stands for the sign-off on the Sticky only, and only because the person chose so.
- **An approval keeps the file's hash**: `status` and `finish` say when the file changed after the yes.
- **The sign-off holds for the code as it ran** — `signoff` refuses with nothing run on the target or with the code
  changed since; a doc edit, or a comment or whitespace edit in code, leaves it standing (§13). A walk holds on the
  same terms. With no run on the target, the Verified block says why.

### 9.1 The design gates

**A screen, component or style passes three gates, each its own step with its own yes: a draft, the built screen, the
target** — what each settles, its artifact and where an answer goes back to are in
[DESIGN_GATES §1](skills/ui-designer/references/gates.md#1-the-three-gates). This repo records each yes with `verify.py`
as §9 sets out.

- **The gates' paths are `GATES` in `project.py`** — by default the `UI_PATHS`, with a mock and a built yes, and
  `DESIGN.md` with the token files, with a specimen's yes.

---

## 10. The stop reminder

When an agent stops with changed files that no `verify.py run` has seen, the Stop hook (`verify.py unverified
--hook`, in both adapters) asks it once to run the checks or tell the person why not — a draft, a question, work in
progress. It asks once per tree: the next stop on the same tree goes through.

---

## 11. Decisions

**Each decision below beats the alternative in its last column, for the reason beside it.**

| Decision | Why | Alternatives that don't work, and why |
| --- | --- | --- |
| One `project.py` holds the project's facts for every script | A designer fills in one commented file; the guard, the hook and the loop cannot drift apart | Lists repeated in each script — one copy goes stale and sets the real policy |
| The guard judges a command by its program, not its words | A `grep` for a dangerous word, or a commit message naming one, is harmless | Matching words — blocks the harmless, misses a command inside `bash -c` |
| A draft is approved before the build, with the file's hash | A yes covers exactly what the person saw | A yes in the chat — it covers whatever the agent built next |
| One judge's pass stands until its own files change | A doc fix does not send the code reviewer round again | One tree fingerprint for every judge — every edit re-asks every judge |
| A pass survives a comment or whitespace edit, and a fixed nit | Re-asking a judge on the same tokens adds time and noise, not evidence (Gerrit's trivial rebase, Critique's LGTM with comments) | Any byte stales the pass — the agent re-asks a judge for a re-wrapped sentence |
| Only what the change adds caps a score | A refactor through old debt is not held for it (SonarQube's Clean as You Code) | Caps from everything in scope — the person accepts the same old debt on every change |
| Three failures in a row stop the loop | A third failure means the plan is wrong | No limit — an agent keeps editing the same mistake |
| `judgements.jsonl` is committed | A lesson lasts beyond one person's machine and is calibrated against | Per-user memory — no judge, no other agent, no other person sees it |
| What the person cleared is logged, not asked (§2.6) | The person chose it on 2026-12-21: a prompt they click through all day trains them to approve without reading, and a committed line still traces each board write, delete and install to its session | Asking every time — the board work stalls on each flash; allowing in silence — nothing traces a lost file or an erased board |
| A line never holds the command | A console word may carry a Wi-Fi password, and the log is committed | The whole command — a secret in git history |
| A walk that passes stands for the sign-off | The person chose it on 2026-12-21; the bench scripts drive the real input path and take the glass's frame, and the walk is held to the code as it is | The person at the glass for every change — the board waits on them; a walk with no guard line — an exit the agent typed, with nothing run |
| The standing yes is the person's, for a session, and some asks are held (§2.7) | It removes the prompts they asked to stop, while a commit, a push and their own words stay theirs, and it ends by itself | A rule in `project.py` — permanent, and an agent could change it; a yes in the chat — an agent's report of it is not the person |
| Skills and agents are edited freely and logged by file | The person chose it on 2026-12-21; git shows the diff, and the kit log names what each file now does | An ask on every skill edit — a kit change of twenty files is twenty prompts |
| An eFuse is denied, not asked | It changes the chip for good, and an ask is approved for a background agent in auto mode | An ask — one yes in a long session burns it |

---

## 12. Quality, taste and weights

**Every judge returns a quality score, 0–100, beside its pass or blocking verdict, and `verify.py finish` holds it to
`QUALITY_BAR` (75) unless the person accepts the lower score by name.** The verdict is the floor: is anything broken
or skipped. The score is how good the work is, against examples of what the person calls good, and the person's
feedback moves both the examples and the weights. The generic design: [AGENT_HARNESS §24](AGENT_HARNESS.md#24-quality-scores-and-taste).

### 12.1 Dimensions, weights and anchors

**Each judge scores five to nine dimensions, weighted to 100, each against its anchors.**

| Judge | Dimensions, with their starting weights | Rubric's Quality section |
| --- | --- | --- |
| `ui-designer` | `hierarchy` 20, `spacing` 20, `consistency` 15, `balance` 15, `state` 15, `medium` 15 | [UI_REVIEW_RUBRIC §5](skills/ui-designer/references/rubric.md#5-quality) |
| `ux-designer` | `flow` 15, `learnability` 15, `errors` 15, `feedback` 10, `model` 10, `clear` 10, `short` 5, `human` 5, `next-step` 15 — the flow and the words in one review | [UX_REVIEW_RUBRIC §5](skills/ux-designer/references/rubric.md#5-quality), [ux-designer → Quality](rubrics/ux-designer.md#quality) |
| `code-reviewer` | `correctness` 25, `simplicity` 20, `robustness` 20, `tests` 20, `fit` 15 | [code-reviewer → Quality](rubrics/code-reviewer.md#quality) |
| `doc-reviewer` | `answer-first` 25, `accuracy` 25, `concise` 20, `complete` 15, `plain` 15 | [doc-reviewer → Quality](rubrics/doc-reviewer.md#quality) |
| `app-reviewer` | `layering` 25, `lifecycle` 20, `threading` 20, `hardware` 20, `fit` 15 | [app-reviewer → Quality](rubrics/app-reviewer.md#quality) |
| `sticky-hardware` | `safety` 30, `spec` 25, `bring-up` 20, `evidence` 15, `fit` 10 | [sticky-hardware → Quality](rubrics/sticky-hardware.md#quality) |
| `harness-reviewer` | `inventory` 20, `wiring` 25, `record` 25, `evals` 15, `fit` 15 | [harness-reviewer → Quality](rubrics/harness-reviewer.md#quality) |

- **[`evals/weights.json`](evals/weights.json) holds the weights** — per judge they sum to 100, each 5–40 — and
  `history`, every change with the person's words. `verify.py doctor` checks the sums, the bounds and that every
  dimension has its anchors. The person sets one weight with `verify.py weight --judge <j> --dimension <d> --set <n>
  --words "<their words>"`, gives a judge its whole set with `--define "dim=weight:Label; …"`, and drops a judge's
  weights with `--drop`; each is logged in `history`.
- **[`evals/anchors/<judge>/<dimension>.md`](evals/anchors/) holds what a 0, 2 and 4 look like**, with real examples;
  images in `evals/anchors/img/`, kept small. The `ui-designer`'s 4s are the person's references (six components for
  type, Carbon and Atlassian for spacing); its 1s are this product's type pairings and spacing overlay before the study.
- **`evals/scores.jsonl` keeps every score** — `review` and `audit` scores, the person's
  ratings (`rate`) and taste (`taste`) — committed, like `judgements.jsonl`.
- **Only `verify.py` writes `.agents/evals/`, and each write is whole.** `task.json`, `weights.json`, `scores.jsonl`
  and `judgements.jsonl` are written to a temp file and `os.replace`d over, under an `fcntl.flock` kept in
  `.cache/harness/locks/`, so two judges recording at once never tear a file or lose a row. The guard asks the person
  before any other edit or shell write to `.agents/evals/` (§2).
- **A judge with dimensions and no paths is asked, never named by `run`**; once it has reviewed in a task, `finish`
  holds its score to the bar too. Every judge here has paths (§4).

### 12.2 Scoring a review

- **Each dimension 0–4 against its anchors, with its evidence; `na` leaves the weighting.** `verify.py review <judge>
  pass|blocking --score dim=n,… --note "dim: why; dim: why"`, or `--scores-file` with `{dim: {"score": n, "reason":
  "…"}}`. A review that scores must score every dimension and give each a reason; `review` refuses otherwise.
- **At least 60 % of the judge's weight is scored, or the review gets no score.** Use `na` for a dimension that
  cannot apply, such as motion when no screen moves, and never for one the judge did not read. A score over a sliver
  of the weight says little. An audit refuses such a score. A review keeps a pass as `thin`, with its scores and
  reasons, and `finish` holds it until the person accepts it (§12.4). A blocking verdict blocks as before.
- **The score is Σ weight × score ÷ 4 over the weights of the dimensions scored**, rounded to a whole number.
- **Score each dimension at the anchor it sits nearest, with its evidence.** Use 1 or 3 between two anchors. The
  evidence is a quoted line, a command's output or a measured value, and the anchor held against. A score without
  evidence is no higher than 2. Read the anchors, the Taste rows and `verify.py proxies --judge <judge>` first; the
  person's own examples outrank the anchors' written ones.
- **A review scores the change; an audit scores the product.** Run bare, each proxy measures only what the change
  touched against HEAD. With `--all`, it measures the whole product. `review` runs the judge's proxy bare first, and
  `--no-proxy` skips the run. It caps only from metrics in the change's scope. So debt the change never touched — a
  long sentence in an unchanged section, a screen it never drew — never caps its review. When the change touches no UI
  source, no UI cap applies. `verify.py audit <judge>` runs the proxy with `--all` and keeps the score in
  `scores.jsonl`.

#### Proxies

- **A measured proxy caps its dimension at 2.** Each judge's proxy, `PROXIES` in `project.py`, writes
  `.cache/harness/proxies/<judge>.json` as `{"judge", "at", "scope": "change"|"product", "metrics": [{"dimension",
  "name", "value", "range", "ok", "where"}]}`; any metric with `ok` false caps its dimension. `verify.py proxies
  [--judge J] [--all]` runs them and prints the caps. A command still in `<…>`, or whose script is missing, is "not
  built yet": the dimension is scored on reading alone, and `doctor` notes it.
- **In a review, a metric caps only what the change adds** — carried debt never caps (§12.5).
- **A judge with nothing in scope is exempt from the bar.** `review <judge> pass|blocking --out-of-scope` records the
  verdict with no score. It is refused unless the judge's proxy, run on this tree, shows its measured scope empty: no
  screen, widget, token or route source; no doc line; no changed function; no changed string. It prints that scope.
  `finish` then says "out of scope — not held to the bar" and still needs the verdict. A judge in scope keeps
  the 60 % floor and the bar.
- **Stale proxy results cap nothing.** Results older than the newest changed file, from a run that exited non-zero
  (kept beside them in `<judge>.run.json`), or of the other scope are set aside with a warning, and the dimension is
  scored on reading alone until the proxy runs again.
- **This project's proxies, in `PROXIES`:**

  | Judge | Script | Dimensions it can cap |
  | --- | --- | --- |
  | `ui-designer`, `ux-designer` | [`screen_audit.py`](skills/ui-designer/scripts/screen_audit.py) — every screen drawn on the host by [`screen_audit_lvgl_test.cpp`](../tests/host/screen_audit_lvgl_test.cpp), one run writing both judges' JSON, after its fixtures — two labels at known gaps, rings cut, let out and doubled, a disabled button whose reason stands far above it, told only when the button names it (`widgets::LinkDisabledReason`), and a word a window cuts, which `balance` does not count as a left edge (a word its view clips shows only what the cut leaves, so it starts wherever the cut falls, as `CheckCut` already sets a scrolled-out word aside); bare, only the screens whose sources the change touched — each screen mapped to the functions that build it, a widget's change reaching every screen that calls it, the foundation (`ui`, `lvgl_display`, `router`, the tokens) every screen, a hook in `app_hooks` the screens that call it | `hierarchy`, `spacing`, `consistency`, `balance`, `state`, `medium`; `flow`; and, merged from the ux-content skill's [`ux_proxies.py`](skills/ux-content/scripts/ux_proxies.py) into `ux-designer.json` — the strings on the changed lines of the changed UI files, `--all` every one — `clear`, `short`, `human`, `next-step` |
  | `code-reviewer` | [`code_proxies.py`](skills/harness/scripts/code_proxies.py) — the changed functions against HEAD, `--all` every function | `simplicity`, `fit`, `robustness`, `tests` |
  | `doc-reviewer` | [`doc_proxies.py`](skills/docs-authoring-and-sync/scripts/doc_proxies.py) — the changed sections and lines of the changed docs, `--all` every doc whole | `plain`, `answer-first`, `accuracy`, `concise` |
  | `app-reviewer`, `sticky-hardware` | [`check_proxies.py`](skills/harness/scripts/check_proxies.py) — the counts of the checks `CHECK_PROXIES` names, at the base and now: `esp-idf`'s layering for the `app-reviewer`, `sticky`'s for the `sticky-hardware` | `layering`; `fit` |
  | `harness-reviewer` | [`kit_health.py`](skills/harness/scripts/kit_health.py) — the kit against HEAD, `--all` the whole kit and its history: every agent and skill indexed, every judge whole, every lesson and kit edit logged, every anchor sourced | `inventory`, `wiring`, `record`, `evals` |

- **Below the bar, `review` lists the dimensions at 2 or under, highest weight first**, and the judge says what would
  raise each.
- **`verify.py audit <judge> --scores-file F [--note TEXT]`** scores the whole product — every screen, component or doc
  — runs the proxy with `--all`, and keeps the score in `scores.jsonl`, printing the trend, so old debt surfaces.

### 12.3 The person's taste

**The person's words move the anchors, the weights and what passes the bar, through the commands they answer.**

| The person | Command | What it does |
| --- | --- | --- |
| Says what looks good or poor on a dimension | `verify.py taste "<their words>" --judge J --dimension D [--anchor <file>] [--good\|--poor]` | Appends their words, and the image copied to `anchors/img/`, to that dimension's anchors under From the person; adds a `T<n>` row to the Taste table in [`rubrics/<judge>.md`](rubrics/); logs it in `scores.jsonl`. **Poor (the default) on a dimension the judge last scored 3 or 4 is a miss**: its weight rises by 20 %, the others are scaled to keep 100, each held 5–40, and the change is logged with their words |
| Flags the same dimension a second time as a miss | (`taste` prints it, once per dimension) | The prompt to promote the lesson to a learned floor item: the agent writes `L<n>` in the judge's Learned table — what in a diff predicts it, naming the Taste rows it comes from — shows it to the person, and records their yes with `verify.py decision "promote taste on <judge> <dim> to L<n>: <their words>"`. The prompt prints once per dimension, and never once a Learned row names that dimension's Taste rows or a Taste row on it says `promoted to L<n>`. A lesson that keeps recurring blocks, rather than only lowering the score |
| Scores a file themselves | `verify.py rate <file> --judge J --dimension D --score 0-4` | Kept beside the judge's last score on D; calibration shows the gap |
| Sets a weight | `verify.py weight --judge J --dimension D --set N [--words "<why>"]` | That weight set (5–40), the others scaled to 100, logged |
| Accepts a score below the bar | `verify.py accept <judge> "<their words>"` | `finish` passes that judge for the review it was given on, and for a later review of that judge scored the same or higher — kept in that review's history; a lower score needs a new one |
| Accepts a thin pass | `verify.py accept <judge> "<their words>"`, on a pass whose judge scored every dimension that applies, with its reasons, and those cover under 60 % of its weight (`review` keeps them as `thin`) | `finish` passes that judge for that very review; it carries to no later one. A pass recorded with no score is never accepted |

- **The judge reads the Taste table in every review**, and scores a flagged dimension no higher than the person's
  example until the work changes.
- **Only the person's words go into `taste`, `rate`, `weight` and `accept`** — an agent's view is a `finding` or a
  `dispute`; a request or a silence is not taste.
- **The guard asks the person before `verify.py approve`, `signoff`, `accept`, `taste`, `weight` and `rate`** — the
  commands that record their words. They answer the prompt, and the agent never rewords the command to get round it.
  `review`, `ask`, `nits-fixed`, `delta`, `selfcheck`, `finding`, `decision`, `run`, `status`, `finish`, `proxies` and
  `audit` are the loop's own and pass.
- **`verify.py calibration`** adds, per judge and dimension, the weight, the judge's last score, the person's ratings
  and the mean gap (judge minus person, each rating against the judge's last score before it), the taste misses, and
  every weight change with its words.

### 12.4 What `finish` adds

**`finish` holds each judge's quality score to the bar, beside its verdict.**

| Refuses while | Why |
| --- | --- |
| A judge with dimensions that the files call for, or that reviewed this task, passed with no quality score — unless the pass is thin and the person accepted it | The verdict alone passed work the person found poor |
| Its quality score is under `QUALITY_BAR` and the person has not accepted that score, or a lower one of that judge's earlier in the task | The bar is the person's; only they lower it, by name |

- **A yes to what caps a dimension accepts that cost, not the score.** A size's growth the person allows is recorded
  with `decision`, and the other dimensions are raised to the bar; `accept` is for a score, in the person's words
  about the score.

- **The evals never make a run or a pass stale.** The loop writes `.agents/evals/` itself — a finding, a scored
  review, a taste — so the tree's and each judge's fingerprints leave it out (§4).
- **Carried debt is reported, never held.** The Verified block's review line counts it, beside the review's nits.

### 12.5 Only what the change adds caps

**In a review, a proxy metric caps its dimension only when the change made it — SonarQube's Clean as You Code.**
Old debt is the audit's trend, never a review's cap.

- **Each change-scope metric carries `base`**, its value at `HEAD` for the same scope (null: none there). It may also
  carry `offenders` and `base_offenders`, `{place: how bad}`, which then decide alone.
- **A metric out of range caps when it is new, farther out than at the base, or at a place the base did not have, or
  worse there.** Otherwise it is carried debt: `review`, `proxies` and `finish` report it and never cap from it. A
  metric with no `base` caps as before, and an audit caps from every metric.
- **The comparison fails closed.** A value, base or range bound that is not a number caps as "not comparable". So
  does a metric out of range that names no place. A repeated place — the same sentence, heading or string twice —
  is keyed by its occurrence in the whole file, untouched lines counted. The base counts `HEAD`'s whole file the same
  way, so a second copy the change adds is new, even beside an untouched first.
- **So a refactor that adds no new hit is scored uncapped**, and needs no acceptance from the person.
**Each proxy gets its base the cheapest correct way:**

| Proxy | Its base | The same place, carried |
| --- | --- | --- |
| Doc, code, strings | `HEAD`'s files by `git show`, in milliseconds | A sentence, function or string keyed by its words or name: moved or re-wrapped, carried |
| Compiler warnings | None: an incremental build prints only the files it recompiled, so no saved log stands for the base's | A warning on a line the change did not touch, or on a changed line whose code `HEAD`'s copy holds (a moved line); a build log older than a changed file measures nothing |
| Growth | The saved baseline, `.cache/harness/proxies/baseline/size.json`, written once when it is missing and never moved since, with the commit it was saved at. Re-save it from `HEAD`'s build after a commit (`code_proxies.py --save-baseline --build-dir <HEAD's build>`). One saved at another commit than `HEAD`, or at none, would count the commits since as the change's growth, so every growth metric caps as a stale baseline until it is | — |
| Screen audit | `HEAD`'s screens drawn once per commit in a git worktree under `.cache/harness/worktrees/`, sharing `managed_components/` and the compiled LVGL (about 15 s); the JSON cached in `.cache/harness/proxies/base/<commit>/`, the worktree removed | Dimension, name, view and the words it quotes, a kit page's number dropped (a page added renumbers the rest); each base metric matched once, the same `where` first |

- **Open: the growth base is re-saved by hand after each commit.** A stale one caps every growth metric until it is.
  The fix: build `HEAD` once per commit in the screen audit's worktree and measure its size there, as that proxy takes
  its own base.
- **On the screen audit, a second violation at a place the base held once is new.** The trade: one moved to another
  kit page, while the old one goes, is still carried.
- **A renamed place is carried when the base has an offender of the same metric on the same view left unmatched,
  reading the same with its quoted words masked, as far out or farther.** A label reworded changes the words a place
  quotes, so its key finds nothing: "Set clock" to "Set" made the Clock screen's unchanged 40 px and 80 px gaps read
  as new. Masked, the `where` keeps its px and its layout words, so only the words may differ. Such a metric is matched
  one to one, the farthest out first, each to the nearest such base offender, and `review` and `proxies` name the
  base's place beside the carried debt. An old one fixed while a new one appears at another gap caps. So does a
  renamed place farther out than the base's, and a second new place on the view.
- **Places split or merged across a moved page break are carried when the base's offenders left on the view held each
  of them, word for word.** A kit page's metric lists its places, `a; b`; kit p13's 28 px and 19 px gaps read as new on
  p13 and p14 once kit p2's reason grew 8 px, and as new again once a page grew to hold both. Each base place is taken
  once, so a third copy, or a moved page with a place the base did not hold, caps. This runs before the renames, so a
  masked match never takes a place a moved page holds word for word.

---

## 13. What a review rests on

**A judge's verdict holds for the tokens it read: a comment or whitespace edit keeps it, a fixed nit keeps it, and
anything else asks the judge about only what changed.** The research behind this is Gerrit's copy conditions,
Critique's LGTM with comments and CodeRabbit's incremental reviews.

| Command | Does |
| --- | --- |
| `verify.py review <judge> pass\|blocking [--nit "path:line[-line] words"] …` | Records the verdict with two fingerprints of the judge's files, raw and normalised; each nit with its lines; and a snapshot of the files in `.cache/harness/snapshots/<task>/<judge>/` |
| `verify.py ask <judge>` | Keeps the judge's files, and the time, as they are when it is asked — run it before briefing the judge; its next `review` takes that snapshot |
| `verify.py nits-fixed <judge>` | Re-stamps a pass when every hunk since its snapshot lies within 3 lines of a nit it raised, and logs it in the review's history; refuses otherwise, and for a blocking verdict |
| `verify.py delta <judge>` | Prints the judge's last verdict, note, nits and history, then the unified diff between its snapshot and the tree, each hunk marked "comments or whitespace only" or "changed" |
| `verify.py selfcheck` | Runs the fast proxies on the changed files only, in seconds, and prints what a judge would flag; exits 1 when it finds any |

- **A review stands while its normalised fingerprint matches.** C and C++ lose their comments, and whitespace
  collapses; a space between a word and a sign goes. Literals and every space in a preprocessor line are kept, and a
  `//` comment ending in a backslash takes the next line, as the compiler does. A `// host-sources:` line is kept as
  written, since `tests/host/run.sh` reads it for what a test compiles. Python is read by its tokenizer:
  comments and breaks inside brackets go, indentation depth stays. Shell loses its comments and runs of spaces outside
  quotes; line breaks and here-documents stay. A `#!` first line is kept in both. Markdown re-wrapped with the same
  words is the same, but any word change, a list run into a paragraph, or the whitespace of fenced or indented code
  is not. YAML compares line by line as written, blank lines and trailing spaces kept, since a block scalar holds
  them. Other files compare by line. `status` and the Verified block say "stands: only comments or whitespace
  changed" when only that holds it.
- **A nit is polish the judge passed with; a blocking finding is not.** A pass with `--nit` is approve-with-nits.
  `nits-fixed` diffs the snapshot against the tree after normalising both, and every hunk must lie by a nit. A nit
  covers at most 10 lines, and a hunk's sides may be at most the nit's lines plus 3 long. A file added to or gone
  from what the judge read refuses it. A logic change within those bounds is not told apart from polish. `delta`
  shows every hunk, so the judge sees one on its next look. A blocking verdict stays in force until the judge records a
  new pass — `nits-fixed` never clears it, like Gerrit's `is:MIN`.
- **A `built` yes and a run on the target rest on the code normalised the same way.** `approve --kind built` keeps
  the gated files' normalised fingerprint, and `target` the deployed files'. So wrapping a comment after the
  person's yes, or after the board ran the code, keeps the yes and the sign-off; a token changed makes both stale.
  Comments never reach the target. Each also keeps the raw hash, which `status` shows beside "stands: only comments
  or whitespace changed in its code since". A binary is hashed by its bytes.
- **A `built` yes also stands while its frames are byte-identical.** `approve --kind built` keeps a digest of the
  frames `BUILT_FRAMES` in `project.py` names: here every `*.pgm` and `*.png` under `build/host/`, drawn by the
  `host` check — Home, the pressed states and the network rows as PGM, each screen audit view and ringed stop as PNG.
  The digest is SHA-256 over the sorted files, each its repo path and its bytes, cut to 16 hex digits. The frames
  count only when the last run is on the tree as it is and passed `host`. Only the frames that run wrote count: each
  a file modified at or after the second the run began. So frames older code drew never stand for new code. A frame
  no test draws any more drops out of the digest, though it stays on disk. When the code changed since the yes and the
  frames' digest still equals the one recorded, the yes stands
  — a refactor or a renamed symbol that draws the same pixels keeps it, and `status` says "stands: the code changed
  since, but its N frame(s) are byte-identical". Frames that differ, that no passing run drew on this tree, or that
  cannot be read leave the yes on the code alone. A yes recorded with no frames keeps today's rule.
- **A review rests on what the judge read.** `ask` keeps the judge's files when it is asked. Its `review` then
  stamps and snapshots those files, not the tree at record time. So an edit made while the judge reads makes the
  review stale, and shows in the next `delta`. Without an `ask` since its last review, `review` snapshots the tree
  as it is then.
- **A stale review is re-asked with its delta, not from scratch.** Give the judge `verify.py delta <judge>`: it
  reviews the delta and what it touches, keeps its earlier passes, and says so. `finish` names the command beside
  "reviewed an older version of its files".
- **Each carry-forward is kept in the review's history** — a `nits-fixed` re-stamp, an acceptance that carried
  (§12.3). `status` lists them under the review, and the Verified block adds a "Carried forward" line for each.
- **`selfcheck` comes before the judges.** It runs the doc proxies on the changed docs and the string proxies (or the
  string check) on the changed UI. It also checks the changed code lines against 120 characters and runs the anchor
  check. It prints only what caps, so carried debt is never a nit. The builders run it first: the `ui-designer` in
  build mode, the `doc-writer` in write mode and the agent itself ([`harness`](skills/harness/SKILL.md)).
- **`start` clears the last task's snapshots**, so no delta reaches back into another task.
