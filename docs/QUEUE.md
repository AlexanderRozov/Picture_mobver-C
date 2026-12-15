# Persistent download queue

The public queue API is declared in `picturemobver/pmv_queue.h`. It is a small SQLite-backed persistence primitive; scheduling, HTTP transfer, validation and retry delays remain responsibilities of the download engine.

## Storage guarantees

- SQLite is opened in read/write-create mode with a five-second busy timeout.
- WAL journaling and FULL synchronous mode are enabled.
- Queue identity is the pair `(source_id, post_id)`; duplicate enqueue requests are ignored.
- `pmv_queue_claim_next` claims the oldest pending item in an immediate transaction and increments its attempt counter.
- On startup, call `pmv_queue_recover` before starting workers. It returns all interrupted `DOWNLOADING` items to `PENDING`.
- A worker marks an item complete only after the download engine has validated and atomically finalized the file.
- Retryable failures return to `PENDING`; permanent failures become `FAILED`.

The queue stores the provider-neutral post payload as JSON. The provider adapter owns serialization and deserialization, so the storage layer does not depend on a JSON library or provider-specific schema.

## Ownership and empty queue

`pmv_queue_claim_next` returns `PMV_OK` in both cases. If an item was claimed, `item.struct_size` is set and the string fields are owned by the caller; release them with `pmv_queue_item_release`. If no pending item exists, `item.struct_size == 0`.

The pointers passed to `pmv_queue_visit` are borrowed and valid only for the duration of the callback. Do not retain them.

## Worker flow

1. Open the queue and call `pmv_queue_recover`.
2. Enqueue discovered posts. The unique key makes discovery idempotent.
3. A worker calls `pmv_queue_claim_next`; an empty result has `struct_size == 0`.
4. Download to a unique temporary file, validate status/content/signature/length, calculate SHA-256, then atomically rename.
5. Call `pmv_queue_complete` only after finalization; otherwise call `pmv_queue_fail` with the retryable flag.
6. Release claimed item strings.

The three-worker limit and provider-specific throttles belong to the scheduler, not to this storage primitive. Download All discovery and sequential viewer traversal remain separate workflows.
