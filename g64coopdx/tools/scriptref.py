#!/usr/bin/env python3
"""A check of the script calls in weemitt/src/port/g64lua.c. It exits with 1 while a call of the table `game` has no
comment above its C function, or while tools/script-api.txt doesn't list each call in one version.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
SOURCE = os.path.join(ROOT, "weemitt", "src", "port", "g64lua.c")
VERSIONS = os.path.join(HERE, "script-api.txt")
PACK = os.path.join(ROOT, "src", "client", "pack.h")

# The tables of calls.
TABLES = ["api", "rules_api", "hide_api", "chaosApi", "hunterApi", "hoopsApi", "podApi"]


def comment_before(text, at):
    """The comment that ends just before offset at, as plain text, or None. Declarations of the game's functions
    between the comment and the call are passed over."""
    head = text[:at].rstrip()
    while head.endswith(");") and "\n" in head and not head[head.rfind("\n") + 1:].lstrip().startswith(("/*", "*")):
        head = head[:head.rfind("\n")].rstrip()
    if not head.endswith("*/"):
        return None
    start = head.rfind("/*")
    if start < 0:
        return None
    body = head[start + 2:-2]
    lines = [line.strip() for line in body.split("\n")]
    return " ".join(line for line in lines if line)


def functions(text):
    """Each C function of the form static int NAME(lua_State *L), with the comment above it."""
    out = {}
    for m in re.finditer(r"^static int (\w+)\(lua_State \*L\) \{", text, re.M):
        out[m.group(1)] = comment_before(text, m.start())
    return out


def table(text, name):
    m = re.search(r"static const luaL_Reg %s\[\] = \{(.*?)\};" % re.escape(name), text, re.S)
    if not m:
        sys.exit("scriptref: no table %s in %s" % (name, SOURCE))
    return re.findall(r'\{"(\w+)",\s*(\w+)\}', m.group(1))


def define(text, name):
    m = re.search(r"^#define %s (.+)$" % re.escape(name), text, re.M)
    if not m:
        sys.exit("scriptref: no #define %s in %s" % (name, SOURCE))
    return m.group(1).strip()


def number(expr):
    """The value of a #define of whole numbers, shifts and products."""
    if not re.fullmatch(r"[0-9u()<>*+ \-]+", expr):
        sys.exit("scriptref: can't read the number %s" % expr)
    return eval(expr.replace("u", ""))


def versions(calls):
    """Each version's calls from script-api.txt, and what is wrong with the list: a call of the code in no version, a
    name that is no call, a call listed twice, or a highest version that isn't the game's own (G64_PACK_API)."""
    by, wrong, seen = {}, [], set()
    with open(VERSIONS) as f:
        for line in f:
            words = line.split()
            if not words or words[0].startswith("#"):
                continue
            for call in words[1:]:
                if call in seen:
                    wrong.append("%s is listed twice" % call)
                seen.add(call)
                by.setdefault(int(words[0]), []).append(call)
    wrong += ["game.%s is in no version" % c for c in calls if c not in seen]
    wrong += ["%s is no call of the game" % c for c in sorted(seen) if c not in calls]
    with open(PACK) as f:
        api = number(define(f.read(), "G64_PACK_API"))
    if not by or max(by) != api:
        wrong.append("the highest version isn't G64_PACK_API (%d)" % api)
    return by, api, wrong


def check():
    with open(SOURCE) as f:
        text = f.read()
    funcs = functions(text)
    missing, seen = [], set()
    for name in TABLES:
        for call, func in table(text, name):
            if call in seen:
                continue
            seen.add(call)
            if not funcs.get(func):
                missing.append(call)
    _, _, wrong = versions(sorted(seen))
    return missing, wrong


def main():
    missing, wrong = check()
    if missing:
        print("scriptref: calls without a comment in g64lua.c: %s" % ", ".join(missing))
    for w in wrong:
        print("scriptref: tools/script-api.txt: %s" % w)
    if not missing and not wrong:
        print("scriptref: every call has its comment and its version")
    sys.exit(0 if not missing and not wrong else 1)


if __name__ == "__main__":
    main()
