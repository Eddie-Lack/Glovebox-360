#!/usr/bin/env python3
"""Checks weemitt/third_party/lua against Lua's release archive.

It downloads the archive that weemitt/third_party/lua/README.md names, checks its SHA-256, and compares each file
here with the archive's src/ copy. The two files with g64coopdx's changes (llimits.h and luaconf.h) are compared
after those changes are taken out. It needs the network. CI runs it.

  python3 tools/check_lua.py              # download the archive
  python3 tools/check_lua.py --archive F  # use an archive already downloaded
"""

import argparse
import hashlib
import io
import pathlib
import re
import sys
import tarfile
import urllib.request

LUA = pathlib.Path(__file__).resolve().parent.parent / "weemitt" / "third_party" / "lua"


def readme_source():
    """The archive's address and SHA-256, as README.md gives them."""
    text = (LUA / "README.md").read_text()
    url = re.search(r"^- Source: (https://www\.lua\.org/ftp/lua-[0-9.]+\.tar\.gz)$", text, re.M)
    sha = re.search(r"`([0-9a-f]{64})`", text)
    if not url or not sha:
        sys.exit("check_lua: README.md names no source or SHA-256")
    return url.group(1), sha.group(1)


def unpatch(name, text):
    """The file without g64coopdx's changes. Each change must be found once."""
    if name == "llimits.h":
        before = text
        text = re.sub(r"/\* g64coopdx: [^\n]*\*/\n#if !defined\(point2uint\)\n(#define point2uint[^\n]*\n)#endif\n",
                      r"\1", text)
        if text == before:
            sys.exit("check_lua: llimits.h lacks the guard around point2uint")
    elif name == "luaconf.h":
        old = "#if !defined(LUA_USE_C89) && !defined(G64_LUA_OWN_STRX2NUMBER)  /* g64coopdx */"
        if text.count(old) != 1:
            sys.exit("check_lua: luaconf.h lacks G64_LUA_OWN_STRX2NUMBER")
        text = text.replace(old, "#if !defined(LUA_USE_C89)")
    return text


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--archive", help="the release archive, already downloaded")
    args = ap.parse_args()
    url, want = readme_source()
    if args.archive:
        data = pathlib.Path(args.archive).read_bytes()
    else:
        with urllib.request.urlopen(url, timeout=60) as r:
            data = r.read()
    got = hashlib.sha256(data).hexdigest()
    if got != want:
        sys.exit(f"check_lua: the archive's SHA-256 is {got}, README.md gives {want}")
    top = url.rsplit("/", 1)[1][:-len(".tar.gz")]
    files = {}
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as tar:
        for m in tar.getmembers():
            prefix = top + "/src/"
            if m.isfile() and m.name.startswith(prefix) and "/" not in m.name[len(prefix):]:
                files[m.name[len(prefix):]] = tar.extractfile(m).read().decode("latin-1")
    bad = 0
    for path in sorted(LUA.iterdir()):
        if path.name == "README.md":
            continue
        if path.name not in files:
            print(f"check_lua: {path.name} is not in the archive")
            bad += 1
            continue
        if unpatch(path.name, path.read_text(encoding="latin-1")) != files[path.name]:
            print(f"check_lua: {path.name} differs from the archive")
            bad += 1
    if bad:
        sys.exit(1)
    print(f"check_lua: {top}: the SHA-256 and every file match")


if __name__ == "__main__":
    main()
