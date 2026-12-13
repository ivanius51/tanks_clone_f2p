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
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from tune_lab import Lab

ROOT = Path(__file__).resolve().parent.parent
RESULT = re.compile(r"\[(PASS|FAIL)\] (Level [^\n]*)")
OUTCOME = re.compile(r"(WON|LOST|TIMEOUT) in (\d+) s: killed (\d+)/(\d+)")
DAMAGE = re.compile(r"player took (\d+) damage in (\d+) hits")
SHOTS = re.compile(r"bot fired (\d+) shots, ([\d.]+) per kill")
# The engine-free runner (TanksClone.exe --sim=N): no window, no engine, a plain loop. TUNE_RUNNER=window uses the old test mode instead.
SIM_OUTCOME = re.compile(r"^level \d+: (won|lost|not finished) after (\d+) s of play .*kills (\d+) of (\d+)", re.M)
SIM_DAMAGE = re.compile(r"^level \d+: player took (\d+) damage in (\d+) hits, bot fired (\d+) shots, ([\d.]+) per kill", re.M)
SIM_HEALTH = re.compile(r"^level \d+: player health (\d+) of (\d+), dealt (\d+) damage", re.M)
SIM_NAMES = {"won": "WON", "lost": "LOST", "not finished": "TIMEOUT"}


def sync_tables(lab):
    """The game reads Resources from a copy next to the exe: copy the AI tables there, or edits would not be seen."""
    source = lab.ai
    target = lab.game / "Resources/configs/ai"
    if lab.compose_preset:
        # An enemy lab: the player bot keeps its fixed tables, the lab's tables become the enemy brain preset.
        from tune_lab import PRESET_KEYS
        for path in lab.player_ai.glob("*.json"):
            shutil.copyfile(path, target / path.name)
        preset = json.loads((target / lab.compose_preset).read_text(encoding="utf-8"))
        for file, key in PRESET_KEYS.items():
            if (source / file).exists():
                preset[key] = json.loads((source / file).read_text(encoding="utf-8"))
        (target / lab.compose_preset).write_text(json.dumps(preset, indent="\t") + "\n", encoding="utf-8")
        return
    for path in source.glob("*.json"):
        shutil.copyfile(path, target / path.name)


def run_level(lab, level, bot, speed, max_time, workdir=None, seed=None):
    workdir = workdir or lab.cwd
    workdir.mkdir(parents=True, exist_ok=True)
    pattern = level
    if level.isdigit():
        number = int(level)  # the campaign order: 1-7 hand made, 8-23 generated (gen_01..)
        pattern = f"campaign/level_{number}.json" if number <= 7 else f"generated/gen_{number - 7:02d}.json"
    before = set(glob.glob(str(workdir / "bot_*")))
    if level.isdigit() and bot == "smart" and os.environ.get("TUNE_RUNNER", "sim") == "sim":
        return run_sim(lab, level, max_time, workdir, before, seed)
    args = [str(lab.exe), "--test=campaign", f"--test-only={pattern}", "--background", "--headless-visuals", f"--test-speed={speed}", "--steps-per-frame=8", f"--max-time={max_time}"]
    args += lab.game_args
    if bot != "smart":
        args.append(f"--bot={bot}")
    started = time.time()
    proc = subprocess.run(args, cwd=workdir, capture_output=True, text=True, timeout=max_time + 60)
    out = proc.stdout
    result = {"level": level, "real_seconds": round(time.time() - started, 1), "exit": proc.returncode}
    match = OUTCOME.search(out)
    if match:
        result.update(outcome=match.group(1), game_seconds=int(match.group(2)), kills=int(match.group(3)), total=int(match.group(4)))
    damage = DAMAGE.search(out)
    if damage:
        result.update(player_damage=int(damage.group(1)), player_hits=int(damage.group(2)))
    shots = SHOTS.search(out)
    if shots:
        result.update(shots=int(shots.group(1)), shots_per_kill=float(shots.group(2)))
    lab.traces.mkdir(parents=True, exist_ok=True)
    kept = []
    for path in sorted(set(glob.glob(str(workdir / "bot_*"))) - before):
        target = lab.traces / (f"{level}_" + (f"s{result['seed']}_" if result.get("seed") is not None else "") + os.path.basename(path))
        os.replace(path, target)
        kept.append(str(target.relative_to(lab.cwd)))
    result["files"] = kept
    return result


def run_sim(lab, level, max_time, workdir, before, seed=None):
    """One level in the engine-free runner. The player is mortal and has no time limit beyond --sim-seconds, like a lab's --mortal --no-time-limit."""
    started = time.time()
    difficulty = os.environ.get("TUNE_DIFFICULTY", "")
    proc = subprocess.run([str(lab.exe), f"--sim={level}", f"--sim-seconds={max_time}"] + ([] if os.environ.get("TUNE_SIM_DEBUG") == "0" else ["--sim-debug"]) + ([f"--sim-seed={seed}"] if seed is not None else []) + ([f"--sim-difficulty={difficulty}"] if difficulty else []), cwd=workdir, capture_output=True, text=True, timeout=max_time + 120)
    out = proc.stdout
    result = {"level": level, "seed": seed, "real_seconds": round(time.time() - started, 1), "exit": proc.returncode}
    match = SIM_OUTCOME.search(out)
    if match:
        result.update(outcome=SIM_NAMES[match.group(1)], game_seconds=int(match.group(2)), kills=int(match.group(3)), total=int(match.group(4)))
    damage = SIM_DAMAGE.search(out)
    if damage:
        result.update(player_damage=int(damage.group(1)), player_hits=int(damage.group(2)), shots=int(damage.group(3)), shots_per_kill=float(damage.group(4)))
    health = SIM_HEALTH.search(out)
    if health:
        result.update(health_left=int(health.group(1)), health_max=int(health.group(2)), damage_dealt=int(health.group(3)))
    # The pipe log: everything the run printed (the game's own log lines too), kept next to the decision trace.
    (workdir / f"bot_sim_{level}_s{seed}.txt").write_text(out + proc.stderr, encoding="utf-8")
    keep_traces(lab, level, workdir, before, result)
    return result


