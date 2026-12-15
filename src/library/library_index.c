#define _POSIX_C_SOURCE 200809L
#include "picturemobver/pmv_library_index.h"
#include "stb_image.h"
#include <openssl/evp.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
struct pmv_library_index { sqlite3 *db; };
typedef struct index_scan_context {
 pmv_library_index *index;const char *root;int64_t generation;
 pmv_library_error_fn on_error;void *user_data;uint64_t indexed;uint64_t errors;
 pmv_status failure;
} index_scan_context;
static pmv_status sql_exec(sqlite3 *db,const char *sql){return sqlite3_exec(db,sql,NULL,NULL,NULL)==SQLITE_OK?PMV_OK:PMV_ERROR_STORAGE;}
static pmv_status hash_file(const char *path,char output[65]){
 FILE *file=fopen(path,"rb");EVP_MD_CTX *ctx;unsigned char buffer[65536],digest[EVP_MAX_MD_SIZE];unsigned int digest_size=0;size_t count,i;
 static const char hex[]="0123456789abcdef";
 if(!file)return PMV_ERROR_IO;ctx=EVP_MD_CTX_new();if(!ctx){fclose(file);return PMV_ERROR_OUT_OF_MEMORY;}
 if(EVP_DigestInit_ex(ctx,EVP_sha256(),NULL)!=1){EVP_MD_CTX_free(ctx);fclose(file);return PMV_ERROR_IO;}
 while((count=fread(buffer,1,sizeof(buffer),file))>0)if(EVP_DigestUpdate(ctx,buffer,count)!=1){EVP_MD_CTX_free(ctx);fclose(file);return PMV_ERROR_IO;}
 if(ferror(file)||EVP_DigestFinal_ex(ctx,digest,&digest_size)!=1||digest_size!=32){EVP_MD_CTX_free(ctx);fclose(file);return PMV_ERROR_IO;}
 EVP_MD_CTX_free(ctx);fclose(file);
 for(i=0;i<digest_size;++i){output[i*2]=hex[digest[i]>>4];output[i*2+1]=hex[digest[i]&15];}
 output[64]='\0';return PMV_OK;
}

static pmv_status compute_dhash(const char *path,char output[17]){
 int width=0,height=0,channels=0,x,y;unsigned char *pixels;uint64_t hash=0;
 if(!stbi_info(path,&width,&height,&channels))return PMV_ERROR_NOT_INITIALIZED;
 if(width<=0||height<=0||width>10000||height>10000)return PMV_ERROR_LIMIT_EXCEEDED;
 pixels=stbi_load(path,&width,&height,&channels,1);if(!pixels)return PMV_ERROR_NOT_INITIALIZED;
 for(y=0;y<8;++y){
  int py=height==1?0:(y*(height-1))/7;
  for(x=0;x<8;++x){
   int lx=width==1?0:(x*(width-1))/8;
   int rx=width==1?0:((x+1)*(width-1))/8;
   unsigned char left=pixels[(size_t)py*(size_t)width+(size_t)lx];
   unsigned char right=pixels[(size_t)py*(size_t)width+(size_t)rx];
   hash=(hash<<1)|(left>right?1u:0u);
  }
 }
 stbi_image_free(pixels);
 snprintf(output,17,"%016llx",(unsigned long long)hash);return PMV_OK;
}
static pmv_status store_dhash(sqlite3 *db,const char *path,const char *hash){
 sqlite3_stmt *st=NULL;int rc;
 if(hash){
  rc=sqlite3_prepare_v2(db,"INSERT INTO local_library_perceptual_hash(full_path,dhash_hex) VALUES(?1,?2) ON CONFLICT(full_path) DO UPDATE SET dhash_hex=excluded.dhash_hex;",-1,&st,NULL);
  if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,path,-1,SQLITE_TRANSIENT);
  if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,2,hash,-1,SQLITE_TRANSIENT);
 }else{
  rc=sqlite3_prepare_v2(db,"DELETE FROM local_library_perceptual_hash WHERE full_path=?1;",-1,&st,NULL);
  if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,path,-1,SQLITE_TRANSIENT);
 }
 if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
 return rc==SQLITE_DONE?PMV_OK:PMV_ERROR_STORAGE;
}

