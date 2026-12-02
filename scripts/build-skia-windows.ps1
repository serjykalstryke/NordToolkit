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
    "//modules/svg",
    "//modules/skresources",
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
extra_cflags = [ "/MD" ]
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

    ninja -d keeprsp -C out/NordWindows `
        skia `
        modules/svg `
        modules/skresources `
        modules/skparagraph `
        modules/skshaper `
        modules/skunicode `
        nord_skia_smoke

    Write-Host "=== RUN WINDOWS GRAPHICS VALIDATION ==="

    & out/NordWindows/nord_skia_smoke.exe

    Write-Host "=== EXPORT VALIDATED WINDOWS SKIA SDK ==="

    $output = (Resolve-Path "out/NordWindows").Path
    $sdk = "$root/windows-skia-sdk"

    New-Item -ItemType Directory -Force `
        -Path "$sdk/lib", "$sdk/metadata" | Out-Null

    $libraries = Get-ChildItem $output `
        -Recurse -File -Filter "*.lib"

    if (!$libraries) {
        throw "No compiled Skia libraries found"
    }

    $manifest = foreach ($library in $libraries) {
        $relative = [IO.Path]::GetRelativePath(
            $output, $library.FullName)

        $target = Join-Path "$sdk/lib" $relative

        New-Item -ItemType Directory -Force `
            -Path (Split-Path $target) | Out-Null

        Copy-Item $library.FullName $target -Force

        [PSCustomObject]@{
            path = $relative.Replace('\', '/')
            bytes = $library.Length
            sha256 = (
                Get-FileHash $target -Algorithm SHA256
            ).Hash.ToLowerInvariant()
        }
    }

    $manifest | ConvertTo-Json -Depth 4 |
        Set-Content "$sdk/metadata/libraries.json"

    $revision |
        Set-Content "$sdk/metadata/skia-revision.txt"

    clang-cl --version |
        Set-Content "$sdk/metadata/compiler.txt"

    Copy-Item "$output/args.gn" "$sdk/metadata/args.gn"

    & bin/gn.exe desc out/NordWindows `
        "//nord_smoke:nord_skia_smoke" libs |
        Set-Content "$sdk/metadata/system-libraries.txt"

    ninja -C out/NordWindows `
        -t commands nord_skia_smoke.exe |
        Select-Object -Last 1 |
        Set-Content "$sdk/metadata/link-command.txt"

    Get-ChildItem $output `
        -Recurse -File -Filter "*smoke*.rsp" |
        ForEach-Object {
            Copy-Item $_.FullName `
                "$sdk/metadata/$($_.Name)" -Force
        }

    Copy-Item LICENSE "$sdk/metadata/Skia-LICENSE.txt"

    Write-Host "Exported $($libraries.Count) libraries"

    Write-Host "=== VERIFY DYNAMIC CRT COMPATIBILITY ==="

    $staticPattern = '(?i)RuntimeLibrary=MT_|[/-]DEFAULTLIB:"?(?:libcmt[d]?|libcpmt[d]?|libucrt[d]?|libvcruntime[d]?)(?:\.lib)?(?=["\s]|$)'

    $dynamicPattern = '(?i)RuntimeLibrary=MD_DynamicRelease|[/-]DEFAULTLIB:"?msvcrt(?:\.lib)?(?=["\s]|$)'

    $dynamicCount = 0

    foreach ($library in Get-ChildItem "$sdk/lib" -Recurse -Filter "*.lib") {
        $bytes = [IO.File]::ReadAllBytes($library.FullName)
        $content = [Text.Encoding]::ASCII.GetString($bytes)

        if ($content -match $staticPattern) {
            throw "Static CRT dependency detected: $($library.Name)"
        }

        if ($content -match $dynamicPattern) {
            $dynamicCount++
            Write-Host "PASS: Dynamic CRT - $($library.Name)"
        } else {
            Write-Host "PASS: No static CRT directives - $($library.Name)"
        }
    }

    if ($dynamicCount -eq 0) {
        throw "Dynamic CRT configuration could not be confirmed"
    }

    "MD_DynamicRelease" |
        Set-Content "$sdk/metadata/runtime.txt"

    Write-Host "ALL SKIA LIBRARIES PASSED CRT VALIDATION"

    Write-Host "=== WINDOWS SKIA BUILD PASSED ==="
}
finally {
    Pop-Location
}
