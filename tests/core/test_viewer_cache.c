#include "picturemobver/pmv_viewer_cache.h"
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
static int write_file(const char *path,const char *content){
 FILE *file=fopen(path,"wb");size_t n=strlen(content);if(!file)return 0;if(fwrite(content,1,n,file)!=n){fclose(file);return 0;}return fclose(file)==0;
}
static pmv_status stage_media(void *data,const char *source,uint64_t post,uint32_t index,pmv_cancel_token *cancel,const char *output,uint8_t *local,uint8_t *sample){
 (void)data;(void)source;(void)post;(void)index;(void)cancel;*local=0;*sample=0;return write_file(output,"staged original")?PMV_OK:PMV_ERROR_IO;
}
int main(void){
 pmv_viewer_sequence *sequence=NULL;size_t ready=0;
 const pmv_viewer_sequence_item sequence_items[]={{"sequence",100,0,".jpg"},{"sequence",101,0,".jpg"}};
 const char *db="pmv_viewer_test.db",*dir="pmv_viewer_cache",*source="pmv_viewer_source.jpg";
 pmv_viewer_cache *cache=NULL;pmv_viewer_media media;FILE *file;
 remove(db);remove("pmv_viewer_test.db-wal");remove("pmv_viewer_test.db-shm");remove(source);make_dir(dir);
 file=fopen(source,"wb");if(!file)return 1;fwrite("local original",1,14,file);fclose(file);
 if(pmv_viewer_cache_open(db,dir,4096,&cache)!=PMV_OK)return 2;
 if(pmv_viewer_cache_store(cache,"danbooru",42,0,source,1,0,&media)!=PMV_OK)return 3;
 if(!media.file_path||!media.is_local||media.is_sample)return 4;
 pmv_viewer_media_release(&media);
 if(pmv_viewer_cache_get(cache,"danbooru",42,0,&media)!=PMV_OK||!media.cache_hit||!media.is_local)return 5;
 pmv_viewer_media_release(&media);
 if(pmv_viewer_cache_set_active(cache,"danbooru",42,0,1)!=PMV_OK)return 6;
 if(pmv_viewer_cache_prefetch(cache,"danbooru",42,1,".jpg",stage_media,NULL,NULL,&media)!=PMV_OK)return 7;
 if(!media.file_path||media.is_local||media.is_sample)return 8;
 pmv_viewer_media_release(&media);
 if(pmv_viewer_cache_set_active(cache,"danbooru",42,1,1)!=PMV_OK)return 9;
 if(pmv_viewer_cache_remove(cache,"danbooru",42,0)!=PMV_OK)return 10;
 if(pmv_viewer_sequence_open(cache,sequence_items,2,stage_media,NULL,&sequence)!=PMV_OK)return 12;
 if(pmv_viewer_sequence_select(sequence,0,NULL,&media)!=PMV_OK||!media.file_path)return 13;
 pmv_viewer_media_release(&media);
 if(pmv_viewer_sequence_prefetch_ahead(sequence,1,NULL,&ready)!=PMV_OK||ready!=1)return 14;
 if(pmv_viewer_sequence_select(sequence,1,NULL,&media)!=PMV_OK||!media.file_path)return 15;
 pmv_viewer_media_release(&media);pmv_viewer_sequence_close(sequence);
 if(pmv_viewer_cache_clear(cache)!=PMV_OK)return 11;
 pmv_viewer_cache_close(cache);remove(source);remove(db);remove("pmv_viewer_test.db-wal");remove("pmv_viewer_test.db-shm");
 remove_dir(dir);return 0;
}
