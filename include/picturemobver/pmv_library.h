#ifndef PICTUREMOBVER_PMV_LIBRARY_H
#define PICTUREMOBVER_PMV_LIBRARY_H

#include "pmv.h"
#include "pmv_tags.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct pmv_library_item {
    uint32_t struct_size;
    const char *full_path;
    const char *file_name;
    const char *extension;
    uint64_t size_bytes;
    int64_t modified_unix_seconds;
} pmv_library_item;

typedef int (*pmv_library_item_fn)(void *user_data, const pmv_library_item *item);
typedef void (*pmv_library_error_fn)(void *user_data, const char *path, pmv_status status);

typedef struct pmv_library_scan_options {
    uint32_t struct_size;
    uint8_t recursive;
    uint8_t include_hidden;
    uint32_t max_depth;
} pmv_library_scan_options;

typedef enum pmv_library_sort {
    PMV_LIBRARY_SORT_NAME_ASC = 0,
    PMV_LIBRARY_SORT_NAME_DESC = 1,
    PMV_LIBRARY_SORT_SIZE_ASC = 2,
    PMV_LIBRARY_SORT_SIZE_DESC = 3,
    PMV_LIBRARY_SORT_MODIFIED_ASC = 4,
    PMV_LIBRARY_SORT_MODIFIED_DESC = 5
} pmv_library_sort;

typedef struct pmv_library_filter {
    uint32_t struct_size;
    const char *query;
    const char *const *included_tags;
    size_t included_tag_count;
    const char *const *excluded_tags;
    size_t excluded_tag_count;
} pmv_library_filter;

PMV_API void pmv_library_scan_options_init(pmv_library_scan_options *options);
PMV_API pmv_status pmv_library_scan_directory(
    const char *directory, const pmv_library_scan_options *options,
    pmv_library_item_fn on_item, pmv_library_error_fn on_error,
    void *user_data, uint64_t *out_files_found);
PMV_API int pmv_library_item_matches(
    const pmv_library_item *item, const pmv_library_filter *filter,
    pmv_tag_store *tags);
PMV_API pmv_status pmv_library_sort_items(
    pmv_library_item *items, size_t count, pmv_library_sort sort);

#ifdef __cplusplus
}
#endif
#endif
