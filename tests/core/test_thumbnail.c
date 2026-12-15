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
static const unsigned char tiny_png[] = {
 0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a,0x00,0x00,0x00,0x0d,0x49,0x48,0x44,0x52,
 0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x01,0x08,0x06,0x00,0x00,0x00,0x1f,0x15,0xc4,0x89,
 0x00,0x00,0x00,0x0b,0x49,0x44,0x41,0x54,0x78,0x9c,0x63,0x60,0x00,0x02,0x00,0x00,0x05,
 0x00,0x01,0xa5,0xf6,0x45,0x40,0x00,0x00,0x00,0x00,0x49,0x45,0x4e,0x44,0xae,0x42,0x60,0x82
};
static pmv_status render_png(void *data,const char *source,uint32_t width,uint32_t height,const char *output){
 FILE *file;(void)data;(void)source;(void)width;(void)height;
 file=fopen(output,"wb");if(!file)return PMV_ERROR_IO;
 if(fwrite("PNG thumbnail test",1,18,file)!=18){fclose(file);return PMV_ERROR_IO;}
 return fclose(file)==0?PMV_OK:PMV_ERROR_IO;
}
int main(void){
 const char *source="pmv_thumbnail_source.jpg",*real_source="pmv_thumbnail_real.png",*rendered="pmv_thumbnail_rendered.png",*db="pmv_thumbnail_test.db",*dir="pmv_thumbnail_cache";
 pmv_thumbnail_cache *cache=NULL;pmv_thumbnail_pixels decoded;char path[1024];size_t required=0;uint8_t hit=0;FILE *file;
 remove(source);remove(real_source);remove(rendered);remove(db);remove("pmv_thumbnail_test.db-wal");remove("pmv_thumbnail_test.db-shm");
 make_dir(dir);file=fopen(source,"wb");if(!file)return 1;fwrite("source",1,6,file);fclose(file);
 file=fopen(real_source,"wb");if(!file)return 10;
 if(fwrite(tiny_png,1,sizeof(tiny_png),file)!=sizeof(tiny_png)){fclose(file);return 11;}fclose(file);
 if(pmv_thumbnail_render_file(NULL,real_source,64,64,rendered)!=PMV_OK)return 12;\n if(pmv_thumbnail_load_rgba(real_source,&decoded)!=PMV_OK)return 15;\n if(decoded.width!=1||decoded.height!=1||decoded.byte_length!=4||!decoded.rgba)return 16;\n pmv_thumbnail_pixels_release(&decoded);\n if(decoded.rgba||decoded.byte_length!=0)return 17;
 file=fopen(rendered,"rb");if(!file)return 13;
 {unsigned char signature[8];if(fread(signature,1,8,file)!=8||signature[0]!=0x89||memcmp(signature+1,"PNG\r\n\x1a\n",7)!=0){fclose(file);return 14;}}
 fclose(file);remove(rendered);
 if(pmv_thumbnail_cache_open(db,dir,1024,&cache)!=PMV_OK)return 2;
 if(pmv_thumbnail_cache_get_or_create(cache,source,128,128,render_png,NULL,path,sizeof(path),&required,&hit)!=PMV_OK||hit)return 3;
 if(pmv_thumbnail_cache_get_size(cache)==0)return 4;
 if(pmv_thumbnail_cache_get_or_create(cache,source,128,128,render_png,NULL,path,sizeof(path),&required,&hit)!=PMV_OK||!hit)return 5;
 if(pmv_thumbnail_cache_clear(cache)!=PMV_OK||pmv_thumbnail_cache_get_size(cache)!=0)return 6;
 pmv_thumbnail_cache_close(cache);cache=NULL;
 if(pmv_thumbnail_cache_open(db,dir,8,&cache)!=PMV_OK)return 7;
 if(pmv_thumbnail_cache_get_or_create(cache,source,256,256,render_png,NULL,path,sizeof(path),&required,&hit)!=PMV_ERROR_LIMIT_EXCEEDED)return 8;
 if(pmv_thumbnail_cache_get_size(cache)!=0)return 9;
 pmv_thumbnail_cache_close(cache);remove(source);remove(real_source);remove(rendered);remove(db);remove("pmv_thumbnail_test.db-wal");remove("pmv_thumbnail_test.db-shm");remove_dir(dir);return 0;
}
