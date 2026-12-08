"""Fails when a layer that must stay engine independent names the engine (run by verify.ps1).

Model, view model, ports, core, game rules and services (but the PENDING ones) may not use cocos2d types or include engine headers; comments are ignored.
core/ may still include our own platform/cocos adapters: it is where they are wired together.

Usage: python tools/check_engine_free.py
"""
import pathlib
import re
import sys

LAYERS = ("model", "viewmodel", "ports", "core", "game", "services")
# services that still use the engine; remove each one here as it moves off
PENDING = {"AtlasResource", "DisplaySettings", "ResourceManager"}
ENGINE = re.compile(r'cocos2d\b|#include\s+["<](2d|base|math|renderer|audio|extensions|ui/UI|platform/CC)')
COMMENT = re.compile(r'//[^\n]*|/\*.*?\*/', re.S)


def main():
    classes = pathlib.Path(__file__).resolve().parent.parent / "Classes"
    bad = []
    for layer in LAYERS:
        for path in sorted((classes / layer).rglob("*")):
            if path.suffix not in (".h", ".cpp") or (layer == "services" and path.stem in PENDING):
                continue
            text = path.read_text(encoding="utf-8-sig", errors="replace")
            # keep the line numbers while the comments go
            code = COMMENT.sub(lambda match: "\n" * match.group().count("\n"), text)
            bad += [f"{path.relative_to(classes)}:{number}: {line.strip()}"
                    for number, line in enumerate(code.split("\n"), 1) if ENGINE.search(line)]
    if bad:
        print("engine code in an engine independent layer:\n  " + "\n  ".join(bad))
        sys.exit(1)
    print("engine independent layers: ok")


if __name__ == "__main__":
    main()