def keep_traces(lab, level, workdir, before, result):
    lab.traces.mkdir(parents=True, exist_ok=True)
    kept = []
    for path in sorted(set(glob.glob(str(workdir / "bot_*"))) - before):
        target = lab.traces / (f"{level}_" + (f"s{result['seed']}_" if result.get("seed") is not None else "") + os.path.basename(path))
        os.replace(path, target)
        kept.append(str(target.relative_to(lab.cwd)))
    result["files"] = kept


def merge_seeds(per_level, lab):
    """One result per level over all its seeds: wins and the means the tuner scores; the files are those of the seed that went worst (the lesson to read)."""
    merged = {}
    for level, items in per_level.items():
        wins = sum(1 for r in items if r.get("outcome") == "WON")
        count = len(items)
        mean = lambda key: round(sum(r.get(key, 0) for r in items) / count, 1)
        worst = min(items, key=lambda r: (r.get("outcome") == "WON", r.get("kills", 0) / max(1, r.get("total", 1))))
        merged[level] = {"level": level, "outcome": "WON" if wins * 2 > count else "LOST", "wins": wins, "seeds": count, "kills": mean("kills"), "total": items[0].get("total", 0),
                         "game_seconds": mean("game_seconds"), "player_damage": mean("player_damage"), "player_hits": mean("player_hits"),
                         "health_left": mean("health_left"), "damage_dealt": mean("damage_dealt"), "files": worst.get("files", []), "worst_seed": worst.get("seed")}
    # Only the worst seed's trace is a lesson; the files of the other games are not kept (156 games a round would fill the disk).
    for items in per_level.values():
        keep = set(merged[items[0]["level"]]["files"])
        for r in items:
            for name in r.get("files", []):
                if name not in keep:
                    try:
                        os.remove(str(lab.cwd / name))
                    except OSError:
                        pass
    return merged


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--levels", required=True, help="comma separated level ids or name parts, campaign level numbers 1-23 (as in the test output), or a part of the level file path (gen_03)")
    parser.add_argument("--bot", default="smart", choices=["smart", "patrol", "rush"])
    parser.add_argument("--speed", type=int, default=120)
    parser.add_argument("--max-time", type=int, default=300)
    parser.add_argument("--repeat", type=int, default=1, help="runs per level (the game reseeds each run identically: use it only to check determinism)")
    parser.add_argument("--lab", default="", help="lab name from tune_lab.py (own game copy, tables, traces); empty = shared project tables")
    parser.add_argument("--seeds", type=int, default=int(os.environ.get("TUNE_SEEDS", "1")), help="games per level, each with another seed from the lab's seeds (engine-free runner only)")
    parser.add_argument("--jobs", type=int, default=int(os.environ.get("TUNE_JOBS", "1")), help="levels played at the same time (each in its own folder)")
    args = parser.parse_args()
    lab = Lab(args.lab)
    sync_tables(lab)
    lab.apply_gpu()
    seeds = lab.seeds[:args.seeds] if args.seeds > 1 else [None]
    jobs = [(x.strip(), seed) for x in args.levels.split(",") if x.strip() for _ in range(args.repeat) for seed in seeds]
    if args.jobs > 1:
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(args.jobs) as pool:
            runs = list(pool.map(lambda item: run_level(lab, item[1][0], args.bot, args.speed, args.max_time, lab.cwd / "work" / f"{item[0]}_{item[1][0]}", item[1][1]), enumerate(jobs)))
    else:
        runs = [run_level(lab, level, args.bot, args.speed, args.max_time, None, seed) for level, seed in jobs]
    per_level = {}
    for r in runs:
        per_level.setdefault(r["level"], []).append(r)
    levels = {}
    for level, items in per_level.items():
        times = sorted(r["game_seconds"] for r in items if r.get("outcome") == "WON")
        kills = sorted(r.get("kills", 0) for r in items)
        levels[level] = {"wins": len(times), "runs": len(items), "median_win_seconds": times[len(times) // 2] if times else None, "median_kills": kills[len(kills) // 2], "total": items[0].get("total")}
    summary = {"levels": levels, "merged": merge_seeds(per_level, lab), "runs": runs, "won": sum(1 for r in runs if r.get("outcome") == "WON"), "total_runs": len(runs)}
    text = json.dumps(summary, indent=1)
    lab.last.write_text(text, encoding="utf-8")
    print(text)


if __name__ == "__main__":
    main()
