#!/bin/sh
# Moves the debug data of release programs to separate files.
#
#   tools/split_debug.sh OBJCOPY DIR PROGRAM...
#
# For each PROGRAM it writes DIR/NAME.debug with the program's debug data, removes the debug data from the program,
# and puts the debug file's name and checksum in the program (.gnu_debuglink). The symbol table stays. OBJCOPY is
# objcopy for Linux programs and x86_64-w64-mingw32-objcopy for Windows programs.
set -e
objcopy=$1
dir=$2
shift 2
mkdir -p "$dir"
for f in "$@"; do
    debug="$dir/$(basename "$f").debug"
    "$objcopy" --only-keep-debug "$f" "$debug"
    "$objcopy" --strip-debug "$f"
    "$objcopy" --add-gnu-debuglink="$debug" "$f"
done
