#ifndef PICTUREMOBVER_PMV_VIEWER_CACHE_H
#define PICTUREMOBVER_PMV_VIEWER_CACHE_H
#include "pmv.h"
#include "pmv_http.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct pmv_viewer_cache pmv_viewer_cache;
typedef struct pmv_viewer_sequence pmv_viewer_sequence;
typedef struct pmv_viewer_sequence_item {
 const char *source_id;
 uint64_t post_id;
 uint32_t media_index;
 const char *media_extension;
} pmv_viewer_sequence_item;
typedef struct pmv_viewer_media {
 uint32_t struct_size;
 char *file_path;
 uint64_t byte_length;
 uint8_t is_local;
 uint8_t is_sample;
 uint8_t cache_hit;
} pmv_viewer_media;
typedef pmv_status (*pmv_viewer_stage_fn)(void *user_data,const char *source_id,
 uint64_t post_id,uint32_t media_index,pmv_cancel_token *cancel_token,
 const char *temporary_file_path,uint8_t *out_is_local,uint8_t *out_is_sample);
PMV_API pmv_status pmv_viewer_cache_open(const char *database_path,const char *cache_directory,
 uint64_t capacity_bytes,pmv_viewer_cache **out_cache);
PMV_API void pmv_viewer_cache_close(pmv_viewer_cache *cache);
PMV_API pmv_status pmv_viewer_cache_get(pmv_viewer_cache *cache,const char *source_id,
 uint64_t post_id,uint32_t media_index,pmv_viewer_media *out_media);
PMV_API pmv_status pmv_viewer_cache_store(pmv_viewer_cache *cache,const char *source_id,
 uint64_t post_id,uint32_t media_index,const char *staged_file,uint8_t is_local,
 uint8_t is_sample,pmv_viewer_media *out_media);
PMV_API pmv_status pmv_viewer_cache_prefetch(pmv_viewer_cache *cache,const char *source_id,
 uint64_t post_id,uint32_t media_index,const char *media_extension,pmv_viewer_stage_fn stage,void *user_data,
 pmv_cancel_token *cancel_token,pmv_viewer_media *out_media);
PMV_API pmv_status pmv_viewer_cache_set_active(pmv_viewer_cache *cache,const char *source_id,
 uint64_t post_id,uint32_t media_index,uint8_t active);
PMV_API pmv_status pmv_viewer_cache_remove(pmv_viewer_cache *cache,const char *source_id,
 uint64_t post_id,uint32_t media_index);
PMV_API pmv_status pmv_viewer_cache_clear(pmv_viewer_cache *cache);
PMV_API uint64_t pmv_viewer_cache_get_size(pmv_viewer_cache *cache);
PMV_API pmv_status pmv_viewer_sequence_open(pmv_viewer_cache *cache,
 const pmv_viewer_sequence_item *items,size_t item_count,pmv_viewer_stage_fn stage,
 void *user_data,pmv_viewer_sequence **out_sequence);
PMV_API void pmv_viewer_sequence_close(pmv_viewer_sequence *sequence);
PMV_API pmv_status pmv_viewer_sequence_select(pmv_viewer_sequence *sequence,size_t index,
 pmv_cancel_token *cancel_token,pmv_viewer_media *out_media);
PMV_API pmv_status pmv_viewer_sequence_prefetch_ahead(pmv_viewer_sequence *sequence,
 size_t count,pmv_cancel_token *cancel_token,size_t *out_ready_count);
PMV_API void pmv_viewer_media_release(pmv_viewer_media *media);
#ifdef __cplusplus
}
#endif
#endif
