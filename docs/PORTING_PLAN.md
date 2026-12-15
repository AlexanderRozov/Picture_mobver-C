# PictureMobver C — Porting plan

## Scope
Port the functionality that already exists in the C# PictureMobver application. This is a compatibility port, not a product redesign. Do not remove existing features merely to make the first C release smaller.

Included:
- gallery provider registry, capabilities, search, tag filters, paging and suggestions;
- post metadata and ordered thumbnail/preview/original media candidates;
- provider authentication, cookies, headers, referers and request throttling;
- single-post downloads, persistent queue, Download All and sequential viewer workflows;
- three global download lanes, per-provider request gates and bounded work queues;
- retries, Retry-After handling, cancellation, progress and durable outcomes;
- temporary .part files, response validation, atomic finalization, skip-existing and SHA-256;
- SQLite persistence and restart recovery;
- local-folder browser, recursive scanning, previews, sorting, move/copy and undo;
- Local Library features already present in the source application, including tags and duplicate review;
- existing manual Retouch/inpainting workflow, without adding generative processing;
- the existing desktop GUI and all current user-facing workflows;
- a C ABI so the engine can also be reused from other UI frameworks and languages.

Excluded:
- image generation and generative AI;
- new AI workflows and Character Studio / MindReflections;
- new product features that do not exist in the current C# application.

## Compatibility rules

1. Preserve current behavior and provider-specific semantics; do not drop difficult providers.
2. Keep exactly three global download lanes initially. Per-provider gates may lower concurrency, never raise the global cap.
3. Keep persistent queue, discovery-driven Download All and sequential traversal as separate workflows. Share item transfer and outcome recording, not their workflow state machines.
4. Classify 404/410 as missing, 429 as rate-limited, timeouts/interrupted streams/5xx as transient, challenge pages and invalid media as rejected, and local filesystem errors as local I/O.
5. A reduced/sample file is never reported as an original success.
6. Write to unique temporary files, validate, then atomically finalize. Never expose partial files as completed.
7. Cancellation is a normal terminal state and cleans temporary files without discarding completed outcomes.
8. Provider behavior must be testable offline with fixtures and a local HTTP server. Live tests are opt-in.

## Provider inventory

The source README currently lists Danbooru, Gelbooru, e621, yande.re, Konachan, Safebooru, Rule34, E-Hentai, Wallhaven, Pixiv, Zerochan, Pinterest (API and WebView capture), and X/Twitter (WebView capture).

Provider-specific constraints:
- E-Hentai has gallery/archive and single-image semantics, quota/509 handling and alternate-server recovery.
- Pixiv may require authenticated sessions and can expose multiple media items per post.
- Pinterest and X/Twitter need a host-provided WebView/session capture bridge; they must not be treated as ordinary public JSON APIs.
- Gelbooru has API and HTML fallback paths. Full-size URL resolution must be tested independently of thumbnail retrieval.
- Rule34 and Zerochan have direct provider and WebView-related paths in the current desktop app.

This inventory is a checklist, not a claim that these adapters have already been ported. Completion requires tested search, metadata mapping, media resolution, auth, throttling and error handling.

## C API design

- C17 only for project-owned implementation code. No C++ translation units or C++ runtime.
- Public headers expose a C ABI and are usable from C++ consumers via extern "C" guards.
- Opaque handles own their internal state.
- Every returned string/buffer has a documented lifetime and matching release function.
- Callbacks carry a caller context pointer and are not invoked while internal locks are held.
- Long-running operations accept cancellation and report progress using stable C structs.
- No UI framework types cross the ABI.
- ABI structs use struct_size for compatible extension.

## Architecture

```text
Win32 desktop GUI (C) / CLI / C# / Python clients
                       |
                   Public C ABI
                       |
                PictureMobver Core (C17)
          |              |              |
       Providers       Media         Storage
          |              |              |
        HTTP       Image codecs       SQLite
                       |
              Local library / viewer
              Manual retouch pipeline
```

The GUI host is Win32 for the first desktop target: it is native, has a C API and requires no C++ runtime. UI code remains a thin client of the same public C ABI used by language bindings. The engine remains UI-framework independent. The first managed binding is C# P/Invoke; Python uses ctypes. A second GUI toolkit is not introduced until there is a concrete non-Windows target to support.

The C-only requirement applies to implementation and dependencies. Do not pull in C++ libraries such as OpenCV's C++ API. Image decoding and pixel processing must use C libraries or project-owned C code behind the C ABI. The current C# retouch baseline uses OpenCV Telea and Navier–Stokes; matching those algorithms is a dedicated porting task, not a reason to add a C++ dependency.

## Milestones

