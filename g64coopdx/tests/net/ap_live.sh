#!/bin/sh
# Runs the Archipelago client against a local Archipelago server (tests/net/ap_live.c). It generates a seed with two
# Glover PC slots, starts MultiServer.py twice (plain, and with TLS and a certificate made for the test), and runs
# build/tests/ap_live against both. It needs archipelago/test.sh's Archipelago in build/archipelago (make apworld)
# and openssl.
set -eu
cd "$(dirname "$0")/../.."
root=$PWD/build/archipelago
work=$PWD/build/tests/ap-live
py=$root/venv/bin/python
rm -rf "$work"
mkdir -p "$work/players" "$work/output"
for name in Alpha Beta; do
    sed "s/^name: .*/name: $name/" archipelago/seed/GloverPC.yaml > "$work/players/$name.yaml"
done
(cd "$root/ap" && yes "" | "$py" Generate.py --seed 7 --player_files_path "$work/players" --outputpath "$work/output" \
    > "$work/generate.log" 2>&1)
seed=$(ls "$work"/output/AP_*.zip)
openssl req -x509 -newkey rsa:2048 -nodes -days 1 -subj /CN=localhost -addext subjectAltName=DNS:localhost \
    -keyout "$work/key.pem" -out "$work/cert.pem" > /dev/null 2>&1
(cd "$root/ap" && "$py" MultiServer.py --host 127.0.0.1 --port 38291 --savefile "$work/plain.save" "$seed" \
    < /dev/null > "$work/server-plain.log" 2>&1) &
plain=$!
(cd "$root/ap" && "$py" MultiServer.py --host 127.0.0.1 --port 38292 --cert "$work/cert.pem" \
    --cert_key "$work/key.pem" --savefile "$work/tls.save" "$seed" < /dev/null > "$work/server-tls.log" 2>&1) &
tls=$!
trap 'kill $plain $tls 2>/dev/null || true' EXIT
sleep 8
G64_AP_CA_FILE="$work/cert.pem" build/tests/ap_live ws://localhost:38291 wss://localhost:38292
