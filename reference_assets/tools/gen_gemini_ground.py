"""Generate art_ref/ground images from PROMPTS.md with the Gemini image API.

The API key is read from the GEMINI_API_KEY environment variable only; it is never written anywhere.

Usage: py -3 gen_gemini_ground.py dirt_ground dirt_junk_small [--model gemini-2.5-flash-image] [--force]
Names are the `<name>.png` headings of PROMPTS.md. Existing files are skipped unless --force.
"""
import argparse
import base64
import json
import os
import re
import sys
import urllib.error
import urllib.request

GROUND = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art_ref", "ground")


def read_prompts():
    text = open(os.path.join(GROUND, "PROMPTS.md"), encoding="utf-8").read()
    return {m.group(1): m.group(2).strip() for m in re.finditer(r"`(\w+)\.png`\s*```text\n(.*?)\n```", text, re.S)}


def generate(key, model, prompt):
    url = "https://generativelanguage.googleapis.com/v1beta/models/%s:generateContent" % model
    body = json.dumps({"contents": [{"parts": [{"text": prompt}]}]}).encode()
    req = urllib.request.Request(url, body, {"Content-Type": "application/json", "x-goog-api-key": key})
    with urllib.request.urlopen(req, timeout=180) as resp:
        data = json.load(resp)
    for part in data["candidates"][0]["content"]["parts"]:
        inline = part.get("inlineData") or part.get("inline_data")
        if inline:
            return base64.b64decode(inline["data"])
    raise RuntimeError("no image in response: %s" % json.dumps(data)[:300])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("names", nargs="+")
    ap.add_argument("--model", default="gemini-2.5-flash-image")
    ap.add_argument("--force", action="store_true")
    o = ap.parse_args()
    key = os.environ.get("GEMINI_API_KEY")
    if not key:
        sys.exit("GEMINI_API_KEY is not set")
    prompts = read_prompts()
    for name in o.names:
        path = os.path.join(GROUND, name + ".png")
        if name not in prompts:
            print("no prompt:", name)
            continue
        if os.path.exists(path) and not o.force:
            print("skip (exists):", name)
            continue
        try:
            png = generate(key, o.model, prompts[name])
        except urllib.error.HTTPError as e:
            print("FAILED", name, e.code, e.read().decode()[:300])
            continue
        open(path, "wb").write(png)
        print("saved", path, len(png))


if __name__ == "__main__":
    main()
