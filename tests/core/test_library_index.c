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
static int write_file(const char *path,const char *content){
 FILE *file=fopen(path,"wb");if(!file)return 0;fwrite(content,1,strlen(content),file);return fclose(file)==0;
}
int main(void){
 const char *root="pmv_library_index_test_data",*db="pmv_library_index_test.db";
 pmv_library_index *index=NULL;pmv_library_scan_options options;uint64_t indexed=0;size_t duplicates=0;
 remove("pmv_library_index_test_data/a.png");remove("pmv_library_index_test_data/b.png");
 remove(db);remove("pmv_library_index_test.db-wal");remove("pmv_library_index_test.db-shm");
 if(make_dir(root)!=0)return 1;
 if(!write_file("pmv_library_index_test_data/a.png","same image bytes")||
    !write_file("pmv_library_index_test_data/b.png","same image bytes"))return 2;
 if(pmv_library_index_open(db,&index)!=PMV_OK)return 3;
 pmv_library_scan_options_init(&options);
 if(pmv_library_index_scan(index,root,&options,NULL,NULL,&indexed)!=PMV_OK||indexed!=2)return 4;
 if(pmv_library_index_visit_duplicates(index,duplicate_count,&duplicates)!=PMV_OK||duplicates!=2)return 5;
 if(pmv_library_index_remove_root(index,root)!=PMV_OK)return 6;
 pmv_library_index_close(index);
 remove("pmv_library_index_test_data/a.png");remove("pmv_library_index_test_data/b.png");
 remove_dir(root);remove(db);remove("pmv_library_index_test.db-wal");remove("pmv_library_index_test.db-shm");
 return 0;
}
