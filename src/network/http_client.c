#include "picturemobver/pmv_http.h"
#include "core/internal.h"
#include "http_internal.h"

#include <curl/curl.h>
#include <stdatomic.h>
#include <ctype.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct pmv_cancel_token {
    atomic_bool cancelled;
};

struct pmv_http_session {
    pmv_http_client *client;
    CURL *easy;
    pmv_mutex mutex;
    char *authorization;
};

struct pmv_http_client {
    uint32_t timeout_ms;
    uint32_t connect_timeout_ms;
    uint32_t max_redirects;
    size_t max_response_bytes;
    char *user_agent;
};

typedef struct pmv_http_transfer {
    pmv_http_response *response;
    size_t capacity;
    size_t max_bytes;
    pmv_status error;
    pmv_http_request const *request;
} pmv_http_transfer;

static atomic_int g_curl_state = ATOMIC_VAR_INIT(0);

static int pmv_curl_initialize(void)
{
    int expected = 0;
    int result;
    if (atomic_compare_exchange_strong(&g_curl_state, &expected, 1)) {
        result = curl_global_init(CURL_GLOBAL_DEFAULT);
        atomic_store(&g_curl_state, result == CURLE_OK ? 2 : -1);
    } else {
        while (atomic_load(&g_curl_state) == 1) {
        }
    }
    return atomic_load(&g_curl_state) == 2;
}

static int pmv_has_line_break(const char *value)
{
    if (value == NULL) return 0;
    return strchr(value, '\r') != NULL || strchr(value, '\n') != NULL;
}

static int pmv_ascii_equal(const char *left, size_t left_size, const char *right)
{
    size_t i;
    size_t right_size = strlen(right);
    if (left_size != right_size) return 0;
    for (i = 0U; i < left_size; ++i) {
        if (tolower((unsigned char)left[i]) != tolower((unsigned char)right[i]))
            return 0;
    }
    return 1;
}

static char *pmv_copy_range(const char *value, size_t size)
{
    char *copy;
    if (size == SIZE_MAX) return NULL;
    copy = (char *)malloc(size + 1U);
    if (copy == NULL) return NULL;
    memcpy(copy, value, size);
    copy[size] = '\0';
    return copy;
}

static void pmv_trim_range(const char **value, size_t *size)
{
    while (*size > 0U && (**value == ' ' || **value == '\t')) {
        ++(*value);
        --(*size);
    }
    while (*size > 0U && ((*value)[*size - 1U] == '\r' ||
        (*value)[*size - 1U] == '\n' || (*value)[*size - 1U] == ' ' ||
        (*value)[*size - 1U] == '\t')) {
        --(*size);
    }
}

static size_t pmv_write_body(char *data, size_t size, size_t count, void *user_data)
{
    pmv_http_transfer *transfer = (pmv_http_transfer *)user_data;
    size_t bytes;
    size_t needed;
    size_t capacity;
    char *new_body;

    if (size != 0U && count > SIZE_MAX / size) {
        transfer->error = PMV_ERROR_LIMIT_EXCEEDED;
        return 0U;
    }
    bytes = size * count;
    if (bytes > transfer->max_bytes - transfer->response->body_size) {
        transfer->error = PMV_ERROR_LIMIT_EXCEEDED;
        return 0U;
    }
    if (bytes > SIZE_MAX - transfer->response->body_size - 1U) {
        transfer->error = PMV_ERROR_LIMIT_EXCEEDED;
        return 0U;
    }
    needed = transfer->response->body_size + bytes + 1U;
    if (needed > transfer->capacity) {
        capacity = transfer->capacity == 0U ? 4096U : transfer->capacity;
        while (capacity < needed) {
            if (capacity > SIZE_MAX / 2U) {
                capacity = needed;
                break;
            }
            capacity *= 2U;
        }
        if (capacity > transfer->max_bytes + 1U) capacity = transfer->max_bytes + 1U;
        new_body = (char *)realloc(transfer->response->body, capacity);
        if (new_body == NULL) {
            transfer->error = PMV_ERROR_OUT_OF_MEMORY;
            return 0U;
        }
        transfer->response->body = new_body;
        transfer->capacity = capacity;
    }
    if (bytes > 0U) {
        memcpy(transfer->response->body + transfer->response->body_size, data, bytes);
        transfer->response->body_size += bytes;
    }
    transfer->response->body[transfer->response->body_size] = '\0';
    return bytes;
}

