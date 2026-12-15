# PictureMobver C

A C17 port of the existing PictureMobver desktop application. The goal is to preserve current functionality in pure C, not create a downloader-only rewrite.

## Scope
- Gallery search and existing providers.
- Download queue, Download All, sequential downloads and recovery.
- Local folder browser, previews, sorting, move/copy and undo.
- Existing Local Library and manual Retouch workflows.
- Desktop GUI and current user-facing workflows.

Excluded: image generation, generative AI, Character Studio / MindReflections and new product features.

## Architecture
The reusable engine is a C17 library with a stable C ABI. Desktop GUI, CLI clients and language bindings use the same public contracts. No C++ code or C++ runtime is used. Public APIs use opaque handles, explicit ownership and stable status codes; no UI framework types cross the ABI.

## Current status
The foundation includes CMake, libcurl, SQLite, OpenSSL SHA-256, HTTP sessions, provider-neutral contracts, failure classification, persistent download queue, local/provider tag persistence, recursive Local Library scanning, query filtering, positive/negative tag filters, sorting, persistent file indexing, exact SHA-256 duplicate grouping, 64-bit dHash candidate matching, bounded thumbnail file cache and a persistent viewer-original disk cache with active-item pinning and a staging callback for prefetch.

A built-in C thumbnail renderer now decodes JPEG, PNG, TGA, BMP, PSD, GIF first-frame, HDR and PNM through vendored stb libraries, resizes to fit the requested bounds and writes PNG. The callback remains available for custom rendering. SVG, WebP, AVIF, TIFF and animated-frame selection are not supported by the built-in renderer yet. The Local Library index now stores 64-bit dHash fingerprints and can enumerate candidate matches by Hamming distance against a reference image; a review UI and more robust crop/rotation-aware matching remain pending. The ordered viewer sequence API selects and pins the current original and prepares the next N media items through a cancellable staging callback; `prefetch_ahead` should be scheduled on a worker thread. The scanner currently uses ANSI Win32 paths; full Unicode path support remains pending. Concrete provider adapters and the streaming download engine are also not implemented yet.

## Building on Windows

Required:
- Visual Studio 2026 with the **Desktop development with C++** workload (MSVC v145 and the Visual Studio 2026 CMake component).
- CMake available in the Visual Studio installation or on `PATH`.
- vcpkg installed at `C:\\dev\\vcpkg`.

The repository's vcpkg manifest installs libcurl, OpenSSL, and SQLite3. The preset points to
`C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake`, so no `VCPKG_ROOT` environment variable is
required for this repository.

### Build from Visual Studio

The CMake preset uses the `Visual Studio 18 2026` generator. Open `PictureMobver.slnx`. Select **Debug|x64** or **Release|x64**, then use **Build → Build
Solution** (Ctrl+Shift+B). The solution contains a Makefile-style Visual C++ project which
runs the corresponding CMake configure preset and builds all CMake targets, including the
test executables. The C17 library remains compiled by CMake; the wrapper does not compile C
sources independently.

Use **Build → Clean Solution** to clean CMake outputs for the selected configuration.
Tests can be run from a Developer PowerShell in the repository root:

```powershell
ctest --test-dir out/build/windows-vcpkg --output-on-failure
```

For Release, use `out/build/windows-vcpkg-release` instead.

### Build from command line

The same CMake presets can be used without opening Visual Studio:

```powershell
cmake --preset windows-vcpkg
cmake --build out/build/windows-vcpkg --config Debug --parallel
ctest --test-dir out/build/windows-vcpkg --output-on-failure
```

For Release, use `windows-vcpkg-release` and `out/build/windows-vcpkg-release`.
