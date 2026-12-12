#!/bin/sh
# Runs Wine with TMPDIR unset. The Makefile's WINE64 names this script.
#
# Debian's and Ubuntu's Wine 9 carry a patch (fixes/temporary-directory.patch) that puts wineserver's folder in
# /run/user/UID. Where that folder is missing, as in many containers, the patch takes TMPDIR from the environment
# and later frees it as if it had allocated it. Wine then aborts at its start with "free(): invalid pointer". Without
# TMPDIR, the patch uses /tmp.
#
# WINE_REAL names the Wine to run; without it, the script takes wine64, else wine, on PATH.
unset TMPDIR
wine=${WINE_REAL:-$(command -v wine64 || command -v wine)}
if [ -z "$wine" ]; then
    echo "tools/wine.sh: no wine64 or wine on PATH" >&2
    exit 127
fi
exec "$wine" "$@"