static void pmv_parse_header_value(pmv_http_response *response, const char *name, size_t name_size,
    const char *value, size_t value_size)
{
    char *end = NULL;
    unsigned long long number;

    if (pmv_ascii_equal(name, name_size, "Content-Length")) {
        number = strtoull(value, &end, 10);
        if (end != value) {
            response->content_length = (uint64_t)number;
            response->has_content_length = 1U;
        }
    } else if (pmv_ascii_equal(name, name_size, "Retry-After")) {
        number = strtoull(value, &end, 10);
        if (end != value && *end == '\0') {
            number = number > UINT32_MAX / 1000U ? UINT32_MAX : number * 1000U;
            response->retry_after_ms = (uint32_t)number;
            response->has_retry_after_ms = 1U;
        } else {
            char *date_text = pmv_copy_range(value, value_size);
            if (date_text != NULL) {
                time_t date = curl_getdate(date_text, NULL);
                if (date >= 0) {
                    response->retry_after_unix_seconds = (int64_t)date;
                    response->has_retry_after_date = 1U;
                }
                free(date_text);
            }
        }
    }
}

static size_t pmv_write_header(char *data, size_t size, size_t count, void *user_data)
{
    pmv_http_transfer *transfer = (pmv_http_transfer *)user_data;
    pmv_http_response *response = transfer->response;
    size_t bytes;
    size_t colon;
    size_t name_size;
    size_t value_size;
    const char *value;
    pmv_http_header *headers;
    char *name_copy;
    char *value_copy;

    if (size != 0U && count > SIZE_MAX / size) return 0U;
    bytes = size * count;
    colon = 0U;
    while (colon < bytes && data[colon] != ':') ++colon;
    if (colon == bytes || colon == 0U) return bytes;

    name_size = colon;
    value = data + colon + 1U;
    value_size = bytes - colon - 1U;
    pmv_trim_range(&value, &value_size);
    name_copy = pmv_copy_range(data, name_size);
    value_copy = pmv_copy_range(value, value_size);
    if (name_copy == NULL || value_copy == NULL) {
        free(name_copy);
        free(value_copy);
        transfer->error = PMV_ERROR_OUT_OF_MEMORY;
        return 0U;
    }

    if (response->header_count == SIZE_MAX / sizeof(pmv_http_header)) {
        free(name_copy);
        free(value_copy);
        transfer->error = PMV_ERROR_OUT_OF_MEMORY;
        return 0U;
    }
    headers = (pmv_http_header *)realloc(
        response->headers, (response->header_count + 1U) * sizeof(pmv_http_header));
    if (headers == NULL) {
        free(name_copy);
        free(value_copy);
        transfer->error = PMV_ERROR_OUT_OF_MEMORY;
        return 0U;
    }
    response->headers = headers;
    response->headers[response->header_count].name = name_copy;
    response->headers[response->header_count].value = value_copy;
    ++response->header_count;
    pmv_parse_header_value(response, name_copy, name_size, value_copy, value_size);
    return bytes;
}

static int pmv_progress(
    void *user_data, curl_off_t download_total, curl_off_t downloaded,
    curl_off_t upload_total, curl_off_t uploaded)
{
    pmv_http_transfer *transfer = (pmv_http_transfer *)user_data;
    pmv_http_request const *request = transfer->request;
    if (request->cancel_token != NULL &&
        atomic_load(&request->cancel_token->cancelled)) return 1;
    if (request->progress != NULL) {
        request->progress(request->progress_user_data,
            downloaded < 0 ? 0U : (uint64_t)downloaded,
            download_total < 0 ? 0U : (uint64_t)download_total,
            uploaded < 0 ? 0U : (uint64_t)uploaded,
            upload_total < 0 ? 0U : (uint64_t)upload_total);
    }
    return 0;
}

