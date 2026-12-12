#!/bin/sh
# Runs Archipelago's tests on the Glover PC world, generates a seed from seed/GloverPC.yaml, and builds
# build/glover_pc.apworld with Archipelago's own "Build APWorlds".
# It needs Python 3.12 or 3.13 and git. It works in build/archipelago.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)/build/archipelago
ap_commit=65306883b543ed50db69d35432d21c59d73a00be
python=${PYTHON:-python3.12}

mkdir -p "$root"
if [ ! -d "$root/ap/.git" ]; then
    git clone --filter=blob:none https://github.com/ArchipelagoMW/Archipelago "$root/ap"
fi
git -C "$root/ap" checkout -q "$ap_commit"
if [ ! -x "$root/venv/bin/python" ]; then
    "$python" -m venv "$root/venv"
    "$root/venv/bin/pip" install -q -r "$root/ap/requirements.txt" pytest pytest-subtests "setuptools<81"
fi
ln -sfn "$here/glover_pc" "$root/ap/worlds/glover_pc"
cd "$root/ap"
AP_TEST_WORLDS=glover_pc "$root/venv/bin/python" -m pytest -q test/general worlds/glover_pc/test
mkdir -p "$root/players"
cp "$here/seed/GloverPC.yaml" "$root/players/"
yes "" | "$root/venv/bin/python" Generate.py --seed 12345 --player_files_path "$root/players" \
    --outputpath "$root/output"
"$root/venv/bin/python" Launcher.py "Build APWorlds" -- "Glover PC" < /dev/null > "$root/build-apworld.log" 2>&1
cp "$root/ap/build/apworlds/glover_pc.apworld" "$here/../build/glover_pc.apworld"
echo "The world is build/glover_pc.apworld"
