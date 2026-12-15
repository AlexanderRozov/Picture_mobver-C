# PictureMobver C

A C17 port of the existing PictureMobver desktop application.

The goal is to preserve the functionality that already exists in the C# application while keeping the implementation in pure C. This is not a reduced downloader-only rewrite.

## Scope

Included in the port:
- gallery search and all existing providers;
- download queue, Download All, sequential downloads and recovery;
- local folder browser, previews, sorting, move/copy and undo;
- existing Local Library functionality;
- existing manual Retouch/inpainting tool;
- the desktop GUI and all current user-facing workflows.

Excluded:
- image generation and generative AI;
- new AI features and Character Studio / MindReflections;
- new product functionality that is not present in the existing application.

Existing limitations are preserved too; this port does not silently add new behavior such as animated GIF playback where the source app does not have it.

## Architecture

The reusable engine is a C17 library with a stable C ABI. The desktop GUI, CLI clients and language bindings use the same public contracts. No C++ code or C++ runtime is used in the project.

The public API uses opaque handles, explicit ownership and stable status codes. No UI framework types cross the ABI.

## Current status

The repository foundation is in place:
- C17 static/shared library build with CMake and libcurl;
- reusable libcurl HTTP client with redirects, headers, bearer authorization, per-request cookies, persistent cookie sessions, referer, timeouts, bounded response bodies, cancellation and transfer progress;
- public client lifecycle and configuration API;
- version and status APIs;
- core smoke tests, including provider registration and search dispatch;
- provider-neutral gallery/search models and capability flags;
- provider registration, metadata enumeration, search, tag-suggestion, viewer-media and download callback dispatch;
- shared transient/rate-limited/missing/rejected/local-I/O failure categories and Retry-After handling;
- SQLite persistent download queue with duplicate suppression and restart recovery;
- SQLite local tag assignments with separate local/provider provenance, exact-source removal and local-only clearing;
- provider compatibility matrix and memory-ownership rules;
- porting scope, ABI rules and migration milestones.

The local tag store is the first Local Library persistence component; folder scanning, preview decoding, sorting/move/undo, duplicate review, viewer sessions and manual retouch are not yet ported. Concrete provider adapters and the streaming download engine are also not implemented yet. See [docs/PORTING_PLAN.md](docs/PORTING_PLAN.md), [docs/PROVIDER_CONTRACTS.md](docs/PROVIDER_CONTRACTS.md), [docs/HTTP.md](docs/HTTP.md), [docs/QUEUE.md](docs/QUEUE.md) and [docs/ABI.md](docs/ABI.md).

## Build

Requirements: CMake 3.20+, a C17 compiler, libcurl, SQLite and platform thread support.

```sh
cmake -S . -B build -DPMV_BUILD_TESTS=ON -DCMAKE_TOOLCHAIN_FILE=<path-to-vcpkg>/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
ctest --test-dir build --build-config Release --output-on-failure
```

Build a static library:

```sh
cmake -S . -B build-static -DPMV_BUILD_SHARED=OFF
cmake --build build-static --config Release
```

## Persistent queue foundation

The SQLite-backed queue API is available in `picturemobver/pmv_queue.h`. It provides idempotent enqueue, transactional item claiming, retry/permanent-failure transitions, completion recording, status counts and restart recovery. See [docs/QUEUE.md](docs/QUEUE.md). The queue is the persistence primitive; the streaming download engine and three-lane scheduler are still being ported.

## Local tag persistence

The SQLite-backed tag store is available in `picturemobver/pmv_tags.h`. Local and provider tags are stored separately; clearing local tags does not affect provider metadata. See [docs/TAGS.md](docs/TAGS.md).
```
