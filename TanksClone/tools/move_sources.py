#!/usr/bin/env python3
"""Moves source files with `git mv` and rewrites every #include that points at them.

Usage:  python tools/move_sources.py moves.txt [--dry-run]
moves.txt: one move per line, paths relative to Classes/, "old new" (e.g. "model/Log.h model/base/Log.h").
        A "dir:" line "old_dir/ new_dir/" moves every .h/.cpp directly inside the directory.
Includes are fixed in Classes/ and proj.win32/ for both full paths and includes relative to the includer.
Then run: tools\verify.ps1 -Reconfigure (CMake globs and the vcxproj are regenerated).
"""
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CLASSES = os.path.join(ROOT, "Classes")
EXTRA_ROOTS = [os.path.join(ROOT, "proj.win32")]
INCLUDE = re.compile(r'(^\s*#\s*include\s+")([^"]+)(")', re.M)
SOURCE_EXT = (".h", ".cpp", ".hpp", ".inl", ".mm")


def load_moves(path):
    moves = {}
    for line in open(path, encoding="utf-8"):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        old, new = line.split()
        if old.endswith("/"):
            for name in sorted(os.listdir(os.path.join(CLASSES, old))):
                if name.endswith(SOURCE_EXT):
                    moves[old + name] = new + name
        else:
            moves[old] = new
    return moves


def rewrite(path, base_dir, moves):
    raw = open(path, "rb").read()
    bom = raw[:3] == b"\xef\xbb\xbf"
    text = raw.decode("utf-8-sig")
    rel = os.path.relpath(path, base_dir).replace(os.sep, "/")

    def fix(match):
        target = match.group(2)
        if target in moves:
            return match.group(1) + moves[target] + match.group(3)
        relative = os.path.normpath(os.path.join(os.path.dirname(rel), target)).replace(os.sep, "/")
        if relative in moves and not os.path.exists(os.path.join(base_dir, target)):
            return match.group(1) + moves[relative] + match.group(3)
        return match.group(0)

    fixed = INCLUDE.sub(fix, text)
    if fixed != text:
        open(path, "wb").write((b"\xef\xbb\xbf" if bom else b"") + fixed.encode("utf-8"))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    moves = load_moves(sys.argv[1])
    if "--dry-run" in sys.argv:
        for old, new in moves.items():
            print(old, "->", new)
        return
    for base in [CLASSES] + EXTRA_ROOTS:
        for path in glob.glob(os.path.join(base, "**", "*"), recursive=True):
            if path.endswith(SOURCE_EXT):
                rewrite(path, CLASSES, moves)
    for old, new in moves.items():
        os.makedirs(os.path.dirname(os.path.join(CLASSES, new)), exist_ok=True)
        subprocess.check_call(["git", "mv", os.path.join(CLASSES, old), os.path.join(CLASSES, new)], cwd=ROOT)
    print("moved", len(moves), "files")


if __name__ == "__main__":
    main()
