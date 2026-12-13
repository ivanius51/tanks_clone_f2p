"""Iterates a local model over the bot's decision tables: ask for a change, apply it, run the levels, keep it or undo it, tell the model what happened.

Usage:
  python tools/tune_loop.py --target 8 --guards 1,2 --iterations 6 [--lane rtx|haiku|relay] [--fails 3] [--lab name]
Lanes: rtx = the local 8B model (fast), haiku = Claude Haiku through the claude CLI, relay = the 8B until --fails attempts in a row are
undone, then one Haiku attempt, then the 8B again from the new tables; both see the same history, marked with the model. Needs the built game (tools/verify.ps1 -TestMode none)
and the local-worker skill. Every attempt is kept in tools/tune_history.json; accepted changes also go to docs/AI_TUNING_LOG.md.

A change is kept when the target level gets better (won, or more kills, or won faster) and no guard level loses a win or kills.
The model sees the rules, the tables, the current results, the evidence from the target's log and the history of its own attempts
with what each one did, so it does not repeat a failed idea.
"""
import argparse
import json
import os
import time
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from tune_lab import Lab

ROOT = Path(__file__).resolve().parent.parent
AI = ROOT / "Resources/configs/ai"  # catalog only; the tables come from the lab
LAB_NAME = ""
GOAL = ""
MORE = False
ENEMY = False
LAB = Lab("")
TABLES = ["player_bot_move.json", "player_bot_utility.json", "player_bot_target.json", "player_bot_escape.json", "player_bot_pickup.json", "player_bot_ability.json"]
LOCAL = Path.home() / ".claude/skills/local-worker/local.ps1"
PROMPT_TOKEN_WARN = 0.85


def wait_gpu_idle(limit=20, quiet_seconds=3, timeout=120):
    """Unloads the local model and waits until the GPU is quiet, so a busy GPU cannot change the game's frame timing."""
    import time
    import urllib.request
    try:
        request = urllib.request.Request("http://localhost:11434/api/generate", data=json.dumps({"model": "qwen3-worker", "keep_alive": 0}).encode(), headers={"Content-Type": "application/json"})
        urllib.request.urlopen(request, timeout=30).read()
    except OSError:
        pass
    quiet, started = 0, time.time()
    while quiet < quiet_seconds and time.time() - started < timeout:
        try:
            load = int(subprocess.run(["nvidia-smi", "--query-gpu=utilization.gpu", "--format=csv,noheader,nounits"], capture_output=True, text=True).stdout.split()[0])
        except (OSError, ValueError, IndexError):
            return
        quiet = quiet + 1 if load <= limit else 0
        time.sleep(1)


def run_levels(levels):
    if os.environ.get("TUNE_RUNNER", "sim") != "sim":
        wait_gpu_idle()  # only the window runner uses the GPU; the engine-free runner has no timing to protect
    out = subprocess.run([sys.executable, str(ROOT / "tools/tune_run.py"), "--levels", ",".join(levels), "--max-time", "400", "--lab", LAB_NAME], capture_output=True, text=True, cwd=ROOT).stdout
    data = json.loads(out)
    if data.get("merged"):
        # Every level over several seeds: wins/seeds, the means, and the files of the worst seed.
        return data["merged"]
    return {r["level"]: r for r in data["runs"]}


def points(run):
    """Health kept plus damage dealt; the window runner reports neither, so its kills count."""
    if "damage_dealt" in run:
        return round(run.get("health_left", 0) + run["damage_dealt"], 1)
    return run.get("kills", 0)


def score(run):
    """Higher is better: a win, then more kills, then less time. In an enemy lab a LOST player is the win: the enemy kills it, with few player kills, fast."""
    if ENEMY:
        lost = run.get("outcome") == "LOST"
        return (1 if lost else 0, run.get("player_damage", 0), -run.get("kills", 0), -run.get("game_seconds", 0) if lost else 0)
    won = run.get("outcome") == "WON"
    return (run.get("wins", 1 if won else 0), points(run), -run.get("game_seconds", 0) if won else 0)


