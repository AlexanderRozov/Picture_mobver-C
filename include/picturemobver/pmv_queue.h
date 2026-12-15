#ifndef PICTUREMOBVER_PMV_QUEUE_H
#define PICTUREMOBVER_PMV_QUEUE_H
#include "pmv.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct pmv_queue pmv_queue;
typedef enum pmv_queue_status {
    PMV_QUEUE_PENDING = 0,
    PMV_QUEUE_DOWNLOADING = 1,
    PMV_QUEUE_COMPLETED = 2,
    PMV_QUEUE_FAILED = 3,
    PMV_QUEUE_UNAVAILABLE = 4
} pmv_queue_status;

typedef struct pmv_queue_item {
    uint32_t struct_size;
    const char *source_id;
    int64_t post_id;
    const char *payload_json;
    const char *destination_directory;
    pmv_queue_status status;
    const char *downloaded_path;
    const char *error;
    int64_t added_at_unix_ms;
    uint32_t attempts;
} pmv_queue_item;

typedef struct pmv_queue_counts {
    uint64_t pending;
    uint64_t downloading;
    uint64_t completed;
    uint64_t failed;
    uint64_t unavailable;
} pmv_queue_counts;

typedef pmv_status (*pmv_queue_visit_fn)(void *user_data, const pmv_queue_item *item);

PMV_API pmv_status pmv_queue_open(const char *database_path, pmv_queue **out_queue);
PMV_API void pmv_queue_close(pmv_queue *queue);
PMV_API pmv_status pmv_queue_recover(pmv_queue *queue, uint64_t *recovered_count);
PMV_API pmv_status pmv_queue_enqueue(pmv_queue *queue, const pmv_queue_item *item, uint8_t *inserted);
PMV_API pmv_status pmv_queue_claim_next(pmv_queue *queue, pmv_queue_item *item);
PMV_API void pmv_queue_item_release(pmv_queue_item *item);
PMV_API pmv_status pmv_queue_complete(pmv_queue *queue, const char *source_id, int64_t post_id,
    const char *downloaded_path);
PMV_API pmv_status pmv_queue_fail(pmv_queue *queue, const char *source_id, int64_t post_id,
    const char *error, uint8_t retryable);
PMV_API pmv_status pmv_queue_remove(pmv_queue *queue, const char *source_id, int64_t post_id);
PMV_API pmv_status pmv_queue_get_counts(pmv_queue *queue, pmv_queue_counts *counts);
PMV_API pmv_status pmv_queue_visit(pmv_queue *queue, pmv_queue_visit_fn visitor, void *user_data);

#ifdef __cplusplus
}
#endif
#endif
