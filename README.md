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

A built-in C thumbnail renderer now decodes JPEG, PNG, TGA, BMP, PSD, GIF first-frame, HDR and PNM through vendored stb libraries, resizes to fit the requested bounds and writes PNG. The callback remains available for custom rendering. SVG, WebP, AVIF, TIFF and animated-frame selection are not supported by the built-in renderer yet. Perceptual duplicate matching remains pending. Viewer prefetch is invoked synchronously by the ABI caller and should be scheduled on a worker thread; the staging callback receives the shared cancellation token. The scanner currently uses ANSI Win32 paths; full Unicode path support remains pending. Concrete provider adapters and the streaming download engine are also not implemented yet.
