#ifndef PICTUREMOBVER_PMV_THUMBNAIL_H
#define PICTUREMOBVER_PMV_THUMBNAIL_H
#include "pmv.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct pmv_thumbnail_cache pmv_thumbnail_cache;
typedef pmv_status (*pmv_thumbnail_render_fn)(void *user_data,const char *source_path,
 uint32_t max_width,uint32_t max_height,const char *output_png_path);
PMV_API pmv_status pmv_thumbnail_render_file(void *user_data, const char *source_path,
 uint32_t max_width, uint32_t max_height, const char *output_png_path);
PMV_API pmv_status pmv_thumbnail_cache_open(const char *database_path,const char *cache_directory,
 uint64_t capacity_bytes,pmv_thumbnail_cache **out_cache);
PMV_API void pmv_thumbnail_cache_close(pmv_thumbnail_cache *cache);
PMV_API pmv_status pmv_thumbnail_cache_get_or_create(pmv_thumbnail_cache *cache,
 const char *source_path,uint32_t max_width,uint32_t max_height,
 pmv_thumbnail_render_fn render,void *user_data,char *path_buffer,size_t path_capacity,
 size_t *required_size,uint8_t *out_cache_hit);
PMV_API pmv_status pmv_thumbnail_cache_clear(pmv_thumbnail_cache *cache);
PMV_API uint64_t pmv_thumbnail_cache_get_size(pmv_thumbnail_cache *cache);
#ifdef __cplusplus
}
#endif
#endif
