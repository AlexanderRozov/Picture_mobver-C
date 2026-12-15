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
The repository foundation includes CMake, libcurl, SQLite, HTTP sessions, provider-neutral contracts, failure classification, persistent download queue, local/provider tag persistence, recursive Local Library scanning, query filtering, positive/negative tag filters and sorting.

The scanner currently emits borrowed records to the caller; a persistent file catalog/index is not implemented yet. Image decoding, thumbnail generation/cache, duplicate review, viewer-original staging/cache and prefetch are still pending. Concrete provider adapters and the streaming download engine are also not implemented yet.

See docs/PORTING_PLAN.md, docs/PROVIDER_CONTRACTS.md, docs/HTTP.md, docs/QUEUE.md, docs/TAGS.md, docs/LOCAL_LIBRARY.md and docs/ABI.md.

## Build
Requirements: CMake 3.20+, C17 compiler, libcurl, SQLite and platform thread support.

```sh
cmake -S . -B build -DPMV_BUILD_TESTS=ON -DCMAKE_TOOLCHAIN_FILE=<path-to-vcpkg>/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
ctest --test-dir build --build-config Release --output-on-failure
```
