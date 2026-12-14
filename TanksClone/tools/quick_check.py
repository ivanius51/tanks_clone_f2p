"""Fast check: picks the best starting tables among the night sweep results, then tries the new signals one value at a time.

Usage: python tools/quick_check.py [minutes]   (lab tune_labs/quick, made with tune_lab.py create quick)
Scores 13 levels x 6 seeds on easy and normal (games won, then health kept plus damage dealt); the winner is checked on 6 other seeds.
"""
import json
import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NAME = os.environ.get("QUICK_LAB", "quick")
LAB = ROOT / "tune_labs" / NAME
AI = LAB / "ai"
SOURCE = ROOT / "Resources/configs/ai"
LEVELS = "1,2,3,4,5,6,7,8,9,10,12,19,20"
SEEDS = [1000 + 7919 * i for i in range(12)]
# table, action, input (None: the action's bias)
NEW = [("move", "aim", None), ("move", "aim", "hit_turn"), ("move", "aim", "time_to_hit"), ("move", "aim", "impact_seconds"), ("move", "aim", "can_kill_first"),
       ("move", "block", None), ("move", "block", "impact_seconds"), ("move", "dodge", "impact_seconds"), ("move", "dodge", "can_escape"), ("move", "dodge", "shells_incoming"),
       ("target", "target", "hit_turn"), ("target", "target", "time_to_hit"), ("target", "target", "target_crossing"), ("target", "target", "base_enemy_tiles"),
       ("utility", "shoot_enemy", "hit_now"), ("move", "path", "base_tiles"), ("move", "hold", "base_tiles")]


def read_tables(folder):
    return {p.name: json.loads(p.read_text(encoding="utf-8")) for p in folder.glob("player_bot_*.json")}


def write_tables(tables):
    for name, data in tables.items():
        (AI / name).write_text(json.dumps(data, indent="\t"), encoding="utf-8")


def overlay(base, other):
    """The values of an older table set on top of the current one (which has the newer signals)."""
    result = json.loads(json.dumps(base))
    for name, data in result.items():
        old = {a["id"]: a for a in other.get(name, {}).get("actions", [])}
        for action in data["actions"]:
            source = old.get(action["id"])
            if not source:
                continue
            action["bias"] = source.get("bias", 0)
            weights = {c["input"]: c.get("weight", 0) for c in source.get("considerations", [])}
            for c in action.get("considerations", []):
                c["weight"] = weights.get(c["input"], c.get("weight", 0))
    return result


def evaluate(tables, seeds):
    write_tables(tables)
    (LAB / "seeds.json").write_text(json.dumps({"seeds": seeds}), encoding="utf-8")
    wins, points = 0, 0.0
    for difficulty in ("easy", "normal"):
        env = dict(os.environ, TUNE_SEEDS=str(len(seeds)), TUNE_JOBS="10", TUNE_SIM_DEBUG="0", TUNE_DIFFICULTY=difficulty)
        out = subprocess.run([sys.executable, "tools/tune_run.py", "--lab", NAME, "--levels", LEVELS], cwd=ROOT, env=env, capture_output=True, text=True, check=True).stdout
        for level in json.loads(out)["merged"].values():
            wins += level["wins"]
            points += level["health_left"] + level["damage_dealt"]
    return wins, round(points, 1)


def main():
    deadline = time.time() + 60 * float(sys.argv[1] if len(sys.argv) > 1 else 20)
    current = read_tables(SOURCE)
    candidates = {"current": current}
    for folder in sorted((ROOT / "tune_labs").glob("player_*")):
        kept = sorted((folder / "best").glob("*"))
        if kept:
            candidates[folder.name] = overlay(current, read_tables(kept[-1] / "ai"))
    results = {}
    for name, tables in candidates.items():
        results[name] = evaluate(tables, SEEDS[:6])
        print("start", name, results[name], flush=True)
    best_name = max(results, key=results.get)
    best, score = candidates[best_name], results[best_name]
    print("chosen", best_name, score, flush=True)
    for short, action_id, name in NEW:
        for value in (1.0, 3.0):
            if time.time() > deadline:
                break
            trial = json.loads(json.dumps(best))
            action = next(a for a in trial[f"player_bot_{short}.json"]["actions"] if a["id"] == action_id)
            if name is None:
                action["bias"] = value
            else:
                next(c for c in action["considerations"] if c["input"] == name)["weight"] = value
            if trial == best:
                continue
            got = evaluate(trial, SEEDS[:6])
            print(f"{action_id}/{name or 'bias'}={value}", got, "KEPT" if got > score else "", flush=True)
            if got > score:
                best, score = trial, got
                (LAB / "best_tables.json").write_text(json.dumps(best, indent=1), encoding="utf-8")
    (LAB / "best_tables.json").write_text(json.dumps(best, indent=1), encoding="utf-8")
    print("held-out current", evaluate(current, SEEDS[6:]), flush=True)
    print("held-out best", evaluate(best, SEEDS[6:]), flush=True)


if __name__ == "__main__":
    main()
