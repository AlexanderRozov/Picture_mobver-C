#include "picturemobver/pmv_queue.h"
#include <sqlite3.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

struct pmv_queue { sqlite3 *db; };

static pmv_status exec_sql(sqlite3 *db, const char *sql)
{
    char *message = NULL;
    int rc = sqlite3_exec(db, sql, NULL, NULL, &message);
    sqlite3_free(message);
    return rc == SQLITE_OK ? PMV_OK : PMV_ERROR_STORAGE;
}

static int valid_text(const char *value) { return value != NULL && value[0] != '\0'; }

static char *duplicate_text(const unsigned char *value)
{
    size_t length;
    char *copy;
    if (value == NULL) return NULL;
    length = strlen((const char *)value);
    copy = (char *)malloc(length + 1U);
    if (copy != NULL) memcpy(copy, value, length + 1U);
    return copy;
}

pmv_status pmv_queue_open(const char *database_path, pmv_queue **out_queue)
{
    pmv_queue *queue;
    int rc;
    const char *schema =
        "PRAGMA journal_mode=WAL;"
        "PRAGMA synchronous=FULL;"
        "PRAGMA foreign_keys=ON;"
        "CREATE TABLE IF NOT EXISTS gallery_download_queue("
        "source_id TEXT NOT NULL, post_id INTEGER NOT NULL, payload_json TEXT NOT NULL,"
        "destination_directory TEXT NOT NULL, status INTEGER NOT NULL DEFAULT 0,"
        "downloaded_path TEXT, error TEXT, added_at_unix_ms INTEGER NOT NULL,"
        "attempts INTEGER NOT NULL DEFAULT 0, PRIMARY KEY(source_id,post_id));"
        "CREATE INDEX IF NOT EXISTS ix_gallery_queue_status_added "
        "ON gallery_download_queue(status,added_at_unix_ms);";
    if (out_queue == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    *out_queue = NULL;
    if (!valid_text(database_path)) return PMV_ERROR_INVALID_ARGUMENT;
    queue = (pmv_queue *)calloc(1U, sizeof(*queue));
    if (queue == NULL) return PMV_ERROR_OUT_OF_MEMORY;
    rc = sqlite3_open_v2(database_path, &queue->db,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, NULL);
    if (rc != SQLITE_OK) { pmv_queue_close(queue); return PMV_ERROR_STORAGE; }
    sqlite3_busy_timeout(queue->db, 5000);
    if (exec_sql(queue->db, schema) != PMV_OK) { pmv_queue_close(queue); return PMV_ERROR_STORAGE; }
    *out_queue = queue;
    return PMV_OK;
}

void pmv_queue_close(pmv_queue *queue)
{
    if (queue == NULL) return;
    if (queue->db != NULL) sqlite3_close(queue->db);
    free(queue);
}

pmv_status pmv_queue_recover(pmv_queue *queue, uint64_t *recovered_count)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (queue == NULL || recovered_count == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    *recovered_count = 0U;
    if (sqlite3_prepare_v2(queue->db,
        "UPDATE gallery_download_queue SET status=0,error='Recovered after interrupted download' "
        "WHERE status=1;", -1, &stmt, NULL) != SQLITE_OK) return PMV_ERROR_STORAGE;
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) *recovered_count = (uint64_t)sqlite3_changes(queue->db);
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE ? PMV_OK : PMV_ERROR_STORAGE;
}

pmv_status pmv_queue_enqueue(pmv_queue *queue, const pmv_queue_item *item, uint8_t *inserted)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (queue == NULL || item == NULL || inserted == NULL ||
        item->struct_size < (uint32_t)sizeof(*item) ||
        !valid_text(item->source_id) || !valid_text(item->payload_json) ||
        !valid_text(item->destination_directory)) return PMV_ERROR_INVALID_ARGUMENT;
    *inserted = 0U;
    if (sqlite3_prepare_v2(queue->db,
        "INSERT OR IGNORE INTO gallery_download_queue(source_id,post_id,payload_json,"
        "destination_directory,status,added_at_unix_ms) VALUES(?,?,?,?,0,?);",
        -1, &stmt, NULL) != SQLITE_OK) return PMV_ERROR_STORAGE;
    sqlite3_bind_text(stmt, 1, item->source_id, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 2, item->post_id);
    sqlite3_bind_text(stmt, 3, item->payload_json, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, item->destination_directory, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 5, item->added_at_unix_ms);
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) *inserted = sqlite3_changes(queue->db) == 1 ? 1U : 0U;
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE ? PMV_OK : PMV_ERROR_STORAGE;
}

