# Local Library C API

## Scanner and file index
The scanner API in include/picturemobver/pmv_library.h recursively streams file records. The SQLite catalog in include/picturemobver/pmv_library_index.h stores path, size, modification time and SHA-256. A scan uses a generation number and removes stale entries only when the whole root was scanned without directory or file errors. If the scan is cancelled or a storage error occurs, its transaction is rolled back.

The index computes SHA-256 while streaming files; it checks size and modification time before and after hashing to detect concurrent changes. Exact duplicate enumeration returns each member with its SHA-256 and group size. Perceptual duplicates are not implemented yet.

## Filtering and sorting
Query terms are ANDed. Quoted phrases remain one term and a leading minus negates a term. Prefixes supported today are name:, ext: and tag:. Included tag filters are ANDed; excluded tag filters are ORed. Sorting is in-place and stable for name, size and modification time.

## Limitations
Windows scanning currently uses ANSI paths. Thumbnail decoding/cache, perceptual hashes, viewer-original cache and prefetch remain separate unfinished components. See docs/PORTING_PLAN.md.
