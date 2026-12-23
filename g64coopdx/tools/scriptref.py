#!/usr/bin/env python3
"""The script reference, made from the game's own code: every call of the table `game`, with the comment that stands
above its C function in weemitt/src/port/g64lua.c, the calls a hook may make, the events and hooks a script may
define, the parts of Lua's libraries that are left out, and the limits. The output is docs/script-reference.md.

    tools/scriptref.py                 writes docs/script-reference.md
    tools/scriptref.py --check         exits with 1 when docs/script-reference.md isn't what the code gives

The comment above a call is the reference's text, so a change to a call and to its comment go together. A call with
no comment is listed with a note, and --check fails while any call has none.
"""
import argparse
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
SOURCE = os.path.join(ROOT, "weemitt", "src", "port", "g64lua.c")
GAME = os.path.join(ROOT, "weemitt", "src", "game")
OUT = os.path.join(ROOT, "docs", "script-reference.md")
VERSIONS = os.path.join(HERE, "script-api.txt")
PACK = os.path.join(ROOT, "src", "client", "pack.h")

# The tables of calls, in the order the reference shows them, with a title for each.
TABLES = [
    ("api", "The game"),
    ("rules_api", "Extra game modes: lines, balls and rules"),
    ("hide_api", "Hide-and-seek modes"),
    ("chaosApi", "The map's scale, Chaos and the other extra modes"),
    ("hunterApi", "The hunter"),
    ("hoopsApi", "Basketball"),
    ("podApi", "Pod racing"),
]

NO_TEXT = "(The code has no comment for this call yet.)"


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


def strings(text, name):
    m = re.search(r"%s\[\] = \{(.*?)\};" % re.escape(name), text, re.S)
    if not m:
        sys.exit("scriptref: no list %s in %s" % (name, SOURCE))
    return re.findall(r'"(\w+)"', m.group(1))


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


def hooks():
    names = set()
    for n in sorted(os.listdir(GAME)):
        if n.endswith(".c"):
            with open(os.path.join(GAME, n), errors="replace") as f:
                names.update(re.findall(r'G64LuaBefore\("(\w+)"', f.read()))
    return sorted(names)


def make():
    with open(SOURCE) as f:
        text = f.read()
    funcs = functions(text)
    missing = []
    out = []
    w = out.append
    w("# The script reference")
    w("")
    w("This page is made from the game's code by `tools/scriptref.py` (`make scriptref`). Don't change it by hand: "
      "change the comment above the call in `weemitt/src/port/g64lua.c`, then run `make scriptref`. `make test` "
      "checks that the page and the code agree.")
    w("")
    w("[scripts.md](scripts.md) says how a script runs, with examples. This page lists what a script may call and "
      "define.")
    w("")
    hook_calls = strings(text, "hookCalls")
    w("## Calls")
    w("")
    w("Every call is a field of the table `game`. A call marked *hook* may be made inside a hook too.")
    w("")
    seen = set()
    for name, title in TABLES:
        entries = table(text, name)
        w("### %s" % title)
        w("")
        for call, func in entries:
            if call in seen:
                continue
            seen.add(call)
            body = funcs.get(func)
            if not body:
                missing.append(call)
                body = NO_TEXT
            mark = " *hook*" if call in hook_calls else ""
            w("- **`game.%s`**%s: %s" % (call, mark, body))
        w("")
    by, api, wrong = versions(sorted(seen))
    w("### The calls' version")
    w("")
    w("This game has version %d of the calls. A pack names the version it was made for with `api=` in its "
      "`pack.txt`, and a game with a lower version refuses the pack. Version 1 is every call that is not listed here."
      % api)
    w("")
    for v in sorted(by):
        if v > 1:
            w("- Version %d: %s." % (v, ", ".join("`game.%s`" % c for c in by[v])))
    w("")
    w("### Lua's own math")
    w("")
    w("`math.sin` and `math.cos` are the game's own, the same on every machine. The other calls of `math` that are "
      "left out are listed below.")
    w("")
    w("## Functions a script defines")
    w("")
    events = strings(text, "eventName")
    calls = sorted(set(re.findall(r'call_event\(L, "(\w+)"', text)) |
                   set(re.findall(r'call_numbers\(L, "(\w+)"', text)) | set(events) |
                   set(re.findall(r'lua_pushstring\(L, "(on_\w+)"\)', text)))
    w("The game calls these when the script has them:")
    w("")
    for e in calls:
        w("- `%s`" % e)
    w("")
    w("The names that `on_action` gives: %s." % ", ".join("`%s`" % a for a in strings(text, "actionName")))
    w("")
    w("The hooks, which run inside the game's step and may stop or change an action: %s." %
      ", ".join("`%s`" % h for h in hooks()))
    w("")
    w("## Left out of Lua's libraries")
    w("")
    w("- The basic functions: %s." % ", ".join("`%s`" % n for n in strings(text, "base_out")))
    w("- `math`: %s." % ", ".join("`%s`" % n for n in strings(text, "math_out") if n not in ("sin", "cos")))
    w("- `string`: %s." % ", ".join("`%s`" % n for n in strings(text, "string_out")))
    w("- `table.move`.")
    w("")
    w("## Limits")
    w("")
    scripts = number(define(text, "G64_LUA_SCRIPTS"))
    w("- Scripts in one game: %d, one for each pack of the session. Each gets an equal share of the limits below." %
      scripts)
    w("- Work in one frame's call: %d units. In the hooks of one frame: %d. In the first run: %d." %
      (number(define(text, "CALL_BUDGET")), number(define(text, "HOOK_BUDGET")), number(define(text, "LOAD_BUDGET"))))
    w("- A call of a function costs %d units, and a step of Lua 1." % number(define(text, "CALL_COST")))
    with open(os.path.join(ROOT, "weemitt", "src", "port", "g64lua_conf.h")) as f:
        conf = f.read()
    w("- Memory: %d bytes." % number(define(conf, "G64_LUA_ARENA")))
    w("- Events a script hears of in one frame: %d." % number(define(text, "EVENT_MAX")))
    w("- Requests to add to the session's values in one frame: %d." % number(define(text, "REQUEST_MAX")))
    with open(os.path.join(ROOT, "weemitt", "src", "port", "g64hud.h")) as f:
        hud = f.read()
    w("- Items on the screens: %d, each text up to %d characters." %
      (number(define(hud, "G64_HUD_MAX")), number(define(hud, "G64_HUD_TEXT"))))
    w("")
    return "\n".join(out), missing, wrong


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    text, missing, wrong = make()
    if args.check:
        try:
            with open(OUT) as f:
                now = f.read()
        except OSError:
            now = None
        ok = now == text
        if not ok:
            print("scriptref: docs/script-reference.md doesn't match the code. Run make scriptref.")
        if missing:
            print("scriptref: calls without a comment in g64lua.c: %s" % ", ".join(missing))
        for w in wrong:
            print("scriptref: tools/script-api.txt: %s" % w)
        if ok and not missing and not wrong:
            print("scriptref: docs/script-reference.md matches the code")
        sys.exit(0 if ok and not missing and not wrong else 1)
    with open(OUT, "w", newline="\n") as f:
        f.write(text)
    print("scriptref: wrote docs/script-reference.md: %s" % (
        "every call has its comment" if not missing else "%d calls without a comment: %s" %
        (len(missing), ", ".join(missing))))


if __name__ == "__main__":
    main()