pmv_status pmv_queue_claim_next(pmv_queue *queue, pmv_queue_item *item)
{
    sqlite3_stmt *select_stmt = NULL, *update_stmt = NULL;
    int rc;
    const unsigned char *source, *payload, *destination;
    char *source_copy = NULL, *payload_copy = NULL, *destination_copy = NULL;
    if (queue == NULL || item == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    memset(item, 0, sizeof(*item));
    if (exec_sql(queue->db, "BEGIN IMMEDIATE;") != PMV_OK) return PMV_ERROR_STORAGE;
    rc = sqlite3_prepare_v2(queue->db,
        "SELECT source_id,post_id,payload_json,destination_directory,added_at_unix_ms,attempts "
        "FROM gallery_download_queue WHERE status=0 ORDER BY added_at_unix_ms,source_id,post_id LIMIT 1;",
        -1, &select_stmt, NULL);
    if (rc != SQLITE_OK) goto rollback;
    rc = sqlite3_step(select_stmt);
    if (rc == SQLITE_DONE) { sqlite3_finalize(select_stmt); exec_sql(queue->db, "COMMIT;"); return PMV_OK; }
    if (rc != SQLITE_ROW) goto rollback;
    source = sqlite3_column_text(select_stmt, 0);
    payload = sqlite3_column_text(select_stmt, 2);
    destination = sqlite3_column_text(select_stmt, 3);
    if (source == NULL || payload == NULL || destination == NULL) goto rollback;
    source_copy = duplicate_text(source);
    payload_copy = duplicate_text(payload);
    destination_copy = duplicate_text(destination);
    if (source_copy == NULL || payload_copy == NULL || destination_copy == NULL) goto rollback;
    item->source_id = source_copy;
    item->post_id = sqlite3_column_int64(select_stmt, 1);
    item->payload_json = payload_copy;
    item->destination_directory = destination_copy;
    item->added_at_unix_ms = sqlite3_column_int64(select_stmt, 4);
    item->attempts = (uint32_t)sqlite3_column_int(select_stmt, 5);
    item->status = PMV_QUEUE_DOWNLOADING;
    rc = sqlite3_prepare_v2(queue->db,
        "UPDATE gallery_download_queue SET status=1,attempts=attempts+1,error=NULL "
        "WHERE source_id=? AND post_id=? AND status=0;", -1, &update_stmt, NULL);
    if (rc != SQLITE_OK) goto rollback;
    sqlite3_bind_text(update_stmt, 1, item->source_id, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(update_stmt, 2, item->post_id);
    rc = sqlite3_step(update_stmt);
    if (rc != SQLITE_DONE || sqlite3_changes(queue->db) != 1) goto rollback;
    sqlite3_finalize(select_stmt); sqlite3_finalize(update_stmt);
    if (exec_sql(queue->db, "COMMIT;") != PMV_OK) {
        pmv_queue_item_release(item);
        return PMV_ERROR_STORAGE;
    }
    item->struct_size = (uint32_t)sizeof(*item);
    item->attempts += 1U;
    return PMV_OK;
rollback:
    sqlite3_finalize(select_stmt); sqlite3_finalize(update_stmt);
    exec_sql(queue->db, "ROLLBACK;");
    free(source_copy); free(payload_copy); free(destination_copy);
    memset(item, 0, sizeof(*item));
    return PMV_ERROR_STORAGE;
}

void pmv_queue_item_release(pmv_queue_item *item)
{
    if (item == NULL) return;
    free((void *)item->source_id);
    free((void *)item->payload_json);
    free((void *)item->destination_directory);
    free((void *)item->downloaded_path);
    free((void *)item->error);
    memset(item, 0, sizeof(*item));
}

static pmv_status update_item(pmv_queue *queue, const char *sql, const char *source_id,
    int64_t post_id, const char *value)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (queue == NULL || !valid_text(source_id)) return PMV_ERROR_INVALID_ARGUMENT;
    if (sqlite3_prepare_v2(queue->db, sql, -1, &stmt, NULL) != SQLITE_OK) return PMV_ERROR_STORAGE;
    if (strstr(sql, "downloaded_path") != NULL) {
        if (!valid_text(value)) { sqlite3_finalize(stmt); return PMV_ERROR_INVALID_ARGUMENT; }
        sqlite3_bind_text(stmt, 1, value, -1, SQLITE_TRANSIENT);
    } else {
        sqlite3_bind_text(stmt, 1, value != NULL ? value : "", -1, SQLITE_TRANSIENT);
    }
    sqlite3_bind_text(stmt, 2, source_id, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 3, post_id);
    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE && sqlite3_changes(queue->db) == 1 ? PMV_OK : PMV_ERROR_STORAGE;
}

pmv_status pmv_queue_complete(pmv_queue *queue, const char *source_id, int64_t post_id, const char *downloaded_path)
{
    return update_item(queue,
        "UPDATE gallery_download_queue SET status=2,downloaded_path=?,error=NULL "
        "WHERE source_id=? AND post_id=? AND status=1;", source_id, post_id, downloaded_path);
}

pmv_status pmv_queue_fail(pmv_queue *queue, const char *source_id, int64_t post_id,
    const char *error, uint8_t retryable)
{
    return update_item(queue, retryable
        ? "UPDATE gallery_download_queue SET status=0,error=? WHERE source_id=? AND post_id=? AND status=1;"
        : "UPDATE gallery_download_queue SET status=3,error=? WHERE source_id=? AND post_id=? AND status=1;",
        source_id, post_id, error);
}

pmv_status pmv_queue_remove(pmv_queue *queue, const char *source_id, int64_t post_id)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (queue == NULL || !valid_text(source_id)) return PMV_ERROR_INVALID_ARGUMENT;
    if (sqlite3_prepare_v2(queue->db,
        "DELETE FROM gallery_download_queue WHERE source_id=? AND post_id=?;", -1, &stmt, NULL) != SQLITE_OK)
        return PMV_ERROR_STORAGE;
    sqlite3_bind_text(stmt, 1, source_id, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 2, post_id);
    rc = sqlite3_step(stmt); sqlite3_finalize(stmt);
    return rc == SQLITE_DONE ? PMV_OK : PMV_ERROR_STORAGE;
}

