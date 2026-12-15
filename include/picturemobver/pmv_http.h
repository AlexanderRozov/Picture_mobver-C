#ifndef PICTUREMOBVER_PMV_HTTP_H
#define PICTUREMOBVER_PMV_HTTP_H
#include "pmv.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct pmv_http_client pmv_http_client;
typedef struct pmv_http_session pmv_http_session;
typedef struct pmv_cancel_token pmv_cancel_token;

typedef struct pmv_http_header {
    char *name;
    char *value;
} pmv_http_header;

typedef struct pmv_http_config {
    uint32_t struct_size;
    uint32_t timeout_ms;
    uint32_t connect_timeout_ms;
    uint32_t max_redirects;
    size_t max_response_bytes;
    const char *user_agent;
} pmv_http_config;

typedef void (*pmv_http_progress_fn)(
    void *user_data, uint64_t downloaded, uint64_t download_total,
    uint64_t uploaded, uint64_t upload_total);

typedef struct pmv_http_request {
    uint32_t struct_size;
    const char *method;
    const char *url;
    const pmv_http_header *headers;
    size_t header_count;
    const char *authorization;
    const char *cookie;
    const char *referer;
    const void *body;
    size_t body_size;
    uint32_t timeout_ms;
    size_t max_response_bytes;
    pmv_cancel_token *cancel_token;
    pmv_http_session *session;
    pmv_http_progress_fn progress;
    void *progress_user_data;
} pmv_http_request;

typedef struct pmv_http_response {
    uint32_t struct_size;
    long status_code;
    char *body;
    size_t body_size;
    pmv_http_header *headers;
    size_t header_count;
    uint64_t content_length;
    uint8_t has_content_length;
    uint32_t retry_after_ms;
    uint8_t has_retry_after_ms;
    int64_t retry_after_unix_seconds;
    uint8_t has_retry_after_date;
} pmv_http_response;


PMV_API void pmv_http_config_init(pmv_http_config *config);
PMV_API pmv_status pmv_http_client_create(
    const pmv_http_config *config, pmv_http_client **out_client);
PMV_API void pmv_http_client_destroy(pmv_http_client *client);
PMV_API pmv_status pmv_http_session_create(pmv_http_client *client, pmv_http_session **out_session);
PMV_API void pmv_http_session_destroy(pmv_http_session *session);
PMV_API pmv_status pmv_http_session_set_authorization(pmv_http_session *session, const char *authorization);
PMV_API pmv_status pmv_http_session_clear_cookies(pmv_http_session *session);
PMV_API pmv_status pmv_http_session_import_cookies(pmv_http_session *session, const char *cookie_jar_text);
PMV_API pmv_status pmv_http_session_export_cookies(
    pmv_http_session *session, char *buffer, size_t capacity, size_t *required_size);
PMV_API pmv_status pmv_cancel_token_create(pmv_cancel_token **out_token);
PMV_API void pmv_cancel_token_destroy(pmv_cancel_token *token);
PMV_API void pmv_cancel_token_cancel(pmv_cancel_token *token);
PMV_API void pmv_cancel_token_reset(pmv_cancel_token *token);
PMV_API pmv_status pmv_http_execute(
    pmv_http_client *client, const pmv_http_request *request,
    pmv_http_response *response);
PMV_API void pmv_http_response_release(pmv_http_response *response);
PMV_API const char *pmv_http_response_get_header(
    const pmv_http_response *response, const char *name);

#ifdef __cplusplus
}
#endif
#endif
