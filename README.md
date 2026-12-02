# Nord Toolkit

**A native, cross-platform C++ application development toolkit.**

Nord Toolkit is an open-source graphical application framework
developed by Nord Software. It combines native C++20 development,
Skia rendering, reusable graphical controls and the Nord SoftGlass
design language.

Nord Toolkit is the shared application development foundation of
Nord Software, supporting NordOS, Linux, Windows and macOS.

Applications are intended to share a common codebase across platforms
without requiring a browser engine, embedded web application or
Electron runtime.

## Downloads — 1.0 Preview 1

| Platform | Architecture | SDK installer |
| --- | --- | --- |
| Linux (Debian 13) | AMD64 | [Download .deb](https://github.com/serjykalstryke/NordToolkit/releases/download/v1.0-preview1/nord-toolkit-linux-amd64.deb) |
| Windows | x64 | [Download .exe](https://github.com/serjykalstryke/NordToolkit/releases/download/v1.0-preview1/nord-toolkit-windows-x64.exe) |
| macOS | Intel | [Download .dmg](https://github.com/serjykalstryke/NordToolkit/releases/download/v1.0-preview1/nord-toolkit-macos-intel.dmg) |
| macOS | Apple Silicon | [Download .dmg](https://github.com/serjykalstryke/NordToolkit/releases/download/v1.0-preview1/nord-toolkit-macos-arm64.dmg) |
| macOS | Universal 2 | [Download .dmg](https://github.com/serjykalstryke/NordToolkit/releases/download/v1.0-preview1/nord-toolkit-macos-universal2.dmg) |

[Release notes](https://github.com/serjykalstryke/NordToolkit/releases/tag/v1.0-preview1) |
[SHA-256 checksums](https://github.com/serjykalstryke/NordToolkit/releases/download/v1.0-preview1/SHA256SUMS)

This is a development preview. Stable API and ABI compatibility
are not yet guaranteed.

## Philosophy

Nord Toolkit is designed around the following principles:

- Native application performance.
- A common application development model across operating systems.
- Shared graphical controls and rendering infrastructure.
- Separation of application behavior from visual styling.
- Discoverable, function-rich graphical interfaces.
- Accessible interaction and responsive rendering.
- Open standards and developer autonomy.
- Minimal dependence on platform-specific application code.

## Installation

### Linux

The current portable Linux SDK installer targets Debian 13 AMD64.

```sh
sudo apt install ./nord-toolkit-linux-amd64.deb
```

Launch the interactive Toolkit Gallery:

```sh
nord-toolkit-gallery-sdl3
```

### Windows

Run the supplied x64 setup executable and follow the installation
wizard.

### macOS

Open the appropriate disk image and follow the included installation
instructions.

The Universal 2 package supports Intel and Apple Silicon Macs.
The preview installers are not Apple-notarized.

### NordOS

The native NordOS SDK is part of the NordOS development environment.

Use the native development profile:

```sh
nord-dev --profile native
```

Native SDK provisioning is documented in the
[NordOS repository](https://github.com/serjykalstryke/NordOS).

The portable SDL3 SDK does not replace the native NordOS SDK.

## SDK contents

The distributed SDK includes:

- Nord Toolkit libraries.
- C++ development headers.
- CMake package integration.
- Nord SoftGlass graphical controls.
- Interactive Toolkit Gallery.
- Typography and text rendering.
- Image decoding infrastructure.
- Third-party license and redistribution notices.

## Application development

Nord Toolkit provides an installed CMake package and exported
library targets.

```cmake
cmake_minimum_required(VERSION 3.22)

project(MyApplication LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(NordToolkit CONFIG REQUIRED)

add_executable(my-application main.cpp)

target_link_libraries(my-application PRIVATE
    Nord::Toolkit
)
```

Configure CMAKE_PREFIX_PATH to reference the SDK installation
prefix when automatic package discovery is unavailable.

The [SDK consumer test](tests/portability/portable-sdk/CMakeLists.txt)
provides a reference for consuming an installed toolkit.

The [examples directory](examples/) contains demonstration
applications and the Toolkit Gallery.

## Architecture

Nord Toolkit separates reusable application controls and rendering
from platform-specific integration.

```mermaid
flowchart TD
    APP["Application"]
    UI["Nord Toolkit"]
    MATERIAL["Controls, layout and SoftGlass"]
    SKIA["Skia rendering"]
    PLATFORM["Platform abstraction"]
    NATIVE["Native NordOS backend"]
    SDL["Portable SDL3 backend"]
    NORD["NordOS"]
    LINUX["Linux"]
    WINDOWS["Windows"]
    MAC["macOS"]

    APP --> UI
    UI --> MATERIAL
    MATERIAL --> SKIA
    UI --> PLATFORM
    PLATFORM --> NATIVE
    PLATFORM --> SDL
    NATIVE --> NORD
    SDL --> LINUX
    SDL --> WINDOWS
    SDL --> MAC
```

### Native NordOS backend

The native backend integrates with Nord Compositor, Wayland,
Skia/GLES and NordOS system interfaces.

It supports Nord-specific integration, including authorized
document access through the Nord User API.

### Portable SDL3 backend

The portable backend allows applications built with Nord Toolkit
to execute on conventional Linux, Windows and macOS environments.

It supplies platform windowing, input, clipboard, popup management,
file chooser integration and other host-specific functionality.

Applications should use shared toolkit interfaces rather than
depending directly on a particular backend wherever practical.

Platform feature parity and integration remain ongoing development
objectives.

## Nord SoftGlass

Nord SoftGlass is the shared visual and interaction language of
Nord Software.

Its material vocabulary includes:

- Matte surfaces and quiet control housings.
- Frosted translucent navigation.
- Optically deep, molded interactive controls.
- Recessed symbols and labels.
- State-dependent internal illumination.
- Tactile depression, latching and responsive motion.
- Calm paper surfaces for reading and writing.

The approved first-party theme families are:

| Theme | Character |
| --- | --- |
| Boreal | Muted forest and mineral tones |
| Arctic | Cool atmospheric and glacial tones |
| Tundra | Restrained earth and botanical tones |

Boreal is the default theme family. Each theme is designed to
support light and dark appearances.

SoftGlass prioritizes functional clarity, accessibility and
purposeful visual richness rather than decorative effects.

Complete implementation of the Nord Human Interface Guidelines
remains an ongoing objective.

## Toolkit Gallery

The interactive Toolkit Gallery demonstrates the available
graphical controls, layouts, material treatments and interaction
states.

It serves as both a development tool and a reference for
application developers.

The medium-term Nord Software website will include an interactive
browser-based component gallery and development documentation.

## Building from source

Nord Toolkit requires CMake 3.22 or newer and a C++20 compiler.

Skia is fetched at a pinned revision. Consult the platform-specific
[build workflows](.github/workflows/) for complete dependencies,
compiler configuration, SDK packaging and validation procedures.

### Native Linux / NordOS build

The following dependencies describe the conventional Debian/Ubuntu
native build environment. NordOS developers should use the managed
native SDK instead.

```sh
sudo apt install cmake ninja-build clang pkg-config python3 git \
    libwayland-dev wayland-protocols libegl-dev libgles-dev \
    libxkbcommon-dev libsystemd-dev libfontconfig-dev \
    libfreetype-dev libharfbuzz-dev libicu-dev \
    libpng-dev libjpeg-dev zlib1g-dev libexpat1-dev \
    libwebp-dev libtiff-dev libheif-dev libjxl-dev
```

Wayland 1.23 or newer and wayland-protocols 1.39 or newer
are required by the current native backend.

```sh
scripts/fetch-skia.sh

cmake -S . -B build \
    -DNORD_ENABLE_NATIVE_BACKEND=ON

cmake --build build
```

### Portable desktop build

Configure the platform-specific dependencies before building.

```sh
cmake -S . -B build-portable \
    -DNORD_ENABLE_NATIVE_BACKEND=OFF \
    -DNORD_ENABLE_SDL3=ON \
    -DNORD_BUILD_GRAPHICS=ON

cmake --build build-portable
```

Use the portable validation suites for SDL3-only builds.

The [SDL3 portability notes](docs/SDL3-PORTABILITY.md) document
the earlier portability milestones.

## Validation and development status

Nord Toolkit 1.0 Preview 1 was published on December 2, 2026.

All five distributed installers passed automated platform-specific
installation, Gallery rendering and independent SDK compilation
validation.

The installers were produced from validated development snapshots
subsequently integrated into the main branch:

| Platform | Source revision |
| --- | --- |
| Linux | 0fdaf56 |
| Windows | c646aae |
| macOS | 3065b63 |
| Release source tag | 24e73e1 |

Future development includes:

- Continued expansion of shared graphical controls.
- Complete SoftGlass and HIG implementation.
- Improved platform feature parity.
- Rendering and performance improvements.
- Accessibility and international input validation.
- Expanded SDK documentation.
- API and ABI stabilization.

## Nord Software ecosystem

Nord Toolkit is used by or intended to support:

- [NordOS](https://github.com/serjykalstryke/NordOS)
- [Nord Framework](https://github.com/serjykalstryke/NordFramework)
- [Nord Compositor](https://github.com/serjykalstryke/NordCompositor)
- [Nord Settings](https://github.com/serjykalstryke/NordSettings)
- [Nord Files](https://github.com/serjykalstryke/NordFiles)
- [Nord Write](https://github.com/serjykalstryke/NordWrite)
- [TypewriterOS](https://github.com/serjykalstryke/TypewriterOS)
- [Nord Software Center](https://github.com/serjykalstryke/NordSoftwareCenter)

Nord Toolkit is not restricted to first-party Nord Software
or applications targeting NordOS.

## History and attribution

Nord Toolkit originated as a fork of
[Cutefish Toolkit](https://github.com/cutefishos/cutefish-toolkit).

It retains the original project's history and attribution while
developing independently as the application framework of
Nord Software.

## License

BSD-3-Clause. See [LICENSE](LICENSE).

Skia and other bundled third-party dependencies retain their
respective licenses and redistribution requirements.
