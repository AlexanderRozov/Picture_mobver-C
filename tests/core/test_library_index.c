#include "picturemobver/pmv_library_index.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#define remove_dir(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_dir(p) mkdir((p),0700)
#define remove_dir(p) rmdir(p)
#endif
static int duplicate_count(void *data,const pmv_library_index_record *record){
 size_t *count=(size_t*)data;if(!record->sha256_hex||record->duplicate_count!=2)return 0;++*count;return 1;
}
static int similar_count(void *data,const pmv_library_index_record *record){
 size_t *count=(size_t*)data;if(record->perceptual_distance!=0)return 0;++*count;return 1;
}
static void write_u16(unsigned char *p,unsigned int value){p[0]=(unsigned char)value;p[1]=(unsigned char)(value>>8);}
static void write_u32(unsigned char *p,unsigned int value){p[0]=(unsigned char)value;p[1]=(unsigned char)(value>>8);p[2]=(unsigned char)(value>>16);p[3]=(unsigned char)(value>>24);}
static int write_bmp(const char *path,unsigned char variant){
 unsigned char header[54]={0};FILE *file;int x,y;
 header[0]='B';header[1]='M';write_u32(header+2,278);write_u32(header+10,54);write_u32(header+14,40);
 write_u32(header+18,9);write_u32(header+22,8);write_u16(header+26,1);write_u16(header+28,24);write_u32(header+34,224);
 file=fopen(path,"wb");if(!file)return 0;if(fwrite(header,1,sizeof(header),file)!=sizeof(header)){fclose(file);return 0;}
 for(y=0;y<8;++y){for(x=0;x<9;++x){unsigned char pixel[3];pixel[0]=pixel[1]=pixel[2]=(unsigned char)(x*25+variant);if(fwrite(pixel,1,3,file)!=3){fclose(file);return 0;}}fputc(0,file);}
 return fclose(file)==0;
}
static int write_file(const char *path,const char *content){
 FILE *file=fopen(path,"wb");if(!file)return 0;fwrite(content,1,strlen(content),file);return fclose(file)==0;
}
int main(void){
 const char *root="pmv_library_index_test_data",*db="pmv_library_index_test.db";
 pmv_library_index *index=NULL;pmv_library_scan_options options;uint64_t indexed=0;size_t duplicates=0,similar=0;
 remove("pmv_library_index_test_data/a.png");remove("pmv_library_index_test_data/b.png");remove("pmv_library_index_test_data/c.bmp");remove("pmv_library_index_test_data/d.bmp");
 remove_dir(root);
 remove(db);remove("pmv_library_index_test.db-wal");remove("pmv_library_index_test.db-shm");
 if(make_dir(root)!=0)return 1;
 if(!write_file("pmv_library_index_test_data/a.png","same image bytes")||
    !write_file("pmv_library_index_test_data/b.png","same image bytes")||
    !write_bmp("pmv_library_index_test_data/c.bmp",0)||
    !write_bmp("pmv_library_index_test_data/d.bmp",1))return 2;
 if(pmv_library_index_open(db,&index)!=PMV_OK)return 3;
 pmv_library_scan_options_init(&options);
 if(pmv_library_index_scan(index,root,&options,NULL,NULL,&indexed)!=PMV_OK||indexed!=4)return 4;
 if(pmv_library_index_visit_duplicates(index,duplicate_count,&duplicates)!=PMV_OK||duplicates!=2)return 5;
 if(pmv_library_index_visit_similar(index,"pmv_library_index_test_data/c.bmp",0,similar_count,&similar)!=PMV_OK||similar!=1)return 7;
 if(pmv_library_index_remove_root(index,root)!=PMV_OK)return 6;
 pmv_library_index_close(index);
 remove("pmv_library_index_test_data/a.png");remove("pmv_library_index_test_data/b.png");remove("pmv_library_index_test_data/c.bmp");remove("pmv_library_index_test_data/d.bmp");
 remove_dir(root);remove(db);remove("pmv_library_index_test.db-wal");remove("pmv_library_index_test.db-shm");
 return 0;
}
