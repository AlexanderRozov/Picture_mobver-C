#include "picturemobver/pmv_http.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    pmv_http_config config;
    pmv_http_client *client = NULL;
    pmv_http_request request;
    pmv_http_session *session = NULL;
    char cookie_buffer[256];
    size_t cookie_size = 0U;
    pmv_http_response response;
    pmv_cancel_token *token = NULL;

    pmv_http_config_init(&config);
    assert(config.max_response_bytes > 0U);
    assert(pmv_http_client_create(&config, &client) == PMV_OK);
    assert(client != NULL);
    assert(pmv_http_session_create(client, &session) == PMV_OK);
    assert(pmv_http_session_set_authorization(session, "Bearer test-token") == PMV_OK);
    assert(pmv_http_session_import_cookies(
        session, "example.com\\tTRUE\\t/\\tFALSE\\t2147483647\\tsession\\tabc123\\n") == PMV_OK);
    assert(pmv_http_session_export_cookies(session, NULL, 0U, &cookie_size) == PMV_ERROR_LIMIT_EXCEEDED);
    assert(cookie_size > 1U);
    assert(pmv_http_session_export_cookies(session, cookie_buffer, sizeof(cookie_buffer), &cookie_size) == PMV_OK);
    assert(strstr(cookie_buffer, "session") != NULL);
    assert(pmv_http_session_clear_cookies(session) == PMV_OK);
    assert(pmv_http_session_export_cookies(session, cookie_buffer, sizeof(cookie_buffer), &cookie_size) == PMV_OK);
    assert(cookie_buffer[0] == '\0');

    memset(&request, 0, sizeof(request));
    request.struct_size = (uint32_t)sizeof(request);
    request.url = "https://127.0.0.1/";
    request.session = session;
    assert(pmv_cancel_token_create(&token) == PMV_OK);
    request.cancel_token = token;
    pmv_cancel_token_cancel(token);
    assert(pmv_http_execute(client, &request, &response) == PMV_ERROR_CANCELLED);

    pmv_cancel_token_reset(token);
    request.url = NULL;
    assert(pmv_http_execute(client, &request, &response) == PMV_ERROR_INVALID_ARGUMENT);

    pmv_cancel_token_destroy(token);
    pmv_http_session_destroy(session);
    pmv_http_client_destroy(client);
    return 0;
}
