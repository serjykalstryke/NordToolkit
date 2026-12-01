#!/usr/bin/env bash

set -Eeuo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEV="$(dirname "$ROOT")"

STAGE="${NORD_BUILD_SDK:-$DEV/NordToolkit-BuildSDK}"
SDL="${NORD_SDL3_SDK:-$DEV/NordToolkit-SDL3-SDK}"
BUILD="${NORD_BUILD_DIR:-$ROOT/build-baseline}"
OUTPUT="${NORD_PACKAGE_OUTPUT:-$DEV/NordPackages}"

MULTIARCH="x86_64-linux-gnu"
LIB="$STAGE/usr/lib/$MULTIARCH"
METADATA="$ROOT/packaging/sdl3-gallery"

NAME="nord-toolkit-gallery-sdl3"

VERSION="$(awk '$1 == "Version:" {print $2}' \
    "$METADATA/control")"

PKGROOT="$(mktemp -d)"
trap 'rm -rf "$PKGROOT"' EXIT

mkdir -p "$OUTPUT"

export PKG_CONFIG_SYSROOT_DIR="$STAGE"
export PKG_CONFIG_LIBDIR="$LIB/pkgconfig:$STAGE/usr/share/pkgconfig"
export PKG_CONFIG_PATH=""
export PATH="$STAGE/usr/bin:$PATH"

export CPATH="$STAGE/usr/include"
export CPATH="$CPATH:$STAGE/usr/include/$MULTIARCH"
export CPATH="$CPATH:$STAGE/usr/include/freetype2"
export CPATH="$CPATH:$STAGE/usr/include/harfbuzz"
export CPATH="$CPATH:$STAGE/usr/include/libpng16"

SDL_CONFIG="$(find "$SDL/usr" \
    \( -iname 'SDL3Config.cmake' \
    -o -iname 'sdl3-config.cmake' \) \
    -print -quit)"

test -n "$SDL_CONFIG"

cmake -S "$ROOT" -B "$BUILD" -G Ninja \
    -DNORD_ENABLE_SDL3=ON \
    -DSDL3_DIR="$(dirname "$SDL_CONFIG")" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_LIBDIR="lib/$NAME" \
    -DCMAKE_PREFIX_PATH="$STAGE/usr" \
    -DCMAKE_LIBRARY_PATH="$LIB" \
    -DPKG_CONFIG_USE_CMAKE_PREFIX_PATH=FALSE \
    -DCMAKE_INSTALL_RPATH='$ORIGIN;$ORIGIN/../lib/nord-toolkit-gallery-sdl3' \
    -DCMAKE_INSTALL_RPATH_USE_LINK_PATH=FALSE \
    -DBUILD_TESTING=OFF

cmake --build "$BUILD" --parallel 8

DESTDIR="$PKGROOT" cmake --install "$BUILD"

rm -rf "$PKGROOT/usr/include"
rm -rf "$PKGROOT/usr/lib/$NAME/cmake"

install -Dm644 "$METADATA/control" \
    "$PKGROOT/DEBIAN/control"

install -Dm644 "$METADATA/$NAME.desktop" \
    "$PKGROOT/usr/share/applications/$NAME.desktop"

test -x "$PKGROOT/usr/bin/nord-toolkit-gallery"

PACKAGE="$OUTPUT/${NAME}_${VERSION}_amd64.deb"

dpkg-deb --root-owner-group --build "$PKGROOT" "$PACKAGE"

dpkg-deb --info "$PACKAGE"
sha256sum "$PACKAGE"

echo "PACKAGE BUILT: $PACKAGE"