def score_set(results):
    """Whole set: more wins, then more kills, then less total time over the won levels."""
    if ENEMY:
        lost = [r for r in results.values() if r.get("outcome") == "LOST"]
        return (len(lost), sum(r.get("player_damage", 0) for r in results.values()), -sum(r.get("kills", 0) for r in results.values() if r.get("outcome") != "LOST"), -sum(r.get("game_seconds", 0) for r in lost))
    # Wins are counted per game (level x seed), so a change that wins 5 of 12 seeds beats one that wins 4.
    wins = sum(r.get("wins", 1 if r.get("outcome") == "WON" else 0) for r in results.values())
    # More wins, then more health kept plus damage dealt (won or lost), then faster wins.
    return (wins, round(sum(points(r) for r in results.values()), 1), -round(sum(r.get("game_seconds", 0) for r in results.values() if r.get("outcome") == "WON")))


def worst(results):
    """The level the model should look at: a level not won (fewest kills share), else the slowest win."""
    if ENEMY:
        # the level where the enemy does worst: the player won it, else the one where the player killed most
        return max(results, key=lambda k: (results[k].get("outcome") != "LOST", results[k].get("kills", 0) / max(1, results[k].get("total", 1))))
    lost = [k for k, r in results.items() if r.get("outcome") != "WON"]
    if lost:
        return min(lost, key=lambda k: results[k].get("kills", 0) / max(1, results[k].get("total", 1)))
    return max(results, key=lambda k: results[k].get("game_seconds", 0))


def brief(run):
    text = f'{run.get("outcome")} {run.get("kills")}/{run.get("total")} in {run.get("game_seconds")} s'
    if "wins" in run:
        text = f'{run.get("wins")}/{run.get("seeds")} seeds won, hp left {run.get("health_left", 0)}, dealt {run.get("damage_dealt", 0)}, kills {run.get("kills")}/{run.get("total")}, {run.get("game_seconds")} s'
    if ENEMY:
        text += f', player took {run.get("player_damage", 0)} damage in {run.get("player_hits", 0)} hits'
    return text


def read_tables():
    return {name: json.loads((LAB.ai / name).read_text(encoding="utf-8")) for name in TABLES}