static pmv_status upsert_record(index_scan_context *ctx,const pmv_library_item *item){
 static const char sql[]="INSERT INTO local_library_files(full_path,root_path,size_bytes,modified_unix_seconds,sha256,last_seen_generation) VALUES(?1,?2,?3,?4,?5,?6) ON CONFLICT(full_path) DO UPDATE SET root_path=excluded.root_path,size_bytes=excluded.size_bytes,modified_unix_seconds=excluded.modified_unix_seconds,sha256=excluded.sha256,last_seen_generation=excluded.last_seen_generation;";
 sqlite3_stmt *st=NULL;char hash[65],dhash[17];struct stat before,after;int rc;pmv_status status;
 if(stat(item->full_path,&before)!=0)return PMV_ERROR_IO;
 status=hash_file(item->full_path,hash);if(status!=PMV_OK)return status;
 status=compute_dhash(item->full_path,dhash);
 if(status==PMV_ERROR_LIMIT_EXCEEDED)return status;
 if(status!=PMV_OK)dhash[0]='\0';
 if(stat(item->full_path,&after)!=0||before.st_size!=after.st_size||before.st_mtime!=after.st_mtime)return PMV_ERROR_IO;
 rc=sqlite3_prepare_v2(ctx->index->db,sql,-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,item->full_path,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,2,ctx->root,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,3,(sqlite3_int64)item->size_bytes);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,4,(sqlite3_int64)item->modified_unix_seconds);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,5,hash,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,6,ctx->generation);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);
 sqlite3_finalize(st);if(rc!=SQLITE_DONE)return PMV_ERROR_STORAGE;status=store_dhash(ctx->index->db,item->full_path,dhash[0]?dhash:NULL);if(status!=PMV_OK)return status;++ctx->indexed;return PMV_OK;
}
static int scan_item(void *data,const pmv_library_item *item){
 index_scan_context *ctx=(index_scan_context*)data;pmv_status status=upsert_record(ctx,item);
 if(status==PMV_OK)return 1;
 ++ctx->errors;if(ctx->on_error)ctx->on_error(ctx->user_data,item->full_path,status);
 if(status==PMV_ERROR_STORAGE||status==PMV_ERROR_OUT_OF_MEMORY){ctx->failure=status;return 0;}
 return 1;
}
static void scan_error(void *data,const char *path,pmv_status status){
 index_scan_context *ctx=(index_scan_context*)data;++ctx->errors;if(ctx->on_error)ctx->on_error(ctx->user_data,path,status);
}
pmv_status pmv_library_index_open(const char *path,pmv_library_index **out){
 pmv_library_index *idx;const char *schema=
 "CREATE TABLE IF NOT EXISTS local_library_roots(root_path TEXT PRIMARY KEY,generation INTEGER NOT NULL);"
 "CREATE TABLE IF NOT EXISTS local_library_files(full_path TEXT PRIMARY KEY,root_path TEXT NOT NULL,size_bytes INTEGER NOT NULL,modified_unix_seconds INTEGER NOT NULL,sha256 TEXT NOT NULL,last_seen_generation INTEGER NOT NULL);"
 "CREATE INDEX IF NOT EXISTS ix_local_library_root ON local_library_files(root_path);"
 "CREATE INDEX IF NOT EXISTS ix_local_library_sha256 ON local_library_files(sha256);"
 "CREATE TABLE IF NOT EXISTS local_library_perceptual_hash(full_path TEXT PRIMARY KEY,dhash_hex TEXT NOT NULL);"
 "CREATE INDEX IF NOT EXISTS ix_local_library_dhash ON local_library_perceptual_hash(dhash_hex);";
 if(!path||!path[0]||!out)return PMV_ERROR_INVALID_ARGUMENT;*out=NULL;
 idx=(pmv_library_index*)calloc(1,sizeof(*idx));if(!idx)return PMV_ERROR_OUT_OF_MEMORY;
 if(sqlite3_open_v2(path,&idx->db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_FULLMUTEX,NULL)!=SQLITE_OK){if(idx->db)sqlite3_close(idx->db);free(idx);return PMV_ERROR_STORAGE;}
 sqlite3_busy_timeout(idx->db,5000);
 if(sql_exec(idx->db,"PRAGMA journal_mode=WAL;")!=PMV_OK||sql_exec(idx->db,"PRAGMA synchronous=FULL;")!=PMV_OK||sql_exec(idx->db,schema)!=PMV_OK){sqlite3_close(idx->db);free(idx);return PMV_ERROR_STORAGE;}
 *out=idx;return PMV_OK;
}
void pmv_library_index_close(pmv_library_index *idx){if(!idx)return;if(idx->db)sqlite3_close(idx->db);free(idx);}
pmv_status pmv_library_index_scan(pmv_library_index *idx,const char *root,const pmv_library_scan_options *options,pmv_library_error_fn on_error,void *user_data,uint64_t *out_count){
 static const char upsert_root[]="INSERT INTO local_library_roots(root_path,generation) VALUES(?1,1) ON CONFLICT(root_path) DO UPDATE SET generation=generation+1;";
 sqlite3_stmt *st=NULL;index_scan_context ctx;int rc;pmv_status status;
 if(!idx||!root||!root[0])return PMV_ERROR_INVALID_ARGUMENT;
 if(sql_exec(idx->db,"BEGIN IMMEDIATE;")!=PMV_OK)return PMV_ERROR_STORAGE;
 rc=sqlite3_prepare_v2(idx->db,upsert_root,-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,root,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);
 sqlite3_finalize(st);if(rc!=SQLITE_DONE){sql_exec(idx->db,"ROLLBACK;");return PMV_ERROR_STORAGE;}
 rc=sqlite3_prepare_v2(idx->db,"SELECT generation FROM local_library_roots WHERE root_path=?1;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,root,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);
 if(rc!=SQLITE_ROW){sqlite3_finalize(st);sql_exec(idx->db,"ROLLBACK;");return PMV_ERROR_STORAGE;}
 memset(&ctx,0,sizeof(ctx));ctx.index=idx;ctx.root=root;ctx.generation=sqlite3_column_int64(st,0);ctx.on_error=on_error;ctx.user_data=user_data;ctx.failure=PMV_OK;sqlite3_finalize(st);
 status=pmv_library_scan_directory(root,options,scan_item,scan_error,&ctx,NULL);
 if(out_count)*out_count=ctx.indexed;
 if(status!=PMV_OK){sql_exec(idx->db,"ROLLBACK;");return ctx.failure!=PMV_OK?ctx.failure:status;}
 if(ctx.errors==0){
  rc=sqlite3_prepare_v2(idx->db,"DELETE FROM local_library_files WHERE root_path=?1 AND last_seen_generation<>?2;",-1,&st,NULL);
  if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,root,-1,SQLITE_TRANSIENT);
  if(rc==SQLITE_OK)rc=sqlite3_bind_int64(st,2,ctx.generation);
  if(rc==SQLITE_OK)rc=sqlite3_step(st);
  sqlite3_finalize(st);if(rc!=SQLITE_DONE){sql_exec(idx->db,"ROLLBACK;");return PMV_ERROR_STORAGE;}
 }
 status=sql_exec(idx->db,"DELETE FROM local_library_perceptual_hash WHERE full_path NOT IN (SELECT full_path FROM local_library_files);");if(status!=PMV_OK){sql_exec(idx->db,"ROLLBACK;");return status;}return sql_exec(idx->db,"COMMIT;");
}
static pmv_status visit_query(pmv_library_index *idx,const char *sql,const char *root,pmv_library_index_visit_fn visitor,void *data){
 sqlite3_stmt *st=NULL;int rc=sqlite3_prepare_v2(idx->db,sql,-1,&st,NULL);
 if(rc==SQLITE_OK&&root)rc=sqlite3_bind_text(st,1,root,-1,SQLITE_TRANSIENT);
 while(rc==SQLITE_OK&&(rc=sqlite3_step(st))==SQLITE_ROW){
  pmv_library_index_record record;memset(&record,0,sizeof(record));record.struct_size=(uint32_t)sizeof(record);
  record.full_path=(const char*)sqlite3_column_text(st,0);record.size_bytes=(uint64_t)sqlite3_column_int64(st,1);
  record.modified_unix_seconds=sqlite3_column_int64(st,2);record.sha256_hex=(const char*)sqlite3_column_text(st,3);
  record.duplicate_count=(uint32_t)sqlite3_column_int(st,4);
  if(!visitor(data,&record)){sqlite3_finalize(st);return PMV_OK;}rc=SQLITE_OK;
 }
 sqlite3_finalize(st);return rc==SQLITE_DONE?PMV_OK:PMV_ERROR_STORAGE;
}
pmv_status pmv_library_index_visit(pmv_library_index *idx,const char *root,pmv_library_index_visit_fn visitor,void *data){
 if(!idx||!root||!visitor)return PMV_ERROR_INVALID_ARGUMENT;
 return visit_query(idx,"SELECT full_path,size_bytes,modified_unix_seconds,sha256,1 FROM local_library_files WHERE root_path=?1 ORDER BY full_path;",root,visitor,data);
}
pmv_status pmv_library_index_visit_duplicates(pmv_library_index *idx,pmv_library_index_visit_fn visitor,void *data){
 if(!idx||!visitor)return PMV_ERROR_INVALID_ARGUMENT;
 return visit_query(idx,"SELECT f.full_path,f.size_bytes,f.modified_unix_seconds,f.sha256,(SELECT COUNT(*) FROM local_library_files d WHERE d.sha256=f.sha256) FROM local_library_files f WHERE f.sha256 IN (SELECT sha256 FROM local_library_files GROUP BY sha256 HAVING COUNT(*)>1) ORDER BY f.sha256,f.full_path;",NULL,visitor,data);
}

