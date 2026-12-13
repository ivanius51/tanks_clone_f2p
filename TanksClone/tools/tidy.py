"""clang-tidy over the game sources, with the checks of .clang-tidy.

Usage: python tools/tidy.py [file-or-folder ...] [--jobs N]
Needs build/cmake-clang-test/compile_commands.json (tools/build.ps1 -Configuration CMakeTest writes it).
Prints each finding once as "file:line:col: warning: text [check]". Exit code 1 when there are findings.
"""
import argparse
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATABASE = os.path.join(ROOT, "build", "cmake-clang-test", "compile_commands.json")
OUTPUT = os.path.join(ROOT, "build", "tidy")
FINDING = re.compile(r"^(.+?):(\d+):(\d+): (warning|error): (.*)$")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("targets", nargs="*", default=[os.path.join(ROOT, "Classes")])
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    args = parser.parse_args()
    tidy = shutil.which("clang-tidy") or r"C:\Program Files\LLVM\bin\clang-tidy.exe"
    if not os.path.exists(tidy):
        print("clang-tidy not found: install LLVM")
        return 2
    if not os.path.exists(DATABASE):
        print("no compile database: run tools\\build.ps1 -Configuration CMakeTest first")
        return 2

    with open(DATABASE, encoding="utf-8") as source:
        entries = json.load(source)
    # The build's precompiled header only loads in the exact MSVC toolset that made it; parse the headers instead.
    for entry in entries:
        entry["command"] = re.sub(r" /(?:Yu|Fp)\S+", "", entry["command"])
    os.makedirs(OUTPUT, exist_ok=True)
    with open(os.path.join(OUTPUT, "compile_commands.json"), "w", encoding="utf-8") as target:
        json.dump(entries, target)

    classes = os.path.normcase(os.path.join(ROOT, "Classes")) + os.sep
    wanted = [os.path.normcase(os.path.abspath(t)) for t in args.targets]
    files = []
    for entry in entries:
        path = os.path.normcase(os.path.abspath(entry["file"]))
        if path.startswith(classes) and not path.endswith("pch.cpp") and any(path == w or path.startswith(w + os.sep) for w in wanted):
            files.append(entry["file"])
    if not files:
        print("no source file of the compile database matches")
        return 2

    def check(path):
        result = subprocess.run([tidy, "-p", OUTPUT, "--quiet", path], capture_output=True, text=True, errors="replace", cwd=ROOT)
        return path, result.returncode, result.stdout

    seen = set()
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        for number, (path, code, output) in enumerate(pool.map(check, files), 1):
            found = False
            for line in output.splitlines():
                match = FINDING.match(line)
                if match:
                    found = True
                    if line not in seen:
                        seen.add(line)
                        print(line, flush=True)
            if code != 0 and not found:
                failed += 1
                print("FAILED " + os.path.relpath(path, ROOT))
            if number % 25 == 0:
                print("... %d of %d files" % (number, len(files)), flush=True)
    print("tidy: %d files, %d findings, %d failed" % (len(files), len(seen), failed))
    return 1 if seen or failed else 0


if __name__ == "__main__":
    sys.exit(main())
