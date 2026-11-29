#!/usr/bin/env bash
set -Eeuo pipefail

cd "$(dirname "$0")/.."

output="$(realpath -m "${1:-$HOME/Development/NordPackages}")"
revision="$(git rev-parse --short=12 HEAD)"
version="1.0+git${revision}"
architecture="$(dpkg --print-architecture)"

if [[ "$architecture" != amd64 ]]; then
    echo "Only amd64 packaging is currently supported."
    exit 1
fi

if [[ -n "$(git status --porcelain --untracked-files=no)" ]]; then
    echo "Commit tracked source changes before packaging."
    exit 1
fi

mkdir -p "$output"

# Build and validate the toolkit.
cmake -S . -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_LIBDIR=lib \
    -DCMAKE_INSTALL_RPATH='$ORIGIN' \
    -DBUILD_TESTING=ON

cmake --build build --parallel "${BUILD_JOBS:-6}"
ctest --test-dir build --output-on-failure

# Prepare isolated Debian package staging.
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

stage="$work/debian/nord-toolkit-sdk"
mkdir -p "$stage/DEBIAN"

DESTDIR="$stage" cmake --install build

libdir="$stage/usr/lib"

test -f "$libdir/libnord-toolkit.so.1"
test -f "$libdir/libnord-toolkit-base.so.1"

install -Dm644 LICENSE \
    "$stage/usr/share/doc/nord-toolkit-sdk/copyright"

cat > "$work/debian/control" <<EOF
Source: nord-toolkit-sdk
Section: libdevel
Priority: optional
Maintainer: NordOS Project

Package: nord-toolkit-sdk
Architecture: amd64
Description: Nord Toolkit native development SDK
EOF

cat > "$work/debian/shlibs.local" <<EOF
libnord-toolkit 1 nord-toolkit-sdk
libnord-toolkit-base 1 nord-toolkit-sdk
EOF

depends="$(
    cd "$work"
    dpkg-shlibdeps -O \
        -l"$libdir" \
        -xnord-toolkit-sdk \
        -e"$libdir/libnord-toolkit.so.1" \
        -e"$libdir/libnord-toolkit-base.so.1" |
        sed -n 's/^shlibs:Depends=//p'
)"

test -n "$depends"

cat > "$stage/DEBIAN/control" <<EOF
Package: nord-toolkit-sdk
Version: $version
Architecture: $architecture
Maintainer: NordOS Project
Section: libdevel
Priority: optional
Depends: $depends
Description: Nord Toolkit native development SDK
EOF

git rev-parse HEAD > "$stage/usr/share/doc/nord-toolkit-sdk/source-revision"

filename="nord-toolkit-sdk_${version}_${architecture}.deb"

dpkg-deb --root-owner-group --build \
    "$stage" "$work/$filename"

mv "$work/$filename" "$output/$filename"

(
    cd "$output"
    sha256sum "$filename" > "$filename.sha256"
    sha256sum -c "$filename.sha256"
)

echo "Package: $output/$filename"
