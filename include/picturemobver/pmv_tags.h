#ifndef PICTUREMOBVER_PMV_TAGS_H
#define PICTUREMOBVER_PMV_TAGS_H

#include "pmv.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct pmv_tag_store pmv_tag_store;

typedef enum pmv_tag_origin {
    PMV_TAG_LOCAL = 0,
    PMV_TAG_PROVIDER = 1
} pmv_tag_origin;

typedef struct pmv_tag_assignment {
    uint32_t struct_size;
    const char *file_path;
    const char *tag_namespace;
    const char *tag_name;
    const char *source_id;
    pmv_tag_origin origin;
    int64_t assigned_at_unix_ms;
} pmv_tag_assignment;

typedef int (*pmv_tag_visit_fn)(void *user_data, const pmv_tag_assignment *assignment);

PMV_API pmv_status pmv_tag_store_open(const char *database_path, pmv_tag_store **out_store);
PMV_API void pmv_tag_store_close(pmv_tag_store *store);
PMV_API pmv_status pmv_tag_store_assign(
    pmv_tag_store *store, const char *file_path, const char *tag_namespace,
    const char *tag_name, pmv_tag_origin origin, const char *source_id);
PMV_API pmv_status pmv_tag_store_remove(
    pmv_tag_store *store, const char *file_path, const char *tag_namespace,
    const char *tag_name, pmv_tag_origin origin, const char *source_id);
PMV_API pmv_status pmv_tag_store_clear(
    pmv_tag_store *store, const char *file_path, pmv_tag_origin origin);
PMV_API pmv_status pmv_tag_store_visit(
    pmv_tag_store *store, const char *file_path, pmv_tag_visit_fn visitor,
    void *user_data);

#ifdef __cplusplus
}
#endif
#endif
