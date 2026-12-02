#!/usr/bin/env bash

set -Eeuo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REVISION="ea1e651d7a105f5ca327dfd65d28957957279e2e"

ARCH="$(uname -m)"

case "$ARCH" in
    arm64) GN_CPU="arm64" ;;
    x86_64) GN_CPU="x64" ;;
    *)
        echo "Unsupported architecture: $ARCH"
        exit 1
        ;;
esac

test "$(uname -s)" = "Darwin"

SOURCE="$ROOT/third_party/skia"
SDK="$ROOT/macos-skia-sdk-$ARCH"
OUTPUT="out/NordMacOS-$ARCH"

echo "=== MACOS SKIA BUILD: $ARCH ==="

CC="$(xcrun --find clang)"
CXX="$(xcrun --find clang++)"

"$CXX" --version
ninja --version
sw_vers

# Fetch precisely the same revision used on Windows.
mkdir -p "$SOURCE"

git -C "$SOURCE" init

git -C "$SOURCE" fetch \
    --depth 1 \
    https://skia.googlesource.com/skia \
    "$REVISION"

git -C "$SOURCE" checkout --detach FETCH_HEAD

test "$(git -C "$SOURCE" rev-parse HEAD)" = "$REVISION"

cd "$SOURCE"

echo "=== FETCH PINNED SKIA DEPENDENCIES ==="

export GIT_SYNC_DEPS_SKIP_EMSDK=1

python3 tools/git-sync-deps

if [[ ! -x bin/gn ]]; then
    python3 bin/fetch-gn
fi

mkdir -p nord_smoke "$OUTPUT"

cp "$ROOT/tests/portability/skia_smoke.cpp" \
    nord_smoke/main.cpp

cp "$ROOT/data/fonts/lora/Lora-Regular.ttf" \
    nord_smoke/Lora-Regular.ttf

cat > nord_smoke/BUILD.gn <<'GN'
executable("nord_skia_smoke") {
  sources = [ "main.cpp" ]

  deps = [
    "//:skia",
    "//modules/skparagraph",
    "//modules/skshaper",
    "//modules/skunicode",
    "//modules/svg",
    "//modules/skresources",
  ]
}
GN

if ! grep -q 'group("nord_smoke")' BUILD.gn; then
    cat >> BUILD.gn <<'GN'

group("nord_smoke") {
  deps = [ "//nord_smoke:nord_skia_smoke" ]
}
GN
fi

cat > "$OUTPUT/args.gn" <<GN
is_official_build = true
is_debug = false
is_component_build = false

target_os = "mac"
target_cpu = "$GN_CPU"

cc = "$CC"
cxx = "$CXX"

is_trivial_abi = false
extra_cflags_cc = [ "-frtti" ]

skia_use_partition_alloc = false

skia_enable_ganesh = false
skia_enable_graphite = false
skia_use_gl = false
skia_use_egl = false
skia_use_vulkan = false
skia_use_metal = false

skia_use_fonthost_mac = true
skia_use_fontconfig = false
skia_use_freetype = false

skia_use_icu = true
skia_use_harfbuzz = true

skia_use_system_icu = false
skia_use_system_harfbuzz = false

skia_enable_pdf = false
skia_enable_svg = true
skia_enable_skottie = false

skia_use_wuffs = false
skia_use_piex = false
skia_use_dng_sdk = false
skia_use_perfetto = false

skia_use_libwebp_decode = false
skia_use_libwebp_encode = false

skia_use_system_libjpeg_turbo = false
skia_use_system_libpng = false
skia_use_system_zlib = false
skia_use_system_expat = false
GN

echo "=== CONFIGURE SKIA ==="

bin/gn gen "$OUTPUT" --fail-on-unused-args

echo "=== COMPILE SKIA GRAPHICS AND TEXT MODULES ==="

ninja -d keeprsp -C "$OUTPUT" -j 4 \
    skia \
    modules/svg \
    modules/skresources \
    modules/skparagraph \
    modules/skshaper \
    modules/skunicode \
    nord_skia_smoke

echo "=== VALIDATE GRAPHICS IMPLEMENTATION ==="

file "$OUTPUT/nord_skia_smoke"

test "$(lipo -archs "$OUTPUT/nord_skia_smoke")" = "$ARCH"

"$OUTPUT/nord_skia_smoke"

echo "=== EXPORT VALIDATED SKIA LIBRARIES ==="

mkdir -p "$SDK/lib" "$SDK/metadata"

python3 - "$OUTPUT" "$SDK" "$ARCH" <<'PY'
import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

source = Path(sys.argv[1])
sdk = Path(sys.argv[2])
arch = sys.argv[3]

manifest = []

for library in sorted(source.rglob("*.a")):
    relative = library.relative_to(source)
    target = sdk / "lib" / relative

    target.parent.mkdir(
        parents=True, exist_ok=True)

    shutil.copy2(library, target)

    actual = subprocess.check_output(
        ["lipo", "-archs", str(target)],
        text=True
    ).strip()

    if actual != arch:
        raise RuntimeError(
            f"Incorrect architecture: {relative}: {actual}"
        )

    manifest.append({
        "path": str(relative),
        "bytes": target.stat().st_size,
        "sha256": hashlib.sha256(
            target.read_bytes()).hexdigest(),
        "architecture": actual
    })

required = {
    "libskia.a",
    "libskparagraph.a",
    "libskshaper.a",
    "libskunicode_core.a",
    "libskunicode_icu.a",
    "libsvg.a",
    "libskresources.a",
    "libskcms.a",
}

available = {
    Path(entry["path"]).name
    for entry in manifest
}

missing = required - available

if missing:
    raise RuntimeError(
        f"Missing Skia libraries: {sorted(missing)}"
    )

(sdk / "metadata/libraries.json").write_text(
    json.dumps(manifest, indent=2) + "\n"
)

print(f"PASS: {len(manifest)} libraries verified")
PY

printf '%s\n' "$REVISION" \
    > "$SDK/metadata/skia-revision.txt"

printf '%s\n' "$ARCH" \
    > "$SDK/metadata/architecture.txt"

"$CXX" --version \
    > "$SDK/metadata/compiler.txt"

sw_vers > "$SDK/metadata/macos-version.txt"

cp "$OUTPUT/args.gn" "$SDK/metadata/"
cp LICENSE "$SDK/metadata/Skia-LICENSE.txt"

bin/gn desc "$OUTPUT" \
    //nord_smoke:nord_skia_smoke defines \
    > "$SDK/metadata/compile-definitions.txt"

bin/gn desc "$OUTPUT" \
    //nord_smoke:nord_skia_smoke frameworks \
    > "$SDK/metadata/frameworks.txt"

bin/gn desc "$OUTPUT" \
    //nord_smoke:nord_skia_smoke libs \
    > "$SDK/metadata/system-libraries.txt"

ninja -C "$OUTPUT" -t commands nord_skia_smoke \
    | tail -n 1 \
    > "$SDK/metadata/link-command.txt"

otool -L "$OUTPUT/nord_skia_smoke" \
    > "$SDK/metadata/runtime-dependencies.txt"

cp "$OUTPUT/nord_skia_smoke" "$SDK/"

echo "ALL MACOS SKIA GRAPHICS VALIDATION PASSED"
