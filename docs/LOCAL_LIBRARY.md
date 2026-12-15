# Local Library C API

## Scanner and index
The scanner API streams directory records. The SQLite catalog stores path, size, modification time and SHA-256. Generation-based scans remove stale rows only after a complete error-free scan. Cancellation or storage failure rolls back the scan transaction. Exact duplicate enumeration returns each file with its SHA-256 and group size.

## Filtering and sorting
Query terms are ANDed. Quoted phrases remain one term and a leading minus negates a term. Prefixes supported today are name:, ext: and tag:. Included tag filters are ANDed; excluded tag filters are ORed. Sorting is in-place and stable for name, size and modification time.

## Thumbnail cache
The cache API is in include/picturemobver/pmv_thumbnail.h. The cache directory must already exist. A renderer callback receives the source path, maximum dimensions and a temporary output path; it must write a PNG there. The cache computes a key from source path, size, modification time and requested dimensions, atomically moves the generated PNG into the cache directory and tracks its size in SQLite. Least-recently-used files are removed when the byte budget is exceeded. A cache hit returns the existing PNG path without invoking the renderer.

The decoder/renderer callback is deliberately independent of Win32/Avalonia/other UI frameworks. The caller controls which C image codec implementation is used.

## Limitations
Windows scanning currently uses ANSI paths. The thumbnail cache stores generated previews but does not yet include a built-in decoder. Perceptual hashes, viewer-original cache and prefetch remain unfinished.
