# Public C ABI conventions

## Language and compatibility

The library is implemented in C17. Public headers are valid C and may be included by C++ consumer code. The implementation and shipped library contain no C++.

Public symbols use the pmv_ prefix. Public enums use stable names. Public structures intended for extension begin with struct_size.

## Handles and ownership

- Public objects are opaque pointers, such as pmv_client *.
- Creation functions write handles through output pointers. The caller owns the handle and releases it with the matching pmv_*_destroy function.
- Input strings and buffers are borrowed for the duration documented by each function.
- Returned strings and buffers must have an explicit lifetime and a matching library release function when allocated.
- Never require consumers to free library memory using their own allocator.

## Errors

Functions return pmv_status. Status values are machine-readable; pmv_status_string is for diagnostics only. Detailed errors must not contain credentials, cookies or signed URLs.

## Callbacks and cancellation

Callbacks carry a caller-owned void *user_data. The library must not retain it beyond the operation unless explicitly documented. Callbacks must not run while internal mutexes are held.

Long-running operations accept cancellation. Cancellation is a normal terminal state, not a generic network failure.

## Threading

Concurrent use of a client is supported only where the API explicitly documents it. Each long-running operation owns its own state. Destroying a client with active operations must cancel and join them or return a documented busy status; it must never free memory still in use.

## UI independence

No window, widget, event-loop, graphics or platform UI types appear in public headers. UI dispatch belongs to the host application.


## Provider contracts

Provider metadata is registered through pmv_provider_register. The library copies the source ID, display name, supported-filter strings and callback table. The provider context pointer remains owned by the caller and must outlive the registered provider.

A pmv_string_view is a borrowed UTF-8 byte range and may not be null-terminated. A pmv_search_request and its filters are borrowed for the duration of the provider callback. Provider search results and suggestion lists are released through their matching pmv_provider_*_release function. If the provider omits a destroy callback, the returned memory must remain valid for the provider lifetime.

Provider capability flags are enforceable declarations. Registration rejects providers that advertise search, tag suggestions, resumable downloads, original-media resolution, multiple viewer media, single-image downloads or archive-completion checks without the required callback.

Provider handles and metadata views are invalidated when the owning client is destroyed. The caller must not destroy provider context while the client can still invoke its callbacks.


Provider operations are invoked through the pmv_provider_* functions. Media responses are initialized by the library before invoking provider callbacks. On callback failure, the library closes any partially opened response. The host must call pmv_media_response_close exactly once after a successful open. Download paths returned as pmv_string_view are borrowed from the provider and remain valid according to that provider's documented lifetime; callers must copy them before retaining them.


## HTTP sessions and cancellation

HTTP clients and sessions are opaque handles. A session belongs to the HTTP client that created it and must be destroyed before that client. A session serializes requests that share its cookie jar. Authorization can be set as a session default or overridden per request.

Cookie jars can be imported/exported as Netscape-format text so the host can persist them in its chosen storage. The C library does not persist credentials automatically.

Cancellation tokens are opaque heap-owned handles. Create and destroy them with the matching API. A token must remain alive for the complete operation and may be cancelled from another thread.
