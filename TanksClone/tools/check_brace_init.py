"""Fails on a declaration initialized with "=" where the code style wants braces: "int X = 1;" -> "int X{ 1 };".

Usage: python tools/check_brace_init.py [file-or-folder ...]
A text check: clang-tidy has no rule for this. Comments and string literals (shader sources) are not looked at, and a
value that holds a ";" of its own (a lambda body) is let through, as are "using" aliases and "auto X = { ... }".
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DECLARATION = re.compile(
    r"^([ \t]*(?:const\s+|constexpr\s+|static\s+)?(?!return\b|else\b)[a-zA-Z_]\w*(?:::[a-zA-Z_]\w*)*(?:<[^<>]+>)?[ \t*&]+)"
    r"\b([a-zA-Z_]\w*)[ \t]*=[ \t]*([^;]+);", re.M)
# In one pass, so a comment marker inside a string (or a quote inside a comment) is not taken for one.
NOT_CODE = re.compile(
    r'R"(?P<tag>[^()\\ \n]*)\((?:.|\n)*?\)(?P=tag)"|/\*(?:.|\n)*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"'
    r"|(?<![0-9A-Za-z_])'(?:\\.|[^'\\\n])+'")
NOT_A_TYPE = {"using", "namespace", "operator", "template", "typedef", "delete", "case", "goto", "throw", "co_return", "co_yield", "new", "return", "else", "concept"}


def blank(match):
    """Same length and line breaks, so offsets still point into the source."""
    text = match.group(0)
    if text.startswith(("//", "/*")):
        return re.sub(r"[^\n]", " ", text)
    return '"' + re.sub(r"[^\n]", "_", text[1:-1]) + '"'


def outside_brackets(value):
    """The characters of the value outside every bracket; None when the brackets do not pair up."""
    depth, outside = 0, []
    for char in value:
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth -= 1
            if depth < 0:
                return None
        elif depth == 0:
            outside.append(char)
    return "".join(outside) if depth == 0 else None


def check_text(code):
    """(line, column, name) of every declaration that should use braces."""
    blanked = NOT_CODE.sub(blank, code)
    for match in DECLARATION.finditer(blanked):
        head, name, value = match.groups()
        words = set(re.findall(r"[A-Za-z_]\w*", head))
        outside = outside_brackets(value.strip())
        if words & NOT_A_TYPE or name in ("operator", "override", "final", "noexcept") or outside is None:
            continue  # the names: a pure virtual wrapped before "const override = 0"
        if blanked[:match.start()].rstrip().endswith((",", "<", "(")):
            continue  # a default in a template or parameter list, not a declaration
        if re.search(r",\s*\**&?\s*[A-Za-z_]\w*\s*=", outside):
            continue  # several declarators
        if "auto" in words and value.strip().startswith("{"):
            continue  # braces would no longer make an initializer_list
        yield code.count("\n", 0, match.start(2)) + 1, match.start(2) - code.rfind("\n", 0, match.start(2)), name


def find(targets=None):
    files = []
    for target in targets or [os.path.join(ROOT, "Classes")]:
        if os.path.isfile(target):
            files.append(target)
        for folder, _, names in os.walk(target):
            files += [os.path.join(folder, n) for n in names if n.endswith((".cpp", ".h"))]
    found = []
    for path in sorted(files):
        with open(path, encoding="utf-8-sig", errors="replace") as source:
            code = source.read()
        found += ["%s(%d,%d): error: initialize '%s' with braces, not '='" % (os.path.abspath(path), line, column, name)
                  for line, column, name in check_text(code)]
    return found


if __name__ == "__main__":
    problems = find(sys.argv[1:])
    for problem in problems:
        print(problem)
    sys.exit(1 if problems else 0)
