#!/usr/bin/env python3
"""The harness-reviewer judge's measured proxies, and the kit's ledger: whether every agent, skill and judge is listed,
wired and recorded where the kit says it is. A proxy outside its range caps its quality dimension at 2; it never fails
a run.

    python3 .agents/skills/harness/scripts/kit_health.py           # the change: the working tree against HEAD
    python3 .agents/skills/harness/scripts/kit_health.py --all     # the audit: the whole kit, the commit history too
    python3 .agents/skills/harness/scripts/kit_health.py --ledger  # the ledger of agents, skills and judges
    python3 .agents/skills/harness/scripts/kit_health.py --test

Measures, by dimension (the keys of .agents/evals/weights.json); each counts problems, in range at 0:
  inventory  an agent or a skill missing from an index — AGENTS.md's tables, .agents/README.md's tables and counts,
             README.md's list and counts where it carries the kit's row, a Codex TOML, HARNESS §8's models table —
             or an index naming one that does not exist
  wiring     a judge not wired whole — its agent, its rubric, its weights with an anchors file per dimension, its row
             in HARNESS §12.1; an anchors folder or a PROXIES entry for no judge; a script a check runs that is gone
  record     a rubric's Learned table malformed (verify.py's rubric check); a lesson routed to a judge with no rubric;
             a judge with more live rubric lessons in the log than Learned rows; with --all, a commit since the kit
             gate that changed a skill or an agent with neither a kit yes in its message nor a kitlog line in it
  evals      an anchor case with no source; weights changed with no history entry — HEAD against the tree, or with
             --all every commit that touched weights.json
The fifth dimension, `fit` — the kit's docs describing the kit as it is, the rules followed — is read, never
measured, so this proxy names its dimensions and never shows the judge's scope empty (.agents/HARNESS.md §12.2).

In the change's scope each metric's problems are `offenders`, and HEAD's are `base_offenders`, so verify.py caps only
what the change added (.agents/HARNESS.md §12.5). Writes .cache/harness/proxies/harness-reviewer.json — {"judge",
"at", "scope", "scope_what", "in_scope", "dimensions", "metrics", "ledger"} — and prints a summary. Python 3.9+,
standard library only.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(subprocess.run(["git", "rev-parse", "--show-toplevel"], capture_output=True, text=True).stdout.strip()
            or ".")
JUDGE = "harness-reviewer"
DIMENSIONS = ("inventory", "wiring", "record", "evals")
PROXIES = ROOT / ".cache/harness/proxies"
AGENTS, SKILLS, RUBRICS, ANCHORS = ".agents/agents/", ".agents/skills/", ".agents/rubrics/", ".agents/evals/anchors/"
WEIGHTS, LOG, SCORES = ".agents/evals/weights.json", ".agents/evals/judgements.jsonl", ".agents/evals/scores.jsonl"
ACTIONS = ".agents/evals/actions.jsonl"  # where `verify.py kitlog` logs a kit change the person no longer approves
KIT_GATE_SINCE = "1ccc9ae"  # the last commit before the kit's log gate (2026-12-21): every commit after it is held to it
LEVEL = re.compile(r"^## [420] ")
# A commit message's record of the person's yes on a kit change, however it was worded: "Approved by the person: …
# kit8", "their yes on the kit diff", "Kit diff approved by the person" — the words may wrap across lines, and a
# list of approved files may come first ("01_abc_regular.png, …, kit9.diff"): a dot ends the sentence only when a
# space follows it.
KIT_YES = re.compile(r"(?:approved by the person|their yes|the person's yes)(?:[^.]|\.(?!\s)){0,400}?\bkit"
                     r"|\bkit diff approved by the person", re.I)


def load_verify():
    """verify.py as a module: its judges, project settings and rubric check are the kit's own, never copied here."""
    spec = importlib.util.spec_from_file_location("verify", Path(__file__).with_name("verify.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def git(*args: str) -> str:
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True).stdout


class Tree:
    """The kit's files as one tree holds them: the working tree, or a commit (`ref`)."""

    def __init__(self, ref: str | None = None):
        self.ref, self._files = ref, None

    def files(self) -> set:
        if self._files is None:
            if self.ref:
                self._files = set(git("ls-tree", "-r", "--name-only", self.ref).splitlines())
            else:
                listed = git("ls-files", "--cached", "--others", "--exclude-standard").splitlines()
                self._files = {f for f in listed if (ROOT / f).is_file()}
        return self._files

    def exists(self, path: str) -> bool:
        return path in self.files()

    def read(self, path: str) -> str:
        if not self.exists(path):
            return ""
        if self.ref:
            return git("show", f"{self.ref}:{path}")
        return (ROOT / path).read_text(errors="replace")


class FakeTree(Tree):
    """A tree from a dict, for the self-test."""

    def __init__(self, files: dict):
        super().__init__()
        self._data, self._files = files, set(files)

    def read(self, path: str) -> str:
        return self._data.get(path, "")


def agents_of(tree: Tree) -> list:
    return sorted(f[len(AGENTS):-3] for f in tree.files() if f.startswith(AGENTS) and f.endswith(".md")
                  and "/" not in f[len(AGENTS):])


def skills_of(tree: Tree) -> list:
    return sorted(f[len(SKILLS):].split("/")[0] for f in tree.files()
                  if f.startswith(SKILLS) and f.endswith("/SKILL.md") and f.count("/") == 3)


def table_after(text: str, header: str) -> list:
    """The rows of the Markdown table whose header line starts with `header`."""
    lines, rows, inside = text.splitlines(), [], False
    for line in lines:
        if line.startswith(header):
            inside = True
            continue
        if inside:
            if not line.startswith("|"):
                break
            if not re.match(r"^\|\s*-+", line):
                rows.append(line)
    return rows


def first_cell_names(rows: list) -> set:
    return {n for r in rows for n in re.findall(r"`([\w-]+)`", r.split("|")[1])}


def inventory(tree: Tree) -> list:
    problems, agents, skills = [], agents_of(tree), skills_of(tree)
    top, kit, readme = tree.read("AGENTS.md"), tree.read(".agents/README.md"), tree.read("README.md")
    indexes = {
        "agent": (agents, {
            "AGENTS.md": set(re.findall(r"^\| \[`[\w-]+`\]\(\.agents/agents/([\w-]+)\.md\)", top, re.M)),
            ".agents/README.md": set(re.findall(r"^\| \[`[\w-]+`\]\(agents/([\w-]+)\.md\)", kit, re.M)),
            ".codex/agents/": {f[len(".codex/agents/"):-5] for f in tree.files()
                               if f.startswith(".codex/agents/") and f.endswith(".toml")},
            "HARNESS §8's models table": first_cell_names(table_after(tree.read(".agents/HARNESS.md"),
                                                                       "| Agent | Model | Effort |")),
        }),
        "skill": (skills, {
            "AGENTS.md": set(re.findall(r"^\| \[`[\w-]+`\]\(\.agents/skills/([\w-]+)/SKILL\.md\)", top, re.M)),
            ".agents/README.md": set(re.findall(r"^\| \[`[\w-]+`\]\(skills/([\w-]+)/SKILL\.md\)", kit, re.M)),
        }),
    }
    # README.md is an index only when it carries the kit's row (`| N agents — …`): a repo whose README is written
    # for the product's own readers, as a public one is, leaves the kit to AGENTS.md and .agents/README.md.
    kit_row = re.findall(r"^\|.*\| \d+ agents — (.*)$", readme, re.M)
    if kit_row:
        indexes["agent"][1]["README.md"] = set(re.findall(r"`([\w-]+)`", kit_row[0]))
    for kind, (have, where) in indexes.items():
        for index, named in where.items():
            for name in have:
                if name not in named:
                    problems.append(f"{kind} {name}: missing from {index}")
            for name in sorted(named - set(have)):
                problems.append(f"{index} names {kind} {name}, which does not exist")
    for index, text, pattern in ((".agents/README.md", kit, r"The (\d+) (agents|skills)"),
                                 ("README.md", readme, r"\| (\d+) (agents|skills) —")):
        for n, kind in re.findall(pattern, text):
            real = len(agents if kind == "agents" else skills)
            if int(n) != real:
                problems.append(f"{index} says {n} {kind}; there are {real}")
    return problems


def wiring(tree: Tree, judges: list, project, built_in_scripts) -> list:
    problems = []
    try:
        weights = json.loads(tree.read(WEIGHTS) or "{}").get("judges", {})
    except ValueError:
        return [f"{WEIGHTS} does not parse"]
    harness = tree.read(".agents/HARNESS.md")
    row_judges = first_cell_names(table_after(harness, "| Judge | Dimensions"))
    for j in judges:
        if not tree.exists(f"{AGENTS}{j}.md"):
            problems.append(f"judge {j}: no agent at {AGENTS}{j}.md")
        if not tree.exists(f"{RUBRICS}{j}.md"):
            problems.append(f"judge {j}: no rubric at {RUBRICS}{j}.md")
        if j not in weights:
            problems.append(f"judge {j}: no weights in {WEIGHTS}")
        if harness and j not in row_judges:
            problems.append(f"judge {j}: no row in HARNESS §12.1's weights table")
        for d in weights.get(j, {}):
            if not tree.exists(f"{ANCHORS}{j}/{d}.md"):
                problems.append(f"judge {j}: dimension {d} has no anchors at {ANCHORS}{j}/{d}.md")
    for folder in sorted({f[len(ANCHORS):].split("/")[0] for f in tree.files()
                          if f.startswith(ANCHORS) and f.count("/") == 4}):
        if folder != "img" and folder not in weights:
            problems.append(f"{ANCHORS}{folder}/ holds anchors for no judge in {WEIGHTS}")
    for name, cmd in getattr(project, "PROXIES", {}).items():
        if name not in judges:
            problems.append(f"PROXIES names {name}, which is no judge")
        problems += [f"PROXIES {name}: {a} is gone" for a in cmd if script_like(a) and not tree.exists(a)]
    for name, spec in getattr(project, "CHECKS", {}).items():
        for a in spec.get("run", ()):
            for p in re.findall(r"[\w./-]+\.(?:py|sh)\b", a):
                if p.startswith((".agents/", "tests/", "scripts/")) and not tree.exists(p):
                    problems.append(f"check {name} runs {p}, which is gone")
    problems += [f"built-in check {n} runs {s}, which is gone" for n, s in built_in_scripts if not tree.exists(s)]
    return problems


def script_like(arg: str) -> bool:
    return not arg.startswith("<") and arg.endswith((".py", ".sh"))


def lessons(log_text: str) -> list:
    rows = []
    for line in log_text.splitlines():
        try:
            rows.append(json.loads(line))
        except ValueError:
            continue
    # verify.py's supersede(): a later row's `supersedes` is the start of the earlier lesson's text it replaces — and,
    # as verify.py's retirable() has it, the person's row only when the later row is the person's too.
    person = lambda row: row.get("source", "person") == "person"
    live = [r for i, r in enumerate(rows)
            if not any(later.get("supersedes") and str(r.get("text", "")).startswith(str(later["supersedes"]))
                       and (person(later) or not person(r)) for later in rows[i + 1:])]
    return [r for r in live if r.get("kind") in ("finding", "decline") and r.get("route") == "rubric"]


def learned_rows(text: str) -> int:
    """The Learned items a rubric has ever numbered — the highest L<n>, so a retired item's gap still counts."""
    rows = table_after(text, "| Item | Since | From the person | Looks for |")
    return max((int(m.group(1)) for r in rows if (m := re.match(r"^\|\s*L(\d+)\s*\|", r))), default=0)


def record(tree: Tree, rubric_problems, commits: list | None) -> list:
    problems = []
    for f in sorted(f for f in tree.files() if f.startswith(RUBRICS) and f.endswith(".md")):
        problems += rubric_problems(f, tree.read(f))
    per_judge: dict = {}
    for r in lessons(tree.read(LOG)):
        j = r.get("judge")
        if not j or not tree.exists(f"{AGENTS}{j}.md"):  # a judge folded or retired: its lessons moved with it
            continue
        if not tree.exists(f"{RUBRICS}{j}.md"):
            problems.append(f"a lesson of {r.get('date')} is routed to {j}'s rubric, which does not exist")
        else:
            per_judge[j] = per_judge.get(j, 0) + 1
    for j, n in sorted(per_judge.items()):
        rows = learned_rows(tree.read(f"{RUBRICS}{j}.md"))
        if n > rows:
            problems.append(f"{j}: {n} live rubric lessons in the log, {rows} Learned rows in its rubric")
    for sha, subject, body in commits or ():
        if not KIT_YES.search(" ".join(body.split())) and KIT_LOGGED not in body:
            problems.append(f"commit {sha} changed a skill or an agent and names no kit yes, nor carries a kitlog "
                            f"line — {subject[:60]}")
    return problems


def kit_commits() -> list:
    """(sha, subject, body) of each commit since the kit gate that changed a skill or an agent — the body marked
    KIT_LOGGED when the commit itself adds a kitlog line."""
    shas = git("log", "--format=%h", f"{KIT_GATE_SINCE}..HEAD", "--", ".agents/skills/", ".agents/agents/").split()
    return [(s, git("log", "-1", "--format=%s", s).strip(), git("log", "-1", "--format=%B", s)
             + (KIT_LOGGED if adds_kitlog(git("show", "--format=", s, "--", ACTIONS)) else "")) for s in shas]


KIT_LOGGED = "\n[a kitlog line in this commit]"


def adds_kitlog(diff: str) -> bool:
    """Whether a commit's diff of the action log adds a line `verify.py kitlog` wrote."""
    for line in diff.splitlines():
        if line.startswith("+{"):
            try:
                if json.loads(line[1:]).get("kind") == "kit":
                    return True
            except ValueError:
                continue
    return False


def weights_changed(before: dict, after: dict) -> list:
    """The judges whose weights moved between two weights.json files, when the history did not grow for them."""
    b, a = before.get("judges", {}), after.get("judges", {})
    grew = {h.get("judge") for h in after.get("history", [])[len(before.get("history", [])):]}
    moved = [j for j in a if j in b and {d: v.get("weight") for d, v in a[j].items()}
             != {d: v.get("weight") for d, v in b[j].items()}]
    return [j for j in moved if j not in grew]


def evals(tree: Tree, base: Tree | None, history: bool) -> list:
    problems = []
    for f in sorted(f for f in tree.files() if f.startswith(ANCHORS) and f.endswith(".md")):
        inside = False
        for i, line in enumerate(tree.read(f).splitlines(), 1):
            if line.startswith("## "):
                inside = bool(LEVEL.match(line))
                continue
            if inside and line.startswith("- ") and not line.rstrip().endswith((")", ").")):
                problems.append(f"{f}:{i}: an anchor case with no source")
    pairs = []
    if base is not None:
        pairs.append(("the change", base.read(WEIGHTS), tree.read(WEIGHTS)))
    if history:
        shas = git("log", "--reverse", "--format=%h", "--", WEIGHTS).split()
        pairs += [(f"commit {s}", git("show", f"{s}^:{WEIGHTS}"), git("show", f"{s}:{WEIGHTS}")) for s in shas[1:]]
    for where, old, new in pairs:
        try:
            moved = weights_changed(json.loads(old or "{}"), json.loads(new or "{}"))
        except ValueError:
            continue
        problems += [f"{where}: {j}'s weights changed with no history entry" for j in moved]
    return problems


def measure(tree: Tree, verify, base: Tree | None, audit: bool) -> dict:
    """The problems in `tree`. A judge counts only where its agent file is: measured at HEAD, a judge this change
    adds is absent, so each piece of it left unwired is new and caps, never carried debt."""
    judges = sorted(j for j in set(verify.JUDGES) if tree.exists(f"{AGENTS}{j}.md") or tree is not base)
    return {
        "inventory": inventory(tree),
        "wiring": wiring(tree, judges, verify.project, verify.BUILT_IN_SCRIPTS),
        "record": record(tree, verify.rubric_problems, kit_commits() if audit else None),
        "evals": evals(tree, base, history=audit),
    }


def ledger(tree: Tree, verify) -> dict:
    weights = json.loads(tree.read(WEIGHTS) or "{}").get("judges", {})
    reviews: dict = {}
    for line in tree.read(SCORES).splitlines():
        try:
            r = json.loads(line)
        except ValueError:
            continue
        if r.get("kind") == "review":
            n, last = reviews.get(r.get("judge"), (0, ""))
            reviews[r.get("judge")] = (n + 1, max(last, r.get("date", "")))
    agents = []
    for a in agents_of(tree):
        text = tree.read(f"{AGENTS}{a}.md")
        meta = lambda key: (re.findall(rf"^\s*{key}:\s*([\w.-]+)", text, re.M) or ["—"])[0]
        rubric = tree.read(f"{RUBRICS}{a}.md")
        taste = len(table_after(rubric, "| Item | Since | From the person | Dimension | Anchor |"))
        n, last = reviews.get(a, (0, "—"))
        agents.append({"agent": a, "judge": a in weights and a in verify.JUDGES, "model": meta("model"),
                       "effort": meta("effort"), "scope": meta("scope"), "reviews": n, "last": last or "—",
                       "learned": learned_rows(rubric), "taste": taste})
    skills = []
    for s in skills_of(tree):
        text = tree.read(f"{SKILLS}{s}/SKILL.md")
        prefix = f"{SKILLS}{s}/"
        files = [f for f in tree.files() if f.startswith(prefix)]
        skills.append({"skill": s, "scope": (re.findall(r"^\s*scope:\s*([\w-]+)", text, re.M) or ["—"])[0],
                       "references": sum(1 for f in files if f.startswith(prefix + "references/")),
                       "scripts": sum(1 for f in files if f.startswith(prefix + "scripts/")),
                       "required_by": sorted(a for a in agents_of(tree) if re.search(
                           rf"requires:.*(?<![\w-]){re.escape(s)}(?![\w-])", tree.read(f"{AGENTS}{a}.md")))})
    return {"agents": agents, "skills": skills}


def print_ledger(led: dict) -> None:
    print("| Agent | Judge | Model / effort | Scope | Reviews | Last | Learned | Taste |")
    print("| --- | --- | --- | --- | --- | --- | --- | --- |")
    for a in led["agents"]:
        print(f"| `{a['agent']}` | {'yes' if a['judge'] else 'no'} | {a['model']} / {a['effort']} | {a['scope']} | "
              f"{a['reviews']} | {a['last']} | {a['learned']} | {a['taste']} |")
    print("\n| Skill | Scope | References | Scripts | Required by |")
    print("| --- | --- | --- | --- | --- |")
    for s in led["skills"]:
        print(f"| `{s['skill']}` | {s['scope']} | {s['references']} | {s['scripts']} | "
              f"{', '.join(s['required_by']) or '—'} |")


def places(problems: list) -> dict:
    """{place: how many problems there}, keyed without line numbers, so a line added above a problem HEAD already had
    leaves it carried debt (.agents/HARNESS.md §12.5)."""
    out: dict = {}
    for p in problems:
        key = re.sub(r":\d+:", ":", p)
        out[key] = out.get(key, 0) + 1
    return out


def run(audit: bool, show_ledger: bool) -> int:
    verify = load_verify()
    tree, base = Tree(), (None if audit else Tree("HEAD"))
    found = measure(tree, verify, base, audit)
    was = None if audit else measure(base, verify, base, False)
    metrics = []
    for dim in DIMENSIONS:
        m = {"dimension": dim, "name": f"{dim} problems", "value": len(found[dim]), "range": [0, 0],
             "ok": not found[dim], "where": "; ".join(found[dim][:3]), "offenders": places(found[dim])}
        if was is not None:
            m["base"], m["base_offenders"] = len(was[dim]), places(was[dim])
        metrics.append(m)
    scope = "product" if audit else "change"
    changed = [f for f in git("diff", "--name-only", "HEAD").splitlines()
               + git("ls-files", "--others", "--exclude-standard").splitlines() if verify.JUDGES[JUDGE](f)] \
        if JUDGE in verify.JUDGES else []
    led = ledger(tree, verify)
    PROXIES.mkdir(parents=True, exist_ok=True)
    at = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    (PROXIES / f"{JUDGE}.json").write_text(json.dumps({
        "judge": JUDGE, "at": at, "scope": scope, "scope_what": "the kit's files the change wrote",
        "in_scope": sorted(set(changed)), "dimensions": list(DIMENSIONS), "metrics": metrics, "ledger": led},
        indent=1, ensure_ascii=False) + "\n")
    for m in metrics:
        print(f"{JUDGE} ({scope}) {m['dimension']}: {m['value']} problem(s)"
              + (f" — base {m['base']}" if "base" in m else ""))
        for p in found[m["dimension"]]:
            print(f"  - {p}")
    if show_ledger:
        print()
        print_ledger(led)
    return 0


def self_test() -> int:
    agent = "---\nname: a-reviewer\nmodel: sonnet\neffort: medium\nmetadata:\n  scope: project\n---\n"
    clean = {
        ".agents/agents/a-reviewer.md": agent,
        ".agents/skills/s/SKILL.md": "---\nname: s\nmetadata:\n  scope: portable\n---\n",
        ".codex/agents/a-reviewer.toml": "",
        "AGENTS.md": "| [`a-reviewer`](.agents/agents/a-reviewer.md) | x |\n| [`s`](.agents/skills/s/SKILL.md) | x |\n",
        ".agents/README.md": "| [`s`](skills/s/SKILL.md) | x |\n| [`a-reviewer`](agents/a-reviewer.md) | x |\n"
                             "The 1 skills\nThe 1 agents\n",
        "README.md": "| [.agents/agents/](.agents/agents/) | 1 agents — `a-reviewer` | — |\n",
        ".agents/HARNESS.md": "| Agent | Model | Effort | Why |\n| --- | --- | --- | --- |\n"
                              "| `a-reviewer` | s | m | w |\n"
                             "\n| Judge | Dimensions | Q |\n| --- | --- | --- |\n| `a-reviewer` | `d` 100 | x |\n",
        ".agents/rubrics/a-reviewer.md": "## Learned\n\n| Item | Since | From the person | Looks for |\n| --- | --- | "
                                         "--- | --- |\n| L1 | 2026-01-01 | saw | looks |\n",
        WEIGHTS: json.dumps({"judges": {"a-reviewer": {"d": {"weight": 100}}}, "history": []}),
        ".agents/evals/anchors/a-reviewer/d.md": "## 4 — good\n\n- a case (the source).\n",
        LOG: json.dumps({"kind": "finding", "route": "rubric", "judge": "a-reviewer", "text": "t", "date": "d"}),
    }

    class P:  # a project.py with one proxy and one check
        PROXIES = {"a-reviewer": ("python3", ".agents/skills/s/scripts/p.py")}
        CHECKS = {"c": {"run": ["python3", ".agents/skills/s/scripts/c.py"]}}

    clean[".agents/skills/s/scripts/p.py"] = clean[".agents/skills/s/scripts/c.py"] = ""
    no_rubric = lambda name, text: []
    judges = ["a-reviewer"]

    def measured(files: dict, base: dict | None = None) -> dict:
        t = FakeTree(files)
        return {"inventory": inventory(t), "wiring": wiring(t, judges, P, ()),
                "record": record(t, no_rubric, None), "evals": evals(t, FakeTree(base) if base else None, False)}

    def without(key):
        return {k: v for k, v in clean.items() if k != key}

    def but(key, value):
        return {**clean, key: value}

    weights_moved = json.dumps({"judges": {"a-reviewer": {"d": {"weight": 100}, "e": {"weight": 0}}}, "history": []})
    cases = [
        ("a clean kit has no problem", all(not v for v in measured(clean).values())),
        ("an agent with no Codex TOML", any("missing from .codex/agents/" in p
                                             for p in measured(without(".codex/agents/a-reviewer.toml"))["inventory"])),
        ("an agent missing from AGENTS.md", any("missing from AGENTS.md" in p
                                                 for p in measured(but("AGENTS.md", clean["AGENTS.md"].split("\n")[1]))
                                                 ["inventory"])),
        ("an index naming an agent that is gone", any("which does not exist" in p for p in measured(
            but(".agents/README.md", clean[".agents/README.md"] + "| [`gone`](agents/gone.md) | x |\n"))["inventory"])),
        ("a count that is wrong", any("says 2 agents" in p for p in measured(but(
            ".agents/README.md", clean[".agents/README.md"].replace("The 1 agents", "The 2 agents")))["inventory"])),
        ("a judge with no rubric", any("no rubric" in p for p in measured(
            without(".agents/rubrics/a-reviewer.md"))["wiring"])),
        ("a dimension with no anchors", any("no anchors" in p for p in measured(
            without(".agents/evals/anchors/a-reviewer/d.md"))["wiring"])),
        ("a check whose script is gone", any("which is gone" in p for p in measured(
            without(".agents/skills/s/scripts/c.py"))["wiring"])),
        ("a rubric lesson with no Learned row", any("1 live rubric lessons" in p for p in measured(
            but(".agents/rubrics/a-reviewer.md", "## Learned\n"))["record"])),
        ("an anchor case with no source", any("no source" in p for p in measured(
            but(".agents/evals/anchors/a-reviewer/d.md", "## 4 — good\n\n- a case with none\n"))["evals"])),
        ("weights moved with no history entry", any("no history entry" in p for p in measured(
            but(WEIGHTS, weights_moved), clean)["evals"])),
        ("weights moved with their history entry pass", not measured(but(WEIGHTS, json.dumps(
            {**json.loads(weights_moved), "history": [{"judge": "a-reviewer"}]})), clean)["evals"]),
        ("a commit with no kit yes", any("names no kit yes" in p for p in record(
            FakeTree({}), no_rubric, [("abc", "kit: a change", "Approved by the person: mock 1")]))),
        ("a commit naming its kit yes passes", not record(
            FakeTree({}), no_rubric, [("abc", "kit: a change", "Approved by the person: kit3.diff")])),
        ("a commit carrying its kitlog line passes", not record(
            FakeTree({}), no_rubric, [("abc", "kit: a change", "Not approved." + KIT_LOGGED)])),
        ("a kitlog line is read from the diff", adds_kitlog('+{"at": "t", "kind": "kit", "text": "x"}')),
        ("a flash's line is no kitlog line", not adds_kitlog('+{"at": "t", "kind": "action"}\n-{"kind": "kit"}')),
        ("a kit yes after a list of dotted files passes", not record(FakeTree({}), no_rubric, [(
            "abc", "kit: a change", "Approved by the person: 01_abc_regular.png,\n  motion_s3.md and kit9.diff.")])),
        ("a kit word in the next sentence is no kit yes", any("names no kit yes" in p for p in record(
            FakeTree({}), no_rubric,
            [("abc", "kit: a change", "Approved by the person: mock 1. The kit is the same.")]))),
        ("a judge with no row in HARNESS §12.1", any("no row in HARNESS" in p for p in measured(but(
            ".agents/HARNESS.md", clean[".agents/HARNESS.md"].replace("| `a-reviewer` | `d` 100 | x |\n", "")))
            ["wiring"])),
        ("an anchors folder for no judge", any("for no judge" in p for p in measured(
            {**clean, ".agents/evals/anchors/gone/d.md": "## 4 — good\n"})["wiring"])),
        ("a lesson routed elsewhere does not count", not measured(but(LOG, clean[LOG] + "\n" + json.dumps(
            {"kind": "finding", "route": "doc", "judge": "a-reviewer", "text": "u"})))["record"]),
        ("a retired Learned item's gap still counts", not measured(but(LOG, clean[LOG] + "\n" + json.dumps(
            {"kind": "finding", "route": "rubric", "judge": "a-reviewer", "text": "u"})).__or__({
            ".agents/rubrics/a-reviewer.md": clean[".agents/rubrics/a-reviewer.md"].replace("| L1 |", "| L2 |")}))
            ["record"]),
        ("a folded judge's lesson is not counted", not measured(but(LOG, clean[LOG] + "\n" + json.dumps(
            {"kind": "finding", "route": "rubric", "judge": "gone", "text": "u"})))["record"]),
        ("a short supersedes prefix retires the lesson it starts", not lessons("\n".join(json.dumps(r) for r in (
            {"kind": "finding", "route": "rubric", "judge": "j", "text": "choreography.md Do 6 still copied, the fix"},
            {"kind": "finding", "route": "skill", "text": "moved", "supersedes": "choreography.md Do 6"})))),
        ("an agent's supersedes prefix leaves the person's lesson", len(lessons("\n".join(json.dumps(r) for r in (
            {"kind": "finding", "route": "rubric", "judge": "j", "text": "worker said by the person"},
            {"kind": "finding", "route": "doc", "text": "worker moved", "source": "agent",
             "supersedes": "worker"})))) == 1),
        ("an agent's supersedes prefix retires its own lesson", not lessons("\n".join(json.dumps(r) for r in (
            {"kind": "finding", "route": "rubric", "judge": "j", "text": "worker at boot", "source": "agent"},
            {"kind": "finding", "route": "doc", "text": "worker moved", "source": "agent",
             "supersedes": "worker"})))),
        ("a long supersedes prefix keeps the lesson that replaces it", len(lessons("\n".join(json.dumps(r) for r in (
            {"kind": "finding", "route": "rubric", "judge": "j", "text": "x" * 70 + " the first"},
            {"kind": "finding", "route": "rubric", "judge": "j", "text": "x" * 70 + " the second",
             "supersedes": "x" * 70 + " the first"})))) == 1),
        ("a judge this change adds, half-wired, is new at the base, never carried", (lambda v, b: (
            not any("new-reviewer" in p for p in measure(b, v, b, False)["wiring"])
            and any("new-reviewer" in p for p in measure(FakeTree(clean), v, b, False)["wiring"])))(
            type("V", (), {"JUDGES": {"a-reviewer": 1, "new-reviewer": 1}, "project": P, "BUILT_IN_SCRIPTS": (),
                           "rubric_problems": staticmethod(no_rubric)}), FakeTree(clean))),
        ("a line moved above a problem keeps it carried",
         places([":".join(("a.md", "3", " no source"))]) == places([":".join(("a.md", "9", " no source"))])),
    ]
    bad = [name for name, ok in cases if not ok]
    for name in bad:
        print(f"FAIL {name}")
    print(f"kit-health self-test: {len(cases) - len(bad)}/{len(cases)} cases pass")
    return 1 if bad else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--all", action="store_true", help="the audit: the whole kit and the commit history")
    ap.add_argument("--ledger", action="store_true", help="print the ledger of agents, skills and judges")
    ap.add_argument("--test", action="store_true", help="the self-test")
    args = ap.parse_args()
    if args.test:
        return self_test()
    return run(args.all, args.ledger)


if __name__ == "__main__":
    sys.exit(main())
