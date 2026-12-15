# HTTP transport

The initial transport is implemented with libcurl, a C library. It is deliberately independent from provider parsing and from any UI framework.

## Request behavior

A request can specify:
- method, URL and binary request body;
- arbitrary HTTP headers;
- Authorization and Cookie header values;
- Referer;
- per-request timeout and response-size limit;
- cancellation token and upload/download progress callback.

HTTP error status codes are returned as normal HTTP responses. Provider and download layers classify them; the transport only reports transport failures (DNS, TLS, connection, timeout, cancellation and local allocation/limit errors).

Redirects are followed according to the client configuration for anonymous requests. Automatic redirects are disabled when an Authorization header, explicit Cookie header or authenticated session is used, preventing credentials from being forwarded to another host; the provider must inspect and validate Location before following such redirects. Only HTTP and HTTPS protocols are permitted. TLS verification remains enabled by libcurl defaults.

## Response ownership

Response body bytes and header names/values are owned by the response. Release them with pmv_http_response_release. A session serializes requests that share its cookie jar and must be destroyed before its parent HTTP client. Body data is binary-safe; use body_size rather than strlen. Header lookup is case-insensitive and returns the last matching value.

Retry-After is parsed as either a delay or an HTTP date. Content-Length is exposed separately.

## Authentication status

The low-level API accepts Authorization and Cookie values per request. A reusable provider session also supports a default authorization value and libcurl's in-memory cookie engine. Set-Cookie responses are captured automatically by the cookie engine; the Netscape cookie jar can be imported/exported for persistence and cleared on logout. Provider-specific login flows and SQLite-backed credential storage are not implemented yet. Sessions serialize concurrent requests to protect the shared libcurl cookie jar; destroy all sessions before destroying their parent HTTP client.

## Build dependency

CMake requires libcurl and links the library through CURL::libcurl. The library itself remains C17 and does not expose curl types in public headers.
