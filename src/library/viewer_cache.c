#define _POSIX_C_SOURCE 200809L
#include "picturemobver/pmv_viewer_cache.h"
#include <openssl/evp.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#define PMV_RENAME(a,b) MoveFileExA((a),(b),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)
#define PMV_SEPARATOR "\\"
#else
#include <unistd.h>
#define PMV_RENAME(a,b) rename((a),(b))
#define PMV_SEPARATOR "/"
#endif
struct pmv_viewer_cache { sqlite3 *db;sqlite3_mutex *mutex;char *directory;uint64_t capacity; };
static char *copy_text(const char *s){size_t n=strlen(s)+1;char *p=(char*)malloc(n);if(p)memcpy(p,s,n);return p;}
static pmv_status exec_sql(sqlite3 *db,const char *sql){return sqlite3_exec(db,sql,NULL,NULL,NULL)==SQLITE_OK?PMV_OK:PMV_ERROR_STORAGE;}
static pmv_status make_key(const char *source,uint64_t post,uint32_t index,char key[65]){
 EVP_MD_CTX *ctx=EVP_MD_CTX_new();unsigned char digest[EVP_MAX_MD_SIZE];unsigned int size=0;char numbers[64];int n;size_t i;
 static const char hex[]="0123456789abcdef";if(!ctx)return PMV_ERROR_OUT_OF_MEMORY;
 n=snprintf(numbers,sizeof(numbers),":%llu:%u",(unsigned long long)post,index);
 if(n<0||(size_t)n>=sizeof(numbers)||EVP_DigestInit_ex(ctx,EVP_sha256(),NULL)!=1||
 EVP_DigestUpdate(ctx,source,strlen(source))!=1||EVP_DigestUpdate(ctx,numbers,(size_t)n)!=1||
 EVP_DigestFinal_ex(ctx,digest,&size)!=1||size!=32){EVP_MD_CTX_free(ctx);return PMV_ERROR_IO;}
 EVP_MD_CTX_free(ctx);for(i=0;i<size;++i){key[i*2]=hex[digest[i]>>4];key[i*2+1]=hex[digest[i]&15];}key[64]='\0';return PMV_OK;
}
static char *make_path(pmv_viewer_cache *cache,const char *key,const char *extension){
 size_t n=strlen(cache->directory)+strlen(key)+strlen(extension)+2;char *path=(char*)malloc(n);
 if(path)snprintf(path,n,"%s%s%s%s",cache->directory,PMV_SEPARATOR,key,extension);return path;
}
static const char *file_extension(const char *path){const char *dot=strrchr(path,'.');const char *slash1=strrchr(path,'/'),*slash2=strrchr(path,'\\'),*slash=slash1;if(slash2&&(!slash||slash2>slash))slash=slash2;return dot&&(!slash||dot>slash)?dot:"";}
static pmv_status copy_file(const char *source,const char *destination){
 FILE *in=fopen(source,"rb"),*out;char buffer[65536];size_t count;
 int failed=0;
 if(!in)return PMV_ERROR_IO;
 out=fopen(destination,"wb");if(!out){fclose(in);return PMV_ERROR_IO;}
 while((count=fread(buffer,1,sizeof(buffer),in))>0)if(fwrite(buffer,1,count,out)!=count){failed=1;break;}
 if(ferror(in))failed=1;
 if(fclose(in)!=0)failed=1;
 if(fclose(out)!=0)failed=1;
 if(failed){remove(destination);return PMV_ERROR_IO;}
 return PMV_OK;
}
void pmv_viewer_media_release(pmv_viewer_media *media){if(!media)return;free(media->file_path);memset(media,0,sizeof(*media));}
static pmv_status load_row(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index,pmv_viewer_media *out){
 sqlite3_stmt *st=NULL;int rc;struct stat info={0};char *path=NULL;
 rc=sqlite3_prepare_v2(cache->db,"SELECT file_path,byte_length,is_local,is_sample FROM viewer_media_cache WHERE source_id=?1 AND post_id=?2 AND media_index=?3;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,source,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,2,(sqlite3_int64)post);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int(st,3,(int)index);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);
 uint8_t local=0,sample=0;
 if(rc==SQLITE_ROW){const char *stored=(const char*)sqlite3_column_text(st,0);local=(uint8_t)sqlite3_column_int(st,2);sample=(uint8_t)sqlite3_column_int(st,3);if(stored&&stat(stored,&info)==0)path=copy_text(stored);}
 sqlite3_finalize(st);
 if(rc!=SQLITE_ROW&&rc!=SQLITE_DONE)return PMV_ERROR_STORAGE;
 if(!path)return PMV_ERROR_NOT_INITIALIZED;
 out->struct_size=(uint32_t)sizeof(*out);out->file_path=path;out->byte_length=(uint64_t)info.st_size;
 out->is_local=local;out->is_sample=sample;
 return PMV_OK;
}
static pmv_status trim_cache(pmv_viewer_cache *cache){
 sqlite3_stmt *st=NULL;int rc;uint64_t total=0;
 rc=sqlite3_prepare_v2(cache->db,"SELECT COALESCE(SUM(byte_length),0) FROM viewer_media_cache;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);if(rc==SQLITE_ROW)total=(uint64_t)sqlite3_column_int64(st,0);sqlite3_finalize(st);
 if(rc!=SQLITE_ROW)return PMV_ERROR_STORAGE;
 while(total>cache->capacity){
  char *path=NULL;uint64_t bytes=0;
  rc=sqlite3_prepare_v2(cache->db,"SELECT file_path,byte_length FROM viewer_media_cache WHERE is_active=0 ORDER BY last_accessed ASC LIMIT 1;",-1,&st,NULL);
  if(rc==SQLITE_OK)rc=sqlite3_step(st);
  if(rc==SQLITE_ROW){path=copy_text((const char*)sqlite3_column_text(st,0));bytes=(uint64_t)sqlite3_column_int64(st,1);}
  sqlite3_finalize(st);if(rc!=SQLITE_ROW||!path)break;
  rc=sqlite3_prepare_v2(cache->db,"DELETE FROM viewer_media_cache WHERE file_path=?1;",-1,&st,NULL);
  if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,path,-1,SQLITE_TRANSIENT);
  if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
  if(rc!=SQLITE_DONE){free(path);return PMV_ERROR_STORAGE;}
  remove(path);free(path);total=total>bytes?total-bytes:0;
 }
 return PMV_OK;
}
pmv_status pmv_viewer_cache_open(const char *database,const char *directory,uint64_t capacity,pmv_viewer_cache **out){
 pmv_viewer_cache *cache;struct stat info;const char *schema=
 "CREATE TABLE IF NOT EXISTS viewer_media_cache(source_id TEXT NOT NULL,post_id INTEGER NOT NULL,media_index INTEGER NOT NULL,file_path TEXT NOT NULL,byte_length INTEGER NOT NULL,is_local INTEGER NOT NULL,is_sample INTEGER NOT NULL,is_active INTEGER NOT NULL DEFAULT 0,last_accessed INTEGER NOT NULL,PRIMARY KEY(source_id,post_id,media_index));"
 "CREATE INDEX IF NOT EXISTS ix_viewer_cache_lru ON viewer_media_cache(is_active,last_accessed);";
 if(!database||!directory||!capacity||!out)return PMV_ERROR_INVALID_ARGUMENT;*out=NULL;
 if(stat(directory,&info)!=0)return PMV_ERROR_IO;
 cache=(pmv_viewer_cache*)calloc(1,sizeof(*cache));if(!cache)return PMV_ERROR_OUT_OF_MEMORY;
 cache->directory=copy_text(directory);cache->capacity=capacity;if(!cache->directory){free(cache);return PMV_ERROR_OUT_OF_MEMORY;}
 if(sqlite3_open_v2(database,&cache->db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_FULLMUTEX,NULL)!=SQLITE_OK){if(cache->db)sqlite3_close(cache->db);free(cache->directory);free(cache);return PMV_ERROR_STORAGE;}
 cache->mutex=sqlite3_mutex_alloc(SQLITE_MUTEX_RECURSIVE);if(!cache->mutex){sqlite3_close(cache->db);free(cache->directory);free(cache);return PMV_ERROR_OUT_OF_MEMORY;}
 sqlite3_busy_timeout(cache->db,5000);
 if(exec_sql(cache->db,"PRAGMA journal_mode=WAL;")!=PMV_OK||exec_sql(cache->db,"PRAGMA synchronous=FULL;")!=PMV_OK||exec_sql(cache->db,schema)!=PMV_OK||exec_sql(cache->db,"UPDATE viewer_media_cache SET is_active=0;")!=PMV_OK){sqlite3_close(cache->db);sqlite3_mutex_free(cache->mutex);free(cache->directory);free(cache);return PMV_ERROR_STORAGE;}
 if(trim_cache(cache)!=PMV_OK){sqlite3_close(cache->db);sqlite3_mutex_free(cache->mutex);free(cache->directory);free(cache);return PMV_ERROR_STORAGE;}
 *out=cache;return PMV_OK;
}
void pmv_viewer_cache_close(pmv_viewer_cache *cache){if(!cache)return;if(cache->db)sqlite3_close(cache->db);if(cache->mutex)sqlite3_mutex_free(cache->mutex);free(cache->directory);free(cache);}
static pmv_status viewer_cache_get_impl(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index,pmv_viewer_media *out){
 sqlite3_stmt *st=NULL;int rc;pmv_status status;
 if(!cache||!source||!out)return PMV_ERROR_INVALID_ARGUMENT;memset(out,0,sizeof(*out));
 status=load_row(cache,source,post,index,out);if(status!=PMV_OK)return status;
 rc=sqlite3_prepare_v2(cache->db,"UPDATE viewer_media_cache SET last_accessed=CAST((julianday('now')-2440587.5)*86400000 AS INTEGER) WHERE source_id=?1 AND post_id=?2 AND media_index=?3;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,source,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,2,(sqlite3_int64)post);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int(st,3,(int)index);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
 if(rc!=SQLITE_DONE){pmv_viewer_media_release(out);return PMV_ERROR_STORAGE;}
 out->cache_hit=1;return PMV_OK;
}
static pmv_status viewer_cache_store_impl(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index,const char *staged,uint8_t local,uint8_t sample,pmv_viewer_media *out){
 char key[65];char *path=NULL,*temp=NULL;struct stat info;sqlite3_stmt *st=NULL;int rc;pmv_status status;const char *ext;
 if(!cache||!source||!source[0]||!staged||!out)return PMV_ERROR_INVALID_ARGUMENT;memset(out,0,sizeof(*out));
 status=make_key(source,post,index,key);if(status!=PMV_OK)return status;ext=file_extension(staged);
 path=make_path(cache,key,ext);temp=make_path(cache,key,".part");if(!path||!temp){free(path);free(temp);return PMV_ERROR_OUT_OF_MEMORY;}
 if(stat(staged,&info)!=0||info.st_size<=0){free(path);free(temp);return PMV_ERROR_IO;}
 if((uint64_t)info.st_size>cache->capacity){free(path);free(temp);return PMV_ERROR_LIMIT_EXCEEDED;}
 remove(temp);status=copy_file(staged,temp);if(status!=PMV_OK){free(path);free(temp);return status;}
 if(PMV_RENAME(temp,path)!=0){remove(temp);free(path);free(temp);return PMV_ERROR_IO;}
 if(exec_sql(cache->db,"BEGIN IMMEDIATE;")!=PMV_OK){remove(path);free(path);free(temp);return PMV_ERROR_STORAGE;}
 rc=sqlite3_prepare_v2(cache->db,"INSERT INTO viewer_media_cache(source_id,post_id,media_index,file_path,byte_length,is_local,is_sample,is_active,last_accessed) VALUES(?1,?2,?3,?4,?5,?6,?7,0,CAST((julianday('now')-2440587.5)*86400000 AS INTEGER)) ON CONFLICT(source_id,post_id,media_index) DO UPDATE SET file_path=excluded.file_path,byte_length=excluded.byte_length,is_local=excluded.is_local,is_sample=excluded.is_sample,last_accessed=excluded.last_accessed;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,source,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,2,(sqlite3_int64)post);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int(st,3,(int)index);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,4,path,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,5,(sqlite3_int64)info.st_size);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int(st,6,local?1:0);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int(st,7,sample?1:0);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
 if(rc!=SQLITE_DONE){exec_sql(cache->db,"ROLLBACK;");remove(path);free(path);free(temp);return PMV_ERROR_STORAGE;}
 status=trim_cache(cache);if(status!=PMV_OK){exec_sql(cache->db,"ROLLBACK;");remove(path);free(path);free(temp);return status;}
 if(stat(path,&info)!=0){exec_sql(cache->db,"COMMIT;");free(path);free(temp);return PMV_ERROR_LIMIT_EXCEEDED;}
 if(exec_sql(cache->db,"COMMIT;")!=PMV_OK){remove(path);free(path);free(temp);return PMV_ERROR_STORAGE;}
 out->struct_size=(uint32_t)sizeof(*out);out->file_path=copy_text(path);out->byte_length=(uint64_t)info.st_size;out->is_local=local;out->is_sample=sample;
 free(path);free(temp);if(!out->file_path)return PMV_ERROR_OUT_OF_MEMORY;return PMV_OK;
}
static pmv_status viewer_cache_prefetch_impl(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index,const char *media_extension,pmv_viewer_stage_fn stage,void *data,pmv_cancel_token *cancel,pmv_viewer_media *out){
 char key[65];char *temp;char suffix[32];uint8_t local=0,sample=0;pmv_status status;
 if(!cache||!source||!stage||!out||!media_extension||media_extension[0]!='.'||strchr(media_extension,'/')||strchr(media_extension,'\\')||strlen(media_extension)>16)return PMV_ERROR_INVALID_ARGUMENT;
 status=pmv_viewer_cache_get(cache,source,post,index,out);if(status==PMV_OK)return PMV_OK;
 if(status!=PMV_ERROR_NOT_INITIALIZED)return status;
 status=make_key(source,post,index,key);if(status!=PMV_OK)return status;
 if(snprintf(suffix,sizeof(suffix),".download%s",media_extension)<0)return PMV_ERROR_INVALID_ARGUMENT;
 temp=make_path(cache,key,suffix);if(!temp)return PMV_ERROR_OUT_OF_MEMORY;
 remove(temp);status=stage(data,source,post,index,cancel,temp,&local,&sample);
 if(status==PMV_OK)status=pmv_viewer_cache_store(cache,source,post,index,temp,local,sample,out);
 remove(temp);free(temp);return status;
}
static pmv_status viewer_cache_set_active_impl(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index,uint8_t active){
 sqlite3_stmt *st=NULL;int rc;if(!cache||(active&&(!source||!source[0])))return PMV_ERROR_INVALID_ARGUMENT;
 if(exec_sql(cache->db,"BEGIN IMMEDIATE;")!=PMV_OK)return PMV_ERROR_STORAGE;
 rc=sqlite3_prepare_v2(cache->db,"UPDATE viewer_media_cache SET is_active=0;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
 if(rc!=SQLITE_DONE){exec_sql(cache->db,"ROLLBACK;");return PMV_ERROR_STORAGE;}
 if(active){rc=sqlite3_prepare_v2(cache->db,"UPDATE viewer_media_cache SET is_active=1 WHERE source_id=?1 AND post_id=?2 AND media_index=?3;",-1,&st,NULL);
  if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,source,-1,SQLITE_TRANSIENT);
  if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,2,(sqlite3_int64)post);
  if(rc==SQLITE_OK)rc=sqlite3_bind_int(st,3,(int)index);
  if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
  if(rc!=SQLITE_DONE){exec_sql(cache->db,"ROLLBACK;");return PMV_ERROR_STORAGE;}
 }
 if(exec_sql(cache->db,"COMMIT;")!=PMV_OK)return PMV_ERROR_STORAGE;return trim_cache(cache);
}
static pmv_status viewer_cache_remove_impl(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index){
 sqlite3_stmt *st=NULL;int rc;char *path=NULL;if(!cache||!source)return PMV_ERROR_INVALID_ARGUMENT;
 rc=sqlite3_prepare_v2(cache->db,"SELECT file_path FROM viewer_media_cache WHERE source_id=?1 AND post_id=?2 AND media_index=?3;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,source,-1,SQLITE_TRANSIENT);if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,2,(sqlite3_int64)post);if(rc==SQLITE_OK)rc=sqlite3_bind_int(st,3,(int)index);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);if(rc==SQLITE_ROW)path=copy_text((const char*)sqlite3_column_text(st,0));sqlite3_finalize(st);
 if(rc!=SQLITE_ROW&&rc!=SQLITE_DONE)return PMV_ERROR_STORAGE;
 rc=sqlite3_prepare_v2(cache->db,"DELETE FROM viewer_media_cache WHERE source_id=?1 AND post_id=?2 AND media_index=?3;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,source,-1,SQLITE_TRANSIENT);if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,2,(sqlite3_int64)post);if(rc==SQLITE_OK)rc=sqlite3_bind_int(st,3,(int)index);if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
 if(rc==SQLITE_DONE&&path)remove(path);free(path);return rc==SQLITE_DONE?PMV_OK:PMV_ERROR_STORAGE;
}
static pmv_status viewer_cache_clear_impl(pmv_viewer_cache *cache){
 sqlite3_stmt *st=NULL;int rc;if(!cache)return PMV_ERROR_INVALID_ARGUMENT;
 rc=sqlite3_prepare_v2(cache->db,"SELECT file_path FROM viewer_media_cache;",-1,&st,NULL);
 if(rc==SQLITE_OK)while((rc=sqlite3_step(st))==SQLITE_ROW){const char *path=(const char*)sqlite3_column_text(st,0);if(path)remove(path);}
 sqlite3_finalize(st);if(rc!=SQLITE_DONE)return PMV_ERROR_STORAGE;return exec_sql(cache->db,"DELETE FROM viewer_media_cache;");
}
static uint64_t viewer_cache_get_size_impl(pmv_viewer_cache *cache){
 sqlite3_stmt *st=NULL;uint64_t size=0;int rc;if(!cache)return 0;
 rc=sqlite3_prepare_v2(cache->db,"SELECT COALESCE(SUM(byte_length),0) FROM viewer_media_cache;",-1,&st,NULL);
 if(rc==SQLITE_OK&&sqlite3_step(st)==SQLITE_ROW)size=(uint64_t)sqlite3_column_int64(st,0);sqlite3_finalize(st);return size;
}

pmv_status pmv_viewer_cache_get(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index,pmv_viewer_media *out){
 pmv_status status;if(!cache)return PMV_ERROR_INVALID_ARGUMENT;sqlite3_mutex_enter(cache->mutex);
 status=viewer_cache_get_impl(cache,source,post,index,out);sqlite3_mutex_leave(cache->mutex);return status;
}
pmv_status pmv_viewer_cache_store(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index,const char *staged,uint8_t local,uint8_t sample,pmv_viewer_media *out){
 pmv_status status;if(!cache)return PMV_ERROR_INVALID_ARGUMENT;sqlite3_mutex_enter(cache->mutex);
 status=viewer_cache_store_impl(cache,source,post,index,staged,local,sample,out);sqlite3_mutex_leave(cache->mutex);return status;
}
pmv_status pmv_viewer_cache_prefetch(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index,const char *extension,pmv_viewer_stage_fn stage,void *data,pmv_cancel_token *cancel,pmv_viewer_media *out){
 pmv_status status;if(!cache)return PMV_ERROR_INVALID_ARGUMENT;sqlite3_mutex_enter(cache->mutex);
 status=viewer_cache_prefetch_impl(cache,source,post,index,extension,stage,data,cancel,out);sqlite3_mutex_leave(cache->mutex);return status;
}
pmv_status pmv_viewer_cache_set_active(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index,uint8_t active){
 pmv_status status;if(!cache)return PMV_ERROR_INVALID_ARGUMENT;sqlite3_mutex_enter(cache->mutex);
 status=viewer_cache_set_active_impl(cache,source,post,index,active);sqlite3_mutex_leave(cache->mutex);return status;
}
pmv_status pmv_viewer_cache_remove(pmv_viewer_cache *cache,const char *source,uint64_t post,uint32_t index){
 pmv_status status;if(!cache)return PMV_ERROR_INVALID_ARGUMENT;sqlite3_mutex_enter(cache->mutex);
 status=viewer_cache_remove_impl(cache,source,post,index);sqlite3_mutex_leave(cache->mutex);return status;
}
pmv_status pmv_viewer_cache_clear(pmv_viewer_cache *cache){
 pmv_status status;if(!cache)return PMV_ERROR_INVALID_ARGUMENT;sqlite3_mutex_enter(cache->mutex);
 status=viewer_cache_clear_impl(cache);sqlite3_mutex_leave(cache->mutex);return status;
}
uint64_t pmv_viewer_cache_get_size(pmv_viewer_cache *cache){
 uint64_t size;if(!cache)return 0;sqlite3_mutex_enter(cache->mutex);
 size=viewer_cache_get_size_impl(cache);sqlite3_mutex_leave(cache->mutex);return size;
}

typedef struct pmv_viewer_sequence_entry {
 char *source_id;
 uint64_t post_id;
 uint32_t media_index;
 char *media_extension;
} pmv_viewer_sequence_entry;
struct pmv_viewer_sequence {
 pmv_viewer_cache *cache;
 sqlite3_mutex *mutex;
 pmv_viewer_sequence_entry *items;
 size_t item_count;
 size_t current_index;
 uint8_t has_current;
 pmv_viewer_stage_fn stage;
 void *user_data;
};
pmv_status pmv_viewer_sequence_open(pmv_viewer_cache *cache,const pmv_viewer_sequence_item *items,
 size_t item_count,pmv_viewer_stage_fn stage,void *user_data,pmv_viewer_sequence **out){
 pmv_viewer_sequence *sequence;size_t i;
 if(!cache||!items||!item_count||!stage||!out)return PMV_ERROR_INVALID_ARGUMENT;
 *out=NULL;
 if(item_count>SIZE_MAX/sizeof(*sequence->items))return PMV_ERROR_LIMIT_EXCEEDED;
 sequence=(pmv_viewer_sequence*)calloc(1,sizeof(*sequence));if(!sequence)return PMV_ERROR_OUT_OF_MEMORY;
 sequence->items=(pmv_viewer_sequence_entry*)calloc(item_count,sizeof(*sequence->items));
 if(!sequence->items){free(sequence);return PMV_ERROR_OUT_OF_MEMORY;}
 sequence->mutex=sqlite3_mutex_alloc(SQLITE_MUTEX_RECURSIVE);
 if(!sequence->mutex){free(sequence->items);free(sequence);return PMV_ERROR_OUT_OF_MEMORY;}
 sequence->cache=cache;sequence->item_count=item_count;sequence->stage=stage;sequence->user_data=user_data;
 for(i=0;i<item_count;++i){
  if(!items[i].source_id||!items[i].source_id[0]||!items[i].media_extension||
     items[i].media_extension[0]!='.'||strchr(items[i].media_extension,'/')||
     strchr(items[i].media_extension,'\\\\')||strlen(items[i].media_extension)>16){
   pmv_viewer_sequence_close(sequence);return PMV_ERROR_INVALID_ARGUMENT;
  }
  sequence->items[i].source_id=copy_text(items[i].source_id);
  sequence->items[i].media_extension=copy_text(items[i].media_extension);
  sequence->items[i].post_id=items[i].post_id;
  sequence->items[i].media_index=items[i].media_index;
  if(!sequence->items[i].source_id||!sequence->items[i].media_extension){
   pmv_viewer_sequence_close(sequence);return PMV_ERROR_OUT_OF_MEMORY;
  }
 }
 *out=sequence;return PMV_OK;
}
void pmv_viewer_sequence_close(pmv_viewer_sequence *sequence){
 size_t i;if(!sequence)return;sqlite3_mutex_enter(sequence->mutex);
 if(sequence->has_current)pmv_viewer_cache_set_active(sequence->cache,NULL,0,0,0);
 for(i=0;i<sequence->item_count;++i){free(sequence->items[i].source_id);free(sequence->items[i].media_extension);}
 free(sequence->items);sqlite3_mutex_leave(sequence->mutex);if(sequence->mutex)sqlite3_mutex_free(sequence->mutex);free(sequence);
}
pmv_status pmv_viewer_sequence_select(pmv_viewer_sequence *sequence,size_t index,
 pmv_cancel_token *cancel,pmv_viewer_media *out){
 pmv_viewer_sequence_entry *item;pmv_status status;
 if(!sequence||!out||index>=sequence->item_count)return PMV_ERROR_INVALID_ARGUMENT;
 memset(out,0,sizeof(*out));sqlite3_mutex_enter(sequence->mutex);
 status=pmv_viewer_cache_set_active(sequence->cache,NULL,0,0,0);
 if(status!=PMV_OK){sqlite3_mutex_leave(sequence->mutex);return status;}
 item=&sequence->items[index];
 status=pmv_viewer_cache_prefetch(sequence->cache,item->source_id,item->post_id,item->media_index,
  item->media_extension,sequence->stage,sequence->user_data,cancel,out);
 if(status==PMV_OK)status=pmv_viewer_cache_set_active(sequence->cache,item->source_id,
  item->post_id,item->media_index,1);
 if(status!=PMV_OK)pmv_viewer_media_release(out);
 else{sequence->current_index=index;sequence->has_current=1;}
 sqlite3_mutex_leave(sequence->mutex);return status;
}
pmv_status pmv_viewer_sequence_prefetch_ahead(pmv_viewer_sequence *sequence,size_t count,
 pmv_cancel_token *cancel,size_t *out_ready_count){
 size_t start,i,ready=0;pmv_status status=PMV_OK;
 if(!sequence||!out_ready_count)return PMV_ERROR_INVALID_ARGUMENT;
 *out_ready_count=0;sqlite3_mutex_enter(sequence->mutex);
 if(!sequence->has_current){sqlite3_mutex_leave(sequence->mutex);return PMV_ERROR_NOT_INITIALIZED;}
 start=sequence->current_index+1;sqlite3_mutex_leave(sequence->mutex);
 for(i=0;i<count&&start<sequence->item_count&&i<sequence->item_count-start;++i){
  pmv_viewer_sequence_entry *item=&sequence->items[start+i];pmv_viewer_media media;
  memset(&media,0,sizeof(media));
  status=pmv_viewer_cache_prefetch(sequence->cache,item->source_id,item->post_id,item->media_index,
   item->media_extension,sequence->stage,sequence->user_data,cancel,&media);
  if(status!=PMV_OK)break;
  ++ready;pmv_viewer_media_release(&media);
 }
 *out_ready_count=ready;return status;
}
