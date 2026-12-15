# Desktop UI

## Technology

The Windows desktop application is written in C17 and uses:

- **Nuklear** for immediate-mode widgets and layout.
- **Win32** for the application window, message loop and native folder selection.
- **OpenGL 1.1 / WGL** as a small C rendering backend for Nuklear draw commands.
- **Win32** message handling translated directly into Nuklear input events.
- **PictureMobver C ABI** for engine and Local Library operations.

There is no WebView, browser runtime, HTML, CSS, JavaScript, C++/CLI or C++ UI layer.

Nuklear is fetched by CMake from the upstream repository at a pinned commit. Its public-domain/MIT dual license is documented in the upstream repository. The application owns its OpenGL context and translates Nuklear's draw-command stream into OpenGL 1.1 textured triangles. No Nuklear demo backend or GDI drawing API is used. Win32/WGL still uses the Windows pixel-format and buffer-swap entry points required to create and present an OpenGL surface.

## Boundaries

- `src/ui/win32/main.c` owns the Win32 window, application lifetime, engine client and native folder picker.
- `src/ui/nuklear/desktop_ui.c` owns the Nuklear context, theme, navigation, Win32 input translation, font atlas, OpenGL context and draw-command renderer.
- `src/ui/nuklear/library_gallery.c` owns the Local Library thumbnail texture cache and paginated Nuklear image grid.
- `src/ui/nuklear/desktop_ui.h` is the small boundary between the Win32 host and the Nuklear view.
- `include/picturemobver/*.h` remains the only interface between the desktop client and the engine.

Do not pass Nuklear, HWND, HDC or other UI types into the engine library. Keep application operations behind the public C API and UI callbacks.

## Current UI

The first shell contains:

- Overview dashboard.
- Local Library page with native folder selection and recursive scan.
- Gallery, Downloads, Tags and Settings navigation placeholders.
- Dark theme and a responsive workspace layout.

The OpenGL backend uses Nuklear exclusively for widgets, layout, focus and input state; OpenGL is only the rasterization layer. The current scan runs synchronously on the UI thread. This is intentionally a first integration step; move long-running scans to a worker and marshal progress/results back to the UI thread before using it for very large folders.

The Local Library page currently reports the number of discovered files. Thumbnail grid rendering, virtualized item presentation, original-image viewing, duplicate review, gallery providers and download queue controls are not connected to the UI yet.

## Build

The Nuklear dependency is populated during the first CMake configure. The build therefore requires access to GitHub unless the FetchContent source is already cached.

Build the solution with **Ctrl+Shift+B** and run `PictureMobver.exe` with **F5**. The Visual Studio project must continue to launch the EXE host, never the engine DLL.
