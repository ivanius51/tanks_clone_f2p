"""Runs chosen campaign levels with the bot and prints a compact result, so the AI tables can be tuned level by level.

Usage:
  python tools/tune_run.py --levels 10,15,16 [--seeds 3] [--bot smart|patrol|rush] [--keep-traces]
Each level is one run per seed (the seed is mixed into the level slot by the game, so seeds differ only by --seed-offset).
Output: one JSON object on stdout (and tools/tune_last.json) with per level: outcome, game seconds, kills/total, shots per kill,
plus the path of the decision trace (bot_*.jsonl) and readable log (bot_*.log) of every run, for reading why the bot did what it did.
The game must be built (tools/verify.ps1 -TestMode none). Runs are headless-visuals, x120, no window.
"""
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXE = ROOT / "build/cmake-clang-test/bin/TanksClone/TanksClone.exe"
TRACE_DIR = ROOT / "tune_traces"
RESULT = re.compile(r"\[(PASS|FAIL)\] (Level [^\n]*)")
OUTCOME = re.compile(r"(WON|LOST|TIMEOUT) in (\d+) s: killed (\d+)/(\d+)")
SHOTS = re.compile(r"bot fired (\d+) shots, ([\d.]+) per kill")


def sync_tables():
    """The game reads Resources from a copy next to the exe: copy the AI tables there, or edits would not be seen."""
    source = ROOT / "Resources/configs/balance/ai"
    target = EXE.parent / "Resources/configs/balance/ai"
    for path in source.glob("*.json"):
        shutil.copyfile(path, target / path.name)


def run_level(level, bot, speed, max_time):
    pattern = level
    if level.isdigit():
        number = int(level)  # the campaign order: 1-7 hand made, 8-23 generated (gen_01..)
        pattern = f"campaign/level_{number}.json" if number <= 7 else f"generated/gen_{number - 7:02d}.json"
    before = set(glob.glob(str(ROOT / "bot_*")))
    args = [str(EXE), "--test=campaign", f"--test-only={pattern}", "--background", "--headless-visuals", f"--test-speed={speed}", f"--max-time={max_time}"]
    if bot != "smart":
        args.append(f"--bot={bot}")
    started = time.time()
    proc = subprocess.run(args, cwd=ROOT, capture_output=True, text=True, timeout=max_time + 60)
    out = proc.stdout
    result = {"level": level, "real_seconds": round(time.time() - started, 1), "exit": proc.returncode}
    match = OUTCOME.search(out)
    if match:
        result.update(outcome=match.group(1), game_seconds=int(match.group(2)), kills=int(match.group(3)), total=int(match.group(4)))
    shots = SHOTS.search(out)
    if shots:
        result.update(shots=int(shots.group(1)), shots_per_kill=float(shots.group(2)))
    TRACE_DIR.mkdir(exist_ok=True)
    kept = []
    for path in sorted(set(glob.glob(str(ROOT / "bot_*"))) - before):
        target = TRACE_DIR / f"{level}_{os.path.basename(path)}"
        os.replace(path, target)
        kept.append(str(target.relative_to(ROOT)))
    result["files"] = kept
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--levels", required=True, help="comma separated level ids or name parts, campaign level numbers 1-23 (as in the test output), or a part of the level file path (gen_03)")
    parser.add_argument("--bot", default="smart", choices=["smart", "patrol", "rush"])
    parser.add_argument("--speed", type=int, default=120)
    parser.add_argument("--max-time", type=int, default=300)
    parser.add_argument("--repeat", type=int, default=1, help="runs per level (the game reseeds each run identically: use it only to check determinism)")
    args = parser.parse_args()
    sync_tables()
    runs = []
    for level in [x.strip() for x in args.levels.split(",") if x.strip()]:
        for _ in range(args.repeat):
            runs.append(run_level(level, args.bot, args.speed, args.max_time))
    per_level = {}
    for r in runs:
        per_level.setdefault(r["level"], []).append(r)
    levels = {}
    for level, items in per_level.items():
        times = sorted(r["game_seconds"] for r in items if r.get("outcome") == "WON")
        kills = sorted(r.get("kills", 0) for r in items)
        levels[level] = {"wins": len(times), "runs": len(items), "median_win_seconds": times[len(times) // 2] if times else None, "median_kills": kills[len(kills) // 2], "total": items[0].get("total")}
    summary = {"levels": levels, "runs": runs, "won": sum(1 for r in runs if r.get("outcome") == "WON"), "total_runs": len(runs)}
    text = json.dumps(summary, indent=1)
    (ROOT / "tools/tune_last.json").write_text(text, encoding="utf-8")
    print(text)


if __name__ == "__main__":
    main()
