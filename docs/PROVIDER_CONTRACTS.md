# Provider contracts

This document maps the existing C# provider abstraction to the C ABI.

## Existing behavior being preserved

The source application's unified provider contract exposes:
- stable source ID and display name;
- declared capabilities, not runtime-type probing;
- search and optional tag suggestions;
- preview/original URL and provider-specific original fallback resolution;
- viewer media count and indexed media opening;
- resumable media responses, including HTTP status, range offsets, ETag, Last-Modified and Retry-After;
- normal post downloads and single-image downloads;
- stable destination filename generation;
- archive-completion checks for providers that download gallery containers.

The C contract models these as pmv_provider_descriptor, capability flags and a callback vtable. The host owns provider context. The library copies descriptor strings and the callback table when registering a provider.

## Provider capability flags

| C capability | Existing application behavior |
| --- | --- |
| PMV_PROVIDER_SEARCH | Search posts |
| PMV_PROVIDER_TAG_SUGGESTIONS | Suggest tags for an input prefix |
| PMV_PROVIDER_PAGINATION | Numeric page or opaque cursor pagination |
| PMV_PROVIDER_AUTHENTICATION | Session or account credentials required/supported |
| PMV_PROVIDER_COLLECTIONS | Boards, galleries or other grouped collections |
| PMV_PROVIDER_MULTIPLE_MEDIA | Multiple viewer/download media items per post |
| PMV_PROVIDER_RESUMABLE_DOWNLOADS | Range-aware shared transfer |
| PMV_PROVIDER_ORIGINAL_MEDIA | Resolve original rather than preview/sample |
| PMV_PROVIDER_SINGLE_IMAGE_DOWNLOAD | Download one representative image from a collection |
| PMV_PROVIDER_ARCHIVE_COMPLETION | Verify archive completeness using provider semantics |
| PMV_PROVIDER_WEBVIEW_SESSION | Host supplies authenticated browser/session capture |
| PMV_PROVIDER_VIEWER_MEDIA | Open indexed viewer media |
| PMV_PROVIDER_DIRECT_DOWNLOAD | Provider-managed direct post download |

Capabilities are declarations, not guesses. A provider must implement the required callbacks for every capability it advertises. A host must not infer support by inspecting a provider's concrete implementation.

## Provider inventory and special cases

| Provider | Contract notes to preserve |
| --- | --- |
| Danbooru | Tag search, pagination, rating and source-specific filters |
| Gelbooru | API and HTML fallback; distinguish thumbnail, sample and original URLs |
| e621 | Authentication/rate limits and source-specific tag/filter semantics |
| yande.re | Booru search and original-media resolution |
| Konachan | Booru search and file metadata |
| Safebooru | Booru search and supported filter subset |
| Rule34 | API parsing plus existing WebView path; never substitute thumbnail for original |
| E-Hentai | Gallery/archive semantics, single-image download, quota/509 behavior and alternate-server recovery |
| Wallhaven | Search filters, paging and original-file selection |
| Pixiv | Authenticated sessions, illustrations with multiple media pages and original URLs |
| Zerochan | Existing page parsing and WebView/session path where required |
| Pinterest | API path plus WebView capture/session path; board/collection semantics |
| X/Twitter | WebView/session capture, post metadata and media-key handling |

This is the migration checklist, not a claim that these providers are implemented in C yet.

## Callback and memory rules

- pmv_string_view is a borrowed UTF-8 byte range. It is not required to be null-terminated.
- Search request strings and filter arrays are borrowed for the duration of the callback.
- Search results and suggestion arrays remain provider-owned. If a matching destroy callback is present, the host calls the release API exactly once. If no destroy callback is present, the provider must return storage valid for the provider lifetime.
- pmv_provider_info string views and supported-filter views are borrowed from the registered provider and remain valid until the client is destroyed.
- The provider context pointer remains caller-owned and must outlive the registered provider and all operations using it.
- A media response owns its response context. Its close callback must release the stream/HTTP response exactly once.
- No callback may retain request pointers after it returns unless explicitly documented by a future asynchronous API.

## Current implementation

The C17 foundation currently provides:
- public gallery/search structures;
- provider capability flags;
- provider registration and duplicate source-ID rejection;
- public dispatch for original URL resolution, viewer media, resumable media responses, filenames, direct downloads, single-image downloads and archive-completion checks;
- copied provider metadata and supported filters;
- search and tag-suggestion callback dispatch;
- release hooks for callback-owned result memory.

HTTP, concrete provider implementations, authentication/session storage and transfer workflows are later milestones.


## Shared download failure taxonomy

The source application uses one failure taxonomy for both queued and sequential downloads. The C API preserves the same categories:

| Category | Meaning | Retry |
| --- | --- | --- |
| TRANSIENT | Network interruption, timeout, HTTP 408/425 or 5xx | Yes |
| RATE_LIMITED | HTTP 429 or 509, with optional Retry-After | Yes |
| MISSING | HTTP 404 or 410 | No |
| REJECTED | Other non-success HTTP responses or invalid media | No |
| LOCAL_IO | Filesystem/storage failures | No |

HTTP status mapping is implemented by pmv_classify_http_failure. Retry delay uses a server-provided Retry-After date first, then Retry-After milliseconds, then the caller's fallback delay. A past Retry-After date produces zero delay. The classifier does not retry missing media, rejected responses or local I/O errors.
