#ifndef PMV_INTERNAL_H
#define PMV_INTERNAL_H
#include "picturemobver/pmv.h"
#include "picturemobver/pmv_provider.h"
struct pmv_provider {
    char *source_id;
    char *display_name;
    char **supported_filters;
    pmv_string_view *filter_views;
    size_t supported_filter_count;
    uint64_t capabilities;
    pmv_provider_vtable vtable;
    void *context;
};
struct pmv_client {
    uint32_t max_parallel_downloads;
    uint32_t max_attempts;
    uint32_t request_timeout_ms;
    char *data_directory;
    char *user_agent;
    char last_error[256];
    pmv_provider **providers;
    size_t provider_count;
    size_t provider_capacity;
};
char *pmv_string_duplicate(const char *value);
void pmv_provider_destroy_internal(pmv_provider *provider);
#endif
