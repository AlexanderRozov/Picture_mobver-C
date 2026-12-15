#include "internal.h"
#include <stdlib.h>
#include <string.h>

static int pmv_valid_text(const char *value)
{
    return value != NULL && value[0] != '\0';
}

void pmv_provider_destroy_internal(pmv_provider *provider)
{
    size_t i;
    if (provider == NULL) return;
    free(provider->source_id);
    free(provider->display_name);
    for (i = 0U; i < provider->supported_filter_count; ++i) {
        free(provider->supported_filters[i]);
    }
    free(provider->supported_filters);
    free(provider->filter_views);
    free(provider);
}

pmv_status pmv_provider_register(
    pmv_client *client,
    const pmv_provider_descriptor *descriptor,
    pmv_provider **out_provider)
{
    pmv_provider *provider;
    pmv_provider **items;
    size_t i;
    size_t capacity;

    if (out_provider == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    *out_provider = NULL;
    if (client == NULL || descriptor == NULL ||
        descriptor->struct_size < (uint32_t)sizeof(*descriptor) ||
        !pmv_valid_text(descriptor->source_id) ||
        !pmv_valid_text(descriptor->display_name) ||
        descriptor->vtable == NULL ||
        descriptor->vtable->struct_size < (uint32_t)sizeof(pmv_provider_vtable)) {
        return PMV_ERROR_INVALID_ARGUMENT;
    }
    if ((descriptor->capabilities & PMV_PROVIDER_SEARCH) != 0U &&
        descriptor->vtable->search == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    if ((descriptor->capabilities & PMV_PROVIDER_TAG_SUGGESTIONS) != 0U &&
        descriptor->vtable->suggest_tags == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    if ((descriptor->capabilities & PMV_PROVIDER_RESUMABLE_DOWNLOADS) != 0U &&
        (descriptor->vtable->open_download == NULL ||
         descriptor->vtable->get_download_file_name == NULL)) return PMV_ERROR_INVALID_ARGUMENT;
    if ((descriptor->capabilities & PMV_PROVIDER_ORIGINAL_MEDIA) != 0U &&
        descriptor->vtable->resolve_original_urls == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    if ((descriptor->capabilities & PMV_PROVIDER_MULTIPLE_MEDIA) != 0U &&
        (descriptor->vtable->get_viewer_media_count == NULL ||
         descriptor->vtable->open_viewer_media == NULL)) return PMV_ERROR_INVALID_ARGUMENT;
    if ((descriptor->capabilities & PMV_PROVIDER_SINGLE_IMAGE_DOWNLOAD) != 0U &&
        descriptor->vtable->download_single_image == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    if ((descriptor->capabilities & PMV_PROVIDER_ARCHIVE_COMPLETION) != 0U &&
        descriptor->vtable->is_archive_complete == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    if ((descriptor->capabilities & PMV_PROVIDER_VIEWER_MEDIA) != 0U &&
        (descriptor->vtable->get_viewer_media_count == NULL ||
         descriptor->vtable->open_viewer_media == NULL)) return PMV_ERROR_INVALID_ARGUMENT;
    if ((descriptor->capabilities & PMV_PROVIDER_DIRECT_DOWNLOAD) != 0U &&
        descriptor->vtable->download_post == NULL) return PMV_ERROR_INVALID_ARGUMENT;

    for (i = 0U; i < client->provider_count; ++i) {
        if (strcmp(client->providers[i]->source_id, descriptor->source_id) == 0)
            return PMV_ERROR_INVALID_ARGUMENT;
    }

    provider = (pmv_provider *)calloc(1U, sizeof(*provider));
    if (provider == NULL) return PMV_ERROR_OUT_OF_MEMORY;
    provider->source_id = pmv_string_duplicate(descriptor->source_id);
    provider->display_name = pmv_string_duplicate(descriptor->display_name);
    provider->capabilities = descriptor->capabilities;
    provider->context = descriptor->context;
    provider->vtable = *descriptor->vtable;
    if (provider->source_id == NULL || provider->display_name == NULL) {
        pmv_provider_destroy_internal(provider);
        return PMV_ERROR_OUT_OF_MEMORY;
    }

    if (descriptor->supported_filter_count > 0U) {
        if (descriptor->supported_filters == NULL ||
            descriptor->supported_filter_count > SIZE_MAX / sizeof(char *) ||
            descriptor->supported_filter_count > SIZE_MAX / sizeof(pmv_string_view)) {
            pmv_provider_destroy_internal(provider);
            return PMV_ERROR_INVALID_ARGUMENT;
        }
        provider->supported_filters = (char **)calloc(descriptor->supported_filter_count, sizeof(char *));
        provider->filter_views = (pmv_string_view *)calloc(descriptor->supported_filter_count, sizeof(pmv_string_view));
        if (provider->supported_filters == NULL || provider->filter_views == NULL) {
            pmv_provider_destroy_internal(provider);
            return PMV_ERROR_OUT_OF_MEMORY;
        }
        for (i = 0U; i < descriptor->supported_filter_count; ++i) {
            if (!pmv_valid_text(descriptor->supported_filters[i])) {
                pmv_provider_destroy_internal(provider);
                return PMV_ERROR_INVALID_ARGUMENT;
            }
            provider->supported_filters[i] = pmv_string_duplicate(descriptor->supported_filters[i]);
            if (provider->supported_filters[i] == NULL) {
                pmv_provider_destroy_internal(provider);
                return PMV_ERROR_OUT_OF_MEMORY;
            }
            provider->supported_filter_count = i + 1U;
            provider->filter_views[i].data = provider->supported_filters[i];
            provider->filter_views[i].size = strlen(provider->supported_filters[i]);
        }
    }

    if (client->provider_count == client->provider_capacity) {
        capacity = client->provider_capacity == 0U ? 4U : client->provider_capacity * 2U;
        if (capacity < client->provider_capacity || capacity > SIZE_MAX / sizeof(pmv_provider *)) {
            pmv_provider_destroy_internal(provider);
            return PMV_ERROR_OUT_OF_MEMORY;
        }
        items = (pmv_provider **)realloc(client->providers, capacity * sizeof(pmv_provider *));
        if (items == NULL) {
            pmv_provider_destroy_internal(provider);
            return PMV_ERROR_OUT_OF_MEMORY;
        }
        client->providers = items;
        client->provider_capacity = capacity;
    }
    client->providers[client->provider_count++] = provider;
    *out_provider = provider;
    return PMV_OK;
}

size_t pmv_provider_count(const pmv_client *client)
{
    return client != NULL ? client->provider_count : 0U;
}

pmv_status pmv_provider_get_info(const pmv_provider *provider, pmv_provider_info *info)
{
    if (provider == NULL || info == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    memset(info, 0, sizeof(*info));
    info->struct_size = (uint32_t)sizeof(*info);
    info->source_id.data = provider->source_id;
    info->source_id.size = strlen(provider->source_id);
    info->display_name.data = provider->display_name;
    info->display_name.size = strlen(provider->display_name);
    info->capabilities = provider->capabilities;
    info->supported_filters.items = provider->filter_views;
    info->supported_filters.count = provider->supported_filter_count;
    return PMV_OK;
}

pmv_status pmv_provider_search(pmv_provider *provider, const pmv_search_request *request, pmv_search_page *page)
{
    if (provider == NULL || request == NULL || page == NULL ||
        request->struct_size < (uint32_t)sizeof(*request) ||
        request->page == 0U || request->page_size == 0U ||
        (request->filter_count > 0U && request->filters == NULL) ||
        provider->vtable.search == NULL ||
        (provider->capabilities & PMV_PROVIDER_SEARCH) == 0U) return PMV_ERROR_INVALID_ARGUMENT;
    memset(page, 0, sizeof(*page));
    page->struct_size = (uint32_t)sizeof(*page);
    return provider->vtable.search(provider->context, request, page);
}

void pmv_provider_search_page_release(pmv_provider *provider, pmv_search_page *page)
{
    if (provider == NULL || page == NULL) return;
    if (provider->vtable.destroy_search_page != NULL)
        provider->vtable.destroy_search_page(provider->context, page);
    memset(page, 0, sizeof(*page));
}

pmv_status pmv_provider_suggest_tags(pmv_provider *provider, pmv_string_view prefix, pmv_string_list *suggestions)
{
    if (provider == NULL || suggestions == NULL ||
        provider->vtable.suggest_tags == NULL ||
        (provider->capabilities & PMV_PROVIDER_TAG_SUGGESTIONS) == 0U)
        return PMV_ERROR_INVALID_ARGUMENT;
    memset(suggestions, 0, sizeof(*suggestions));
    return provider->vtable.suggest_tags(provider->context, prefix, suggestions);
}

void pmv_provider_string_list_release(pmv_provider *provider, pmv_string_list *list)
{
    if (provider == NULL || list == NULL) return;
    if (provider->vtable.destroy_string_list != NULL)
        provider->vtable.destroy_string_list(provider->context, list);
    memset(list, 0, sizeof(*list));
}


pmv_status pmv_provider_resolve_original_urls(
    pmv_provider *provider, const pmv_gallery_post *post, pmv_string_list *urls)
{
    if (provider == NULL || post == NULL || urls == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    if (provider->vtable.resolve_original_urls == NULL ||
        (provider->capabilities & PMV_PROVIDER_ORIGINAL_MEDIA) == 0U)
        return PMV_ERROR_NOT_IMPLEMENTED;
    memset(urls, 0, sizeof(*urls));
    return provider->vtable.resolve_original_urls(provider->context, post, urls);
}

pmv_status pmv_provider_get_viewer_media_count(
    pmv_provider *provider, const pmv_gallery_post *post, uint32_t *count, uint8_t *is_known)
{
    if (provider == NULL || post == NULL || count == NULL || is_known == NULL)
        return PMV_ERROR_INVALID_ARGUMENT;
    if (provider->vtable.get_viewer_media_count == NULL ||
        (provider->capabilities & (PMV_PROVIDER_VIEWER_MEDIA | PMV_PROVIDER_MULTIPLE_MEDIA)) == 0U)
        return PMV_ERROR_NOT_IMPLEMENTED;
    *count = 0U;
    *is_known = 0U;
    return provider->vtable.get_viewer_media_count(provider->context, post, count, is_known);
}

pmv_status pmv_provider_open_viewer_media(
    pmv_provider *provider, const pmv_gallery_post *post, uint32_t media_index,
    pmv_media_response *response)
{
    pmv_status status;
    if (provider == NULL || post == NULL || response == NULL)
        return PMV_ERROR_INVALID_ARGUMENT;
    if (provider->vtable.open_viewer_media == NULL ||
        (provider->capabilities & (PMV_PROVIDER_VIEWER_MEDIA | PMV_PROVIDER_MULTIPLE_MEDIA)) == 0U)
        return PMV_ERROR_NOT_IMPLEMENTED;
    memset(response, 0, sizeof(*response));
    response->struct_size = (uint32_t)sizeof(*response);
    status = provider->vtable.open_viewer_media(
        provider->context, post, media_index, response);
    if (status != PMV_OK) pmv_media_response_close(response);
    return status;
}

pmv_status pmv_provider_open_download(
    pmv_provider *provider, pmv_string_view media_url, int64_t offset,
    pmv_string_view entity_tag, pmv_string_view last_modified,
    pmv_media_response *response)
{
    pmv_status status;
    if (provider == NULL || response == NULL || offset < 0)
        return PMV_ERROR_INVALID_ARGUMENT;
    if (provider->vtable.open_download == NULL ||
        (provider->capabilities & PMV_PROVIDER_RESUMABLE_DOWNLOADS) == 0U)
        return PMV_ERROR_NOT_IMPLEMENTED;
    memset(response, 0, sizeof(*response));
    response->struct_size = (uint32_t)sizeof(*response);
    status = provider->vtable.open_download(
        provider->context, media_url, offset, entity_tag, last_modified, response);
    if (status != PMV_OK) pmv_media_response_close(response);
    return status;
}

pmv_status pmv_provider_get_download_file_name(
    pmv_provider *provider, const pmv_gallery_post *post,
    char *buffer, size_t capacity, size_t *required_size)
{
    if (provider == NULL || post == NULL || required_size == NULL)
        return PMV_ERROR_INVALID_ARGUMENT;
    if (provider->vtable.get_download_file_name == NULL ||
        (provider->capabilities & PMV_PROVIDER_RESUMABLE_DOWNLOADS) == 0U)
        return PMV_ERROR_NOT_IMPLEMENTED;
    return provider->vtable.get_download_file_name(
        provider->context, post, buffer, capacity, required_size);
}

pmv_status pmv_provider_download_post(
    pmv_provider *provider, const pmv_gallery_post *post,
    pmv_string_view destination_directory, pmv_string_view *result_path)
{
    if (provider == NULL || post == NULL || result_path == NULL)
        return PMV_ERROR_INVALID_ARGUMENT;
    if (provider->vtable.download_post == NULL ||
        (provider->capabilities & PMV_PROVIDER_DIRECT_DOWNLOAD) == 0U)
        return PMV_ERROR_NOT_IMPLEMENTED;
    result_path->data = NULL;
    result_path->size = 0U;
    return provider->vtable.download_post(
        provider->context, post, destination_directory, result_path);
}

pmv_status pmv_provider_download_single_image(
    pmv_provider *provider, const pmv_gallery_post *post,
    pmv_string_view destination_directory, pmv_string_view *result_path)
{
    if (provider == NULL || post == NULL || result_path == NULL)
        return PMV_ERROR_INVALID_ARGUMENT;
    if (provider->vtable.download_single_image == NULL ||
        (provider->capabilities & PMV_PROVIDER_SINGLE_IMAGE_DOWNLOAD) == 0U)
        return PMV_ERROR_NOT_IMPLEMENTED;
    result_path->data = NULL;
    result_path->size = 0U;
    return provider->vtable.download_single_image(
        provider->context, post, destination_directory, result_path);
}

pmv_status pmv_provider_is_archive_complete(
    pmv_provider *provider, const pmv_gallery_post *post,
    pmv_string_view destination_directory, uint8_t *is_complete)
{
    if (provider == NULL || post == NULL || is_complete == NULL)
        return PMV_ERROR_INVALID_ARGUMENT;
    if (provider->vtable.is_archive_complete == NULL ||
        (provider->capabilities & PMV_PROVIDER_ARCHIVE_COMPLETION) == 0U)
        return PMV_ERROR_NOT_IMPLEMENTED;
    *is_complete = provider->vtable.is_archive_complete(
        provider->context, post, destination_directory);
    return PMV_OK;
}

void pmv_media_response_close(pmv_media_response *response)
{
    if (response == NULL) return;
    if (response->close != NULL) response->close(response->context);
    memset(response, 0, sizeof(*response));
}
