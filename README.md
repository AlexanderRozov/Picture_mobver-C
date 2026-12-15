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
The foundation includes CMake, libcurl, SQLite, OpenSSL SHA-256, HTTP sessions, provider-neutral contracts, failure classification, persistent download queue, local/provider tag persistence, recursive Local Library scanning, query filtering, positive/negative tag filters, sorting, persistent file indexing, exact duplicate grouping and a bounded SQLite thumbnail-file cache with renderer callback.

Thumbnail decoding is intentionally supplied through a C callback so the engine stays independent from UI frameworks. Perceptual duplicate review and viewer-original staging/cache/prefetch are still pending. The scanner currently uses ANSI Win32 paths; full Unicode path support remains pending. Concrete provider adapters and the streaming download engine are also not implemented yet.
