#!/usr/bin/env python3
"""Removes the space inside the parentheses of control statements: "if ( a )" -> "if (a)".

Covers if, else if, if constexpr, for, while, switch and catch. Usage: strip_paren_spaces.py [--check] [paths...]
(default path: Classes). With --check nothing is written and the exit code is 1 when a file would change.
"""
import os
import re
import sys

KEYWORD = re.compile(r'\b(?:if(?:\s+constexpr)?|for|while|switch|catch)\s*\(')


def skip_literal(text, index):
    quote = text[index]
    index += 1
    while index < len(text) and text[index] != quote:
        index += 2 if text[index] == chr(92) else 1
    return index + 1


def find_close(text, open_index):
    depth = 0
    index = open_index
    while index < len(text):
        char = text[index]
        if char in '"\'':
            index = skip_literal(text, index)
            continue
        if char == '(':
            depth += 1
        elif char == ')':
            depth -= 1
            if depth == 0:
                return index
        index += 1
    return -1


def fix(text):
    out = []
    position = 0
    for match in KEYWORD.finditer(text):
        if match.start() < position:
            continue
        open_index = match.end() - 1
        close_index = find_close(text, open_index)
        if close_index < 0:
            continue
        inner = text[open_index + 1:close_index]
        stripped = inner
        if stripped.startswith(' ') and not stripped.startswith('  '):
            stripped = stripped[1:]
        if stripped.endswith(' ') and not stripped.endswith('  ') and not stripped.endswith('\t '):
            stripped = stripped[:-1]
        out.append(text[position:open_index + 1])
        out.append(stripped)
        position = close_index
    out.append(text[position:])
    return ''.join(out)


def main():
    args = [a for a in sys.argv[1:] if a != '--check']
    check = '--check' in sys.argv
    changed = 0
    for root in args or ['Classes']:
        paths = [root] if os.path.isfile(root) else [os.path.join(d, f) for d, _, fs in os.walk(root) for f in fs]
        for path in paths:
            if not path.endswith(('.cpp', '.h', '.inl')):
                continue
            raw = open(path, 'rb').read()
            text = raw.decode('utf-8-sig')
            bom = raw.startswith(b'\xef\xbb\xbf')
            new = fix(text)
            if new != text:
                changed += 1
                if not check:
                    open(path, 'w', encoding='utf-8-sig' if bom else 'utf-8', newline='').write(new)
    print('%d file(s) %s' % (changed, 'would change' if check else 'changed'))
    return 1 if check and changed else 0


if __name__ == '__main__':
    sys.exit(main())
