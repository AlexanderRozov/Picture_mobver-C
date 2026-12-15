#ifndef PICTUREMOBVER_PMV_LIBRARY_INDEX_H
#define PICTUREMOBVER_PMV_LIBRARY_INDEX_H
#include "pmv_library.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct pmv_library_index pmv_library_index;
typedef struct pmv_library_index_record {
 uint32_t struct_size;
 const char *full_path;
 uint64_t size_bytes;
 int64_t modified_unix_seconds;
 const char *sha256_hex;
 uint32_t duplicate_count;
 uint32_t perceptual_distance;
} pmv_library_index_record;
typedef int (*pmv_library_index_visit_fn)(void *user_data,const pmv_library_index_record *record);
PMV_API pmv_status pmv_library_index_open(const char *database_path,pmv_library_index **out_index);
PMV_API void pmv_library_index_close(pmv_library_index *index);
PMV_API pmv_status pmv_library_index_scan(pmv_library_index *index,const char *directory,
 const pmv_library_scan_options *options,pmv_library_error_fn on_error,void *user_data,
 uint64_t *out_files_indexed);
PMV_API pmv_status pmv_library_index_visit(pmv_library_index *index,const char *root_path,
 pmv_library_index_visit_fn visitor,void *user_data);
PMV_API pmv_status pmv_library_index_visit_similar(pmv_library_index *index,const char *reference_path,
 uint32_t max_hamming_distance,pmv_library_index_visit_fn visitor,void *user_data);
PMV_API pmv_status pmv_library_index_visit_duplicates(pmv_library_index *index,
 pmv_library_index_visit_fn visitor,void *user_data);
PMV_API pmv_status pmv_library_index_remove_root(pmv_library_index *index,const char *root_path);
#ifdef __cplusplus
}
#endif
#endif
