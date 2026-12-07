#!/bin/sh
# Builds the Khronos OpenXR loader for 64-bit Windows with MinGW: weemitt/deps/openxr-mingw/openxr_loader.dll. The
# Windows program loads it at run time for --vr (docs/vr.md); the release ships it next to the program.
#
#   tools/build_openxr_loader.sh
#
# The source is the official OpenXR SDK at one tag, checked against its commit. The loader is under the Apache
# License 2.0; its LICENSE goes next to the DLL. Needs git, cmake, ninja, python3 and the 64-bit MinGW compiler
# (Debian/Ubuntu: mingw-w64 cmake ninja-build).
set -e
cd "$(dirname "$0")/.."
TAG=release-1.1.65
COMMIT=24a1f2b92d212501a2b1b8d30ffd53abf55fcfa8
SRC=weemitt/deps/OpenXR-SDK-src
BUILDDIR=weemitt/deps/OpenXR-SDK-build
OUT=weemitt/deps/openxr-mingw
HOST=x86_64-w64-mingw32
mkdir -p weemitt/deps
[ -d $SRC ] || git clone -q --depth 1 --branch $TAG https://github.com/KhronosGroup/OpenXR-SDK.git $SRC
if [ "$(git -C $SRC rev-parse HEAD)" != "$COMMIT" ]; then
    echo "$SRC is not OpenXR SDK $TAG ($COMMIT)" >&2
    exit 1
fi
cat > weemitt/deps/mingw-openxr.cmake <<EOT
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER $HOST-gcc)
set(CMAKE_CXX_COMPILER $HOST-g++)
set(CMAKE_RC_COMPILER $HOST-windres)
set(CMAKE_FIND_ROOT_PATH /usr/$HOST)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
EOT
# MinGW's winapifamily.h lacks WINAPI_PARTITION_SYSTEM, which the loader's headers test. The C++ runtime is linked in:
# the DLL then needs only Windows's own DLLs.
cmake -S $SRC -B $BUILDDIR -G Ninja -DCMAKE_TOOLCHAIN_FILE="$PWD/weemitt/deps/mingw-openxr.cmake" \
    -DCMAKE_BUILD_TYPE=Release -DDYNAMIC_LOADER=ON -DBUILD_TESTS=OFF -DBUILD_API_LAYERS=OFF \
    -DCMAKE_C_FLAGS=-DWINAPI_PARTITION_SYSTEM=0 -DCMAKE_CXX_FLAGS=-DWINAPI_PARTITION_SYSTEM=0 \
    "-DCMAKE_SHARED_LINKER_FLAGS=-static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic"
ninja -C $BUILDDIR openxr_loader
mkdir -p $OUT
cp $BUILDDIR/src/loader/libopenxr_loader.dll $OUT/openxr_loader.dll
$HOST-strip $OUT/openxr_loader.dll
cp $SRC/LICENSE $OUT/LICENSE-openxr-loader.txt
# The loader holds JsonCpp (public domain, or MIT).
cp $SRC/src/external/jsoncpp/LICENSE $OUT/LICENSE-jsoncpp.txt
# Only Windows's own DLLs.
deps=$($HOST-objdump -p $OUT/openxr_loader.dll | sed -n 's/^\s*DLL Name: //p' | tr 'A-Z' 'a-z' | sort -u)
for d in $deps; do
    case "$d" in
        kernel32.dll|advapi32.dll|msvcrt.dll|user32.dll|shell32.dll|ole32.dll|api-ms-win-*) ;;
        *) echo "openxr_loader.dll needs $d" >&2; exit 1 ;;
    esac
done
echo "The OpenXR loader is $OUT/openxr_loader.dll (OpenXR SDK $TAG); it needs only: $(echo $deps)"