pmv_status pmv_queue_get_counts(pmv_queue *queue, pmv_queue_counts *counts)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (queue == NULL || counts == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    memset(counts, 0, sizeof(*counts));
    if (sqlite3_prepare_v2(queue->db,
        "SELECT status,COUNT(*) FROM gallery_download_queue GROUP BY status;", -1, &stmt, NULL) != SQLITE_OK)
        return PMV_ERROR_STORAGE;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        uint64_t count = (uint64_t)sqlite3_column_int64(stmt, 1);
        switch (sqlite3_column_int(stmt, 0)) {
        case 0: counts->pending = count; break;
        case 1: counts->downloading = count; break;
        case 2: counts->completed = count; break;
        case 3: counts->failed = count; break;
        case 4: counts->unavailable = count; break;
        default: break;
        }
    }
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE ? PMV_OK : PMV_ERROR_STORAGE;
}

pmv_status pmv_queue_visit(pmv_queue *queue, pmv_queue_visit_fn visitor, void *user_data)
{
    sqlite3_stmt *stmt = NULL;
    int rc;
    if (queue == NULL || visitor == NULL) return PMV_ERROR_INVALID_ARGUMENT;
    if (sqlite3_prepare_v2(queue->db,
        "SELECT source_id,post_id,payload_json,destination_directory,status,downloaded_path,error,"
        "added_at_unix_ms,attempts FROM gallery_download_queue ORDER BY added_at_unix_ms;",
        -1, &stmt, NULL) != SQLITE_OK) return PMV_ERROR_STORAGE;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        pmv_queue_item item;
        memset(&item, 0, sizeof(item));
        item.struct_size = (uint32_t)sizeof(item);
        item.source_id = (const char *)sqlite3_column_text(stmt, 0);
        item.post_id = sqlite3_column_int64(stmt, 1);
        item.payload_json = (const char *)sqlite3_column_text(stmt, 2);
        item.destination_directory = (const char *)sqlite3_column_text(stmt, 3);
        item.status = (pmv_queue_status)sqlite3_column_int(stmt, 4);
        item.downloaded_path = (const char *)sqlite3_column_text(stmt, 5);
        item.error = (const char *)sqlite3_column_text(stmt, 6);
        item.added_at_unix_ms = sqlite3_column_int64(stmt, 7);
        item.attempts = (uint32_t)sqlite3_column_int(stmt, 8);
        if (visitor(user_data, &item) != PMV_OK) { sqlite3_finalize(stmt); return PMV_ERROR_CANCELLED; }
    }
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE ? PMV_OK : PMV_ERROR_STORAGE;
}