static unsigned int hamming_distance(uint64_t value){unsigned int count=0;while(value){value&=value-1;++count;}return count;}
pmv_status pmv_library_index_visit_similar(pmv_library_index *idx,const char *reference,
 uint32_t max_distance,pmv_library_index_visit_fn visitor,void *data){
 sqlite3_stmt *st=NULL;char reference_hash[17];uint64_t reference_value;int rc;
 if(!idx||!reference||!visitor||max_distance>64)return PMV_ERROR_INVALID_ARGUMENT;
 rc=sqlite3_prepare_v2(idx->db,"SELECT dhash_hex FROM local_library_perceptual_hash WHERE full_path=?1;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,reference,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);
 if(rc!=SQLITE_ROW){sqlite3_finalize(st);return rc==SQLITE_DONE?PMV_ERROR_NOT_INITIALIZED:PMV_ERROR_STORAGE;}
 snprintf(reference_hash,sizeof(reference_hash),"%s",(const char*)sqlite3_column_text(st,0));sqlite3_finalize(st);
 reference_value=(uint64_t)strtoull(reference_hash,NULL,16);
 rc=sqlite3_prepare_v2(idx->db,"SELECT f.full_path,f.size_bytes,f.modified_unix_seconds,f.sha256,p.dhash_hex,(SELECT COUNT(*) FROM local_library_files d WHERE d.sha256=f.sha256) FROM local_library_files f JOIN local_library_perceptual_hash p ON p.full_path=f.full_path WHERE f.full_path<>?1 ORDER BY f.full_path;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,reference,-1,SQLITE_TRANSIENT);
 while(rc==SQLITE_OK&&(rc=sqlite3_step(st))==SQLITE_ROW){
  pmv_library_index_record record;uint64_t candidate=(uint64_t)strtoull((const char*)sqlite3_column_text(st,4),NULL,16);
  unsigned int distance=hamming_distance(reference_value^candidate);
  if(distance<=max_distance){
   memset(&record,0,sizeof(record));record.struct_size=(uint32_t)sizeof(record);
   record.full_path=(const char*)sqlite3_column_text(st,0);record.size_bytes=(uint64_t)sqlite3_column_int64(st,1);
   record.modified_unix_seconds=sqlite3_column_int64(st,2);record.sha256_hex=(const char*)sqlite3_column_text(st,3);
   record.duplicate_count=(uint32_t)sqlite3_column_int(st,5);record.perceptual_distance=distance;
   if(!visitor(data,&record)){sqlite3_finalize(st);return PMV_OK;}
  }
  rc=SQLITE_OK;
 }
 sqlite3_finalize(st);return rc==SQLITE_DONE?PMV_OK:PMV_ERROR_STORAGE;
}

pmv_status pmv_library_index_remove_root(pmv_library_index *idx,const char *root){
 sqlite3_stmt *st=NULL;int rc;if(!idx||!root)return PMV_ERROR_INVALID_ARGUMENT;
 if(sql_exec(idx->db,"BEGIN IMMEDIATE;")!=PMV_OK)return PMV_ERROR_STORAGE;
 rc=sqlite3_prepare_v2(idx->db,"DELETE FROM local_library_perceptual_hash WHERE full_path IN (SELECT full_path FROM local_library_files WHERE root_path=?1);",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,root,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
 if(rc!=SQLITE_DONE){sql_exec(idx->db,"ROLLBACK;");return PMV_ERROR_STORAGE;}
 rc=sqlite3_prepare_v2(idx->db,"DELETE FROM local_library_roots WHERE root_path=?1;",-1,&st,NULL);
 if(rc==SQLITE_OK)rc=sqlite3_bind_text(st,1,root,-1,SQLITE_TRANSIENT);
 if(rc==SQLITE_OK)rc=sqlite3_step(st);sqlite3_finalize(st);
 if(rc!=SQLITE_DONE){sql_exec(idx->db,"ROLLBACK;");return PMV_ERROR_STORAGE;}
 return sql_exec(idx->db,"COMMIT;");
}
