"""Iterates a local model over the bot's decision tables: ask for a change, apply it, run the levels, keep it or undo it, tell the model what happened.

Usage:
  python tools/tune_loop.py --target 8 --guards 1,2 --iterations 6 [--lane rtx|code] [--ctx 32768]
Lanes are the local-worker lanes: rtx = the 8B model (fast), code = the 30B model. Needs the built game (tools/verify.ps1 -TestMode none)
and the local-worker skill. Every attempt is kept in tools/tune_history.json; accepted changes also go to docs/AI_TUNING_LOG.md.

A change is kept when the target level gets better (won, or more kills, or won faster) and no guard level loses a win or kills.
The model sees the rules, the tables, the current results, the evidence from the target's log and the history of its own attempts
with what each one did, so it does not repeat a failed idea.
"""
import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from tune_lab import Lab

ROOT = Path(__file__).resolve().parent.parent
AI = ROOT / "Resources/configs/balance/ai"  # catalog only; the tables come from the lab
LAB_NAME = ""
LAB = Lab("")
TABLES = ["player_bot_move.json", "player_bot_utility.json", "player_bot_target.json", "player_bot_escape.json"]
LOCAL = Path.home() / ".claude/skills/local-worker/local.ps1"
PROMPT_TOKEN_WARN = 0.85


def run_levels(levels):
    out = subprocess.run([sys.executable, str(ROOT / "tools/tune_run.py"), "--levels", ",".join(levels), "--max-time", "400", "--lab", LAB_NAME], capture_output=True, text=True, cwd=ROOT).stdout
    data = json.loads(out)
    return {r["level"]: r for r in data["runs"]}


def score(run):
    """Higher is better: a win, then more kills, then less time."""
    won = run.get("outcome") == "WON"
    return (1 if won else 0, run.get("kills", 0), -run.get("game_seconds", 0) if won else 0)


def brief(run):
    text = f'{run.get("outcome")} {run.get("kills")}/{run.get("total")} in {run.get("game_seconds")} s'
    return text


def read_tables():
    return {name: json.loads((LAB.ai / name).read_text(encoding="utf-8")) for name in TABLES}


def log_excerpt(run, limit=6000):
    logs = [f for f in run.get("files", []) if f.endswith(".log")]
    if not logs:
        return ""
    lines = (LAB.cwd / logs[0]).read_text(encoding="utf-8", errors="replace").splitlines()
    keep = [l[9:] for l in lines if "STUCK" in l or "ESCAPE" in l or "SWITCH" in l]
    step = max(1, len(lines) // 60)
    keep += [l[9:] for l in lines[::step] if "fire:" not in l]
    return "\n".join(keep)[:limit]


def build_prompt(target, guards, results, history):
    rules = (ROOT / "docs/AI_TUNING.md").read_text(encoding="utf-8").split("## The trace")[0]
    catalog = json.loads((AI / "utility_catalog.json").read_text(encoding="utf-8"))
    tables = ""
    for name, table in read_tables().items():
        tables += f"### {name}\n{json.dumps(table, separators=(',', ':'))}\ncatalog: {json.dumps(catalog.get(name, {}), separators=(',', ':'))}\n\n"
    state = f"Target level {target}: {brief(results[target])}.\n" + "".join(f"Guard level {g}: {brief(results[g])}.\n" for g in guards)
    past = "none yet" if not history else "\n".join(
        f'{i + 1}. {h["edits"]} -> {h["verdict"]} ({h["effect"]})' for i, h in enumerate(history[-12:]))
    return f"""You tune the decision tables of a tank-game bot, one change at a time. Runs are exact: the same tables always give the same result.

{rules}

## Tables (compact JSON) and what their names mean
{tables}
## Current results (the tables above are the CURRENT ones, they already include every accepted change)
{state}
## History of your previous attempts (kept = the tables now contain it; undone = it made things worse and was removed)
{past}

## Evidence from the target level's log (columns: game seconds, decision; "ahead breakable Npx" = a brick wall N px ahead, 64 px = a tile)
{log_excerpt(results[target])}

## Your answer
Do not repeat an undone change. Reply with ONLY one JSON object, no other text:
{{"file":"<one of the four table files>","edits":[{{"action":"<action id>","input":"<consideration input name, or null to change the action bias>","field":"weight|bias|min|max|gate","new":<number, or true/false for gate>}}],"reason":"<2-3 sentences citing the evidence>"}}
At most 3 edits, all in one file, only names that exist in that table. Numbers follow the limits in the rules.
"""


def ask(prompt, lane, ctx, name):
    LAB.traces.mkdir(parents=True, exist_ok=True)
    task, out = LAB.traces / f"{name}_task.md", LAB.traces / f"{name}_answer.txt"
    task.write_text(prompt, encoding="utf-8")
    proc = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(LOCAL), "-Task", str(task), "-Lane", lane, "-Ctx", str(ctx), "-Out", str(out)],
                          capture_output=True, text=True)
    info = re.search(r"prompt (\d+) tok \| output (\d+)|prompt (\d+) tok", proc.stdout + proc.stderr)
    tokens = int(next(g for g in info.groups() if g)) if info else 0
    if tokens > ctx * PROMPT_TOKEN_WARN:
        print(f"  WARNING: prompt {tokens} tokens of {ctx}: close to the context limit", flush=True)
    text = out.read_text(encoding="utf-8", errors="replace") if out.exists() else ""
    match = re.search(r"\{.*\}", text, re.S)
    try:
        return json.loads(match.group(0)), tokens
    except (AttributeError, ValueError):
        return None, tokens


