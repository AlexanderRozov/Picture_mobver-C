#ifndef PICTUREMOBVER_PMV_PROVIDER_H
#define PICTUREMOBVER_PMV_PROVIDER_H
#include "pmv_models.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct pmv_provider pmv_provider;
typedef struct pmv_media_response {
    uint32_t struct_size;
    void *context;
    int32_t status_code;
    int64_t content_length;
    int64_t range_start;
    int64_t total_length;
    pmv_string_view entity_tag;
    pmv_string_view last_modified;
    uint32_t retry_after_ms;
    int64_t retry_after_unix_seconds;
    int (*read)(void *context, void *buffer, size_t capacity, size_t *bytes_read);
    void (*close)(void *context);
} pmv_media_response;
typedef struct pmv_provider_vtable {
    uint32_t struct_size;
    pmv_status (*search)(void *context, const pmv_search_request *request, pmv_search_page *page);
    pmv_status (*suggest_tags)(void *context, pmv_string_view prefix, pmv_string_list *suggestions);
    pmv_status (*resolve_original_urls)(void *context, const pmv_gallery_post *post, pmv_string_list *urls);
    pmv_status (*get_viewer_media_count)(void *context, const pmv_gallery_post *post, uint32_t *count, uint8_t *is_known);
    pmv_status (*open_viewer_media)(void *context, const pmv_gallery_post *post, uint32_t media_index, pmv_media_response *response);
    pmv_status (*open_download)(void *context, pmv_string_view media_url, int64_t offset, pmv_string_view entity_tag, pmv_string_view last_modified, pmv_media_response *response);
    pmv_status (*get_download_file_name)(void *context, const pmv_gallery_post *post, char *buffer, size_t capacity, size_t *required_size);
    pmv_status (*download_post)(void *context, const pmv_gallery_post *post, pmv_string_view destination_directory, pmv_string_view *result_path);
    pmv_status (*download_single_image)(void *context, const pmv_gallery_post *post, pmv_string_view destination_directory, pmv_string_view *result_path);
    uint8_t (*is_archive_complete)(void *context, const pmv_gallery_post *post, pmv_string_view destination_directory);
    void (*destroy_search_page)(void *context, pmv_search_page *page);
    void (*destroy_string_list)(void *context, pmv_string_list *list);
} pmv_provider_vtable;
typedef struct pmv_provider_descriptor {
    uint32_t struct_size;
    const char *source_id;
    const char *display_name;
    uint64_t capabilities;
    const char *const *supported_filters;
    size_t supported_filter_count;
    const pmv_provider_vtable *vtable;
    void *context;
} pmv_provider_descriptor;
PMV_API pmv_status pmv_provider_register(pmv_client *client, const pmv_provider_descriptor *descriptor, pmv_provider **out_provider);
PMV_API size_t pmv_provider_count(const pmv_client *client);
PMV_API pmv_status pmv_provider_get_info(const pmv_provider *provider, pmv_provider_info *info);
PMV_API pmv_status pmv_provider_search(pmv_provider *provider, const pmv_search_request *request, pmv_search_page *page);
PMV_API void pmv_provider_search_page_release(pmv_provider *provider, pmv_search_page *page);
PMV_API pmv_status pmv_provider_suggest_tags(pmv_provider *provider, pmv_string_view prefix, pmv_string_list *suggestions);
PMV_API void pmv_provider_string_list_release(pmv_provider *provider, pmv_string_list *list);

PMV_API pmv_status pmv_provider_resolve_original_urls(
    pmv_provider *provider, const pmv_gallery_post *post, pmv_string_list *urls);
PMV_API pmv_status pmv_provider_get_viewer_media_count(
    pmv_provider *provider, const pmv_gallery_post *post, uint32_t *count, uint8_t *is_known);
PMV_API pmv_status pmv_provider_open_viewer_media(
    pmv_provider *provider, const pmv_gallery_post *post, uint32_t media_index,
    pmv_media_response *response);
PMV_API pmv_status pmv_provider_open_download(
    pmv_provider *provider, pmv_string_view media_url, int64_t offset,
    pmv_string_view entity_tag, pmv_string_view last_modified,
    pmv_media_response *response);
PMV_API pmv_status pmv_provider_get_download_file_name(
    pmv_provider *provider, const pmv_gallery_post *post,
    char *buffer, size_t capacity, size_t *required_size);
PMV_API pmv_status pmv_provider_download_post(
    pmv_provider *provider, const pmv_gallery_post *post,
    pmv_string_view destination_directory, pmv_string_view *result_path);
PMV_API pmv_status pmv_provider_download_single_image(
    pmv_provider *provider, const pmv_gallery_post *post,
    pmv_string_view destination_directory, pmv_string_view *result_path);
PMV_API pmv_status pmv_provider_is_archive_complete(
    pmv_provider *provider, const pmv_gallery_post *post,
    pmv_string_view destination_directory, uint8_t *is_complete);
PMV_API void pmv_media_response_close(pmv_media_response *response);

#ifdef __cplusplus
}
#endif
#endif
