# Local tag store

The local tag store is the first persistence component of the Local Library port. It is intentionally independent of the download queue and media catalog.

## Behavior

- Local tags and provider-origin tags are stored as separate assignments.
- Provider assignments retain their source ID.
- Duplicate assignments are ignored by a composite primary key.
- Clearing local tags for a file does not touch provider tags.
- Removing a provider tag requires the exact source ID.
- Namespace and name are stored separately; input parsing remains the caller's responsibility.

## API and ownership

See `include/picturemobver/pmv_tags.h`.

The store owns its SQLite connection. Input strings are borrowed for each call. The visit callback receives borrowed strings valid only during that callback. Returning zero from the visitor stops enumeration successfully.

The database uses WAL mode and FULL synchronous writes. It does not modify media files or the download queue.
