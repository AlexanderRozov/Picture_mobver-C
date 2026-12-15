#define _POSIX_C_SOURCE 200809L
#include "picturemobver/pmv_thumbnail.h"
#include <openssl/evp.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#ifndef S_IFDIR
#define S_IFDIR _S_IFDIR
#endif
#define pmv_rename(a,b) MoveFileExA((a),(b),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)
#else
#include <unistd.h>
#define pmv_rename(a,b) rename((a),(b))
#endif
struct pmv_thumbnail_cache{sqlite3 *db;sqlite3_mutex *mutex;char *directory;uint64_t capacity;};
static pmv_status exec_sql(sqlite3 *db,const char *sql){return sqlite3_exec(db,sql,NULL,NULL,NULL)==SQLITE_OK?PMV_OK:PMV_ERROR_STORAGE;}
static char *duplicate_string(const char *value){size_t n=strlen(value)+1;char *copy=(char*)malloc(n);if(copy)memcpy(copy,value,n);return copy;}
static pmv_status source_key(const char *path,uint32_t width,uint32_t height,char key[65]){
 struct stat info;EVP_MD_CTX *ctx;unsigned char digest[EVP_MAX_MD_SIZE];unsigned int size=0;char input[4096];static const char hex[]="0123456789abcdef";size_t i;int length;
 if(stat(path,&info)!=0)return PMV_ERROR_IO;
 length=snprintf(input,sizeof(input),"%s\n%lld\n%lld\n%u\n%u",path,(long long)info.st_size,(long long)info.st_mtime,width,height);
 if(length<0||(size_t)length>=sizeof(input))return PMV_ERROR_LIMIT_EXCEEDED;
 ctx=EVP_MD_CTX_new();if(!ctx)return PMV_ERROR_OUT_OF_MEMORY;
 if(EVP_DigestInit_ex(ctx,EVP_sha256(),NULL)!=1||EVP_DigestUpdate(ctx,input,(size_t)length)!=1||EVP_DigestFinal_ex(ctx,digest,&size)!=1||size!=32){EVP_MD_CTX_free(ctx);return PMV_ERROR_IO;}
 EVP_MD_CTX_free(ctx);for(i=0;i<size;++i){key[i*2]=hex[digest[i]>>4];key[i*2+1]=hex[digest[i]&15];}key[64]='\0';return PMV_OK;
}
static char *cache_path(const pmv_thumbnail_cache *cache,const char *key,const char *suffix){
 size_t n=strlen(cache->directory)+strlen(key)+strlen(suffix)+2;char *path=(char*)malloc(n);if(!path)return NULL;
 snprintf(path,n,"%s/%s%s",cache->directory,key,suffix);return path;
}
static pmv_status copy_file(const char *source,const char *destination){
 FILE *in=fopen(source,"rb"),*out;char buffer[65536];size_t count;
 if(!in)return PMV_ERROR_IO;out=fopen(destination,"wb");if(!out){fclose(in);return PMV_ERROR_IO;}
 while((count=fread(buffer,1,sizeof(buffer),in))>0)if(fwrite(buffer,1,count,out)!=count){fclose(in);fclose(out);remove(destination);return PMV_ERROR_IO;}
 {int failed=0;if(ferror(in))failed=1;if(fclose(in)!=0)failed=1;if(fclose(out)!=0)failed=1;if(failed){remove(destination);return PMV_ERROR_IO;}}return PMV_OK;
}
static pmv_status trim_cache(pmv_thumbnail_cache *cache){
 sqlite3_stmt *st=NULL;int rc;uint64_t total=0;
 rc=sqlite3_prepare_v2(cache->db,"SELECT COALESCE(SUM(byte_length),0) FROM thumbnail_cache;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);if(rc==SQLITE_ROW)total=(uint64_t)sqlite3_column_int64(st,0);sqlite3_finalize(st);if(rc!=SQLITE_ROW)return PMV_ERROR_STORAGE;
 while(total>cache->capacity){
  char *path=NULL;uint64_t bytes=0;
  rc=sqlite3_prepare_v2(cache->db,"SELECT cache_path,byte_length FROM thumbnail_cache ORDER BY last_accessed ASC LIMIT 1;",-1,&st,NULL);
  if(rc==SQLITE_OK)rc=sqlite3_step(st);if(rc==SQLITE_ROW){const unsigned char *value=sqlite3_column_text(st,0);path=duplicate_string((const char*)value);bytes=(uint64_t)sqlite3_column_int64(st,1);}sqlite3_finalize(st);
  if(rc!=SQLITE_ROW||!path)return PMV_ERROR_STORAGE;
  rc=sqlite3_prepare_v2(cache->db,"DELETE FROM thumbnail_cache WHERE cache_path=?1;",-1,&st,NULL);
  if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,path,-1,SQLITE_TRANSIENT);if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
  if(rc!=SQLITE_DONE){free(path);return PMV_ERROR_STORAGE;}remove(path);free(path);total=total>bytes?total-bytes:0;
 }
 return PMV_OK;
}
pmv_status pmv_thumbnail_cache_open(const char *database,const char *directory,uint64_t capacity,pmv_thumbnail_cache **out){
 pmv_thumbnail_cache *cache;const char *schema="CREATE TABLE IF NOT EXISTS thumbnail_cache(cache_key TEXT PRIMARY KEY,source_path TEXT NOT NULL,width INTEGER NOT NULL,height INTEGER NOT NULL,byte_length INTEGER NOT NULL,cache_path TEXT NOT NULL,last_accessed INTEGER NOT NULL);CREATE INDEX IF NOT EXISTS ix_thumbnail_lru ON thumbnail_cache(last_accessed);";
 if(!database||!directory||!capacity||!out)return PMV_ERROR_INVALID_ARGUMENT;*out=NULL;
 cache=(pmv_thumbnail_cache*)calloc(1,sizeof(*cache));if(!cache)return PMV_ERROR_OUT_OF_MEMORY;
 cache->directory=duplicate_string(directory);cache->capacity=capacity;if(!cache->directory){free(cache);return PMV_ERROR_OUT_OF_MEMORY;}
 if(sqlite3_open_v2(database,&cache->db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_FULLMUTEX,NULL)!=SQLITE_OK){if(cache->db)sqlite3_close(cache->db);free(cache->directory);free(cache);return PMV_ERROR_STORAGE;}
 cache->mutex=sqlite3_mutex_alloc(SQLITE_MUTEX_RECURSIVE);if(!cache->mutex){sqlite3_close(cache->db);free(cache->directory);free(cache);return PMV_ERROR_OUT_OF_MEMORY;}
 sqlite3_busy_timeout(cache->db,5000);
 if(exec_sql(cache->db,"PRAGMA journal_mode=WAL;")!=PMV_OK||exec_sql(cache->db,"PRAGMA synchronous=FULL;")!=PMV_OK||exec_sql(cache->db,schema)!=PMV_OK){sqlite3_close(cache->db);sqlite3_mutex_free(cache->mutex);free(cache->directory);free(cache);return PMV_ERROR_STORAGE;}
 if(trim_cache(cache)!=PMV_OK){sqlite3_close(cache->db);sqlite3_mutex_free(cache->mutex);free(cache->directory);free(cache);return PMV_ERROR_STORAGE;}
 *out=cache;return PMV_OK;
}
void pmv_thumbnail_cache_close(pmv_thumbnail_cache *cache){if(!cache)return;if(cache->db)sqlite3_close(cache->db);if(cache->mutex)sqlite3_mutex_free(cache->mutex);free(cache->directory);free(cache);}
static pmv_status thumbnail_cache_get_or_create_impl(pmv_thumbnail_cache *cache,const char *source,uint32_t width,uint32_t height,pmv_thumbnail_render_fn render,void *data,char *buffer,size_t capacity,size_t *required,uint8_t *hit){
 char key[65];char *final_path,*temp_path;sqlite3_stmt *st=NULL;int rc;struct stat info;pmv_status status;uint8_t cache_hit=0;
 if(!cache||!source||!source[0]||!width||!height||!render||!required)return PMV_ERROR_INVALID_ARGUMENT;
 status=source_key(source,width,height,key);if(status!=PMV_OK)return status;
 final_path=cache_path(cache,key,".png");temp_path=cache_path(cache,key,".tmp");if(!final_path||!temp_path){free(final_path);free(temp_path);return PMV_ERROR_OUT_OF_MEMORY;}
 rc=sqlite3_prepare_v2(cache->db,"SELECT cache_path FROM thumbnail_cache WHERE cache_key=?1;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,key,-1,SQLITE_TRANSIENT);if(rc==SQLITE_OK)rc=sqlite3_step(st);
 if(rc==SQLITE_ROW){const char *existing=(const char*)sqlite3_column_text(st,0);if(existing&&stat(existing,&info)==0){free(final_path);final_path=duplicate_string(existing);cache_hit=1;}}
 sqlite3_finalize(st);
 if(!cache_hit){
  remove(temp_path);status=render(data,source,width,height,temp_path);if(status!=PMV_OK){remove(temp_path);free(final_path);free(temp_path);return status;}
  if(stat(temp_path,&info)!=0||info.st_size<=0){remove(temp_path);free(final_path);free(temp_path);return PMV_ERROR_IO;}
  if(pmv_rename(temp_path,final_path)==0){
   rc=sqlite3_prepare_v2(cache->db,"INSERT INTO thumbnail_cache(cache_key,source_path,width,height,byte_length,cache_path,last_accessed) VALUES(?1,?2,?3,?4,?5,?6,CAST((julianday('now')-2440587.5)*86400000 AS INTEGER)) ON CONFLICT(cache_key) DO UPDATE SET byte_length=excluded.byte_length,cache_path=excluded.cache_path,last_accessed=excluded.last_accessed;",-1,&st,NULL);
   if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,key,-1,SQLITE_TRANSIENT);
   if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,2,source,-1,SQLITE_TRANSIENT);
   if(rc==SQLITE_OK)rc=sqlite3_bind_int(st,3,(int)width);
   if(rc==SQLITE_OK)rc=sqlite3_bind_int(st,4,(int)height);
   if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,5,(sqlite3_int64)info.st_size);
   if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,6,final_path,-1,SQLITE_TRANSIENT);
   if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
   if(rc!=SQLITE_DONE){remove(final_path);free(final_path);free(temp_path);return PMV_ERROR_STORAGE;}
   status=trim_cache(cache);if(status!=PMV_OK){free(final_path);free(temp_path);return status;}
   /* The newly rendered item may itself exceed the configured cache budget. */
   if(stat(final_path,&info)!=0){free(final_path);free(temp_path);return PMV_ERROR_LIMIT_EXCEEDED;}
  }else{remove(temp_path);free(final_path);free(temp_path);return PMV_ERROR_IO;}
 }else{
  rc=sqlite3_prepare_v2(cache->db,"UPDATE thumbnail_cache SET last_accessed=CAST((julianday('now')-2440587.5)*86400000 AS INTEGER) WHERE cache_key=?1;",-1,&st,NULL);
  if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,key,-1,SQLITE_TRANSIENT);if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
  if(rc!=SQLITE_DONE){free(final_path);free(temp_path);return PMV_ERROR_STORAGE;}
 }
 *required=strlen(final_path)+1;if(buffer&&capacity>=*required)memcpy(buffer,final_path,*required);
 if(hit)*hit=cache_hit;status=buffer&&capacity<*required?PMV_ERROR_LIMIT_EXCEEDED:PMV_OK;
 free(final_path);free(temp_path);return status;
}
static pmv_status thumbnail_cache_clear_impl(pmv_thumbnail_cache *cache){
 sqlite3_stmt *st=NULL;int rc;if(!cache)return PMV_ERROR_INVALID_ARGUMENT;
 rc=sqlite3_prepare_v2(cache->db,"SELECT cache_path FROM thumbnail_cache;",-1,&st,NULL);
 if(rc==SQLITE_OK)while((rc=sqlite3_step(st))==SQLITE_ROW){const char *path=(const char*)sqlite3_column_text(st,0);if(path)remove(path);}
 sqlite3_finalize(st);if(rc!=SQLITE_DONE)return PMV_ERROR_STORAGE;return exec_sql(cache->db,"DELETE FROM thumbnail_cache;");
}
static uint64_t thumbnail_cache_get_size_impl(pmv_thumbnail_cache *cache){
 sqlite3_stmt *st=NULL;uint64_t size=0;int rc;if(!cache)return 0;
 rc=sqlite3_prepare_v2(cache->db,"SELECT COALESCE(SUM(byte_length),0) FROM thumbnail_cache;",-1,&st,NULL);
 if(rc==SQLITE_OK&&sqlite3_step(st)==SQLITE_ROW)size=(uint64_t)sqlite3_column_int64(st,0);sqlite3_finalize(st);return size;
}

pmv_status pmv_thumbnail_cache_get_or_create(pmv_thumbnail_cache *cache,const char *source,uint32_t width,uint32_t height,pmv_thumbnail_render_fn render,void *data,char *buffer,size_t capacity,size_t *required,uint8_t *hit){
 pmv_status status;if(!cache)return PMV_ERROR_INVALID_ARGUMENT;sqlite3_mutex_enter(cache->mutex);
 status=thumbnail_cache_get_or_create_impl(cache,source,width,height,render,data,buffer,capacity,required,hit);
 sqlite3_mutex_leave(cache->mutex);return status;
}
pmv_status pmv_thumbnail_cache_clear(pmv_thumbnail_cache *cache){
 pmv_status status;if(!cache)return PMV_ERROR_INVALID_ARGUMENT;sqlite3_mutex_enter(cache->mutex);
 status=thumbnail_cache_clear_impl(cache);sqlite3_mutex_leave(cache->mutex);return status;
}
uint64_t pmv_thumbnail_cache_get_size(pmv_thumbnail_cache *cache){
 uint64_t size;if(!cache)return 0;sqlite3_mutex_enter(cache->mutex);
 size=thumbnail_cache_get_size_impl(cache);sqlite3_mutex_leave(cache->mutex);return size;
}
