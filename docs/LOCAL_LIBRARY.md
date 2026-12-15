# Local Library C API

## Scanner and index
The scanner API streams directory records. The SQLite catalog stores path, size, modification time and SHA-256. Generation-based scans remove stale rows only after a complete error-free scan. Cancellation or storage failure rolls back the scan transaction. Exact duplicate enumeration returns each file with its SHA-256 and group size.

## Filtering and sorting
Query terms are ANDed. Quoted phrases remain one term and a leading minus negates a term. Prefixes supported are name:, ext:, local:, source: and tag:. Plain terms search file names and tag names. Included tag filters are ANDed; excluded tag filters are ORed. local: matches user-assigned tags; source: matches provider-origin tag names or provider IDs. Sorting is in-place and stable for name, size and modification time.

## Thumbnail cache
The API is in include/picturemobver/pmv_thumbnail.h. The cache directory must exist. A renderer callback receives source path, maximum dimensions and a temporary output path; it must write a PNG. The cache computes a key from source path, size, modification time and dimensions, atomically moves the PNG into the cache directory and applies byte-bounded LRU eviction. The built-in `pmv_thumbnail_render_file` renderer decodes supported raster formats using the vendored stb C libraries, fits images within the requested bounds without upscaling, and writes PNG thumbnails using bilinear resampling. The callback remains available for custom renderers. Images wider or taller than 10000 pixels are rejected. The renderer is independent of the GUI toolkit.

## Viewer original cache and prefetch
The API is in include/picturemobver/pmv_viewer_cache.h. Original media is copied into a persistent cache keyed by provider/source ID, post ID and media index. The cache records local/sample flags, file size and access order. Exactly one active entry can be pinned against eviction. On cache open, active pins from a previous process are cleared.

Prefetch is exposed as a staging callback. Call it from a worker thread; the callback receives a cancellation token and a temporary destination path with the requested media extension. The cache copies the staged file into its managed directory, stores metadata and removes the temporary file. Cache operations are serialized per cache handle, including concurrent prefetch calls. The caller owns cancellation and must wait for workers to finish before closing the cache. Returned media paths are owned by the caller and released with pmv_viewer_media_release.

## Limitations
Windows scanning currently uses ANSI paths. The built-in renderer supports JPEG, PNG, TGA, BMP, PSD, GIF first-frame, HDR and PNM inputs. SVG, AVIF, WebP, TIFF and animated-frame selection are not supported by this renderer. Perceptual hashes, full sequential-viewer state management and provider-specific media selection remain unfinished.
