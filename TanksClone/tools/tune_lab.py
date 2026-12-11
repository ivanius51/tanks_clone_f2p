"""A lab is an isolated place for one tuner (one model): its own copy of the game, AI tables, traces, history and log.

Usage: python tools/tune_lab.py create <name> [game switches...]   (copies the built game and the current tables into tune_labs/<name>;
                                                                   switches such as --mortal --no-time-limit go to every run of the lab)
       python tools/tune_lab.py merge <name>      (copies the lab's tables back into Resources, to keep a winner)
Pass --lab <name> to tune_run.py and tune_loop.py. Without --lab they work on the shared project tables as before.
"""
import json
import os
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LABS = ROOT / "tune_labs"
SOURCE_GAME = ROOT / "build/cmake-clang-test/bin/TanksClone"
SOURCE_AI = ROOT / "Resources/configs/ai"


DEFAULT_SEEDS = [1000 + 7919 * i for i in range(16)]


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
        config = json.loads(settings.read_text(encoding="utf-8-sig")) if name and settings.exists() else {}
        self.game_args = config.get("game_args", [])
        # "enemy" labs tune an ENEMY tank brain against a fixed player bot: the tables of the lab are composed into this preset file.
        self.objective = config.get("objective", "player")
        self.compose_preset = config.get("compose_preset", "")
        self.player_ai = self.root / "player_ai"
        # The seeds every level is played with (a level is won or lost differently per seed): seeds.json of the lab, else the default list.
        seeds_file = self.root / "seeds.json"
        self.seeds = json.loads(seeds_file.read_text(encoding="utf-8-sig"))["seeds"] if name and seeds_file.exists() else DEFAULT_SEEDS
        # "igpu" runs the game on the integrated GPU (keeps the RTX free for the local model), "rtx" on the discrete one, "" leaves Windows to choose.
        self.gpu = os.environ.get("TUNE_GPU") or config.get("gpu", "")

    def apply_gpu(self):
        """Windows per-app graphics preference (the same switch as Settings > Graphics): 1 = power saving (iGPU), 2 = high performance."""
        value = {"igpu": 1, "rtx": 2}.get(self.gpu)
        if value is None or sys.platform != "win32":
            return
        import winreg
        with winreg.CreateKey(winreg.HKEY_CURRENT_USER, r"Software\Microsoft\DirectX\UserGpuPreferences") as key:
            winreg.SetValueEx(key, str(self.exe.resolve()), 0, winreg.REG_SZ, f"GpuPreference={value};")


def create(name, *game_args):
    lab = Lab(name)
    if lab.root.exists():
        sys.exit(f"lab {name} already exists")
    lab.root.mkdir(parents=True)
    shutil.copytree(SOURCE_GAME, lab.game, ignore=shutil.ignore_patterns("bot_2*", "crashes", "active_test.txt"))
    shutil.copytree(SOURCE_AI, lab.ai)
    if game_args:
        (lab.root / "lab.json").write_text(json.dumps({"game_args": list(game_args)}, indent=1), encoding="utf-8")
    lab.log.write_text(f"# Tuning log of lab {name}\n\n", encoding="utf-8")
    print("created", lab.root)


PRESET_KEYS = {"player_bot_utility.json": "utility", "player_bot_move.json": "move", "player_bot_ability.json": "ability", "player_bot_weapon.json": "weapon",
               "player_bot_escape.json": "escape", "player_bot_target.json": "target", "player_bot_pickup.json": "pickup"}


def create_enemy(name, player_tables, enemy_type="Basic"):
    """A lab that tunes the ENEMY: enemy_type tanks are driven by a bot preset (the lab's ai/ tables), the player bot plays with the fixed tables in player_ai/ (a folder of player_bot_*.json)."""
    create(name, "--mortal", "--no-time-limit")
    lab = Lab(name)
    shutil.copytree(player_tables, lab.player_ai)
    preset_name = "bot_shield_tank.json"  # an existing registered preset id; the lab's copy of the file is replaced by the composed tables
    preset = json.loads((lab.game / "Resources/configs/ai" / preset_name).read_text(encoding="utf-8"))
    for file, key in PRESET_KEYS.items():
        (lab.ai / file).write_text(json.dumps(preset.get(key, {"actions": []}), indent="\t") + "\n", encoding="utf-8")
    tank = lab.game / "Resources/configs/objects/movables/tanks/enemies" / f"{enemy_type}.json"
    text = tank.read_text(encoding="utf-8")
    text = text.replace('"ai": "Wander"', '"ai": "Bot", "bot_preset": "cfg.ai.bot_shield_tank"').replace('"ai": "Hunter"', '"ai": "Bot", "bot_preset": "cfg.ai.bot_shield_tank"')
    tank.write_text(text, encoding="utf-8")
    (lab.root / "lab.json").write_text(json.dumps({"game_args": ["--mortal", "--no-time-limit"], "objective": "enemy", "compose_preset": preset_name}, indent=1), encoding="utf-8")
    print("enemy lab", name, ": tanks of type", enemy_type, "are bot driven; tune with --lab", name)


def merge(name):
    lab = Lab(name)
    for path in lab.ai.glob("*.json"):
        shutil.copyfile(path, SOURCE_AI / path.name)
    print("tables of", name, "copied into Resources")


def reseed(name, count=16):
    """New random seeds for the lab (swap them now and then, so the tables do not learn 16 particular games). Old results do not compare with the new ones."""
    import random
    seeds = random.sample(range(1000, 10 ** 6), int(count))
    (Lab(name).root / "seeds.json").write_text(json.dumps({"seeds": seeds}), encoding="utf-8")
    print("seeds of", name, ":", seeds)


def refresh(name):
    """Brings the lab's game copy up to the current build (exe, data, engine files) and keeps its own tables, traces and history."""
    lab = Lab(name)
    resources = lab.game / "Resources"
    if resources.exists():
        shutil.rmtree(resources)
    shutil.copytree(SOURCE_GAME, lab.game, dirs_exist_ok=True, ignore=shutil.ignore_patterns("bot_2*", "crashes", "active_test.txt"))
    if lab.compose_preset:
        tank = lab.game / "Resources/configs/objects/movables/tanks/enemies" / "Basic.json"
        text = tank.read_text(encoding="utf-8")
        text = text.replace('"ai": "Wander"', '"ai": "Bot", "bot_preset": "cfg.ai.bot_shield_tank"').replace('"ai": "Hunter"', '"ai": "Bot", "bot_preset": "cfg.ai.bot_shield_tank"')
        tank.write_text(text, encoding="utf-8")
    print("game copy of", name, "refreshed from the current build")


if __name__ == "__main__":
    {"create": create, "merge": merge, "create_enemy": create_enemy, "refresh": refresh, "reseed": reseed}[sys.argv[1]](*sys.argv[2:])
