#define _POSIX_C_SOURCE 200809L
#include "picturemobver/pmv_library.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define pmv_strcasecmp _stricmp
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <strings.h>
#define pmv_strcasecmp strcasecmp
#endif
typedef struct scan_context {
 const pmv_library_scan_options *options;
 pmv_library_item_fn on_item;
 pmv_library_error_fn on_error;
 void *user_data;
 uint64_t found;
} scan_context;
static int equals_ignore_case(const char *a,const char *b){return pmv_strcasecmp(a,b)==0;}
static int contains_ignore_case(const char *text,const char *part){
 size_t n;
 if(part==NULL||part[0]=='\0')return 1;
 n=strlen(part);
 for(;*text;++text){size_t i=0;while(i<n&&text[i]&&tolower((unsigned char)text[i])==tolower((unsigned char)part[i]))++i;if(i==n)return 1;}
 return 0;
}
static int supported_image(const char *ext){
 static const char *values[]={".jpg",".jpeg",".png",".gif",".webp",".avif",".bmp",".tif",".tiff",".jxl"};
 size_t i;for(i=0;i<sizeof(values)/sizeof(values[0]);++i)if(equals_ignore_case(ext,values[i]))return 1;return 0;
}
static const char *file_name_of(const char *path){
 const char *a=strrchr(path,'/'),*b=strrchr(path,'\\'),*last=a;
 if(b!=NULL&&(last==NULL||b>last))last=b;return last?last+1:path;
}
static const char *extension_of(const char *name){const char *dot=strrchr(name,'.');return dot&&dot!=name?dot:"";}
static char *join_path(const char *directory,const char *name){
 size_t a=strlen(directory),b=strlen(name);char separator='/';char *result;
#ifdef _WIN32
 separator='\\';
#endif
 result=(char*)malloc(a+b+2);if(!result)return NULL;memcpy(result,directory,a);
 if(a&&directory[a-1]!='/'&&directory[a-1]!='\\')result[a++]=separator;
 memcpy(result+a,name,b+1);return result;
}
static pmv_status emit_file(scan_context *ctx,const char *path,uint64_t size,int64_t modified){
 pmv_library_item item;const char *name=file_name_of(path),*ext=extension_of(name);
 if(!supported_image(ext))return PMV_OK;
 memset(&item,0,sizeof(item));item.struct_size=(uint32_t)sizeof(item);item.full_path=path;
 item.file_name=name;item.extension=ext;item.size_bytes=size;item.modified_unix_seconds=modified;
 ++ctx->found;return ctx->on_item(ctx->user_data,&item)?PMV_OK:PMV_ERROR_CANCELLED;
}
#ifdef _WIN32
static pmv_status scan_directory(scan_context *ctx,const char *directory,uint32_t depth){
 WIN32_FIND_DATAA data;HANDLE handle;char *pattern;pmv_status status=PMV_OK;
 if(depth>ctx->options->max_depth)return PMV_OK;
 pattern=join_path(directory,"*");if(!pattern)return PMV_ERROR_OUT_OF_MEMORY;
 handle=FindFirstFileA(pattern,&data);free(pattern);
 if(handle==INVALID_HANDLE_VALUE){if(ctx->on_error)ctx->on_error(ctx->user_data,directory,PMV_ERROR_IO);return PMV_OK;}
 do{
  char *path;uint64_t size;int64_t modified;
  if(!strcmp(data.cFileName,".")||!strcmp(data.cFileName,".."))continue;
  if(!ctx->options->include_hidden&&(data.dwFileAttributes&FILE_ATTRIBUTE_HIDDEN))continue;
  path=join_path(directory,data.cFileName);if(!path){status=PMV_ERROR_OUT_OF_MEMORY;break;}
  if(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){if(ctx->options->recursive)status=scan_directory(ctx,path,depth+1);}
  else{ULARGE_INTEGER bytes,ticks;bytes.HighPart=data.nFileSizeHigh;bytes.LowPart=data.nFileSizeLow;ticks.HighPart=data.ftLastWriteTime.dwHighDateTime;ticks.LowPart=data.ftLastWriteTime.dwLowDateTime;size=bytes.QuadPart;modified=(int64_t)(ticks.QuadPart/10000000ULL)-11644473600LL;status=emit_file(ctx,path,size,modified);}
  free(path);if(status!=PMV_OK)break;
 }while(FindNextFileA(handle,&data));
 FindClose(handle);return status;
}
#else
static pmv_status scan_directory(scan_context *ctx,const char *directory,uint32_t depth){
 DIR *handle;struct dirent *entry;pmv_status status=PMV_OK;
 if(depth>ctx->options->max_depth)return PMV_OK;
 handle=opendir(directory);if(!handle){if(ctx->on_error)ctx->on_error(ctx->user_data,directory,PMV_ERROR_IO);return PMV_OK;}
 while((entry=readdir(handle))!=NULL){
  char *path;struct stat info;
  if(!strcmp(entry->d_name,".")||!strcmp(entry->d_name,".."))continue;
  if(!ctx->options->include_hidden&&entry->d_name[0]=='.')continue;
  path=join_path(directory,entry->d_name);if(!path){status=PMV_ERROR_OUT_OF_MEMORY;break;}
  if(lstat(path,&info)!=0||S_ISLNK(info.st_mode)){free(path);continue;}
  if(S_ISDIR(info.st_mode)){if(ctx->options->recursive)status=scan_directory(ctx,path,depth+1);}
  else if(S_ISREG(info.st_mode))status=emit_file(ctx,path,(uint64_t)info.st_size,(int64_t)info.st_mtime);
  free(path);if(status!=PMV_OK)break;
 }
 closedir(handle);return status;
}
#endif
void pmv_library_scan_options_init(pmv_library_scan_options *options){
 if(!options)return;memset(options,0,sizeof(*options));options->struct_size=(uint32_t)sizeof(*options);options->recursive=1;options->max_depth=128;
}
pmv_status pmv_library_scan_directory(const char *directory,const pmv_library_scan_options *options,
 pmv_library_item_fn on_item,pmv_library_error_fn on_error,void *user_data,uint64_t *out_found){
 pmv_library_scan_options defaults;scan_context ctx;pmv_status status;
 if(!directory||!directory[0]||!on_item)return PMV_ERROR_INVALID_ARGUMENT;
 pmv_library_scan_options_init(&defaults);memset(&ctx,0,sizeof(ctx));ctx.options=options?options:&defaults;
 if(ctx.options->struct_size<sizeof(pmv_library_scan_options)||!ctx.options->max_depth||ctx.options->max_depth>4096)return PMV_ERROR_INVALID_ARGUMENT;
 ctx.on_item=on_item;ctx.on_error=on_error;ctx.user_data=user_data;
 status=scan_directory(&ctx,directory,0);if(out_found)*out_found=ctx.found;return status;
}
typedef struct tag_match_context {
 const char *expected;
 int origin;
 int found;
} tag_match_context;
static int match_tag(void *data,const pmv_tag_assignment *assignment){
 tag_match_context *ctx=(tag_match_context*)data;
 if(ctx->origin>=0&&(int)assignment->origin!=ctx->origin)return 1;
 if(contains_ignore_case(assignment->tag_name,ctx->expected)||
    (assignment->origin==PMV_TAG_PROVIDER&&contains_ignore_case(assignment->source_id,ctx->expected)))ctx->found=1;
 return !ctx->found;
}
static int has_tag_origin(pmv_tag_store *tags,const char *path,const char *expected,int origin){
 tag_match_context ctx;
 if(!tags||!path||!expected||!expected[0])return 0;
 ctx.expected=expected;ctx.origin=origin;ctx.found=0;
 (void)pmv_tag_store_visit(tags,path,match_tag,&ctx);return ctx.found;
}
static int has_tag(pmv_tag_store *tags,const char *path,const char *expected){
 return has_tag_origin(tags,path,expected,-1);
}
static int match_query_term(const pmv_library_item *item,const char *term,pmv_tag_store *tags){
 if(!strncmp(term,"name:",5))return contains_ignore_case(item->file_name,term+5);
 if(!strncmp(term,"ext:",4)){
  const char *ext=term+4;char buffer[128];size_t n=strlen(ext);
  if(!n)return 0;
  if(ext[0]=='.')return equals_ignore_case(item->extension,ext);
  if(n>=sizeof(buffer))return 0;
  buffer[0]='.';memcpy(buffer+1,ext,n+1);return equals_ignore_case(item->extension,buffer);
 }
 if(!strncmp(term,"local:",6))return has_tag_origin(tags,item->full_path,term+6,PMV_TAG_LOCAL);
 if(!strncmp(term,"source:",7))return has_tag_origin(tags,item->full_path,term+7,PMV_TAG_PROVIDER);
 if(!strncmp(term,"tag:",4))return has_tag(tags,item->full_path,term+4);
 return contains_ignore_case(item->file_name,term)||has_tag(tags,item->full_path,term);
}
int pmv_library_item_matches(const pmv_library_item *item,const pmv_library_filter *filter,pmv_tag_store *tags){
 const char *query;size_t position=0,length,i;
 if(!item||!item->full_path||!item->file_name||!filter||filter->struct_size<sizeof(*filter))return 0;
 if((filter->included_tag_count&&!filter->included_tags)||(filter->excluded_tag_count&&!filter->excluded_tags))return 0;
 for(i=0;i<filter->included_tag_count;++i)if(!has_tag(tags,item->full_path,filter->included_tags[i]))return 0;
 for(i=0;i<filter->excluded_tag_count;++i)if(has_tag(tags,item->full_path,filter->excluded_tags[i]))return 0;
 query=filter->query;if(!query)return 1;length=strlen(query);
 while(position<length){
  char token[256];size_t used=0;int negative=0,matched;
  while(position<length&&isspace((unsigned char)query[position]))++position;if(position>=length)break;
  if(query[position]=='-'){negative=1;++position;}
  if(query[position]=='"'){++position;while(position<length&&query[position]!='"'&&used+1<sizeof(token))token[used++]=query[position++];if(position<length&&query[position]=='"')++position;}
  else while(position<length&&!isspace((unsigned char)query[position])&&used+1<sizeof(token))token[used++]=query[position++];
  token[used]='\0';if(!used)continue;matched=match_query_term(item,token,tags);
  if((negative&&matched)||(!negative&&!matched))return 0;
 }
 return 1;
}
static int compare_items(const pmv_library_item *a,const pmv_library_item *b,pmv_library_sort sort){
 int result;
 switch(sort){
  case PMV_LIBRARY_SORT_NAME_ASC:case PMV_LIBRARY_SORT_NAME_DESC:result=pmv_strcasecmp(a->file_name,b->file_name);return sort==PMV_LIBRARY_SORT_NAME_ASC?result:-result;
  case PMV_LIBRARY_SORT_SIZE_ASC:return (a->size_bytes>b->size_bytes)-(a->size_bytes<b->size_bytes);
  case PMV_LIBRARY_SORT_SIZE_DESC:return (a->size_bytes<b->size_bytes)-(a->size_bytes>b->size_bytes);
  case PMV_LIBRARY_SORT_MODIFIED_ASC:return (a->modified_unix_seconds>b->modified_unix_seconds)-(a->modified_unix_seconds<b->modified_unix_seconds);
  case PMV_LIBRARY_SORT_MODIFIED_DESC:return (a->modified_unix_seconds<b->modified_unix_seconds)-(a->modified_unix_seconds>b->modified_unix_seconds);
  default:return 0;
 }
}
pmv_status pmv_library_sort_items(pmv_library_item *items,size_t count,pmv_library_sort sort){
 size_t i;if((!items&&count)||sort<PMV_LIBRARY_SORT_NAME_ASC||sort>PMV_LIBRARY_SORT_MODIFIED_DESC)return PMV_ERROR_INVALID_ARGUMENT;
 for(i=1;i<count;++i){pmv_library_item value=items[i];size_t j=i;while(j&&compare_items(&value,&items[j-1],sort)<0){items[j]=items[j-1];--j;}items[j]=value;}
 return PMV_OK;
}
