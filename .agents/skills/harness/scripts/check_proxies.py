#!/usr/bin/env python3
"""The judges' proxies drawn from their script checks: each check that prints `<what> — <n> hits (baseline <b>)`
becomes a metric on the dimension `CHECK_PROXIES` in .agents/project.py names for it. One run writes every listed
judge's JSON (verify.py runs one command for all the judges that share it). A proxy outside its range caps its quality
dimension at 2; it never fails a run.

    python3 .agents/skills/harness/scripts/check_proxies.py          # the change
    python3 .agents/skills/harness/scripts/check_proxies.py --all    # the whole product, for an audit
    python3 .agents/skills/harness/scripts/check_proxies.py --test

Each count's range is 0 to its check's baseline — the debt the skill accepted — and that baseline is also its `base`.
So both scopes cap the same way: wherever a count stands over its baseline. A count already over at HEAD caps a review
that did not raise it, which `verify.py run` keeps from happening, since it fails the change on those checks first;
the proxy's own reach is the audit, where no gate runs. A check that prints no count, exits with an error and no count
over, or runs past its time writes a metric out of range, so a broken check fails closed. A pinned count — one a check
holds equal to its baseline, such as a required setter — that falls under it is in range here; the check itself fails
it. A check named `<check>:<prefix>` takes only the count lines of <check> whose name starts with the word <prefix> —
one script that counts several rules (the Sticky check's pins, code and commands) measures each rule's own dimension — and the
check still runs once; its error exit caps a prefix only when no count anywhere in its output stands over. Each JSON
names the dimensions its counts measure, so the judge's other dimensions are read and its scope is never shown empty
(.agents/HARNESS.md §12.2). Writes .cache/harness/proxies/<judge>.json — {"judge", "at", "scope",
"scope_what", "in_scope", "dimensions", "metrics"}. Python 3.9+, standard library only.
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
PROXIES = ROOT / ".cache/harness/proxies"
TIMEOUT_S = 300
# `<what> — 3 hits (baseline 2 — the reason)`, `<what>: 0 hit(s) (baseline 0)`; never an indented evidence line.
COUNT = re.compile(r"^(?P<what>\S.*?)\s*(?:—|:)\s*(?P<hits>\d+) hit(?:s|\(s\))? \(baseline (?P<base>\d+)")
# A copy a check keeps of a firmware constant that no longer matches it, or that is gone: a drift check prints
# `<what> — DIFFER   <copy> | <original> (firmware)` or `<what> — MISSING  <copy> | <original>`.
DIFFERENT = re.compile(r"^\S.*— (?:DIFFER|MISSING)\b")
# The checks verify.py runs itself rather than from project.CHECKS: their commands.
BUILT_IN = {"esp-idf": ["python3", ".agents/skills/esp-idf-app/scripts/esp_idf.py", "check"]}


def load_verify():
    spec = importlib.util.spec_from_file_location("verify", Path(__file__).with_name("verify.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def counts(output: str) -> list:
    """(what, hits, baseline) for each count line a check printed at the start of its line."""
    return [(m["what"].strip(), int(m["hits"]), int(m["base"]))
            for m in (COUNT.match(line) for line in output.splitlines()) if m]


def split(check: str) -> tuple:
    """(the check to run, the prefix its count lines are kept by) — `voice:C2` is ("voice", "C2")."""
    name, _, prefix = check.partition(":")
    return name, prefix


def metrics_for(check: str, dimension: str, output: str, code: int = 0) -> list:
    _, prefix = split(check)
    every = counts(output)
    found = [c for c in every if re.match(rf"{re.escape(prefix)}\b", c[0])]
    if not found:
        return [failed(check, dimension, f"`{check}` printed no `— <n> hits (baseline <b>)` line")]
    out = [{"dimension": dimension, "name": f"{check}: {what[:90]}", "value": hits, "range": [0, base],
            "ok": hits <= base, "base": base} for what, hits, base in found]
    differ = [line for line in output.splitlines() if DIFFERENT.match(line)]
    if differ:
        out.append({"dimension": dimension, "name": f"{check}: copies that differ", "value": len(differ),
                    "range": [0, 0], "ok": False, "base": 0, "where": differ[0][:120]})
    if code != 0 and all(hits <= base for _, hits, base in every) and all(m["ok"] for m in out):
        out.append(failed(check, dimension, f"`{check}` exited {code} with every count in range"))
    return out


def failed(check: str, dimension: str, why: str) -> dict:
    return {"dimension": dimension, "name": f"{check}: ran clean", "value": 1, "range": [0, 0], "ok": False,
            "base": 0, "where": why}


def command(check: str, project) -> list | None:
    if check in BUILT_IN:
        return BUILT_IN[check]
    spec = getattr(project, "CHECKS", {}).get(check)
    return list(spec["run"]) if spec and spec.get("run") else None


def execute(cmd: list | None, timeout: float = TIMEOUT_S) -> tuple:
    """(exit code, stdout) of a check; a missing check or one past its time is an error with no output."""
    if not cmd:
        return 127, ""
    try:
        r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)
    except (OSError, subprocess.TimeoutExpired):
        return 124, ""
    return r.returncode, r.stdout


def build(table: dict, project, judges: dict, changed: list, scope: str, runner=execute) -> dict:
    """{judge: its proxy JSON}. Each check runs once, however many judges read it."""
    ran: dict = {}
    out = {}
    for judge, dims in table.items():
        metrics = []
        for dimension, checks in dims.items():
            for check in checks:
                name, _ = split(check)
                if name not in ran:
                    ran[name] = runner(command(name, project))
                code, text = ran[name]
                metrics += metrics_for(check, dimension, text, code)
        wants = judges.get(judge, lambda f: False)
        out[judge] = {"judge": judge, "scope": scope,
                      "scope_what": "the files this judge reads that the change wrote, measured by its script checks",
                      "in_scope": sorted(f for f in changed if wants(f)), "dimensions": sorted(dims),
                      "metrics": metrics}
    return out


def run(audit: bool) -> int:
    verify = load_verify()
    scope = "product" if audit else "change"
    found = build(getattr(verify.project, "CHECK_PROXIES", {}), verify.project, verify.JUDGES,
                  verify.changed_files(), scope)
    at = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")  # after the checks: an edit during them is newer
    PROXIES.mkdir(parents=True, exist_ok=True)
    for judge, data in found.items():
        (PROXIES / f"{judge}.json").write_text(json.dumps({**data, "at": at}, indent=1) + "\n")
        over = [m for m in data["metrics"] if not m["ok"]]
        print(f"{judge} ({scope}): {len(data['metrics'])} count(s) on {', '.join(data['dimensions'])}, "
              f"{len(over)} out of range")
        for m in over:
            where = f" — {m['where']}" if m.get("where") else ""
            print(f"  - {m['name']}: {m['value']} (range {m['range']}){where}")
    return 0


def self_test() -> int:
    render = ("render checks — 21 file(s) read\n"
              "R1 No blend mode — 0 hits (baseline 0)\nR2 No libm call — 3 hits (baseline 1)\n")
    hardware = ("DRV2605L rated voltage and overdrive clamp set — 2 hits (baseline 2)\n"
                "    an evidence line — 9 hits (baseline 0)\n")
    layering = "esp-idf layering: 0 hit(s) (baseline 0)\n"
    reason = "worlds: every world made outside the engine — 1 hits (baseline 1 — the face's jar)\n"
    drift = ("Seeded — 0 hits (baseline 0)\nAxis: up (kYAxis) — DIFFER   2 (simulator) | 1 (firmware)\n"
             "Copied: kAddress — MISSING  — | 0x53\nAxis: out (kZAxis) — SAME     0\n")
    m = metrics_for("render", "budget", render)
    calls = []

    def runner(cmd):
        calls.append(cmd)
        return {("a",): (0, "A — 0 hits (baseline 0)\n"), ("b",): (2, "B — 0 hits (baseline 0)\n")}.get(
            tuple(cmd or ()), (127, ""))

    class P:
        CHECKS = {"a": {"run": ["a"]}, "b": {"run": ["b"]}}

    table = {"j1": {"budget": ["a"]}, "j2": {"fit": ["a", "b"]}, "j3": {"fit": ["gone"]}}
    built = build(table, P, {"j1": lambda f: f.startswith("src/")}, ["src/x.c", "docs/y.md"], "change", runner)
    voice = "V1 a key — 1 hits (baseline 0)\nC1 a backend no host test builds — 0 hits (baseline 0)\n"
    pcalls = []

    def prunner(cmd):
        pcalls.append(cmd)
        return 1, voice

    class Q:
        CHECKS = {"v": {"run": ["v"]}}

    pbuilt = build({"j": {"secrets": ["v:V1"], "contract": ["v:C1"]}}, Q, {}, [], "change", prunner)
    cases = [
        ("each count line is read", len(counts(render)) == 2),
        ("a count at its baseline is in range", m[0]["ok"] and m[0]["base"] == 0),
        ("a count over its baseline is out of range", not m[1]["ok"] and m[1]["range"] == [0, 1]),
        ("the baseline is the base", m[1]["base"] == 1),
        ("an indented line holding a count is not counted", counts(hardware) == [
            ("DRV2605L rated voltage and overdrive clamp set", 2, 2)]),
        ("the hit(s) form is read", counts(layering) == [("esp-idf layering", 0, 0)]),
        ("a baseline with its reason is read", counts(reason) == [("worlds: every world made outside the engine",
                                                                    1, 1)]),
        ("a copy that differs or is missing is out of range, counted once each", any(
            x["name"].endswith("copies that differ") and x["value"] == 2 and not x["ok"]
            for x in metrics_for("sim-drift", "determinism", drift))),
        ("a copy the same is not counted", not any(x["name"].endswith("copies that differ") for x in metrics_for(
            "sim-drift", "determinism", "Seeded — 0 hits (baseline 0)\nAxis: out — SAME     0\n"))),
        ("a check with no command is an error", execute(None) == (127, "")),
        ("a check whose program is gone is an error", execute(["/nonexistent/check"])[0] != 0),
        ("a check past its time is an error with no output", execute(["sleep", "3"], timeout=1) == (124, "")),
        ("a check that prints no count fails closed", not metrics_for("x", "fit", "nothing here")[0]["ok"]),
        ("a check that exits with an error and no count over fails closed",
         any(not x["ok"] for x in metrics_for("x", "fit", "A — 0 hits (baseline 0)\n", 2))),
        ("the layering check is esp_idf.py check",
         command("esp-idf", object()) == ["python3", ".agents/skills/esp-idf-app/scripts/esp_idf.py", "check"]),
        ("a check in CHECKS is its run", command("a", P) == ["a"]),
        ("an unknown check has none", command("nope", P) is None),
        ("each check runs once for every judge that reads it", calls.count(["a"]) == 1 and calls.count(["b"]) == 1),
        ("a judge's JSON names only its own dimensions", built["j2"]["dimensions"] == ["fit"]),
        ("a prefix keeps only its own count lines", [x["name"] for x in metrics_for("v:C1", "fit", voice)] == [
            "v:C1: C1 a backend no host test builds"]),
        ("a prefix with no count line fails closed", not metrics_for("v:Z", "fit", voice)[0]["ok"]),
        ("a prefix is a whole word: C1 takes no C10", [x["name"] for x in metrics_for(
            "v:C1", "fit", voice + "C10 a later rule — 0 hits (baseline 0)\n")] == [
            "v:C1: C1 a backend no host test builds"]),
        ("an error exit caps a prefix whose counts are in range only when nothing else stands over",
         all(x["ok"] for x in metrics_for("v:C1", "fit", voice, 1)) and
         any(not x["ok"] for x in metrics_for("v:C1", "fit", voice.replace("V1 a key — 1", "V1 a key — 0"), 1))),
        ("two prefixes of one check run it once", pcalls.count(["v"]) == 1 and
         [len(pbuilt["j"]["metrics"])] == [2]),
        ("in_scope holds the changed files the judge reads", built["j1"]["in_scope"] == ["src/x.c"]),
        ("a judge with no paths has nothing in scope", built["j2"]["in_scope"] == []),
        ("a check with an error exit fails its judge closed", any(not x["ok"] for x in built["j2"]["metrics"])),
        ("a check that is gone fails its judge closed", not built["j3"]["metrics"][0]["ok"]),
    ]
    bad = [name for name, ok in cases if not ok]
    for name in bad:
        print(f"FAIL {name}")
    print(f"check-proxies self-test: {len(cases) - len(bad)}/{len(cases)} cases pass")
    return 1 if bad else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--all", action="store_true", help="the whole product's scope, for an audit")
    ap.add_argument("--test", action="store_true", help="the self-test")
    args = ap.parse_args()
    return self_test() if args.test else run(args.all)


if __name__ == "__main__":
    sys.exit(main())
