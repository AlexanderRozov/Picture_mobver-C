#include "picturemobver/pmv_queue.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void remove_database(const char *path)
{
    char sidecar[256];
    (void)remove(path);
    (void)snprintf(sidecar, sizeof(sidecar), "%s-wal", path); (void)remove(sidecar);
    (void)snprintf(sidecar, sizeof(sidecar), "%s-shm", path); (void)remove(sidecar);
}

int main(void)
{
    const char *path = "pmv_queue_test.db";
    pmv_queue *queue = NULL;
    pmv_queue_item input;
    pmv_queue_item claimed;
    pmv_queue_counts counts;
    uint8_t inserted = 0U;
    uint64_t recovered = 0U;

    remove_database(path);
    assert(pmv_queue_open(path, &queue) == PMV_OK);
    memset(&input, 0, sizeof(input));
    input.struct_size = (uint32_t)sizeof(input);
    input.source_id = "danbooru";
    input.post_id = 42;
    input.payload_json = "{\"id\":42}";
    input.destination_directory = "downloads";
    input.added_at_unix_ms = 1000;
    assert(pmv_queue_enqueue(queue, &input, &inserted) == PMV_OK && inserted == 1U);
    assert(pmv_queue_enqueue(queue, &input, &inserted) == PMV_OK && inserted == 0U);

    memset(&claimed, 0, sizeof(claimed));
    assert(pmv_queue_claim_next(queue, &claimed) == PMV_OK);
    assert(claimed.struct_size == (uint32_t)sizeof(claimed));
    assert(strcmp(claimed.source_id, "danbooru") == 0);
    assert(claimed.post_id == 42 && claimed.attempts == 1U);
    pmv_queue_item_release(&claimed);

    assert(pmv_queue_recover(queue, &recovered) == PMV_OK && recovered == 1U);
    assert(pmv_queue_claim_next(queue, &claimed) == PMV_OK);
    assert(claimed.struct_size == (uint32_t)sizeof(claimed) && claimed.attempts == 2U);
    assert(pmv_queue_complete(queue, "danbooru", 42, "downloads/danbooru_42.jpg") == PMV_OK);
    pmv_queue_item_release(&claimed);

    assert(pmv_queue_get_counts(queue, &counts) == PMV_OK);
    assert(counts.completed == 1U && counts.pending == 0U && counts.downloading == 0U);
    memset(&claimed, 0, sizeof(claimed));
    assert(pmv_queue_claim_next(queue, &claimed) == PMV_OK && claimed.struct_size == 0U);

    pmv_queue_close(queue);
    remove_database(path);
    return 0;
}
