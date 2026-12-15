# PictureMobver C — Porting plan

## Scope
Port existing C# PictureMobver functionality without redesigning or dropping difficult features. Include gallery providers/search, authentication, downloads and recovery, local folder browser, Local Library tags/filtering/duplicates/previews/viewer, existing manual Retouch, Win32 GUI and C#/Python bindings. Exclude image generation, generative AI and Character Studio / MindReflections.

## Compatibility rules
1. Preserve provider-specific behavior.
2. Keep exactly three global download lanes.
3. Keep Download All discovery, sequential viewer traversal and queue persistence as separate workflows.
4. Classify 404/410 as missing, 429 as rate-limited, timeouts/interrupted streams/5xx as transient, invalid media/challenge pages as rejected, filesystem errors as local I/O.
5. A sample file is never an original success.
6. Write to unique .part files, validate, then atomically finalize.
7. Cancellation cleans temporary files without discarding completed outcomes.
8. Provider and local workflows need deterministic offline tests.

## C ABI
C17 implementation only; no C++ translation units or runtime. Use opaque handles, stable status values, struct_size versioning and explicit ownership. Callback records are borrowed only for callback duration unless stated otherwise. No UI toolkit types cross the ABI.

## Architecture
```text
Win32 GUI (C) / CLI / C# P/Invoke / Python ctypes
                       |
                   Public C ABI
                       |
                PictureMobver Core (C17)
             |          |          |
          Providers   Library    Storage
             |          |          |
           libcurl   C codecs    SQLite
```

Win32 is the first GUI target. C# uses P/Invoke and Python uses ctypes. Image dependencies must expose C APIs; do not add C++ OpenCV.

## Milestones

### M0 — Repository and ABI foundation
- [x] C17 project, public client ABI and lifecycle.
- [x] Core smoke tests and build configuration.
- [ ] ABI ownership and consumer compile tests.

### M1 — Core models and provider contracts
- [x] Provider descriptors, capabilities, registry and search contracts.
- [x] Failure classification and Retry-After handling.
- [x] Provider compatibility documentation.

### M2 — Network and providers
- [x] libcurl HTTP transport, sessions, cookies, headers, cancellation and progress.
- [ ] Provider adapters, parsing fixtures, throttling and WebView session bridge.

### M3 — Download engine, queue and recovery
- [x] SQLite persistent queue, dedupe, transactional claiming and recovery.
- [ ] Streaming .part downloads, SHA-256, validation and atomic finalization.
- [ ] Three worker lanes, per-provider rate gates, retry and progress.
- [ ] Separate Download All and sequential viewer workflows.

### M4 — Local library, viewer and manual retouch
- [x] SQLite local/provider tag persistence with provenance.
- [x] Recursive directory scan with depth limit, hidden-file option and callback cancellation.
- [x] Query filtering with AND terms, quoted phrases, negation, name/ext/tag terms.
- [x] Positive and negative tag filters.
- [x] Sorting by filename, size and modified time.
- [x] SQLite file catalog with generation-based scan reconciliation.
- [x] SHA-256 file fingerprints and exact duplicate group enumeration.
- [x] 64-bit dHash fingerprints and Hamming-distance candidate search for visually similar images.
- [x] Bounded SQLite thumbnail cache with LRU eviction and serialized cache operations.
- [x] Built-in C thumbnail decoder/resizer/PNG renderer for JPEG, PNG, TGA, BMP, PSD, first-frame GIF, HDR and PNM.
- [x] Persistent viewer-original cache, active-item pinning and cancellable staging callback for prefetch.
- [x] Ordered viewer sequence API with current-item selection and configurable prefetch-ahead window.
- [ ] Crop/rotation-aware perceptual matching and duplicate review UI.
- [ ] Provider-specific original/sample selection and automatic cancellation of stale prefetch when navigation changes.
- [ ] File move/copy, collision-safe naming and undo.
- [ ] Manual retouch is outside the current work slice.

### M5 — GUI, language bindings and release
- [ ] Win32 GUI over public C ABI.
- [ ] CLI sample, C# P/Invoke and Python ctypes.
- [ ] Provider/session bridge and packaging.
- [ ] Offline regression suite and parity verification.

## Local Library behavior reference
The C# implementation is the behavioral source of truth. Query terms use AND semantics; quoted phrases are one term; a leading minus negates a term. Prefixes include name:, ext:, local:, source: and tag:. Included tags are ANDed and excluded tags are ORed. Provider tag provenance is retained. The viewer protects the active original from LRU eviction and cancels stale prefetch when selection changes.

## Definition of done
Compilation alone is not feature parity. Local scan, tag filtering, sorting, duplicate classification, preview cache bounds, original selection, prefetch cancellation and restart behavior require deterministic tests.
