#include "picturemobver/pmv_models.h"
#include <limits.h>

pmv_download_failure_category pmv_classify_http_failure(uint16_t http_status)
{
    if (http_status == 404U || http_status == 410U)
        return PMV_DOWNLOAD_FAILURE_MISSING;
    if (http_status == 429U || http_status == 509U)
        return PMV_DOWNLOAD_FAILURE_RATE_LIMITED;
    if (http_status == 0U || http_status == 408U || http_status == 425U ||
        http_status >= 500U)
        return PMV_DOWNLOAD_FAILURE_TRANSIENT;
    return PMV_DOWNLOAD_FAILURE_REJECTED;
}

int pmv_download_failure_is_retryable(pmv_download_failure_category category)
{
    return category == PMV_DOWNLOAD_FAILURE_TRANSIENT ||
        category == PMV_DOWNLOAD_FAILURE_RATE_LIMITED;
}

uint32_t pmv_download_failure_get_retry_delay_ms(
    const pmv_download_failure_info *failure,
    uint32_t fallback_delay_ms,
    int64_t now_unix_seconds)
{
    uint64_t seconds;

    if (failure == NULL || failure->struct_size < (uint32_t)sizeof(*failure))
        return fallback_delay_ms;
    if (failure->has_retry_after_date != 0U) {
        if (failure->retry_after_unix_seconds <= now_unix_seconds) return 0U;
        seconds = (uint64_t)failure->retry_after_unix_seconds -
            (uint64_t)now_unix_seconds;
        if (seconds > (uint64_t)UINT32_MAX / UINT64_C(1000)) return UINT32_MAX;
        return (uint32_t)(seconds * UINT64_C(1000));
    }
    if (failure->has_retry_after_ms != 0U) return failure->retry_after_ms;
    return fallback_delay_ms;
}
