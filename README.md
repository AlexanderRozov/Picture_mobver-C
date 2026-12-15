# PictureMobver C

A C17 implementation of the PictureMobver gallery search and download engine.

The first porting scope is deliberately limited to existing gallery functionality:
- provider discovery and search;
- post metadata and media candidates;
- single-item, queue and Download All workflows;
- resumable/recoverable downloads, retries, cancellation and progress;
- provider-specific authentication, pagination and request throttling.

Image generation, AI features, Character Studio, local image retouching and the local-library viewer are out of scope.

## Design

The reusable engine is a C library with a stable C ABI. UI applications and language bindings call the same public API; no C++ is used in the project.

The initial implementation target is C17. Third-party dependencies may be written in C. The public API uses opaque handles, fixed-width types, explicit ownership and callbacks.

## Status

The repository is being initialized. See [docs/PORTING_PLAN.md](docs/PORTING_PLAN.md) for the migration scope and milestones.
