#ifndef PICTUREMOBVER_PMV_MODELS_H
#define PICTUREMOBVER_PMV_MODELS_H
#include "pmv.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct pmv_string_view { const char *data; size_t size; } pmv_string_view;
typedef struct pmv_string_list { const pmv_string_view *items; size_t count; } pmv_string_list;
typedef struct pmv_filter { pmv_string_view key; pmv_string_view value; } pmv_filter;
typedef struct pmv_search_request {
    uint32_t struct_size;
    pmv_string_view tags;
    uint32_t page;
    uint32_t page_size;
    const pmv_filter *filters;
    size_t filter_count;
    pmv_string_view cursor;
} pmv_search_request;
typedef struct pmv_gallery_post {
    uint32_t struct_size;
    pmv_string_view source_id;
    int64_t id;
    pmv_string_view preview_url;
    pmv_string_view file_url;
    pmv_string_list tags;
    int32_t width;
    int32_t height;
    int64_t file_size;
    pmv_string_view rating;
    pmv_string_view file_extension;
    pmv_string_view sample_url;
    uint8_t is_sample;
    pmv_string_view source_post_url;
    pmv_string_view source_author;
    pmv_string_view source_text;
    pmv_string_view media_key;
} pmv_gallery_post;
typedef struct pmv_search_page {
    uint32_t struct_size;
    const pmv_gallery_post *posts;
    size_t post_count;
    uint32_t page;
    uint8_t has_more;
    uint8_t total_count_is_exact;
    uint8_t has_total_count;
    int64_t total_count;
    uint8_t has_total_pages;
    uint32_t total_pages;
    pmv_string_view next_cursor;
} pmv_search_page;
typedef enum pmv_provider_capability {
    PMV_PROVIDER_SEARCH = UINT64_C(1) << 0,
    PMV_PROVIDER_TAG_SUGGESTIONS = UINT64_C(1) << 1,
    PMV_PROVIDER_PAGINATION = UINT64_C(1) << 2,
    PMV_PROVIDER_AUTHENTICATION = UINT64_C(1) << 3,
    PMV_PROVIDER_COLLECTIONS = UINT64_C(1) << 4,
    PMV_PROVIDER_MULTIPLE_MEDIA = UINT64_C(1) << 5,
    PMV_PROVIDER_RESUMABLE_DOWNLOADS = UINT64_C(1) << 6,
    PMV_PROVIDER_ORIGINAL_MEDIA = UINT64_C(1) << 7,
    PMV_PROVIDER_SINGLE_IMAGE_DOWNLOAD = UINT64_C(1) << 8,
    PMV_PROVIDER_ARCHIVE_COMPLETION = UINT64_C(1) << 9,
    PMV_PROVIDER_WEBVIEW_SESSION = UINT64_C(1) << 10,
    PMV_PROVIDER_VIEWER_MEDIA = UINT64_C(1) << 11,
    PMV_PROVIDER_DIRECT_DOWNLOAD = UINT64_C(1) << 12
} pmv_provider_capability;
typedef struct pmv_provider_info {
    uint32_t struct_size;
    pmv_string_view source_id;
    pmv_string_view display_name;
    uint64_t capabilities;
    pmv_string_list supported_filters;
} pmv_provider_info;

typedef enum pmv_download_failure_category {
    PMV_DOWNLOAD_FAILURE_TRANSIENT = 0,
    PMV_DOWNLOAD_FAILURE_RATE_LIMITED = 1,
    PMV_DOWNLOAD_FAILURE_MISSING = 2,
    PMV_DOWNLOAD_FAILURE_REJECTED = 3,
    PMV_DOWNLOAD_FAILURE_LOCAL_IO = 4
} pmv_download_failure_category;

typedef struct pmv_download_failure_info {
    uint32_t struct_size;
    pmv_download_failure_category category;
    uint16_t http_status;
    uint8_t has_retry_after_ms;
    uint32_t retry_after_ms;
    uint8_t has_retry_after_date;
    int64_t retry_after_unix_seconds;
    pmv_string_view message;
} pmv_download_failure_info;

PMV_API pmv_download_failure_category pmv_classify_http_failure(uint16_t http_status);
PMV_API int pmv_download_failure_is_retryable(pmv_download_failure_category category);
PMV_API uint32_t pmv_download_failure_get_retry_delay_ms(
    const pmv_download_failure_info *failure,
    uint32_t fallback_delay_ms,
    int64_t now_unix_seconds);

#ifdef __cplusplus
}
#endif
#endif
