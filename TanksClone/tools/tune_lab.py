"""A lab is an isolated place for one tuner (one model): its own copy of the game, AI tables, traces, history and log.

Usage: python tools/tune_lab.py create <name> [game switches...]   (copies the built game and the current tables into tune_labs/<name>;
                                                                   switches such as --mortal --no-time-limit go to every run of the lab)
       python tools/tune_lab.py merge <name>      (copies the lab's tables back into Resources, to keep a winner)
Pass --lab <name> to tune_run.py and tune_loop.py. Without --lab they work on the shared project tables as before.
"""
import json
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LABS = ROOT / "tune_labs"
SOURCE_GAME = ROOT / "build/cmake-clang-test/bin/TanksClone"
SOURCE_AI = ROOT / "Resources/configs/balance/ai"


class Lab:
    def __init__(self, name):
        self.root = LABS / name if name else ROOT
        self.game = self.root / "game" if name else SOURCE_GAME
        self.ai = self.root / "ai" if name else SOURCE_AI
        self.traces = self.root / "traces" if name else ROOT / "tune_traces"
        self.history = self.root / "history.json" if name else ROOT / "tools/tune_history.json"
        self.last = self.root / "last.json" if name else ROOT / "tools/tune_last.json"
        self.log = self.root / "TUNING_LOG.md" if name else ROOT / "docs/AI_TUNING_LOG.md"
        self.exe = self.game / "TanksClone.exe"
        self.cwd = self.root if name else ROOT
        settings = self.root / "lab.json"
        # Extra game switches of this lab, e.g. ["--mortal", "--no-time-limit"] for a bot that can die and has no time limit.
        self.game_args = json.loads(settings.read_text(encoding="utf-8")).get("game_args", []) if name and settings.exists() else []


def create(name, *game_args):
    lab = Lab(name)
    if lab.root.exists():
        sys.exit(f"lab {name} already exists")
    lab.root.mkdir(parents=True)
    shutil.copytree(SOURCE_GAME, lab.game, ignore=shutil.ignore_patterns("bot_*", "crashes", "active_test.txt"))
    shutil.copytree(SOURCE_AI, lab.ai)
    if game_args:
        (lab.root / "lab.json").write_text(json.dumps({"game_args": list(game_args)}, indent=1), encoding="utf-8")
    lab.log.write_text(f"# Tuning log of lab {name}\n\n", encoding="utf-8")
    print("created", lab.root)


def merge(name):
    lab = Lab(name)
    for path in lab.ai.glob("*.json"):
        shutil.copyfile(path, SOURCE_AI / path.name)
    print("tables of", name, "copied into Resources")


if __name__ == "__main__":
    {"create": create, "merge": merge}[sys.argv[1]](*sys.argv[2:])
