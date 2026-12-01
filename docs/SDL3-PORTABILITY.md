# Nord Toolkit — SDL3 Portability

## Proof of Concept 1

Validated December 1, 2026.

### Validated capabilities

- Native toolkit compilation on NordOS 0.1.0.
- Independent SDL3 platform backend.
- Shared Skia rendering and SoftGlass controls.
- Automatic backend selection.
- Existing toolkit gallery running through SDL3.
- Standard Debian application packaging.
- Installation in the independent Debian runtime.
- Graphical execution through the Nord Kernel API.
- Execution independent of the native development SDK.

### Architecture

SDL3 is an optional compatibility backend for distributing
Nord Software on conventional operating systems.

It does not replace the native NordOS Wayland backend.

Native builds retain their existing dependencies,
compositor integration and rendering architecture.

Applications should not require backend-specific code.

### Build

The SDL3 backend is enabled with:

    -DNORD_ENABLE_SDL3=ON

It is disabled by default.

The experimental Debian package can be generated using:

    nord-dev ./scripts/package-sdl3-gallery.sh

The packaging script requires the staged toolkit and
SDL3 development SDKs.

### Current limitations

- CPU raster rendering.
- Host-provided window decorations.
- Preliminary popup and input handling.
- Linux-specific event loop and system dependencies.
- Incomplete clipboard and cursor integration.
- Windows and macOS builds not yet validated.

### Next development milestones

1. Native SoftGlass window decorations through SDL3.
2. Complete platform input and window management.
3. Portable clipboard and file dialogs.
4. Separate Linux-specific platform services.
5. Windows compilation and validation.
6. macOS compilation and validation.
7. Hardware-accelerated rendering.

## Proof of Concept 2

Validated December 1, 2026.

### Validated capabilities

- SoftGlass window decorations.
- Window movement and resizing.
- System cursor integration.
- Clipboard and keyboard text editing.
- Popup positioning and nested menus.
- Outside-click and Escape dismissal.
- SDL3 portable file chooser integration.
- Independent Debian runtime execution.
- All twelve runtime acceptance tests passed.

### Linux file dialogs

SDL3 supports desktop portal and Zenity providers.
The isolated Debian gallery package depends on Zenity
to provide file dialogs without host D-Bus access.

### Remaining work

- International IME composition validation.
- Platform-independent system services.
- Windows and macOS compilation.
- Hardware-accelerated rendering.
- Authorized NordOS document-access integration.

The native NordOS backend remains independent of SDL3.