def log_excerpt(run, limit=6000):
    limit = 16000 if MORE else limit
    logs = [f for f in run.get("files", []) if f.endswith(".log")]
    if not logs:
        return ""
    lines = (LAB.cwd / logs[0]).read_text(encoding="utf-8", errors="replace").splitlines()
    keep = [l[9:] for l in lines if "HIT:" in l or "DEATH" in l][-14:]
    keep += [l[9:] for l in lines if "STUCK" in l or "ESCAPE" in l or "SWITCH" in l or "PICKUP" in l or "WARNING" in l]
    step = max(1, len(lines) // (150 if MORE else 60))
    keep += [l[9:] for l in lines[::step] if "fire:" not in l]
    return "\n".join(keep)[:limit]


def decision_digest(run):
    """Counts from the decision trace, so a small model does not have to read raw logs: how often each action won,
    how close the runner-up was, and how much of the time the bot stood still."""
    traces = [f for f in run.get("files", []) if f.endswith(".jsonl")]
    if not traces:
        return ""
    from collections import Counter, defaultdict
    wins, close, margins, still = defaultdict(Counter), defaultdict(Counter), defaultdict(list), 0
    lines = max((LAB.cwd / f for f in traces), key=lambda f: f.stat().st_size).read_text(encoding="utf-8", errors="replace").splitlines()
    for line in lines:
        try:
            row = json.loads(line)
        except ValueError:
            continue
        kind, chosen = row.get("kind"), row.get("chosen")
        wins[kind][chosen] += 1
        scores = sorted(((v, k) for k, v in row.get("scores", {}).items() if v is not None), reverse=True)
        if len(scores) > 1:
            gap = scores[0][0] - scores[1][0]
            margins[kind].append(gap)
            if gap < 0.25:
                close[kind][f"{scores[0][1]} over {scores[1][1]}"] += 1
        if kind == "move" and row.get("inputs", {}).get("still_seconds", 0) > 1.5:
            still += 1
    text = ""
    for kind in wins:
        total = sum(wins[kind].values())
        share = ", ".join(f"{a} {100 * n // total}%" for a, n in wins[kind].most_common())
        text += f"- {kind} decisions ({total}): chosen {share}.\n"
        if close[kind]:
            text += f"  close calls (winner beat runner-up by < 0.25): " + ", ".join(f"{k} x{n}" for k, n in close[kind].most_common(5)) + "\n"
    moves = sum(wins["move"].values()) or 1
    text += f"- the bot stood still (> 1.5 s) in {100 * still // moves}% of its move decisions.\n"
    return text


def death_report(results):
    text = ""
    for level, run in results.items():
        logs = [f for f in run.get("files", []) if f.endswith(".log")]
        if not logs or str(run.get("outcome", "")).upper().startswith("WON"):
            continue
        lines = (LAB.cwd / logs[0]).read_text(encoding="utf-8", errors="replace").splitlines()
        hits = [l[9:] for l in lines if "HIT:" in l or "DEATH" in l][-(8 if MORE else 4):]
        if hits:
            text += f"Level {level}:" + chr(10) + chr(10).join("  " + h for h in hits) + chr(10)
    return text[:(6000 if MORE else 2500)] or "none (no hits recorded, or the level was not lost)" + chr(10)


def trace_tail(results, rows=30):
    """The last decisions before the end of every lost level: time, action, health, danger inputs, scores."""
    text = ""
    for level, run in results.items():
        traces = [f for f in run.get("files", []) if f.endswith(".jsonl")]
        if not traces or run.get("outcome") == "WON":
            continue
        lines = max((LAB.cwd / f for f in traces), key=lambda f: f.stat().st_size).read_text(encoding="utf-8", errors="replace").splitlines()
        text += f"Level {level}, last decisions before the end:" + chr(10)
        for line in lines[-rows:]:
            try:
                row = json.loads(line)
            except ValueError:
                continue
            i = row.get("inputs", {})
            scores = " ".join(f"{k}={v:.1f}" for k, v in row.get("scores", {}).items() if v is not None)
            text += f"  t={row['t']:.0f} {row['kind']}:{row['chosen']} hp={row['hp']} near={i.get('enemies_near', '-')} threat={i.get('threat', '-')} exposed={i.get('exposed', '-')} [{scores}]" + chr(10)
    return text[:12000]


def build_prompt(target, guards, results, history, number=1, total=1):
    rules = (ROOT / "docs/AI_TUNING.md").read_text(encoding="utf-8").split("## The trace")[0]
    manual = (ROOT / "docs/AI_BOT_MANUAL.md").read_text(encoding="utf-8")
    if ENEMY:
        manual += chr(10) + "NOTE: in this lab the tables drive an ENEMY tank; the HIT and DEATH lines are about the PLAYER bot being hit: they show what worked for the enemy (hits on the player are good)." + chr(10)
    catalog = json.loads((ROOT / "Resources/configs/editor/ai_catalog.json").read_text(encoding="utf-8"))
    tables = ""
    for name, table in read_tables().items():
        tables += f"### {name}\n{json.dumps(table, separators=(',', ':'))}\ncatalog: {json.dumps(catalog.get(name, {}), separators=(',', ':'))}\n\n"
    state = GOAL + f"Target level {target}: {brief(results[target])}.\n" + "".join(f"Guard level {g}: {brief(results[g])}.\n" for g in guards)
    past = "none yet" if not history else "\n".join(
        f'{i + 1}. [{h.get("model", "?")}] {h["edits"]} -> {h["verdict"]} ({h["effect"]})' for i, h in enumerate(history[-(40 if MORE else 12):]))
    flat = [h for h in history if h["verdict"] == "undone"]
    same = sum(1 for h in flat if h.get("no_change"))
    tried = "; ".join(sorted({str(h["edits"]) for h in flat if isinstance(h["edits"], list)})) or "nothing"
    loop = f"""## How this loop works (read this)
You are attempt {number} of {total}. After your answer a program applies your edits to the tables, plays the target level and the guard levels with the bot (exact, repeatable runs), and compares with the current results. Better target and no worse guard = KEPT (the tables keep it and you build on it). Otherwise = UNDONE (the tables go back as they were, so the tables shown are always the best known). Your next prompt then shows that outcome in the history.
Winning is the only goal: more kills and a faster win count as better, a changed number that gives the identical result counts as nothing. {same} of your undone attempts changed the result by exactly nothing: that means those actions never decide anything in this level, so do not touch them again. Change something else: look at which action actually WINS in the log (the decision column), and change the weights of THAT action or of the action that should win instead (raise its weight, or lower the weight of the one that wins wrongly). Small steps of 0.3-1.0 are enough; do not repeat any edit from the history, not even with a slightly different number.

"""
    return f"""You tune the decision tables of a tank-game bot, one change at a time. Runs are exact: the same tables always give the same result.
{loop}
{rules}

{manual}

## Tables (compact JSON) and what their names mean
{tables}
## Current results (the tables above are the CURRENT ones, they already include every accepted change)
{state}
## History of your previous attempts (kept = the tables now contain it; undone = it made things worse and was removed)
{past}

## Decision summary of the target level (counted from the trace; close calls are the easiest decisions to flip with a small weight change)
{decision_digest(results[target])}
## Why the bot died (all lost levels: the last hits and the death)
{death_report(results)}
{"## Decisions just before each loss (move/fire choices with every action's score: find the action that should have won)" + chr(10) + trace_tail(results) if MORE else ""}
## Evidence from the target level's log (columns: game seconds, decision; "ahead breakable Npx" = a brick wall N px ahead, 64 px = a tile)
{log_excerpt(results[target])}

## Your answer
Do not repeat an undone change. Already tried and undone (forbidden): {tried}
Reply with ONLY one JSON object, no other text:
{{"file":"<one of the table files above>","edits":[{{"action":"<action id, or * for the whole table>","input":"<consideration input name, or null for an action field>","field":"<see below>","new":<value>}}],"reason":"<2-3 sentences citing the evidence>"}}
Fields: of a consideration: weight (0-5), min, max, gate (true/false), curve ("linear", "inverse", "square", "step", "logistic"), exponent (0.2-5), mid (0-1), slope (1-40).
Of an action (input null): bias (0-3), combine ("add" or "multiply"). Of the table (action "*"): stickiness (0-1).
At most 3 edits, all in one file, only names that exist in that table. Numbers follow the limits in the rules.
"""


def ask(prompt, lane, ctx, name, think=False):
    LAB.traces.mkdir(parents=True, exist_ok=True)
    task, out = LAB.traces / f"{name}_task.md", LAB.traces / f"{name}_answer.txt"
    task.write_text(prompt, encoding="utf-8")
    if lane == "haiku":
        env = {k: v for k, v in os.environ.items() if not k.startswith("ANTHROPIC_DEFAULT_")}
        proc = subprocess.run(["claude", "-p", "--model", "claude-haiku-5-5"], input=prompt, capture_output=True, text=True, encoding="utf-8", env=env, cwd=os.environ.get("TEMP"), timeout=300, shell=True)
        out.write_text(proc.stdout, encoding="utf-8")
        return parse(out.read_text(encoding="utf-8")), len(prompt) // 4
    proc = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(LOCAL), "-Task", str(task), "-Lane", lane, "-Ctx", str(ctx), "-Out", str(out)] + (["-Think"] if think else []),
                          capture_output=True, text=True)
    info = re.search(r"prompt (\d+) tok \| output (\d+)|prompt (\d+) tok", proc.stdout + proc.stderr)
    tokens = int(next(g for g in info.groups() if g)) if info else 0
    if not tokens:
        sys.exit("the local model did not answer (is Ollama running?): " +(proc.stdout + proc.stderr)[-600:])
    if tokens > ctx * PROMPT_TOKEN_WARN:
        print(f"  WARNING: prompt {tokens} tokens of {ctx}: close to the context limit", flush=True)
    text = out.read_text(encoding="utf-8", errors="replace") if out.exists() else ""
    return parse(text), tokens


