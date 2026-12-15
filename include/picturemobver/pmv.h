#ifndef PICTUREMOBVER_PMV_H
#define PICTUREMOBVER_PMV_H

#include <stddef.h>
#include <stdint.h>

#if defined(PMV_STATIC)
    #define PMV_API
#elif defined(_WIN32)
    #if defined(PMV_BUILDING_LIBRARY)
        #define PMV_API __declspec(dllexport)
    #else
        #define PMV_API __declspec(dllimport)
    #endif
#else
    #define PMV_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PMV_VERSION_MAJOR 0
#define PMV_VERSION_MINOR 1
#define PMV_VERSION_PATCH 0

typedef struct pmv_client pmv_client;

typedef enum pmv_status {
    PMV_OK = 0,
    PMV_ERROR_INVALID_ARGUMENT = 1,
    PMV_ERROR_OUT_OF_MEMORY = 2,
    PMV_ERROR_NOT_INITIALIZED = 3,
    PMV_ERROR_NOT_IMPLEMENTED = 4,
    PMV_ERROR_NETWORK = 5,
    PMV_ERROR_PROVIDER = 6,
    PMV_ERROR_STORAGE = 7,
    PMV_ERROR_CANCELLED = 8,
    PMV_ERROR_IO = 9,
    PMV_ERROR_LIMIT_EXCEEDED = 10
} pmv_status;

typedef struct pmv_config {
    uint32_t struct_size;
    uint32_t max_parallel_downloads;
    uint32_t max_attempts;
    uint32_t request_timeout_ms;
    const char *data_directory;
    const char *user_agent;
} pmv_config;

typedef struct pmv_version {
    uint32_t major;
    uint32_t minor;
    uint32_t patch;
} pmv_version;

PMV_API void pmv_config_init(pmv_config *config);
PMV_API pmv_status pmv_create(const pmv_config *config, pmv_client **out_client);
PMV_API void pmv_destroy(pmv_client *client);
PMV_API pmv_version pmv_get_version(void);
PMV_API const char *pmv_status_string(pmv_status status);
PMV_API const char *pmv_last_error(const pmv_client *client);

#ifdef __cplusplus
}
#endif
#endif
