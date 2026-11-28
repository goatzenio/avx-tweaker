# AVX Tweaker

![AVX Tweaker](assets/banner.png)

A lightweight Windows optimization utility built with C++17, DirectX 11, and Dear ImGui.

## Overview

AVX Tweaker provides system optimization controls, service management, debloating tools, and network diagnostics in a responsive desktop interface. The AVX edition uses a deep-black interface with a premium emerald accent while retaining the original application's behavior and workflows.

## Key Features

- **System Tweaks**: Reversible OS adjustments including process scheduling, core parking, power plan tuning, and timer configurations.
- **Service Management**: Profiles to adjust background service configurations.
- **Debloater**: Detection and uninstallation of unnecessary built-in packages and applications.
- **Network Diagnostics**: Latency and bufferbloat measurement with DNS flush and network stack reset tools.
- **System Restore**: Automated restore point creation before applying system changes.
- **DirectX 11 Interface**: Hardware-accelerated UI with animated shader effects and responsive controls.

## Typography

The interface ships with two embedded typefaces, so it renders identically on every Windows install:

- **Titillium Web** — body text, labels, and controls. Chosen for its technical, squared character and excellent legibility at small sizes.
- **Chakra Petch** — display headings, page titles, and large numeric readouts. A distinctive squared techno face that gives AVX its own identity.

Both are rasterized with supersampled glyphs for sharp edges at any DPI. Fonts are licensed under the SIL Open Font License 1.1; license texts are in `assets/fonts/`.

## Building from Source

### Prerequisites

- Windows 10 or 11 (64-bit)
- Visual Studio 2019 or 2022 with Desktop Development with C++ installed

### Build Steps

Run the build script from PowerShell or Command Prompt:

```cmd
build.bat
```

The compiled binary will be placed in `build\AVXTweaker.exe`.

## Project Structure

```
.
├── assets/          # Application icons and game artwork
├── external/        # Minimal vendored dependencies (Dear ImGui)
├── src/             # Source code
│   ├── app.cpp      # UI view and state management
│   ├── app.h        # UI interfaces and constants
│   ├── assets.h     # Embedded icon data
│   ├── assets_games.h # Embedded artwork data
│   ├── main.cpp     # Win32 entry point and DirectX 11 setup
│   ├── sys.cpp      # System backend and tweak implementations
│   ├── sys.h        # System backend header
│   └── tunnel.h     # Background shader definition
├── build.bat        # Command-line build script
└── README.md
```

## Branding

AVX Tweaker is the AVX-branded edition of the application. Application data is stored in `%LOCALAPPDATA%\AVXTweaker`.