def parse(text):
    text = re.sub(r"<think>.*?</think>", "", text, flags=re.S)
    match = re.search(r"\{.*\}", text, re.S)
    try:
        return json.loads(match.group(0))
    except (AttributeError, ValueError):
        return None


def fix_file(proposal):
    """A small model sometimes writes the level (level_12) or a table name without .json into "file": find the table by its name or by the action the edit names."""
    name = str(proposal.get("file", ""))
    if name in TABLES:
        return
    for table in TABLES:
        if table == name + ".json" or table.replace(".json", "") == name:
            proposal["file"] = table
            return
    wanted = {e.get("action") for e in proposal.get("edits", []) if isinstance(e, dict)}
    for table in TABLES:
        ids = {a.get("id") for a in json.loads((LAB.ai / table).read_text(encoding="utf-8")).get("actions", [])}
        if wanted and wanted <= ids:
            proposal["file"] = table
            return


def apply(proposal):
    """Applies the edits; returns (applied edits, problems). The file is backed up by the caller."""
    fix_file(proposal)
    if proposal.get("file") not in TABLES:
        return [], [f'unknown file {proposal.get("file")}: it must be one of {", ".join(TABLES)}']
    path = LAB.ai / proposal["file"]
    data = json.loads(path.read_text(encoding="utf-8"))
    applied, problems = [], []
    for e in proposal.get("edits", [])[:3]:
        field, new = e.get("field"), e.get("new")
        if e.get("action") == "*" and field == "stickiness" and isinstance(new, (int, float)):
            data["stickiness"] = min(1.0, max(0.0, float(new)))
            applied.append(f'*.stickiness={data["stickiness"]}')
            continue
        action = next((a for a in data["actions"] if a["id"] == e.get("action")), None)
        if action is None:
            problems.append(f'unknown action {e.get("action")}')
            continue
        field, new = e.get("field"), e.get("new")
        target = action if e.get("input") in (None, "null") else next((c for c in action.get("considerations", []) if c["input"] == e.get("input")), None)
        if target is None:
            problems.append(f'unknown input {e.get("input")} in {e.get("action")}')
            continue
        limits = {"exponent": (0.2, 5.0), "mid": (0.0, 1.0), "slope": (1.0, 40.0)}
        if field == "gate" and target is not action:
            target["gate"] = bool(new)
        elif field == "curve" and target is not action and new in ("linear", "inverse", "square", "step", "logistic"):
            target["curve"] = new
        elif field == "combine" and target is action and new in ("add", "multiply"):
            target["combine"] = new
        elif field in limits and target is not action and isinstance(new, (int, float)):
            low, high = limits[field]
            new = min(high, max(low, float(new)))
            target[field] = new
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


