# Local Library C API

## Scanner
The public API is in include/picturemobver/pmv_library.h. Directory enumeration is recursive by default and streams borrowed records to the caller. Copy the path if it must outlive the callback. Returning zero from the item callback cancels enumeration. Directory access errors are reported independently and scanning continues. Symbolic links are skipped.

Supported extensions: JPG/JPEG, PNG, GIF, WebP, AVIF, BMP, TIFF and JXL. Hidden entries are excluded by default. max_depth bounds recursion. Windows currently uses the ANSI Win32 file API; full Unicode path support remains a known gap. POSIX builds use opendir/lstat.

## Filtering
Query terms are ANDed. Quoted phrases remain one term and a leading minus negates a term. Supported prefixes are name:, ext: and tag:. Plain terms search file names and tag names. Included tag filters are ANDed; excluded tag filters are ORed. Tag filtering requires a tag store.

The C# search syntax also supports local: and source:; those distinctions will be added when provider-origin metadata is projected into filter records.

## Sorting
Sort is in-place and stable for name, size and modification time, ascending or descending. The caller owns the array and its strings.

## Current limitations
The scanner is synchronous; invoke it from a worker thread to keep a UI responsive. It streams records and deliberately does not retain a complete in-memory catalog. Persistent file indexing, incremental rescan, thumbnail decoding/cache, duplicate hashing and viewer media cache/prefetch are separate next steps.
