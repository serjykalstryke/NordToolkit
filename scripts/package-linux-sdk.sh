#!/usr/bin/env bash

set -Eeuo pipefail

SDK="$(realpath "${1:?SDK directory required}")"
RUNTIME="$(realpath "${2:?Debian runtime required}")"
OUTPUT="$(realpath -m "${3:?Output directory required}")"
VERSION="${4:?Package version required}"

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PACKAGE="nord-toolkit-sdl3-sdk"

test -f "$SDK/lib/libnord-toolkit.so.1.0"
test -f "$SDK/lib/libnord-toolkit-base.so.1.0"
test -x "$SDK/bin/nord-gallery-linux"
test -f "$SDK/lib/cmake/NordToolkit/NordToolkitConfig.cmake"

grep -Fx 'VERSION_ID="13"' "$RUNTIME/etc/os-release"

dpkg --validate-version "$VERSION"

STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT

PREFIX="$STAGE/opt/nord-toolkit"

mkdir -p \
    "$PREFIX" \
    "$STAGE/DEBIAN" \
    "$STAGE/usr/bin" \
    "$STAGE/usr/share/applications" \
    "$STAGE/usr/share/doc/$PACKAGE" \
    "$OUTPUT"

cp -a "$SDK/." "$PREFIX/"

# Map direct ELF dependencies to Debian 13 packages.
declare -A OWNERS=(
    [libSDL3.so.0]=libsdl3-0
    [libicuuc.so.76]=libicu76
    [libicui18n.so.76]=libicu76
    [libicudata.so.76]=libicu76
    [libfreetype.so.6]=libfreetype6
    [libfontconfig.so.1]=libfontconfig1
    [libharfbuzz.so.0]=libharfbuzz0b
    [libtiff.so.6]=libtiff6
    [libwebp.so.7]=libwebp7
    [libwebpdemux.so.2]=libwebpdemux2
    [libheif.so.1]=libheif1
    [libjxl.so.0.11]=libjxl0.11
    [libjxl_threads.so.0.11]=libjxl0.11
    [libpng16.so.16]=libpng16-16t64
    [libjpeg.so.62]=libjpeg62-turbo
    [libexpat.so.1]=libexpat1
    [libz.so.1]=zlib1g
    [libstdc++.so.6]=libstdc++6
    [libgcc_s.so.1]=libgcc-s1
    [libatomic.so.1]=libatomic1
    [libc.so.6]=libc6
    [libm.so.6]=libc6
    [libpthread.so.0]=libc6
    [libdl.so.2]=libc6
    [librt.so.1]=libc6
    [ld-linux-x86-64.so.2]=libc6
)

declare -A REQUIRED=()

echo "=== AUDIT DIRECT ELF DEPENDENCIES ==="

for binary in \
    "$PREFIX/bin/nord-gallery-linux" \
    "$PREFIX/lib/libnord-toolkit.so.1.0" \
    "$PREFIX/lib/libnord-toolkit-base.so.1.0"
do
    readelf -d "$binary" > "$STAGE/dynamic.txt"

    while IFS= read -r library; do
        case "$library" in
            libnord-toolkit.so.1|libnord-toolkit-base.so.1)
                test -e "$PREFIX/lib/$library"
                continue
                ;;
        esac

        owner="${OWNERS[$library]:-}"

        if [ -z "$owner" ]; then
            echo "Unmapped dependency: $library" >&2
            exit 1
        fi

        REQUIRED["$owner"]=1
        echo "$library -> $owner"
    done < <(
        sed -n 's/.*(NEEDED).*Shared library: \[\(.*\)\]/\1/p' \
            "$STAGE/dynamic.txt"
    )
done

rm "$STAGE/dynamic.txt"

# Runtime resources not represented by ELF dependencies.
REQUIRED[zenity]=1
REQUIRED[fonts-dejavu-core]=1

echo "=== GENERATE PACKAGE DEPENDENCIES ==="

DEPENDENCIES=()

while IFS= read -r dependency; do
    record="$(dpkg-query \
        --admindir="$RUNTIME/var/lib/dpkg" \
        -W \
        -f='${db:Status-Status}\t${Version}' \
        "$dependency")"

    IFS=$'\t' read -r status version <<< "$record"

    test "$status" = installed
    test -n "$version"

    DEPENDENCIES+=("$dependency (>= $version)")
    echo "$dependency >= $version"
done < <(
    printf '%s\n' "${!REQUIRED[@]}" | sort
)

DEPENDS="$(printf '%s, ' "${DEPENDENCIES[@]}")"
DEPENDS="${DEPENDS%, }"

# Gallery command.
cat > "$STAGE/usr/bin/nord-toolkit-gallery-sdl3" <<'EOF'
#!/bin/sh
exec /opt/nord-toolkit/bin/nord-gallery-linux "$@"
EOF

chmod 755 "$STAGE/usr/bin/nord-toolkit-gallery-sdl3"

# Desktop integration.
cat > "$STAGE/usr/share/applications/nord-toolkit-sdl3.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=Nord Toolkit Gallery
Comment=Explore Nord SoftGlass components
Exec=/usr/bin/nord-toolkit-gallery-sdl3
Icon=applications-development
Terminal=false
Categories=Development;Graphics;
StartupNotify=true
EOF

# Initial license documentation.
DOC="$STAGE/usr/share/doc/$PACKAGE"

cp "$ROOT/LICENSE" "$DOC/copyright"
cp "$ROOT/third_party/skia/LICENSE" "$DOC/skia-LICENSE"

cat > "$DOC/README" <<'EOF'
Nord Toolkit SDL3 Development SDK

Installation prefix:
    /opt/nord-toolkit

Launch the Gallery:
    nord-toolkit-gallery-sdl3

CMake configuration:
    cmake -S . -B build \
        -DCMAKE_PREFIX_PATH=/opt/nord-toolkit

Application CMake targets:
    Nord::Toolkit
    Nord::ToolkitBase

This SDK uses SDL3 and is separate from the native
NordOS Wayland/EGL toolkit.
EOF

SIZE="$(du -sk "$PREFIX" "$STAGE/usr" | awk '{s+=$1} END {print s}')"

cat > "$STAGE/DEBIAN/control" <<EOF
Package: $PACKAGE
Version: $VERSION
Architecture: amd64
Maintainer: Nord Software
Section: libdevel
Priority: optional
Installed-Size: $SIZE
Depends: $DEPENDS
Recommends: libheif-plugin-dav1d, libheif-plugin-libde265
Conflicts: nord-toolkit-gallery-sdl3
Description: Nord Toolkit cross-platform SDL3 development SDK
 Includes the Nord Toolkit shared libraries, development headers,
 CMake integration, SoftGlass resources and interactive Gallery.
EOF

# Record package payload checksums.
(
    cd "$STAGE"
    find opt usr -type f -print0 \
        | sort -z \
        | xargs -0 md5sum \
        > DEBIAN/md5sums
)

FILE="$OUTPUT/${PACKAGE}_${VERSION}_amd64.deb"

dpkg-deb --root-owner-group --build "$STAGE" "$FILE"

dpkg-deb --info "$FILE"

(
    cd "$OUTPUT"
    sha256sum "$(basename "$FILE")" \
        > "$(basename "$FILE").sha256"

    sha256sum -c "$(basename "$FILE").sha256"
)

echo "=== LINUX INSTALLER BUILT ==="
ls -lh "$FILE"