def snapshot(results, applied):
    """Every kept change is saved as its own folder (tables + score), so the best try can be picked later and nothing is lost."""
    import shutil
    score = score_set(results)
    root = LAB.root / "best"
    number = len(list(root.glob("*"))) + 1 if root.exists() else 1
    if ENEMY:
        folder = root / f"{number:03d}_{score[0]}enemywins_{score[1]}damage_{-score[3]}s"
    else:
        folder = root / f"{number:03d}_{score[0]}won_{score[1]}points_{-score[2]}s"
    shutil.copytree(LAB.ai, folder / "ai", ignore=shutil.ignore_patterns("*.bak"))
    (folder / "score.txt").write_text(f"change: {applied}" + chr(10) + chr(10).join(f"level {k}: {brief(v)}" for k, v in results.items()) + chr(10), encoding="utf-8")


def next_sweep(history):
    """No model: tries every weight at low / mid / high (0, 1.5, 3) and every action bias at 0 / 1 / 2, one change per run, skipping values already tried."""
    tried = {str(e) for h in history if isinstance(h.get("edits"), list) for e in h["edits"]}
    for table in TABLES:
        data = json.loads((LAB.ai / table).read_text(encoding="utf-8"))
        for action in data["actions"]:
            for value in (0.0, 1.0, 2.0):
                name = f'{action["id"]}/None.bias={value}'
                if float(action.get("bias", 0)) != value and name not in tried:
                    return {"file": table, "edits": [{"action": action["id"], "input": None, "field": "bias", "new": value}], "reason": "sweep: bias low/mid/high"}
            for c in action.get("considerations", []):
                if c.get("gate") and not c.get("weight"):
                    continue
                for value in (0.0, 1.5, 3.0):
                    name = f'{action["id"]}/{c["input"]}.weight={value}'
                    if float(c.get("weight", 0)) != value and name not in tried:
                        return {"file": table, "edits": [{"action": action["id"], "input": c["input"], "field": "weight", "new": value}], "reason": "sweep: weight low/mid/high"}
    return None


