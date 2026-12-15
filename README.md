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

The recommended Windows setup is Visual Studio with the **Desktop development with C++** workload,
CMake, Ninja, and [vcpkg](https://github.com/microsoft/vcpkg).

Install vcpkg and bootstrap it:

```powershell
git clone https://github.com/microsoft/vcpkg.git C:\\dev\\vcpkg
C:\\dev\\vcpkg\\bootstrap-vcpkg.bat
$env:VCPKG_ROOT = "C:\\dev\\vcpkg"
```

The repository manifest installs libcurl, OpenSSL, and SQLite3. Configure and build with:

```powershell
cmake --preset windows-vcpkg
cmake --build --preset windows-vcpkg
ctest --preset windows-vcpkg
```

For an optimized build, use the `windows-vcpkg-release` configure and build presets.

### Visual Studio

`PictureMobver.slnx` is a lightweight XML solution that groups the repository's source,
headers, tests, build files, and documentation in Solution Explorer. It is a file-organizing
solution, not a generated CMake/MSBuild project, so it does not configure or build the CMake
targets by itself.

For full Visual Studio CMake integration (CMake configuration, IntelliSense, target selection,
build, and debugging), use **File → Open → Folder** and select the repository root, then choose
the **Windows x64 (vcpkg)** CMake configure preset. Ensure `VCPKG_ROOT` is set in the
environment used to launch Visual Studio. You can also open `CMakeLists.txt` through the
CMake folder workflow; do not expect opening the `.slnx` file to activate CMake integration.

If dependencies are already installed system-wide, the project can also be configured without
vcpkg by using a regular CMake generator and making CURL, SQLite3, OpenSSL, and Threads
discoverable by CMake.
