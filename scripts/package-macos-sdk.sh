#!/usr/bin/env bash

set -Eeuo pipefail

test "$(uname -s)" = Darwin

SDK="$(cd "${1:?SDK directory required}" && pwd)"
mkdir -p "${2:?Output directory required}"
OUTPUT="$(cd "$2" && pwd)"
VERSION="${3:?Version required}"
ARCH="${4:-universal2}"

case "$ARCH" in
    universal2)
        ARCHS=(arm64 x86_64)
        ;;
    arm64|x86_64)
        ARCHS=("$ARCH")
        test "$(uname -m)" = "$ARCH"
        ;;
    *)
        exit 1
        ;;
esac

ROOT="$(cd "$(dirname "$0")/.." && pwd)"

[[ "$VERSION" =~ ^[A-Za-z0-9.+-]+$ ]]

echo "=== VERIFY $ARCH SDK ==="

python3 - "$SDK" "$ARCH" <<'PY'
import hashlib
import json
import sys
from pathlib import Path

sdk = Path(sys.argv[1])

manifest = json.loads(
    (sdk / "share/nord-toolkit/runtime/manifest.json").read_text()
)

arch = sys.argv[2]

if arch != "universal2":
    assert manifest["architecture"] == arch

    for entry in manifest["third_party_libraries"]:
        path = sdk / "lib" / entry["library"]
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        assert digest == entry["bundled_sha256"], path

        assert entry["formula"] not in {"x265", "x264"}

        print("VERIFIED:", path.name)

    sys.exit(0)

assert set(manifest["architectures"]) == {
    "arm64", "x86_64"
}

expected = {
    "bin/nord-gallery-macos",
    "lib/libnord-toolkit.1.0.dylib",
    "lib/libnord-toolkit-base.1.0.dylib",
}

assert {
    item["path"]
    for item in manifest["universal_binaries"]
} == expected

for item in manifest["universal_binaries"]:
    path = sdk / item["path"]
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    assert digest == item["sha256"], path
    print("VERIFIED:", path.name)
PY

for binary in \
    "$SDK/bin/nord-gallery-macos" \
    "$SDK/lib/libnord-toolkit.1.0.dylib" \
    "$SDK/lib/libnord-toolkit-base.1.0.dylib"
do
    lipo "$binary" -verify_arch "${ARCHS[@]}"
    codesign --verify --strict "$binary"
done

test -f "$SDK/lib/cmake/NordToolkit/NordToolkitConfig.cmake"

STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT

DEST="$STAGE/NordToolkit-SDK"

ditto "$SDK" "$DEST"

cp "$ROOT/LICENSE" "$DEST/LICENSE.txt"

APP="$DEST/Nord Toolkit Gallery.app"

mkdir -p "$APP/Contents/MacOS"

cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN"
"http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key>
    <string>Nord Toolkit Gallery</string>
    <key>CFBundleDisplayName</key>
    <string>Nord Toolkit Gallery</string>
    <key>CFBundleIdentifier</key>
    <string>software.nord.toolkit.gallery</string>
    <key>CFBundleExecutable</key>
    <string>launcher</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleVersion</key>
    <string>1</string>
    <key>CFBundleShortVersionString</key>
    <string>1.0</string>
    <key>NSHighResolutionCapable</key>
    <true/>
</dict>
</plist>
PLIST

cat > "$APP/Contents/MacOS/launcher" <<'EOF'
#!/bin/bash
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
exec "$HERE/../../../bin/nord-gallery-macos" "$@"
EOF

chmod 755 "$APP/Contents/MacOS/launcher"

plutil -lint "$APP/Contents/Info.plist"

codesign --force --sign - --timestamp=none "$APP"
codesign --verify --strict "$APP"

ln -s /Applications "$STAGE/Applications"

printf 'Nord Toolkit SDL3 SDK — macOS %s\n' \
    "$ARCH" > "$DEST/README.txt"

cat >> "$DEST/README.txt" <<'EOF'

INSTALLATION

Drag the entire NordToolkit-SDK folder into Applications.

Open Nord Toolkit Gallery.app inside the installed folder.

DEVELOPMENT

Configure your CMake project with:

  -DCMAKE_PREFIX_PATH=/Applications/NordToolkit-SDK

Link your application against Nord::Toolkit.

UNINSTALLATION

Remove the NordToolkit-SDK folder from Applications.

This development preview is not notarized.
EOF

echo "=== TEST PACKAGED GALLERY LAUNCHER ==="

CAPTURES="$(mktemp -d)"

"$APP/Contents/MacOS/launcher" "--capture=$CAPTURES"

test "$(find "$CAPTURES" -name '*.png' | wc -l | tr -d ' ')" -eq 8

rm -rf "$CAPTURES"

echo "PASS: Eight packaged Gallery captures"

echo "=== BUILD DISK IMAGE ==="

FILE="nord-toolkit-macos-${ARCH}-${VERSION}.dmg"

hdiutil create \
    -volname "Nord Toolkit SDK" \
    -srcfolder "$STAGE" \
    -format UDZO \
    "$OUTPUT/$FILE"

hdiutil verify "$OUTPUT/$FILE"

(
    cd "$OUTPUT"
    shasum -a 256 "$FILE" > "$FILE.sha256"
    shasum -a 256 -c "$FILE.sha256"
)

echo "MACOS INSTALLER BUILT"
ls -lh "$OUTPUT/$FILE"
