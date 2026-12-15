#include "picturemobver/pmv_library.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct scan_state{size_t count;}scan_state;
static int count_item(void *data,const pmv_library_item *item){scan_state *state=(scan_state*)data;if(!item->full_path||!item->file_name)return 0;++state->count;return 1;}
int main(void){
 pmv_library_scan_options options;scan_state state={0};pmv_library_item items[3],item;pmv_library_filter filter;uint64_t found=0;pmv_tag_store *tags=NULL;
 pmv_library_scan_options_init(&options);if(options.recursive!=1||options.max_depth==0)return 1;
 memset(items,0,sizeof(items));items[0].file_name="z.png";items[0].size_bytes=3;items[1].file_name="a.png";items[1].size_bytes=1;items[2].file_name="m.png";items[2].size_bytes=2;
 if(pmv_library_sort_items(items,3,PMV_LIBRARY_SORT_NAME_ASC)!=PMV_OK||strcmp(items[0].file_name,"a.png"))return 2;
 if(pmv_library_sort_items(items,3,PMV_LIBRARY_SORT_SIZE_DESC)!=PMV_OK||items[0].size_bytes!=3)return 3;
 memset(&item,0,sizeof(item));item.full_path="C:/library/z.png";item.file_name="z.png";
 memset(&filter,0,sizeof(filter));filter.struct_size=(uint32_t)sizeof(filter);filter.query="name:z";
 if(!pmv_library_item_matches(&item,&filter,NULL))return 4;
 filter.query="-name:z";if(pmv_library_item_matches(&item,&filter,NULL))return 5;
 remove("pmv_library_filter_test.db");remove("pmv_library_filter_test.db-wal");remove("pmv_library_filter_test.db-shm");
 if(pmv_tag_store_open("pmv_library_filter_test.db",&tags)!=PMV_OK)return 6;
 if(pmv_tag_store_assign(tags,item.full_path,"","blue_hair",PMV_TAG_LOCAL,NULL)!=PMV_OK)return 7;
 if(pmv_tag_store_assign(tags,item.full_path,"character","alice",PMV_TAG_PROVIDER,"danbooru")!=PMV_OK)return 8;
 filter.query="local:blue";if(!pmv_library_item_matches(&item,&filter,tags))return 9;
 filter.query="source:danbooru";if(!pmv_library_item_matches(&item,&filter,tags))return 10;
 filter.query="-source:danbooru";if(pmv_library_item_matches(&item,&filter,tags))return 11;
 pmv_tag_store_close(tags);remove("pmv_library_filter_test.db");remove("pmv_library_filter_test.db-wal");remove("pmv_library_filter_test.db-shm");
 if(pmv_library_scan_directory("tests/core",&options,count_item,NULL,&state,&found)!=PMV_OK)return 12;
 if(found!=state.count)return 13;return 0;
}
