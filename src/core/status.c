#include "picturemobver/pmv.h"

const char *pmv_status_string(pmv_status status)
{
    switch (status) {
        case PMV_OK: return "Success";
        case PMV_ERROR_INVALID_ARGUMENT: return "Invalid argument";
        case PMV_ERROR_OUT_OF_MEMORY: return "Out of memory";
        case PMV_ERROR_NOT_INITIALIZED: return "Client is not initialized";
        case PMV_ERROR_NOT_IMPLEMENTED: return "Feature is not implemented yet";
        case PMV_ERROR_NETWORK: return "Network error";
        case PMV_ERROR_PROVIDER: return "Provider error";
        case PMV_ERROR_STORAGE: return "Storage error";
        case PMV_ERROR_CANCELLED: return "Operation cancelled";
        case PMV_ERROR_IO: return "Input/output error";
        case PMV_ERROR_LIMIT_EXCEEDED: return "Configured limit exceeded";
        default: return "Unknown status";
    }
}