### M0 — Repository and ABI foundation
- [x] Initialize C17 project and build configuration.
- [x] Add public C header and opaque client handle.
- [x] Add lifecycle, version and status APIs.
- [ ] Add ABI ownership/callback conventions and C/C++ consumer compile tests (C++ is test-only).

### M1 — Core models and provider contracts
- [x] Provider descriptors, capability flags and registry.
- [x] Search request/result/post models, including opaque cursor pagination.
- [x] C callback contracts for search and tag suggestions.
- [x] Provider metadata and supported-filter enumeration.
- [x] Normalize download failure categories and retry-after behavior.
- [x] Document the provider compatibility matrix and special cases.

### M2 — Network and providers
- [x] HTTP client with persistent provider sessions/cookie jar, headers, referer, timeout and cancellation.
- [x] Initial libcurl transport with request headers, authorization/cookie headers, referer, redirect policy, response headers, bounded response body, cancellation and progress.
- [ ] Response validation and provider request gates.
- [ ] Booru providers and HTML fallbacks.
- [ ] E-Hentai gallery/archive behavior.
- [ ] Wallhaven and Pixiv.
- [ ] Zerochan, Rule34 and WebView capture bridge.
- [ ] Pinterest and X/Twitter session capture bridge.

### M3 — Download engine, persistent queue and SQLite recovery
- [ ] Stream media to unique .part files and calculate SHA-256.
- [ ] Validate HTTP status, content type, image signature and expected length.
- [ ] Atomically finalize validated files and preserve skip-existing behavior.
- [ ] Port retry taxonomy, Retry-After handling and source-specific rate limits.
- [ ] Implement exactly three global download lanes and bounded per-provider gates.
- [ ] Implement progress, cancellation and temporary-file cleanup.
- [ ] Add SQLite schema, migrations and durable download outcomes.
- [ ] Implement persistent queue, restart recovery and interrupted-job reconciliation.
- [ ] Port Download All as a discovery/worker workflow with bounded work queues.
- [ ] Port sequential viewer traversal as a separate workflow.
- [ ] Preserve sample/original distinction, duplicate handling and recovery semantics.

### M4 — Local library, viewer and manual retouch
- [ ] Port recursive folder scanning and streaming result batches.
- [ ] Port bounded preview decoding, thumbnail generation and cache behavior for supported formats.
- [ ] Port local navigation, sorting, move/copy, collision-safe naming and undo.
- [x] Add SQLite tag-assignment persistence with separate local/provider provenance.
- [ ] Port positive/negative tag filtering and Local Library search syntax.
- [ ] Port duplicate scanning, exact SHA-256 and perceptual duplicate review.
- [ ] Preserve existing persistence formats or provide tested migrations.
- [ ] Port viewer media sessions, original-media loading, prefetch and cancellation.
- [ ] Port manual Retouch brush/mask editing and undo/clear behavior.
- [ ] Port existing Telea and Navier–Stokes inpainting behavior using C-only implementation/dependencies.
- [ ] Preserve alpha for supported RGBA inputs and save results as a separate PNG.
- [ ] Verify source images are never overwritten.

### M5 — GUI, language bindings and release
- [ ] Build native Win32 GUI in C over the public C ABI.
- [ ] Port existing desktop workflows without removing provider, download, library or viewer capabilities.
- [ ] Add a CLI sample client for exercising the C ABI.
- [ ] Add C# P/Invoke bindings and usage sample.
- [ ] Add Python ctypes bindings and usage sample.
- [ ] Document WebView/session capture bridge contracts for providers that require a browser host.
- [ ] Add C and C++ consumer ABI compile tests (C++ is test-only; implementation remains C).
- [ ] Port provider and local-feature fixtures/regression scenarios from C#.
- [ ] Compare behavior against the source app for each provider and local workflow.
- [ ] Test restart recovery, duplicates, large queues and large folders.
- [ ] Package the library and desktop GUI for the selected platforms.
- [ ] Document build, ABI versioning, integration and deployment.

## Source-of-truth mapping

The C# repository remains the behavioral reference. Before implementing a feature, inspect its Core/Application contracts, Infrastructure adapter and tests. Do not copy C# architecture mechanically; preserve behavior with small C modules and explicit ownership.

Key download components to port:
- IGalleryDownloadQueue and the SQLite-backed queue implementation;
- GalleryPostDownloadService retry/failure semantics;
- DownloadAllCoordinator bounded discovery channel, workers and per-source gates;
- GallerySequentialSession traversal, pause/stop and outcome recording;
- provider media-plan resolution and durable outcome journal.

## Definition of done

Compilation alone is not feature parity. Each provider and workflow must pass deterministic tests for parsing, media URL resolution, transfer validation, retry/cancellation, duplicate/sample handling and persistence recovery. A provider is not complete merely because its thumbnails load.