void pmv_http_config_init(pmv_http_config *config)
{
    if (config == NULL) return;
    config->struct_size = (uint32_t)sizeof(*config);
    config->timeout_ms = 30000U;
    config->connect_timeout_ms = 10000U;
    config->max_redirects = 8U;
    config->max_response_bytes = 16U * 1024U * 1024U;
    config->user_agent = "PictureMobver-C/0.1";
}

pmv_status pmv_http_client_create(const pmv_http_config *config, pmv_http_client **out_client)
{
    pmv_http_config defaults;
    const pmv_http_config *selected;
    pmv_http_client *client;
    if (out_client == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    *out_client = NULL;
    pmv_http_config_init(&defaults);
    selected = config != NULL ? config : &defaults;
    if (selected->struct_size != 0U &&
        selected->struct_size < (uint32_t)sizeof(pmv_http_config))
        return PMV_ERROR_INVALID_ARGUMENT;
    if (selected->max_response_bytes == SIZE_MAX ||
        selected->max_redirects > 50U ||
        selected->timeout_ms > (uint32_t)LONG_MAX ||
        selected->connect_timeout_ms > (uint32_t)LONG_MAX ||
        pmv_has_line_break(selected->user_agent))
        return PMV_ERROR_INVALID_ARGUMENT;
    if (!pmv_curl_initialize()) return PMV_ERROR_NETWORK;
    client = (pmv_http_client *)calloc(1U, sizeof(*client));
    if (client == NULL) return PMV_ERROR_OUT_OF_MEMORY;
    client->timeout_ms = selected->timeout_ms != 0U ? selected->timeout_ms : defaults.timeout_ms;
    client->connect_timeout_ms = selected->connect_timeout_ms != 0U
        ? selected->connect_timeout_ms : defaults.connect_timeout_ms;
    client->max_redirects = selected->max_redirects;
    client->max_response_bytes = selected->max_response_bytes != 0U
        ? selected->max_response_bytes : defaults.max_response_bytes;
    client->user_agent = pmv_string_duplicate(
        selected->user_agent != NULL ? selected->user_agent : defaults.user_agent);
    if (client->user_agent == NULL) {
        free(client);
        return PMV_ERROR_OUT_OF_MEMORY;
    }
    *out_client = client;
    return PMV_OK;
}

void pmv_http_client_destroy(pmv_http_client *client)
{
    if (client == NULL) return;
    free(client->user_agent);
    free(client);
}

pmv_status pmv_http_session_create(pmv_http_client *client, pmv_http_session **out_session)
{
    pmv_http_session *session;
    if (client == NULL || out_session == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    *out_session = NULL;
    session = (pmv_http_session *)calloc(1U, sizeof(*session));
    if (session == NULL) return PMV_ERROR_OUT_OF_MEMORY;
    if (!pmv_mutex_init(&session->mutex)) {
        free(session);
        return PMV_ERROR_OUT_OF_MEMORY;
    }
    session->easy = curl_easy_init();
    if (session->easy == NULL ||
        curl_easy_setopt(session->easy, CURLOPT_COOKIEFILE, "") != CURLE_OK) {
        if (session->easy != NULL) curl_easy_cleanup(session->easy);
        pmv_mutex_destroy(&session->mutex);
        free(session);
        return PMV_ERROR_NETWORK;
    }
    session->client = client;
    *out_session = session;
    return PMV_OK;
}

void pmv_http_session_destroy(pmv_http_session *session)
{
    if (session == NULL) return;
    pmv_mutex_lock(&session->mutex);
    curl_easy_cleanup(session->easy);
    session->easy = NULL;
    free(session->authorization);
    session->authorization = NULL;
    pmv_mutex_unlock(&session->mutex);
    pmv_mutex_destroy(&session->mutex);
    free(session);
}

pmv_status pmv_http_session_set_authorization(pmv_http_session *session, const char *authorization)
{
    char *copy = NULL;
    if (session == NULL || pmv_has_line_break(authorization))
        return PMV_ERROR_INVALID_ARGUMENT;
    if (authorization != NULL) {
        copy = pmv_string_duplicate(authorization);
        if (copy == NULL) return PMV_ERROR_OUT_OF_MEMORY;
    }
    pmv_mutex_lock(&session->mutex);
    free(session->authorization);
    session->authorization = copy;
    pmv_mutex_unlock(&session->mutex);
    return PMV_OK;
}

pmv_status pmv_http_session_clear_cookies(pmv_http_session *session)
{
    CURLcode result;
    if (session == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    pmv_mutex_lock(&session->mutex);
    result = curl_easy_setopt(session->easy, CURLOPT_COOKIELIST, "ALL");
    pmv_mutex_unlock(&session->mutex);
    return result == CURLE_OK ? PMV_OK : PMV_ERROR_NETWORK;
}

pmv_status pmv_http_session_import_cookies(pmv_http_session *session, const char *cookie_jar_text)
{
    const char *line;
    const char *end;
    char *copy;
    CURLcode result;
    if (session == NULL || cookie_jar_text == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    pmv_mutex_lock(&session->mutex);
    line = cookie_jar_text;
    while (*line != '\0') {
        end = strchr(line, '\n');
        if (end == NULL) end = line + strlen(line);
        if (end > line && end[-1] == '\r') --end;
        if (end > line) {
            copy = pmv_copy_range(line, (size_t)(end - line));
            if (copy == NULL) {
                pmv_mutex_unlock(&session->mutex);
                return PMV_ERROR_OUT_OF_MEMORY;
            }
            result = curl_easy_setopt(session->easy, CURLOPT_COOKIELIST, copy);
            free(copy);
            if (result != CURLE_OK) {
                pmv_mutex_unlock(&session->mutex);
                return PMV_ERROR_INVALID_ARGUMENT;
            }
        }
        line = *end == '\0' ? end : end + 1;
    }
    pmv_mutex_unlock(&session->mutex);
    return PMV_OK;
}

pmv_status pmv_http_session_export_cookies(
    pmv_http_session *session, char *buffer, size_t capacity, size_t *required_size)
{
    struct curl_slist *cookies = NULL;
    struct curl_slist *item;
    size_t required = 1U;
    size_t offset = 0U;
    if (session == NULL || required_size == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    pmv_mutex_lock(&session->mutex);
    if (curl_easy_getinfo(session->easy, CURLINFO_COOKIELIST, &cookies) != CURLE_OK) {
        pmv_mutex_unlock(&session->mutex);
        return PMV_ERROR_NETWORK;
    }
    for (item = cookies; item != NULL; item = item->next) {
        size_t length = strlen(item->data);
        if (length > SIZE_MAX - required - 1U) {
            curl_slist_free_all(cookies);
            pmv_mutex_unlock(&session->mutex);
            return PMV_ERROR_LIMIT_EXCEEDED;
        }
        required += length + 1U;
    }
    *required_size = required;
    if (buffer == NULL || capacity < required) {
        curl_slist_free_all(cookies);
        pmv_mutex_unlock(&session->mutex);
        return PMV_ERROR_LIMIT_EXCEEDED;
    }
    for (item = cookies; item != NULL; item = item->next) {
        size_t length = strlen(item->data);
        memcpy(buffer + offset, item->data, length);
        offset += length;
        buffer[offset++] = '\n';
    }
    buffer[offset] = '\0';
    curl_slist_free_all(cookies);
    pmv_mutex_unlock(&session->mutex);
    return PMV_OK;
}

pmv_status pmv_cancel_token_create(pmv_cancel_token **out_token)
{
    pmv_cancel_token *token;
    if (out_token == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    *out_token = NULL;
    token = (pmv_cancel_token *)malloc(sizeof(*token));
    if (token == NULL) return PMV_ERROR_OUT_OF_MEMORY;
    atomic_init(&token->cancelled, 0);
    *out_token = token;
    return PMV_OK;
}

void pmv_cancel_token_destroy(pmv_cancel_token *token)
{
    free(token);
}

void pmv_cancel_token_cancel(pmv_cancel_token *token)
{
    if (token != NULL) atomic_store(&token->cancelled, 1);
}

void pmv_cancel_token_reset(pmv_cancel_token *token)
{
    if (token != NULL) atomic_store(&token->cancelled, 0);
}

void pmv_http_response_release(pmv_http_response *response)
{
    size_t i;
    if (response == NULL) return;
    free(response->body);
    for (i = 0U; i < response->header_count; ++i) {
        free(response->headers[i].name);
        free(response->headers[i].value);
    }
    free(response->headers);
    memset(response, 0, sizeof(*response));
}

const char *pmv_http_response_get_header(const pmv_http_response *response, const char *name)
{
    size_t i;
    if (response == NULL || name == NULL) return NULL;
    for (i = response->header_count; i > 0U; --i) {
        const pmv_http_header *header = &response->headers[i - 1U];
        if (pmv_ascii_equal(header->name, strlen(header->name), name))
            return header->value;
    }
    return NULL;
}

pmv_status pmv_http_execute(
    pmv_http_client *client, const pmv_http_request *request, pmv_http_response *response)
{
    CURL *curl;
    CURLcode result;
    struct curl_slist *headers = NULL;
    struct curl_slist *new_headers;
    size_t i;
    pmv_http_transfer transfer;
    pmv_status status = PMV_OK;
    pmv_http_session *session;
    const char *authorization;
    int owns_curl = 0;
    const char *method;
    long response_code = 0L;
    uint32_t timeout;
    size_t max_bytes;
    char *line;

    if (client == NULL || request == NULL || response == NULL ||
        request->struct_size < (uint32_t)sizeof(*request) ||
        request->url == NULL || request->url[0] == '\0' ||
        pmv_has_line_break(request->url) ||
        request->timeout_ms > (uint32_t)LONG_MAX ||
        (request->header_count > 0U && request->headers == NULL) ||
        (request->body_size > 0U && request->body == NULL) ||
        request->body_size > (size_t)INT64_MAX ||
        (request->max_response_bytes == SIZE_MAX) ||
        pmv_has_line_break(request->authorization) ||
        pmv_has_line_break(request->cookie) ||
        pmv_has_line_break(request->referer))
        return PMV_ERROR_INVALID_ARGUMENT;
    memset(response, 0, sizeof(*response));
    response->struct_size = (uint32_t)sizeof(*response);
    if (request->cancel_token != NULL &&
        atomic_load(&request->cancel_token->cancelled)) return PMV_ERROR_CANCELLED;

    session = request->session;
    if (session != NULL && session->client != client) return PMV_ERROR_INVALID_ARGUMENT;
    if (session != NULL) {
        pmv_mutex_lock(&session->mutex);
        curl = session->easy;
        curl_easy_reset(curl);
        curl_easy_setopt(curl, CURLOPT_COOKIEFILE, "");
        authorization = request->authorization != NULL
            ? request->authorization : session->authorization;
    } else {
        curl = curl_easy_init();
        if (curl == NULL) return PMV_ERROR_OUT_OF_MEMORY;
        owns_curl = 1;
        authorization = request->authorization;
    }
    memset(&transfer, 0, sizeof(transfer));
    transfer.response = response;
    transfer.request = request;
    timeout = request->timeout_ms != 0U ? request->timeout_ms : client->timeout_ms;
    max_bytes = request->max_response_bytes != 0U
        ? request->max_response_bytes : client->max_response_bytes;
    if (max_bytes == SIZE_MAX) {
        status = PMV_ERROR_INVALID_ARGUMENT;
        goto cleanup;
    }
    transfer.max_bytes = max_bytes;

    for (i = 0U; i < request->header_count; ++i) {
        const pmv_http_header *header = &request->headers[i];
        size_t name_size;
        size_t value_size;
        if (header->name == NULL || header->value == NULL) {
            status = PMV_ERROR_INVALID_ARGUMENT;
            goto cleanup;
        }
        if (header->name[0] == 0 ||
            pmv_has_line_break(header->name) || pmv_has_line_break(header->value)) {
            status = PMV_ERROR_INVALID_ARGUMENT;
            goto cleanup;
        }
        name_size = strlen(header->name);
        value_size = strlen(header->value);
        if (name_size > SIZE_MAX - value_size - 3U) {
            status = PMV_ERROR_INVALID_ARGUMENT;
            goto cleanup;
        }
        line = (char *)malloc(name_size + value_size + 3U);
        if (line == NULL) {
            status = PMV_ERROR_OUT_OF_MEMORY;
            goto cleanup;
        }
        memcpy(line, header->name, name_size);
        memcpy(line + name_size, ": ", 2U);
        memcpy(line + name_size + 2U, header->value, value_size + 1U);
        new_headers = curl_slist_append(headers, line);
        free(line);
        if (new_headers == NULL) {
            status = PMV_ERROR_OUT_OF_MEMORY;
            goto cleanup;
        }
        headers = new_headers;
    }
    if (authorization != NULL) {
        size_t length = strlen(authorization);
        line = (char *)malloc(length + 16U);
        if (line == NULL) { status = PMV_ERROR_OUT_OF_MEMORY; goto cleanup; }
        memcpy(line, "Authorization: ", 15U);
        memcpy(line + 15U, authorization, length + 1U);
        new_headers = curl_slist_append(headers, line);
        free(line);
        if (new_headers == NULL) { status = PMV_ERROR_OUT_OF_MEMORY; goto cleanup; }
        headers = new_headers;
    }
    if (request->cookie != NULL) {
        size_t length = strlen(request->cookie);
        line = (char *)malloc(length + 9U);
        if (line == NULL) { status = PMV_ERROR_OUT_OF_MEMORY; goto cleanup; }
        memcpy(line, "Cookie: ", 8U);
        memcpy(line + 8U, request->cookie, length + 1U);
        new_headers = curl_slist_append(headers, line);
        free(line);
        if (new_headers == NULL) { status = PMV_ERROR_OUT_OF_MEMORY; goto cleanup; }
        headers = new_headers;
    }

    method = request->method != NULL ? request->method : "GET";
    if (method[0] == 0 || pmv_has_line_break(method)) {
        status = PMV_ERROR_INVALID_ARGUMENT;
        goto cleanup;
    }
    curl_easy_setopt(curl, CURLOPT_URL, request->url);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
#else
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
#endif
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION,
        authorization == NULL && request->cookie == NULL && session == NULL ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, (long)client->max_redirects);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, (long)timeout);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, (long)client->connect_timeout_ms);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, client->user_agent);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, pmv_write_body);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, pmv_write_header);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, pmv_progress);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    if (request->referer != NULL) curl_easy_setopt(curl, CURLOPT_REFERER, request->referer);
    if (headers != NULL) curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    if (strcmp(method, "GET") == 0) {
        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    } else if (strcmp(method, "POST") == 0) {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request->body);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)request->body_size);
    } else {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method);
        if (request->body != NULL) {
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request->body);
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)request->body_size);
        }
    }

    result = curl_easy_perform(curl);
    if (transfer.error != PMV_OK) {
        status = transfer.error;
        goto cleanup;
    }
    if (result != CURLE_OK) {
        if (result == CURLE_ABORTED_BY_CALLBACK && request->cancel_token != NULL &&
            atomic_load(&request->cancel_token->cancelled))
            status = PMV_ERROR_CANCELLED;
        else
            status = PMV_ERROR_NETWORK;
        goto cleanup;
    }
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);
    response->status_code = response_code;

cleanup:
    curl_slist_free_all(headers);
    if (owns_curl != 0) curl_easy_cleanup(curl);
    if (session != NULL) pmv_mutex_unlock(&session->mutex);
    if (status != PMV_OK) pmv_http_response_release(response);
    return status;
}
