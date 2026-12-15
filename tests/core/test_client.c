#include "picturemobver/pmv.h"
#include "picturemobver/pmv_provider.h"
#include <assert.h>
#include <string.h>

static pmv_status fake_search(void *context, const pmv_search_request *request, pmv_search_page *page)
{
    (void)context;
    assert(request->page == 2U);
    assert(request->page_size == 25U);
    page->page = request->page;
    page->has_more = 1U;
    return PMV_OK;
}

static pmv_status fake_viewer_count(
    void *context, const pmv_gallery_post *post, uint32_t *count, uint8_t *is_known)
{
    (void)context;
    (void)post;
    *count = 1U;
    *is_known = 1U;
    return PMV_OK;
}

static pmv_status fake_open_viewer(
    void *context, const pmv_gallery_post *post, uint32_t media_index,
    pmv_media_response *response)
{
    (void)context;
    (void)post;
    assert(media_index == 0U);
    response->status_code = 200;
    return PMV_OK;
}

int main(void)
{
    pmv_config config;
    pmv_client *client = NULL;
    pmv_version version;
    pmv_provider *provider = NULL;
    pmv_provider_info info;
    pmv_search_request request;
    pmv_search_page page;
    pmv_media_response media_response;
    pmv_gallery_post post;
    uint32_t media_count;
    uint8_t media_count_known;
    pmv_provider_vtable vtable;
    pmv_provider_descriptor descriptor;
    pmv_download_failure_info failure;
    const char *filters[] = {"rating", "order"};

    pmv_config_init(&config);
    assert(config.struct_size == sizeof(pmv_config));
    assert(config.max_parallel_downloads == 3U);
    assert(config.max_attempts == 5U);
    assert(pmv_create(&config, &client) == PMV_OK);
    assert(client != NULL);
    assert(strcmp(pmv_last_error(client), "") == 0);

    version = pmv_get_version();
    assert(version.major == PMV_VERSION_MAJOR);
    assert(version.minor == PMV_VERSION_MINOR);
    assert(strcmp(pmv_status_string(PMV_OK), "Success") == 0);

    memset(&vtable, 0, sizeof(vtable));
    vtable.struct_size = (uint32_t)sizeof(vtable);
    vtable.search = fake_search;
    vtable.get_viewer_media_count = fake_viewer_count;
    vtable.open_viewer_media = fake_open_viewer;
    memset(&descriptor, 0, sizeof(descriptor));
    descriptor.struct_size = (uint32_t)sizeof(descriptor);
    descriptor.source_id = "test-provider";
    descriptor.display_name = "Test Provider";
    descriptor.capabilities = PMV_PROVIDER_SEARCH | PMV_PROVIDER_PAGINATION |
        PMV_PROVIDER_VIEWER_MEDIA;
    descriptor.supported_filters = filters;
    descriptor.supported_filter_count = 2U;
    descriptor.vtable = &vtable;

    assert(pmv_provider_register(client, &descriptor, &provider) == PMV_OK);
    assert(provider != NULL);
    assert(pmv_provider_count(client) == 1U);
    assert(pmv_provider_get_info(provider, &info) == PMV_OK);
    assert(info.capabilities == descriptor.capabilities);
    assert(info.supported_filters.count == 2U);
    assert(info.supported_filters.items[0].size == 6U);
    assert(memcmp(info.source_id.data, "test-provider", info.source_id.size) == 0);

    memset(&request, 0, sizeof(request));
    request.struct_size = (uint32_t)sizeof(request);
    request.page = 2U;
    request.page_size = 25U;
    assert(pmv_provider_search(provider, &request, &page) == PMV_OK);
    assert(page.page == 2U);
    assert(page.has_more == 1U);
    pmv_provider_search_page_release(provider, &page);

    memset(&post, 0, sizeof(post));
    post.struct_size = (uint32_t)sizeof(post);
    assert(pmv_provider_get_viewer_media_count(
        provider, &post, &media_count, &media_count_known) == PMV_OK);
    assert(media_count == 1U && media_count_known == 1U);
    assert(pmv_provider_open_viewer_media(
        provider, &post, 0U, &media_response) == PMV_OK);
    assert(media_response.status_code == 200);
    pmv_media_response_close(&media_response);

    assert(pmv_provider_register(client, &descriptor, &provider) == PMV_ERROR_INVALID_ARGUMENT);
    assert(pmv_classify_http_failure(404U) == PMV_DOWNLOAD_FAILURE_MISSING);
    assert(pmv_classify_http_failure(410U) == PMV_DOWNLOAD_FAILURE_MISSING);
    assert(pmv_classify_http_failure(429U) == PMV_DOWNLOAD_FAILURE_RATE_LIMITED);
    assert(pmv_classify_http_failure(509U) == PMV_DOWNLOAD_FAILURE_RATE_LIMITED);
    assert(pmv_classify_http_failure(503U) == PMV_DOWNLOAD_FAILURE_TRANSIENT);
    assert(pmv_classify_http_failure(403U) == PMV_DOWNLOAD_FAILURE_REJECTED);
    assert(pmv_download_failure_is_retryable(PMV_DOWNLOAD_FAILURE_TRANSIENT) != 0);
    assert(pmv_download_failure_is_retryable(PMV_DOWNLOAD_FAILURE_MISSING) == 0);

    memset(&failure, 0, sizeof(failure));
    failure.struct_size = (uint32_t)sizeof(failure);
    failure.has_retry_after_date = 1U;
    failure.retry_after_unix_seconds = 120;
    assert(pmv_download_failure_get_retry_delay_ms(&failure, 500U, 100) == 20000U);
    assert(pmv_download_failure_get_retry_delay_ms(&failure, 500U, 120) == 0U);
    failure.has_retry_after_date = 0U;
    failure.has_retry_after_ms = 1U;
    failure.retry_after_ms = 750U;
    assert(pmv_download_failure_get_retry_delay_ms(&failure, 500U, 100) == 750U);

    pmv_destroy(client);
    pmv_destroy(NULL);

    client = (pmv_client *)1;
    assert(pmv_create(&config, NULL) == PMV_ERROR_INVALID_ARGUMENT);
    assert(pmv_create(NULL, &client) == PMV_OK);
    pmv_destroy(client);
    return 0;
}
