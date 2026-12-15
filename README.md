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
The reusable engine is a C17 library with a stable C ABI. The Windows desktop host is a separate native Win32 C executable using Nuklear for immediate-mode UI and a native OpenGL 1.1 renderer. There is no WebView, HTML, JavaScript, browser runtime or C++ code. CLI clients and language bindings can use the same public contracts. Public APIs use opaque handles, explicit ownership and stable status codes; no UI framework types cross the ABI.

## Current status
The foundation includes CMake, libcurl, SQLite, OpenSSL SHA-256, HTTP sessions, provider-neutral contracts, failure classification, persistent download queue, local/provider tag persistence, recursive Local Library scanning, query filtering, positive/negative tag filters, sorting, persistent file indexing, exact SHA-256 duplicate grouping, 64-bit dHash candidate matching, bounded thumbnail file cache and a persistent viewer-original disk cache with active-item pinning and a staging callback for prefetch.

A built-in C thumbnail renderer now decodes JPEG, PNG, TGA, BMP, PSD, GIF first-frame, HDR and PNM through vendored stb libraries, resizes to fit the requested bounds and writes PNG. The callback remains available for custom rendering. SVG, WebP, AVIF, TIFF and animated-frame selection are not supported by the built-in renderer yet. The Local Library index now stores 64-bit dHash fingerprints and can enumerate candidate matches by Hamming distance against a reference image; a review UI and more robust crop/rotation-aware matching remain pending. The ordered viewer sequence API selects and pins the current original and prepares the next N media items through a cancellable staging callback; `prefetch_ahead` should be scheduled on a worker thread. The scanner currently uses ANSI Win32 paths; full Unicode path support remains pending. Concrete provider adapters and the streaming download engine are also not implemented yet.

The Nuklear desktop shell now has a dark native workspace with sidebar navigation (Overview, Local Library, Gallery, Downloads, Tags and Settings). Local Library scanning and thumbnail generation run on a worker thread; generated PNG thumbnails are stored in a persistent SQLite-backed LRU cache under `%TEMP%\\PictureMobverC` (512 MiB default). The page displays a five-column thumbnail grid with 100 images per page and a selected-thumbnail preview. OpenGL textures are cached in the UI with a bounded 256-texture limit. Gallery, Downloads, Tags and Settings remain navigation placeholders; original-resolution viewing, virtualized scrolling, duplicate review and cancellation are pending. Nuklear is fetched at a pinned upstream revision during CMake configuration. A small in-project OpenGL 1.1 backend renders Nuklear draw commands; no GDI-based rendering, WebView, browser runtime or C++ UI layer is used.

## Building on Windows

Required:
- Visual Studio 2026 with the **Desktop development with C++** workload (MSVC v145 and the Visual Studio 2026 CMake component).
- CMake 3.21+ (Visual Studio, CLion, or a copy on `PATH`).
- vcpkg installed at `C:\\dev\\vcpkg` (or set `VCPKG_ROOT`).

The repository's vcpkg manifest installs libcurl, OpenSSL, and SQLite3.

Use **CMake presets** so Visual Studio and CLion share the same dependencies. If an IDE already
configured the project without vcpkg, reset the CMake cache (delete `out/build/*` or
`cmake-build-*`) and reload.

### Build and run from Visual Studio

Open `PictureMobver.slnx`. Select **Debug|x64** or **Release|x64**, then **Build → Build
Solution** (Ctrl+Shift+B). The Makefile-style project runs the `windows-vcpkg` Ninja
Multi-Config preset and builds the shared engine, Win32 desktop executable and tests.

Press **F5** to launch `PictureMobver.exe` under the Visual Studio debugger. The DLL remains
a library and is loaded by the desktop executable; it is never launched directly. The desktop
window uses Nuklear with a native Win32/WGL + OpenGL backend. Use **Local Library → Choose folder and scan**
to exercise the current recursive C library scanner.

You can also **File → Open → Folder** / **Open → CMake** on `CMakeLists.txt` and pick the
`windows-vcpkg` preset. The optional `windows-vs` preset uses the Visual Studio 18 2026
generator (needs CMake 4.2+ from Visual Studio or CLion).

```powershell
ctest --preset windows-vcpkg
```

Release uses the same build tree with `--config Release` (`cmake --build --preset windows-vcpkg-release`).

### Build from CLion

1. Open the repository folder (`CMakeLists.txt` at the root).
2. **Settings → Build, Execution, Deployment → Toolchains**: add **Visual Studio**
   (not the bundled MinGW) and make it the default.
3. **Settings → Build, Execution, Deployment → CMake**: enable presets and select
   **clion-debug** (or **clion-release**).
4. **Reset Cache and Reload CMake Project**, then **Build → Build Project**.

`clion-debug` uses Ninja + MSVC + vcpkg (`x64-windows`). If you stay on bundled MinGW,
choose **clion-mingw-debug** instead; the first configure compiles curl, OpenSSL and SQLite
for `x64-mingw-dynamic`.

```powershell
cmake --preset clion-debug
cmake --build --preset clion-debug
ctest --preset clion-debug
```

### Build from command line

```powershell
cmake --preset windows-vcpkg
cmake --build --preset windows-vcpkg
ctest --preset windows-vcpkg
```

For Release: `windows-vcpkg-release`. For a CLion-style Ninja tree: `clion-debug`.