def mix_step():
    """Takes some values of one table from an earlier kept set (best/), so good parts of different sets get tried together."""
    import random
    folders = [f for f in (LAB.root / "best").glob("*") if (f / "ai").is_dir()]
    if not folders:
        return None
    table = random.choice(TABLES)
    old = json.loads((random.choice(folders) / "ai" / table).read_text(encoding="utf-8"))
    now = {a["id"]: a for a in json.loads((LAB.ai / table).read_text(encoding="utf-8"))["actions"]}
    edits = []
    for action in old["actions"]:
        current = now.get(action["id"])
        if not current:
            continue
        if action.get("bias", 0) != current.get("bias", 0):
            edits.append({"action": action["id"], "input": None, "field": "bias", "new": action.get("bias", 0)})
        weights = {c["input"]: c.get("weight", 0) for c in current.get("considerations", [])}
        edits += [{"action": action["id"], "input": c["input"], "field": "weight", "new": c.get("weight", 0)}
                  for c in action.get("considerations", []) if c["input"] in weights and c.get("weight", 0) != weights[c["input"]]]
    return {"file": table, "edits": random.sample(edits, random.randint(1, len(edits))), "reason": "mix with an earlier kept set"} if edits else None


def random_step():
    """After the ordered sweep: a few random weights or biases of one table at once, until the time is up."""
    import random
    table = random.choice(TABLES)
    data = json.loads((LAB.ai / table).read_text(encoding="utf-8"))
    fields = []
    for action in data["actions"]:
        fields.append((action["id"], None, "bias", float(action.get("bias", 0))))
        fields += [(action["id"], c["input"], "weight", float(c.get("weight", 0))) for c in action.get("considerations", []) if not (c.get("gate") and not c.get("weight"))]
    edits = []
    for action, name, field, old in random.sample(fields, min(len(fields), random.randint(1, 3))):
        new = random.choice([v / 4 for v in range(17) if v / 4 != old])
        edits.append({"action": action, "input": name, "field": field, "new": new})
    return {"file": table, "edits": edits, "reason": "random step"} if edits else None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--target", default="")
    parser.add_argument("--set", default="", help="tune a whole level set without a fixed target: kept when the set has more wins, then more kills, then less total time; the prompt shows the worst level")
    parser.add_argument("--guards", default="1,2")
    parser.add_argument("--iterations", type=int, default=6)
    parser.add_argument("--lane", default="rtx", choices=["rtx", "haiku", "relay", "amd", "sweep"])
    parser.add_argument("--more", action="store_true", help="fill the prompt with more evidence: longer history, longer logs, the trace before each death")
    parser.add_argument("--ctx", type=int, default=32768)
    parser.add_argument("--lab", default="")
    parser.add_argument("--fails", type=int, default=3, help="relay: 8B attempts without a kept change before Haiku gets one turn")
    parser.add_argument("--faster", action="store_true", help="keep going after a win: a faster win of the target counts as better")
    parser.add_argument("--until", default="", help="stop when all these levels are won (the early introduction levels): time to fine tune by hand")
    parser.add_argument("--think", action="store_true", help="thinking mode of the 8B model (slower, better reasoning)")
    parser.add_argument("--minutes", type=float, default=0, help="stop after this long; the sweep goes on with random steps once every value was tried")
    args = parser.parse_args()
    global LAB, LAB_NAME, GOAL, MORE, ENEMY
    MORE = args.more
    LAB_NAME, LAB = args.lab, Lab(args.lab)
    ENEMY = LAB.objective == "enemy"
    guards = [g for g in args.guards.split(",") if g]
    levels = [args.target] + guards
    if args.set:
        levels = [g for g in args.set.split(",") if g]
        args.faster = True
        GOAL = (f"GOAL: the whole level set {','.join(levels)}. A change is KEPT when the set gets more wins, then more kills, then a lower TOTAL game time, "
                "and no level loses its win. The target below is just the worst level of the set right now; a change may help it or speed up many levels at once. "
                "Level 10 should be won in 60 s or less." + chr(10) +
                "Method: go through the parameters one by one and try each at a LOW (0), MID (1.5) and HIGH (3) value, not tiny steps; a parameter that never changes any result can be left alone." + chr(10))
        if "--mortal" in LAB.game_args:
            GOAL += ("In this lab the bot is NOT invulnerable and has no time limit: LOST means it was killed (or its base fell). "
                     "Staying alive matters as much as killing: dodging, keeping distance, using the shield ability at the right moment, not driving into fire." + chr(10))
    if ENEMY:
        GOAL = ("GOAL: you tune the brain of an ENEMY tank (health 6, slow, ranged) that fights a FIXED player bot. A change is KEPT when the enemy wins more: "
                "the player is destroyed on more levels, then the player kills fewer enemies, then the player dies sooner. In the results below WON = the player won (bad for you), LOST = the player was killed (good). "
                "The tables below are the ENEMY's: move, fire, ability, target, escape. Make it hunt the player, hold its shots, take cover and dodge, finish a weakened player, fight as a pack. "
                "The player has no invulnerability and no time limit. The enemy is NOT cheating: only these tables change." + chr(10))
    history = json.loads(LAB.history.read_text()) if LAB.history.exists() else []
    results = run_levels(levels)
    print("start:", {k: brief(v) for k, v in results.items()}, flush=True)
    misses = 0
    deadline = time.time() + args.minutes * 60 if args.minutes else None
    for i in range(args.iterations):
        if deadline and time.time() > deadline:
            print("time is up", flush=True)
            break
        lane = args.lane
        if args.until and all(results.get(u, {}).get("outcome") == "WON" for u in args.until.split(",") if u in results):
            print(f"until reached: levels {args.until} are all won; stop here for fine tuning", flush=True)
            break
        if lane == "relay":
            lane = "haiku" if misses >= args.fails else "rtx"
        if not args.faster and results[args.target].get("outcome") == "WON" and all(results[g].get("outcome") == "WON" for g in guards):
            print("target is won; stop")
            break
        if args.set:
            args.target = worst(results)
            guards = [k for k in levels if k != args.target]
            print(f"  focus: level {args.target} ({brief(results[args.target])}); set total {-score_set(results)[2]} s, {score_set(results)[0]}/{len(levels)} won", flush=True)
        if lane == "sweep":
            proposal, tokens = next_sweep(history), 0
            if not proposal and deadline:
                proposal = (i % 4 == 0 and mix_step()) or random_step()
            if not proposal:
                print("sweep finished: every weight and bias was tried at low, mid and high", flush=True)
                break
        else:
            proposal, tokens = ask(build_prompt(args.target, guards, results, history, i + 1, args.iterations), lane, args.ctx, f"it{i}", args.think)
        print(f"[{i + 1}] {lane}: prompt {tokens} tokens", flush=True)
        if not proposal or "file" not in proposal:
            misses += 1
            history.append({"edits": "(no usable answer)", "model": lane, "verdict": "undone", "effect": "the answer was not the JSON object"})
            print("  no usable answer", flush=True)
            continue
        fix_file(proposal)
        path = LAB.ai / proposal["file"] if proposal.get("file") in TABLES else None
        backup = path.read_text(encoding="utf-8") if path else None
        applied, problems = apply(proposal)
        if not applied:
            misses += 1
            history.append({"model": lane, "edits": proposal.get("edits"), "verdict": "undone", "effect": "nothing could be applied: " + "; ".join(problems)})
            print("  nothing applied:", problems, flush=True)
            continue
        if any(h["verdict"] == "undone" and sorted(map(str, h["edits"])) == sorted(applied) for h in history if isinstance(h["edits"], list)):
            path.write_text(backup, encoding="utf-8")
            misses += 1
            history.append({"model": lane, "edits": applied, "verdict": "undone", "effect": "REJECTED WITHOUT A RUN: exactly the same edits were already tried and undone; propose a different action or input"})
            print("  repeat, rejected:", applied, flush=True)
            continue
        new = run_levels(levels)
        better = score(new[args.target]) > score(results[args.target])
        guards_ok = all(score(new[g])[:2] >= score(results[g])[:2] for g in guards)
        if args.set:
            better, guards_ok = score_set(new) > score_set(results), all(score(new[g])[0] >= score(results[g])[0] for g in levels)
        if better and guards_ok and args.set:
            # Some levels still play out differently from run to run: a change is kept only when a second run is better too.
            again = run_levels(levels)
            if not (score_set(again) > score_set(results)):
                better = False
                print("  second run did not confirm the gain", flush=True)
            else:
                new = again
        effect = "; ".join(f"L{k}: {brief(results[k])} -> {brief(new[k])}" for k in levels)
        if better and guards_ok:
            results = new
            misses = 0
            history.append({"model": lane, "edits": applied, "verdict": "kept", "effect": effect})
            LAB.log.open("a", encoding="utf-8").write(f'- [{lane}] level {args.target}, {proposal["file"]}: {", ".join(applied)}. Why: {proposal.get("reason", "")} Result: {effect}\n')
            print("  KEPT:", applied, effect, flush=True)
            snapshot(results, applied)
        else:
            path.write_text(backup, encoding="utf-8")
            misses += 1
            history.append({"model": lane, "edits": applied, "verdict": "undone", "no_change": all(brief(new[k]) == brief(results[k]) for k in levels), "effect": effect + ("" if better else " (target not better)") + ("" if guards_ok else " (a guard got worse)")})
            print("  undone:", applied, effect, flush=True)
        if lane == "haiku":
            misses = 0
        LAB.history.write_text(json.dumps(history, indent=1), encoding="utf-8")
    LAB.history.write_text(json.dumps(history, indent=1), encoding="utf-8")
    print("final:", {k: brief(v) for k, v in results.items()})


if __name__ == "__main__":
    main()
