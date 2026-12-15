#include "picturemobver/pmv_thumbnail.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#define remove_dir(p) _rmdir(p)
#else
#include <sys/stat.h>
#define make_dir(p) mkdir((p),0700)
#define remove_dir(p) rmdir(p)
#endif
static pmv_status render_png(void *data,const char *source,uint32_t width,uint32_t height,const char *output){
 FILE *file;(void)data;(void)source;(void)width;(void)height;
 file=fopen(output,"wb");if(!file)return PMV_ERROR_IO;
 if(fwrite("PNG thumbnail test",1,18,file)!=18){fclose(file);return PMV_ERROR_IO;}
 return fclose(file)==0?PMV_OK:PMV_ERROR_IO;
}
int main(void){
 const char *source="pmv_thumbnail_source.jpg",*db="pmv_thumbnail_test.db",*dir="pmv_thumbnail_cache";
 pmv_thumbnail_cache *cache=NULL;char path[1024];size_t required=0;uint8_t hit=0;FILE *file;
 remove(source);remove(db);remove("pmv_thumbnail_test.db-wal");remove("pmv_thumbnail_test.db-shm");
 make_dir(dir);file=fopen(source,"wb");if(!file)return 1;fwrite("source",1,6,file);fclose(file);
 if(pmv_thumbnail_cache_open(db,dir,1024,&cache)!=PMV_OK)return 2;
 if(pmv_thumbnail_cache_get_or_create(cache,source,128,128,render_png,NULL,path,sizeof(path),&required,&hit)!=PMV_OK||hit)return 3;
 if(pmv_thumbnail_cache_get_size(cache)==0)return 4;
 if(pmv_thumbnail_cache_get_or_create(cache,source,128,128,render_png,NULL,path,sizeof(path),&required,&hit)!=PMV_OK||!hit)return 5;
 if(pmv_thumbnail_cache_clear(cache)!=PMV_OK||pmv_thumbnail_cache_get_size(cache)!=0)return 6;
 pmv_thumbnail_cache_close(cache);cache=NULL;
 if(pmv_thumbnail_cache_open(db,dir,8,&cache)!=PMV_OK)return 7;
 if(pmv_thumbnail_cache_get_or_create(cache,source,256,256,render_png,NULL,path,sizeof(path),&required,&hit)!=PMV_ERROR_LIMIT_EXCEEDED)return 8;
 if(pmv_thumbnail_cache_get_size(cache)!=0)return 9;
 pmv_thumbnail_cache_close(cache);remove(source);remove(db);remove("pmv_thumbnail_test.db-wal");remove("pmv_thumbnail_test.db-shm");remove_dir(dir);return 0;
}
