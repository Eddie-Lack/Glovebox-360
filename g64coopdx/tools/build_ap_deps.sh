#!/bin/sh
# Builds the libraries of the Archipelago client (docs/archipelago.md, "The network library") as static libraries:
# mbedTLS (TLS) and zlib (the WebSocket's compression). It builds them for 64-bit Linux and for 64-bit Windows with
# MinGW, into weemitt/deps/ap-linux64 and weemitt/deps/ap-mingw64 (include/ and lib/ in each).
#
#   tools/build_ap_deps.sh [linux64|mingw64]
#
# Without a target it builds both.
# The sources are the official repositories at one tag each, checked against the tag's commit. mbedTLS is under the
# Apache License 2.0 and zlib under the zlib license (THIRD_PARTY_NOTICES.md). Needs git, make, python3, gcc and the
# 64-bit MinGW compiler (Debian/Ubuntu: mingw-w64).
set -e
cd "$(dirname "$0")/.."
MBEDTLS_TAG=v3.6.8
MBEDTLS_COMMIT=82e69999f91126589a28b70dd75b69fbcabe2711
ZLIB_TAG=v1.3.2
ZLIB_COMMIT=da607da739fa6047df13e66a2af6b8bec7c2a498
DEPS=weemitt/deps
mkdir -p $DEPS

fetch() { # url tag commit dir
    [ -d "$4" ] || git clone -q --depth 1 --branch "$2" "$1" "$4"
    if [ "$(git -C "$4" rev-parse HEAD)" != "$3" ]; then
        echo "$4 is not $1 at $2 ($3)" >&2
        exit 1
    fi
}
fetch https://github.com/Mbed-TLS/mbedtls.git $MBEDTLS_TAG $MBEDTLS_COMMIT $DEPS/mbedtls-src
# The release's generated sources need the framework's scripts.
git -C $DEPS/mbedtls-src submodule update -q --init --depth 1 framework
fetch https://github.com/madler/zlib.git $ZLIB_TAG $ZLIB_COMMIT $DEPS/zlib-src

build() { # name cc ar extra-make-args
    out=$DEPS/ap-$1
    work=$DEPS/ap-$1-build
    rm -rf "$work"
    mkdir -p "$work" "$out/include" "$out/lib"
    cp -r $DEPS/mbedtls-src "$work/mbedtls"
    cp -r $DEPS/zlib-src "$work/zlib"
    # The copy may hold objects of another build.
    make -s -C "$work/mbedtls" clean >/dev/null
    make -s -C "$work/mbedtls" lib -j4 CC="$2" AR="$3" $4 CFLAGS="-O2 -fPIC"
    cp "$work"/mbedtls/library/libmbedtls.a "$work"/mbedtls/library/libmbedx509.a \
        "$work"/mbedtls/library/libmbedcrypto.a "$out/lib/"
    cp -r "$work"/mbedtls/include/mbedtls "$work"/mbedtls/include/psa "$out/include/"
    # zlib's own Makefile needs its configure; the library is these files.
    (cd "$work/zlib" && for f in adler32 crc32 deflate infback inffast inflate inftrees trees zutil compress uncompr; do
        $2 -O2 -fPIC -c $f.c -o $f.o
    done && $3 rcs libz.a *.o)
    cp "$work/zlib/libz.a" "$out/lib/"
    cp "$work/zlib/zlib.h" "$work/zlib/zconf.h" "$out/include/"
    rm -rf "$work"
}
case "${1:-all}" in
    linux64) build linux64 gcc ar "" ;;
    mingw64) build mingw64 x86_64-w64-mingw32-gcc x86_64-w64-mingw32-ar "WINDOWS_BUILD=1" ;;
    all)
        build linux64 gcc ar ""
        build mingw64 x86_64-w64-mingw32-gcc x86_64-w64-mingw32-ar "WINDOWS_BUILD=1"
        ;;
    *) echo "usage: $0 [linux64|mingw64]" >&2; exit 2 ;;
esac
echo "The Archipelago client's libraries are in $DEPS/ap-linux64 and $DEPS/ap-mingw64 (mbedTLS $MBEDTLS_TAG, zlib $ZLIB_TAG)"