def apply(proposal):
    """Applies the edits; returns (applied edits, problems). The file is backed up by the caller."""
    path = LAB.ai / proposal["file"]
    if proposal.get("file") not in TABLES:
        return [], [f'unknown file {proposal.get("file")}']
    data = json.loads(path.read_text(encoding="utf-8"))
    applied, problems = [], []
    for e in proposal.get("edits", [])[:3]:
        action = next((a for a in data["actions"] if a["id"] == e.get("action")), None)
        if action is None:
            problems.append(f'unknown action {e.get("action")}')
            continue
        field, new = e.get("field"), e.get("new")
        target = action if e.get("input") in (None, "null") else next((c for c in action.get("considerations", []) if c["input"] == e.get("input")), None)
        if target is None:
            problems.append(f'unknown input {e.get("input")} in {e.get("action")}')
            continue
        if field == "gate" and target is not action:
            target["gate"] = bool(new)
        elif field in ("weight", "bias", "min", "max") and isinstance(new, (int, float)) and (field != "bias" or target is action) and (field == "bias" or target is not action):
            if field == "weight":
                new = min(5.0, max(0.0, float(new)))
            if field == "bias":
                new = min(3.0, max(0.0, float(new)))
            target[field] = float(new)
        else:
            problems.append(f"cannot set {field} here")
            continue
        applied.append(f'{e.get("action")}/{e.get("input")}.{field}={new}')
    path.write_text(json.dumps(data, indent="\t") + "\n", encoding="utf-8")
    return applied, problems


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--target", required=True)
    parser.add_argument("--guards", default="1,2")
    parser.add_argument("--iterations", type=int, default=6)
    parser.add_argument("--lane", default="rtx", choices=["rtx", "code"])
    parser.add_argument("--ctx", type=int, default=32768)
    parser.add_argument("--lab", default="")
    args = parser.parse_args()
    global LAB, LAB_NAME
    LAB_NAME, LAB = args.lab, Lab(args.lab)
    guards = [g for g in args.guards.split(",") if g]
    levels = [args.target] + guards
    history = json.loads(LAB.history.read_text()) if LAB.history.exists() else []
    results = run_levels(levels)
    print("start:", {k: brief(v) for k, v in results.items()}, flush=True)
    for i in range(args.iterations):
        if results[args.target].get("outcome") == "WON" and all(results[g].get("outcome") == "WON" for g in guards):
            print("target is won; stop")
            break
        proposal, tokens = ask(build_prompt(args.target, guards, results, history), args.lane, args.ctx, f"it{i}")
        print(f"[{i + 1}] prompt {tokens} tokens", flush=True)
        if not proposal or "file" not in proposal:
            history.append({"edits": "(no usable answer)", "verdict": "undone", "effect": "the answer was not the JSON object"})
            print("  no usable answer", flush=True)
            continue
        path = LAB.ai / proposal["file"] if proposal.get("file") in TABLES else None
        backup = path.read_text(encoding="utf-8") if path else None
        applied, problems = apply(proposal)
        if not applied:
            history.append({"edits": proposal.get("edits"), "verdict": "undone", "effect": "nothing could be applied: " + "; ".join(problems)})
            print("  nothing applied:", problems, flush=True)
            continue
        new = run_levels(levels)
        better = score(new[args.target]) > score(results[args.target])
        guards_ok = all(score(new[g])[:2] >= score(results[g])[:2] for g in guards)
        effect = "; ".join(f"L{k}: {brief(results[k])} -> {brief(new[k])}" for k in levels)
        if better and guards_ok:
            results = new
            history.append({"edits": applied, "verdict": "kept", "effect": effect})
            LAB.log.open("a", encoding="utf-8").write(f'- level {args.target}, {proposal["file"]}: {", ".join(applied)}. Why: {proposal.get("reason", "")} Result: {effect}\n')
            print("  KEPT:", applied, effect, flush=True)
        else:
            path.write_text(backup, encoding="utf-8")
            history.append({"edits": applied, "verdict": "undone", "effect": effect + ("" if better else " (target not better)") + ("" if guards_ok else " (a guard got worse)")})
            print("  undone:", applied, effect, flush=True)
        LAB.history.write_text(json.dumps(history, indent=1), encoding="utf-8")
    LAB.history.write_text(json.dumps(history, indent=1), encoding="utf-8")
    print("final:", {k: brief(v) for k, v in results.items()})


if __name__ == "__main__":
    main()
