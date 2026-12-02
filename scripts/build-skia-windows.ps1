$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $true

$root = (Resolve-Path "$PSScriptRoot/..").Path

$revision = "ea1e651d7a105f5ca327dfd65d28957957279e2e"

$source = "$root/third_party/skia"

New-Item -ItemType Directory -Force `
    -Path $source | Out-Null

git -C $source init

git -C $source fetch --depth 1 `
    https://skia.googlesource.com/skia $revision

git -C $source checkout --detach FETCH_HEAD

$actualRevision = (git -C $source rev-parse HEAD).Trim()

if ($actualRevision -ne $revision) {
    throw "Incorrect Skia revision"
}

Push-Location $source

try {
    Write-Host "=== FETCH PINNED SKIA DEPENDENCIES ==="

    $env:GIT_SYNC_DEPS_SKIP_EMSDK = "1"

    python tools/git-sync-deps

    if (!(Test-Path "bin/gn.exe")) {
        python bin/fetch-gn
    }

    Write-Host "=== DISCOVER WINDOWS TOOLCHAIN ==="

    $vswhere = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"

    $vs = (& $vswhere `
        -latest `
        -products '*' `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -property installationPath).Trim()

    if (!$vs) {
        throw "Visual Studio C++ toolchain unavailable"
    }

    $vc = "$vs/VC".Replace('\', '/')

    $clang = (Get-Command clang-cl.exe).Source

    $llvm = (Split-Path (Split-Path $clang)).Replace('\', '/')

    clang-cl --version

    Write-Host "Visual C++: $vc"
    Write-Host "LLVM: $llvm"

    Write-Host "=== PREPARE NORD GRAPHICS TEST ==="

    New-Item -ItemType Directory -Force `
        -Path nord_smoke | Out-Null

    Copy-Item `
        "$root/tests/portability/skia_smoke.cpp" `
        nord_smoke/main.cpp

    Copy-Item `
        "$root/data/fonts/lora/Lora-Regular.ttf" `
        nord_smoke/Lora-Regular.ttf

    @'
executable("nord_skia_smoke") {
  sources = [ "main.cpp" ]

  deps = [
    "//:skia",
    "//modules/skparagraph",
    "//modules/skshaper",
    "//modules/skunicode",
  ]
}
'@ | Set-Content nord_smoke/BUILD.gn -Encoding ascii

    @'

group("nord_smoke") {
  deps = [ "//nord_smoke:nord_skia_smoke" ]
}
'@ | Add-Content BUILD.gn -Encoding ascii

    New-Item -ItemType Directory -Force `
        -Path out/NordWindows | Out-Null

    @"
is_official_build = true
is_debug = false
is_component_build = false

target_cpu = "x64"
clang_win = "$llvm"
win_vc = "$vc"

is_trivial_abi = false
extra_cflags_cc = [ "/GR" ]

skia_use_partition_alloc = false

skia_enable_ganesh = false
skia_enable_graphite = false
skia_use_gl = false
skia_use_egl = false
skia_use_vulkan = false
skia_use_direct3d = false

skia_enable_fontmgr_win = true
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
"@ | Set-Content out/NordWindows/args.gn -Encoding ascii

    Write-Host "=== CONFIGURE SKIA ==="

    & bin/gn.exe gen out/NordWindows

    Write-Host "=== BUILD SKIA AND TEXT MODULES ==="

    ninja -C out/NordWindows `
        skia `
        modules/svg `
        modules/skresources `
        modules/skparagraph `
        modules/skshaper `
        modules/skunicode `
        nord_skia_smoke

    Write-Host "=== RUN WINDOWS GRAPHICS VALIDATION ==="

    & out/NordWindows/nord_skia_smoke.exe

    Write-Host "=== WINDOWS SKIA BUILD PASSED ==="
}
finally {
    Pop-Location
}
